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
    : compute_shader({ "shaders/fluid/fluid.comp" }, "compute fluid"),
      fluid_shader({ "shaders/fluid/fluid.vert", "shaders/fluid/fluid.frag" }, "fluid"),
      line_mesh_shader({ "shaders/line_mesh/line_mesh.vert", "shaders/line_mesh/line_mesh.frag" }, "line mesh"),
      fluid_points_shader({ "shaders/fluid/fluid-points.vert", "shaders/fluid/fluid-points.frag" }, "fluid points"),
      lambert_shader({ "shaders/vertex/position_and_normal.vert", "shaders/fragment/lambert.frag" }, "lambert") {
    set_defaults();
    init();

    create_wireframe_cube_mesh(wireframe_cube);
    create_icosphere_mesh(sphere_mesh, 3);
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

    std::cout << "Building " << x_count * y_count * z_count << " particles... ";
    particles.resize(x_count * y_count * z_count);

    std::size_t index = 0;
    for(std::size_t i = 0; i < x_count; ++i) {
        for(std::size_t j = 0; j < y_count; ++j) {
            for(std::size_t k = 0; k < z_count; ++k) {
                particles[index] = Particle(corner + (2.0f * particle_radius + particle_spacing) * Vector(i, j + 1, k));
                ++index;
            }
        }
    }

    delete_buffers();
    make_particle_mesh();
    normalize_masses();

    std::cout << "Finished.\n";
}

void FluidSimulation::delete_buffers() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &VAO);
    VAO = buffer = 0;
}

void FluidSimulation::update() {
    Timer timer;

    EventHandler& eh = Context::event_handler();
    float step = 5.0f;
    Vector interaction;
    if(eh.is_key_down(GLFW_KEY_LEFT)) {
        interaction.x -= step;
    }
    if(eh.is_key_down(GLFW_KEY_RIGHT)) {
        interaction.x += step;
    }
    if(eh.is_key_down(GLFW_KEY_UP)) {
        interaction.y += step - gravity.y;
    }
    if(eh.is_key_down(GLFW_KEY_DOWN)) {
        interaction.y -= step;
    }

    sphere_pos.y = 1.0f - std::sin(Context::event_handler().get_time());

    compute_shader.use();
    compute_shader.set_uniform("u_count", static_cast<unsigned int>(particles.size()));
    compute_shader.set_uniform("u_frames", frames);
    compute_shader.set_uniform("u_viscosity", viscosity);
    compute_shader.set_uniform("u_dt", dt);
    compute_shader.set_uniform("u_particle_radius", particle_radius);
    compute_shader.set_uniform("u_h", h);
    compute_shader.set_uniform("u_rho0", rho0);
    compute_shader.set_uniform("u_bulk", bulk);
    compute_shader.set_uniform("u_restitution", restitution);
    compute_shader.set_uniform("u_friction_wall", friction_wall);
    compute_shader.set_uniform("u_gravity", gravity);
    compute_shader.set_uniform("u_interaction", interaction);
    compute_shader.set_uniform("u_box_pmin", box.min_point);
    compute_shader.set_uniform("u_box_pmax", box.max_point);
    compute_shader.set_uniform("u_sphere_center", sphere_pos);
    compute_shader.set_uniform("u_sphere_radius", sphere_radius);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);

    const GLuint groups = (particles.size() + 127) / 128;
    for(unsigned int pass = 0; pass < 3; ++pass) {
        compute_shader.set_uniform("u_pass", pass);
        glDispatchCompute(groups, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
    }

    ++frames;

    update_time = timer.elapsed_time();
}

void FluidSimulation::normalize_masses() {
    const std::size_t byte_size = particles.size() * sizeof(Particle);

    compute_shader.use();
    compute_shader.set_uniform("u_count", static_cast<unsigned int>(particles.size()));
    compute_shader.set_uniform("u_h", h);
    compute_shader.set_uniform("u_pass", 0u);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer);
    glDispatchCompute((particles.size() + 127) / 128, 1, 1);
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);

    GLuint staging = 0;
    glCreateBuffers(1, &staging);
    glNamedBufferData(staging, byte_size, nullptr, GL_STREAM_READ);
    glCopyNamedBufferSubData(buffer, staging, 0, 0, byte_size);
    glGetNamedBufferSubData(staging, 0, byte_size, particles.data());
    glDeleteBuffers(1, &staging);

    double rhos = 0.0, rho2s = 0.0;
    for(const Particle& p : particles) {
        rhos += p.density;
        rho2s += static_cast<double>(p.density) * p.density;
    }

    if(rho2s > 0.0) {
        const float scale = static_cast<float>(rho0 * rhos / rho2s);
        for(Particle& p : particles) {
            p.mass *= scale;
        }
        glNamedBufferSubData(buffer, 0, byte_size, particles.data());
    }
}

void FluidSimulation::draw(const mat4& vp_matrix, const mat4& view, const mat4& proj) {
    Timer timer;

    Point light_position(1.0f, 10.0f, 1.0f);

    lambert_shader.use();
    mat4 model = translate(sphere_pos.as_vector()) * scale(sphere_radius);
    lambert_shader.set_uniform("u_mvp", vp_matrix * model);
    lambert_shader.set_uniform("u_model", model);
    lambert_shader.set_uniform("u_color", Color(1.0f));
    lambert_shader.set_uniform("u_light_pos", light_position);
    sphere_mesh.draw();

    fluid_points_shader.use();
    fluid_points_shader.set_uniform("u_view", view);
    fluid_points_shader.set_uniform("u_proj", proj);
    fluid_points_shader.set_uniform("u_color", Color(0.259, 0.561, 0.89));
    fluid_points_shader.set_uniform("u_radius", particle_radius);
    fluid_points_shader.set_uniform("u_light_dir", Vector(1.0f, 1.0f, 1.0f));

    static int gl_viewport_params[4];
    glGetIntegerv(GL_VIEWPORT, gl_viewport_params);
    fluid_points_shader.set_uniform("u_viewport_height", gl_viewport_params[3]);

    glBindVertexArray(VAO);
    glDrawArraysInstanced(GL_POINTS, 0, 1, particles.size());

    draw_time = timer.elapsed_time();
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
    ImGui::Text("Draw Time: %.6fs", draw_time);
    ImGui::Text("Update Time: %.6fs", update_time);

    ImGui::NewLine();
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
    ImGui::DragFloat3("Sphere Center", &sphere_pos.x, 0.1f);
    ImGui::DragFloat("Sphere Radius", &sphere_radius, 0.1f, 0.0f, 1.0f);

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
    /* VAO */
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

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

    int attr = 0;
    enable_instance_attribute(attr++, sizeof(Particle::pos) / sizeof(float), offsetof(Particle, pos));
    enable_instance_attribute(attr++, sizeof(Particle::vel) / sizeof(float), offsetof(Particle, vel));
    enable_instance_attribute(attr++, sizeof(Particle::vel_half) / sizeof(float), offsetof(Particle, vel_half));
    enable_instance_attribute(attr++, sizeof(Particle::force) / sizeof(float), offsetof(Particle, force));
    enable_instance_attribute(attr++, sizeof(Particle::acceleration) / sizeof(float), offsetof(Particle, acceleration));
    enable_instance_attribute(attr++, sizeof(Particle::mass) / sizeof(float), offsetof(Particle, mass));
    enable_instance_attribute(attr++, sizeof(Particle::density) / sizeof(float), offsetof(Particle, density));
}
