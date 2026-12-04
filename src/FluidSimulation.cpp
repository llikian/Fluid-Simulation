/***************************************************************************************************
 * @file  FluidSimulation.cpp
 * @brief Implementation of the FluidSimulation class
 **************************************************************************************************/

#include "FluidSimulation.hpp"
#include "maths/transforms.hpp"

FluidSimulation::FluidSimulation() {
    Vector box_size = box.max_point - box.min_point;

    std::size_t x_count = box_size.x / (2.0f * particle_radius + particle_spacing);
    std::size_t y_count = box_size.y / (2.0f * particle_radius + particle_spacing) / 3;
    std::size_t z_count = box_size.z / (2.0f * particle_radius + particle_spacing);

    Point corner = box.min_point + Vector(particle_radius + particle_spacing);

    for(std::size_t i = 0; i < x_count; ++i) {
        for(std::size_t j = 0; j < y_count; ++j) {
            for(std::size_t k = 0; k < z_count; ++k) {
                particles.emplace_back().pos = corner + (2.0f * particle_radius + particle_spacing) * Vector(i, j, k);
            }
        }
    }
}

void FluidSimulation::update() {
}

void FluidSimulation::draw(const Shader& shader, const mat4& vp_matrix, const Mesh& mesh) {
    shader.set_uniform("u_color", vec4(0.0f, 0.0f, 1.0f, 1.0f));

    for(const Particle& p : particles) {
        mat4 model = translate(p.pos.x, p.pos.y, p.pos.z) * scale(particle_radius);
        shader.set_uniform("u_mvp", vp_matrix * model);
        shader.set_uniform("u_model", model);
        shader.set_uniform("u_normals_model_matrix", transpose_inverse_3x3(model));
        mesh.draw();
    }
}

void FluidSimulation::draw_box(const Shader& line_mesh_shader,
                               const mat4& vp_matrix,
                               const Mesh& mesh,
                               const Color& color) {
    line_mesh_shader.use();
    line_mesh_shader.set_uniform("u_color", color);
    line_mesh_shader.set_uniform("u_mvp", vp_matrix * box.get_global_model_matrix());

    int line_width;
    glGetIntegerv(GL_LINE_WIDTH, &line_width);
    glLineWidth(5.0f);
    mesh.draw();
    glLineWidth(line_width);
}
