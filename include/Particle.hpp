/***************************************************************************************************
 * @file  Particle.hpp
 * @brief Declaration of the Particle class
 **************************************************************************************************/

#pragma once

#include "maths/Point.hpp"
#include "maths/Vector.hpp"

struct Particle {
    Particle() = default;
    explicit Particle(const Point& pos);

    Point pos;
    Vector vel;
    Vector vel_half;
    Vector force;
    Vector acceleration;
    float mass = 1.0f;
    float density = 0.0f;
};
