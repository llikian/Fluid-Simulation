/***************************************************************************************************
 * @file  FluidSimulation.cpp
 * @brief Implementation of the FluidSimulation class
 **************************************************************************************************/

#include "FluidSimulation.hpp"

#include <cmath>
#include "engine/Context.hpp"
#include "maths/transforms.hpp"
#include "mesh/primitives.hpp"
#include "utility/Timer.hpp"
#include "imgui.h"

FluidSimulation::FluidSimulation()
    : fluid_shader({ "shaders/fluid/fluid.vert", "shaders/fluid/fluid.frag" }, "fluid"),
      line_mesh_shader({ "shaders/line_mesh/line_mesh.vert", "shaders/line_mesh/line_mesh.frag" }, "line mesh") {
    set_defaults();
    init();

    create_wireframe_cube_mesh(wireframe_cube);
}

FluidSimulation::~FluidSimulation() {
    delete_buffers();
}

void FluidSimulation::init() {
    frames = 0;

    Vector box_size = box.max_point - box.min_point;

    std::size_t x_count = box_size.x / (2.0f * particle_radius + particle_spacing);
    std::size_t y_count = box_size.y / (2.0f * particle_radius + particle_spacing) / 3;
    std::size_t z_count = box_size.z / (2.0f * particle_radius + particle_spacing);

    Point corner = box.min_point + Vector(particle_radius + particle_spacing);

    std::cout << "Building " << x_count * y_count * z_count << " particles.\n";
    particles.resize(x_count * y_count * z_count);

    std::size_t index = 0;
    for(std::size_t i = 0; i < x_count; ++i) {
        for(std::size_t j = 0; j < y_count; ++j) {
            for(std::size_t k = 0; k < z_count; ++k) {
                particles[index] = Particle(corner + (2.0f * particle_radius + particle_spacing) * Vector(i, j, k));
                ++index;
            }
        }
    }

    update_density();
    float rho2s = 0.f, rhos = 0.f;
    for(Particle& p : particles) {
        rho2s += p.density * p.density;
        rhos += p.density;
    }
    if(rho2s > 0.f) {
        const float scale = rho0 * rhos / rho2s;
        for(Particle& p : particles) {
            p.mass *= scale;
        }
    }

    delete_buffers();
    make_particle_mesh();
}

void FluidSimulation::delete_buffers() {
    glDeleteBuffers(1, &buffer);
    glDeleteBuffers(1, &EBO);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    VAO = VBO = EBO = buffer = 0;
}

void FluidSimulation::update() {
    Timer timer;

    update_density();
    update_force();

    EventHandler& event_handler = Context::event_handler();
    float interaction_force = 5.0f;

    for(Particle& p : particles) {
        Vector force = p.force + gravity;
        if(event_handler.is_key_down(GLFW_KEY_LEFT)) {
            force.x -= interaction_force;
        }
        if(event_handler.is_key_down(GLFW_KEY_RIGHT)) {
            force.x += interaction_force;
        }
        if(event_handler.is_key_down(GLFW_KEY_UP)) {
            force.y += interaction_force - gravity.y;
        }
        if(event_handler.is_key_down(GLFW_KEY_DOWN)) {
            force.y -= interaction_force;
        }
        p.acceleration = force;
        p.force = Vector();
    }

    solve();

    handle_collisions();

    ++frames;

    // std::cout << "Update took " << timer.elapsed_time() << "s\n";
}

void FluidSimulation::update_density() {
    float h2 = h * h;
    float h4 = h2 * h2;
    float four_over_pi_h2 = 4.0f / (PI_F * h2);
    float four_over_pi_h8 = 4.0f / (PI_F * h4 * h4); // FIX THIS: should be h4*h4 but breaks when it is
    for(Particle& p : particles) {
        p.density = 0.0f;
    }

    for(std::size_t i = 0; i < particles.size(); ++i) {
        Particle& p_i = particles[i];
        p_i.density += p_i.mass * four_over_pi_h2;

        for(std::size_t j = i + 1; j < particles.size(); ++j) {
            Particle& p_j = particles[j];
            float d = h2 - length_sqr(p_i.pos - p_j.pos);

            if(d > 0.0f) {
                float rho_ij = four_over_pi_h8 * d * d * d;
                p_i.density += p_j.mass * rho_ij;
                p_j.density += p_i.mass * rho_ij;
            }
        }
    }
}

void FluidSimulation::update_force() {
    float h2 = h * h;
    float one_over_pi_h4 = 1.0f / (PI_F * h2 * h2);

    for(Particle& p_i : particles) {
        for(Particle& p_j : particles) {
            Vector r_ij = p_i.pos - p_j.pos;
            float r2 = length_sqr(r_ij);

            if(h2 - r2 > 0.0f && r2 > 0.0f) {
                float q_ij = std::sqrt(r2) / h;
                float a = (1.0f - q_ij) * one_over_pi_h4 * p_j.mass / p_j.density;
                float b = 15.0f * bulk * (p_i.density + p_j.density - 2.0f * rho0) * (1.0f - q_ij) / q_ij;

                p_i.force += (a * (b * r_ij - 40.0f * viscosity * (p_i.vel - p_j.vel)));
            }
        }

        p_i.force /= p_i.density;
    }
}

void FluidSimulation::solve() {
    if(frames == 0) {
        for(Particle& p : particles) {
            p.vel_half = p.vel + 0.5f * dt * p.acceleration;
        }
    } else {
        for(Particle& p : particles) {
            p.vel_half += dt * p.acceleration;
            p.vel = p.vel_half + 0.5f * dt * p.acceleration;
            p.pos += dt * p.vel_half;
        }
    }
}

void FluidSimulation::handle_collisions() {
    for(Particle& p : particles) {
        for(unsigned int j = 0; j < 3; ++j) {
            if((p.pos[j] < box.min_point[j] && p.vel_half[j] < 0.0f) ||
               (p.pos[j] > box.max_point[j] && p.vel_half[j] > 0.0f)) {
                p.pos[j] = std::clamp(p.pos[j], box.min_point[j], box.max_point[j]);
                p.vel[j] *= -restitution;
                p.vel_half[j] *= -restitution;

                p.vel *= friction_wall;
                p.vel_half *= friction_wall;
            }
        }
    }
}

void FluidSimulation::draw(const mat4& vp_matrix) {
    Timer timer;

    float min_density = INFINITY_F;
    float max_density = -INFINITY_F;
    for(const Particle& p : particles) {
        float v = p.density;

        if(v < min_density) {
            min_density = v;
        }
        if(v > max_density) {
            max_density = v;
        }
    }

    fluid_shader.use();
    fluid_shader.set_uniform("u_light.position", Point(0.0f, 10.0f, 0.0f));
    fluid_shader.set_uniform("u_light.color", Color(1.0f));
    fluid_shader.set_uniform("u_color", vec4(0.0f, 0.0f, 1.0f, 1.0f));
    fluid_shader.set_uniform("u_vp_matrix", vp_matrix);
    fluid_shader.set_uniform("u_radius", particle_radius);

    glNamedBufferData(buffer, particles.size() * sizeof(Particle), particles.data(), GL_DYNAMIC_DRAW);
    glBindVertexArray(VAO);
    glDrawElementsInstanced(GL_TRIANGLES, mesh_indices.size(), GL_UNSIGNED_INT, nullptr, particles.size());

    // std::cout << "Drawing took " << timer.elapsed_time() << "s\n";
}

void FluidSimulation::draw_box(const mat4& vp_matrix, const Color& color) {
    line_mesh_shader.use();
    line_mesh_shader.set_uniform("u_color", color);
    line_mesh_shader.set_uniform("u_mvp", vp_matrix * box.get_global_model_matrix());

    float line_width;
    glGetFloatv(GL_LINE_WIDTH, &line_width);
    glLineWidth(5.0f);
    wireframe_cube.draw();
    glLineWidth(line_width);
}

void FluidSimulation::draw_imgui_window() {
    ImGui::Begin("Fluid Simulation");

    ImGui::Text("Frames: %u", frames);
    ImGui::DragFloat("Viscosity", &viscosity);
    ImGui::DragFloat("DT", &dt, 0.001f, 0.0f, 1.0f, "%.5f");
    ImGui::DragFloat3("Gravity", &gravity.x);

    ImGui::NewLine();
    ImGui::DragFloat("Particle Radius", &particle_radius);
    ImGui::DragFloat("Particle Spacing", &particle_spacing);

    ImGui::NewLine();
    ImGui::DragFloat("h", &h);
    ImGui::DragFloat("rho0", &rho0);
    ImGui::DragFloat("bulk", &bulk);

    ImGui::NewLine();
    ImGui::TextUnformatted("---- Box ----");
    float step = 0.2f;

    ImGui::TextUnformatted("Min:");
    ImGui::SameLine();
    ImGui::PushItemWidth(50.0f);
    ImGui::DragFloat("##min x", &box.min_point.x, step, -INFINITY_F, box.max_point.x - step);
    ImGui::SameLine();
    ImGui::DragFloat("##min y", &box.min_point.y, step, -INFINITY_F, box.max_point.y - step);
    ImGui::SameLine();
    ImGui::DragFloat("##min z", &box.min_point.z, step, -INFINITY_F, box.max_point.z - step);

    ImGui::TextUnformatted("Max:");
    ImGui::SameLine();
    ImGui::DragFloat("##max x", &box.max_point.x, step, box.min_point.x + step, INFINITY_F);
    ImGui::SameLine();
    ImGui::DragFloat("##max y", &box.max_point.y, step, box.min_point.y + step, INFINITY_F);
    ImGui::SameLine();
    ImGui::DragFloat("##max z", &box.max_point.z, step, box.min_point.z + step, INFINITY_F);
    ImGui::PopItemWidth();

    ImGui::NewLine();
    ImGui::DragFloat("Restitution", &restitution);
    ImGui::DragFloat("Friction_wall", &friction_wall);

    ImGui::NewLine();
    if(ImGui::Button("Reset Simulation")) {
        init();
    }
    if(ImGui::Button("Reset Parameters")) {
        set_defaults();
    }

    ImGui::End();
}

void FluidSimulation::make_particle_mesh() {
    static constexpr unsigned int faces[12][5] {
        { 13, 5,  18, 4,  12 },
        { 12, 4,  10, 8,  0  },
        { 13, 12, 0,  16, 1  },
        { 13, 1,  9,  11, 5  },
        { 1,  16, 17, 3,  9  },
        { 0,  8,  2,  17, 16 },
        { 5,  11, 7,  19, 18 },
        { 4,  18, 19, 6,  10 },
        { 9,  3,  15, 7,  11 },
        { 10, 6,  14, 2,  8  },
        { 17, 2,  14, 15, 3  },
        { 19, 7,  15, 14, 6  }
    };

    std::vector<Point> vertices {
        Point(normalize(Vector(1.0f, 1.0f, 1.0f))),    // 0
        Point(normalize(Vector(1.0f, 1.0f, -1.0f))),   // 1
        Point(normalize(Vector(1.0f, -1.0f, 1.0f))),   // 2
        Point(normalize(Vector(1.0f, -1.0f, -1.0f))),  // 3
        Point(normalize(Vector(-1.0f, 1.0f, 1.0f))),   // 4
        Point(normalize(Vector(-1.0f, 1.0f, -1.0f))),  // 5
        Point(normalize(Vector(-1.0f, -1.0f, 1.0f))),  // 6
        Point(normalize(Vector(-1.0f, -1.0f, -1.0f))), // 7

        Point(normalize(Vector(INV_GOLDEN_RATIO_F, 0.0f, GOLDEN_RATIO_F))),   // 8
        Point(normalize(Vector(INV_GOLDEN_RATIO_F, 0.0f, -GOLDEN_RATIO_F))),  // 9
        Point(normalize(Vector(-INV_GOLDEN_RATIO_F, 0.0f, GOLDEN_RATIO_F))),  // 10
        Point(normalize(Vector(-INV_GOLDEN_RATIO_F, 0.0f, -GOLDEN_RATIO_F))), // 11

        Point(normalize(Vector(0.0f, GOLDEN_RATIO_F, INV_GOLDEN_RATIO_F))),   // 12
        Point(normalize(Vector(0.0f, GOLDEN_RATIO_F, -INV_GOLDEN_RATIO_F))),  // 13
        Point(normalize(Vector(0.0f, -GOLDEN_RATIO_F, INV_GOLDEN_RATIO_F))),  // 14
        Point(normalize(Vector(0.0f, -GOLDEN_RATIO_F, -INV_GOLDEN_RATIO_F))), // 15

        Point(normalize(Vector(GOLDEN_RATIO_F, INV_GOLDEN_RATIO_F, 0.0f))),  // 16
        Point(normalize(Vector(GOLDEN_RATIO_F, -INV_GOLDEN_RATIO_F, 0.0f))), // 17
        Point(normalize(Vector(-GOLDEN_RATIO_F, INV_GOLDEN_RATIO_F, 0.0f))), // 18
        Point(normalize(Vector(-GOLDEN_RATIO_F, -INV_GOLDEN_RATIO_F, 0.0f))) // 19
    };

    for(const unsigned int* face : faces) {
        vertices.push_back(
            midpoint(vertices[face[0]], vertices[face[1]], vertices[face[2]], vertices[face[3]], vertices[face[4]]));

        unsigned int index = vertices.size() - 1;

        for(std::uint8_t i = 0; i < 5; ++i) {
            mesh_indices.push_back(face[i]);
            mesh_indices.push_back(face[(i + 1) % 5]);
            mesh_indices.push_back(index);
        }
    }

    for(const Point& vertex : vertices) {
        mesh_data.push_back(normalize(vertex.as_vector()).as_point());
    }

    /* VAO */
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    /* VBO */
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, mesh_data.size() * sizeof(Point), mesh_data.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(Point), nullptr);
    glEnableVertexAttribArray(0);

    /* buffer */
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, particles.size() * sizeof(Particle), particles.data(), GL_DYNAMIC_DRAW);

    auto enable_instance_attribute = [](GLuint location, GLint components, std::size_t offset) {
        glVertexAttribPointer(location,
                              components,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Particle),
                              reinterpret_cast<void*>(offset));
        glEnableVertexAttribArray(location);
        glVertexAttribDivisor(location, 1);
    };

    int attr = 1;
    enable_instance_attribute(attr++, sizeof(Particle::pos) / sizeof(float), offsetof(Particle, pos));
    enable_instance_attribute(attr++, sizeof(Particle::vel) / sizeof(float), offsetof(Particle, vel));
    enable_instance_attribute(attr++, sizeof(Particle::vel_half) / sizeof(float), offsetof(Particle, vel_half));
    enable_instance_attribute(attr++, sizeof(Particle::force) / sizeof(float), offsetof(Particle, force));
    enable_instance_attribute(attr++, sizeof(Particle::acceleration) / sizeof(float), offsetof(Particle, acceleration));
    enable_instance_attribute(attr++, sizeof(Particle::mass) / sizeof(float), offsetof(Particle, mass));
    enable_instance_attribute(attr++, sizeof(Particle::density) / sizeof(float), offsetof(Particle, density));

    /* Indices & EBO */
    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 mesh_indices.size() * sizeof(unsigned int),
                 mesh_indices.data(),
                 GL_STATIC_DRAW);
}
