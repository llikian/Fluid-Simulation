/***************************************************************************************************
 * @file  FluidSimulation.hpp
 * @brief Declaration of the FluidSimulation class
 **************************************************************************************************/

#pragma once

#include <vector>
#include "assets/Shader.hpp"
#include "culling/AABB.hpp"
#include "mesh/Mesh.hpp"

struct Particle {
    Point pos;
    Vector vel;
    Vector vel_half;
    Vector force;
    Vector acceleration;
    float mass;

    float density;
};

class FluidSimulation {
public:
    explicit FluidSimulation();

    void update();

    void draw(const Shader& shader, const mat4& vp_matrix, const Mesh& mesh);
    void draw_box(const Shader& line_mesh_shader, const mat4& vp_matrix, const Mesh& mesh, const Color& color);

private:
    std::vector<Particle> particles;

    float particle_radius = 0.05f;
    float particle_spacing = 0.01f;

    float friction = 1.0f; ///< Coefficient de rebond (1=élastique, 0=arrêt)

    float h = 0.15f;      ///< Rayon d'influence (smoothing length)
    float rho0 = 1000.0f; ///< Densité de référence
    float bulk = 300.0f;  ///< Module de compressibilité

    AABB box { Point(-1.0f, 0.0f, -0.3f), Point(1.0f, 3.0f, 0.3f) }; ///< Boîte englobante

    float restitution = 0.1f;    ///< Coefficient de rebond [0=mou, 1=élastique]
    float friction_wall = 0.95f; ///< Atténuation tangentielle au contact du mur

    float dt = 0.01f;
};

