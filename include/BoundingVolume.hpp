/***************************************************************************************************
 * @file  BoundingVolume.hpp
 * @brief Declaration of the BoundingVolume class
 **************************************************************************************************/

#pragma once

#include <vector>
#include "maths/mat4.hpp"
#include "maths/Point.hpp"
#include "Particle.hpp"

enum class BoundingVolumeType : std::uint8_t {
    BoxAA,
    Sphere,
};

struct BoundingVolume {
    virtual ~BoundingVolume() = default;

    virtual BoundingVolumeType type() const = 0;

    virtual void intersect(Particle& p, float restitution, float friction_wall) = 0;
    virtual void init_particles(std::vector<Particle>& particles, float particle_radius, float particle_spacing) = 0;
    virtual mat4 get_model_matrix() const = 0;
    virtual void add_imgui_fields() = 0;
};

struct BoundingBoxAA : BoundingVolume {
    BoundingBoxAA(const Point& pmin, const Point& pmax);

    BoundingVolumeType type() const override { return BoundingVolumeType::BoxAA; }

    void intersect(Particle& p, float restitution, float friction_wall) override;
    void init_particles(std::vector<Particle>& particles, float particle_radius, float particle_spacing) override;
    mat4 get_model_matrix() const override;
    void add_imgui_fields() override;

    Point pmin;
    Point pmax;
};

struct BoundingSphere : BoundingVolume {
    BoundingSphere(const Point& center, float radius);

    BoundingVolumeType type() const override { return BoundingVolumeType::Sphere; }

    void intersect(Particle& p, float restitution, float friction_wall) override;
    void init_particles(std::vector<Particle>& particles, float particle_radius, float particle_spacing) override;
    mat4 get_model_matrix() const override;
    void add_imgui_fields() override;

    void bounce(Vector& velocity, const Vector& normal, float restitution, float friction_wall);

    Point center;
    float radius;
};
