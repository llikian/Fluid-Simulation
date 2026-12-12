/***************************************************************************************************
 * @file  FluidSimulation.hpp
 * @brief Declaration of the FluidSimulation class
 **************************************************************************************************/

#pragma once

#include <vector>
#include "assets/Shader.hpp"
#include "culling/AABB.hpp"
#include "maths/constants.hpp"
#include "mesh/Mesh.hpp"

inline void update_mvp_and_model_uniforms(const Shader& shader, const mat4& vp_matrix, const mat4& model) {
    shader.set_uniform("u_mvp", vp_matrix * model);
    shader.set_uniform("u_model", model);
}

struct Particle {
    Particle() = default;

    explicit Particle(const Point& pos) : pos(pos) {}

    // clang-format off
    Point pos;           float mass = 1.0f;
    Vector vel;          float density = 0.0f;
    Vector vel_half;     float pad0 = 0.0f;
    Vector force;        float pad1 = 0.0f;
    Vector acceleration; float pad2 = 0.0f;
    // clang-format on
};

class FluidSimulation {
public:
    explicit FluidSimulation();

    ~FluidSimulation();

    void init();
    void delete_buffers();

    void set_defaults() {
        frames = 0;
        viscosity = 0.999f;
        dt = 0.01f;
        gravity = Vector(0.0f, -9.8f, 0.0f);

        particles_color = Color(0.259f, 0.561f, 0.89f);
        particle_radius = 0.025f;
        particle_spacing = 0.01f;

        h = 0.15f;
        rho0 = 1000.0f;
        bulk = 50.0f;

        box.min_point = Point(-1.0f, 0.0f, -0.3f);
        box.max_point = Point(1.0f, 3.0f, 0.3f);

        restitution = 0.1f;
        friction_wall = 0.95f;

        Point box_center = box.get_center();
        sphere_pos = Point(box_center.x, box_center.y + 1.0f, box_center.z);
        sphere_radius = 0.5f;
    }

    void update();
    void normalize_masses();

    void draw(const mat4& vp_matrix, const mat4& view, const mat4& proj);
    void draw_box(const mat4& vp_matrix, const Color& color);

    void draw_imgui_window();

    void make_particle_mesh();

private:
    std::vector<Particle> particles;

    // Parameters
    unsigned int frames;
    float viscosity;
    float dt;
    Vector gravity;

    Color particles_color;
    float particle_radius;
    float particle_spacing;

    float h;    ///< Rayon d'influence (smoothing length)
    float rho0; ///< Densité de référence
    float bulk; ///< Module de compressibilité

    AABB box; ///< Boîte englobante

    float restitution;   ///< Coefficient de rebond [0=mou, 1=élastique]
    float friction_wall; ///< Atténuation tangentielle au contact du mur

    Point sphere_pos;
    float sphere_radius;

    // Rendering
    Shader compute_shader;
    Shader fluid_shader;
    Shader line_mesh_shader;
    Shader fluid_points_shader;
    Shader lambert_shader;

    Mesh wireframe_cube;
    Mesh sphere_mesh;
    Mesh plane_mesh;
    Mesh cube_mesh;

    unsigned int VAO = 0;
    unsigned int buffer = 0;

    float update_time = 0.0f;
    float draw_time = 0.0f;
};
