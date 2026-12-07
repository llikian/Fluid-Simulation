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

struct Particle {
    Particle() = default;

    explicit Particle(const Point& pos) : pos(pos) {}

    Point pos;
    Vector vel;
    Vector vel_half;
    Vector force;
    Vector acceleration;
    float mass = 1.0f;
    float density = 0.0f;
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

        particle_radius = 0.05f;
        particle_spacing = 0.01f;

        h = 0.15f;
        rho0 = 1000.0f;
        bulk = 50.0f;

        box.min_point = Point(-1.0f, 0.0f, -0.3f);
        box.max_point = Point(1.0f, 3.0f, 0.3f);

        restitution = 0.1f;
        friction_wall = 0.95f;
    }

    void update();
    void update_density();
    void update_force();
    void solve();
    void handle_collisions();

    void draw(const mat4& vp_matrix);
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

    float particle_radius;
    float particle_spacing;

    float h;    ///< Rayon d'influence (smoothing length)
    float rho0; ///< Densité de référence
    float bulk; ///< Module de compressibilité

    AABB box; ///< Boîte englobante

    float restitution;   ///< Coefficient de rebond [0=mou, 1=élastique]
    float friction_wall; ///< Atténuation tangentielle au contact du mur

    // Rendering
    Shader fluid_shader;
    Shader line_mesh_shader;

    Mesh wireframe_cube;

    unsigned int VAO = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
    unsigned int buffer = 0;
    std::vector<Point> mesh_data;
    std::vector<unsigned int> mesh_indices;
};
