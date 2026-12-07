/***************************************************************************************************
 * @file  BoundingVolume.cpp
 * @brief Implementation of the BoundingVolume class
 **************************************************************************************************/

#include "BoundingVolume.hpp"

#include "maths/constants.hpp"
#include "imgui.h"

BoundingBoxAA::BoundingBoxAA(const Point& pmin, const Point& pmax) : pmin(pmin), pmax(pmax) {
}

void BoundingBoxAA::intersect(Particle& p, float restitution, float friction_wall) {
    for(unsigned int j = 0; j < 3; ++j) {
        if((p.pos[j] < pmin[j] && p.vel_half[j] < 0.0f) || (p.pos[j] > pmax[j] && p.vel_half[j] > 0.0f)) {
            p.pos[j] = std::clamp(p.pos[j], pmin[j], pmax[j]);
            p.vel[j] *= -restitution;
            p.vel_half[j] *= -restitution;

            p.vel *= friction_wall;
            p.vel_half *= friction_wall;
        }
    }
}

void BoundingBoxAA::init_particles(std::vector<Particle>& particles, float particle_radius, float particle_spacing) {
    Vector box_size = pmax - pmin;

    std::size_t x_count = box_size.x / (2.0f * particle_radius + particle_spacing);
    std::size_t y_count = box_size.y / (2.0f * particle_radius + particle_spacing) / 3;
    std::size_t z_count = box_size.z / (2.0f * particle_radius + particle_spacing);

    Point corner = pmin + Vector(particle_radius + particle_spacing);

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
}

mat4 BoundingBoxAA::get_model_matrix() const {
    Point center = midpoint(pmin, pmax);

    return mat4(pmax.x - center.x,
                0.0f,
                0.0f,
                center.x,
                0.0f,
                pmax.y - center.y,
                0.0f,
                center.y,
                0.0f,
                0.0f,
                pmax.z - center.z,
                center.z);
}

void BoundingBoxAA::add_imgui_fields() {
    float step = 0.2f;

    ImGui::TextUnformatted("Min:");
    ImGui::SameLine();
    ImGui::PushItemWidth(50.0f);
    ImGui::DragFloat("##min x", &pmin.x, step, -INFINITY_F, pmax.x - step);
    ImGui::SameLine();
    ImGui::DragFloat("##min y", &pmin.y, step, -INFINITY_F, pmax.y - step);
    ImGui::SameLine();
    ImGui::DragFloat("##min z", &pmin.z, step, -INFINITY_F, pmax.z - step);

    ImGui::TextUnformatted("Max:");
    ImGui::SameLine();
    ImGui::DragFloat("##max x", &pmax.x, step, pmin.x + step, INFINITY_F);
    ImGui::SameLine();
    ImGui::DragFloat("##max y", &pmax.y, step, pmin.y + step, INFINITY_F);
    ImGui::SameLine();
    ImGui::DragFloat("##max z", &pmax.z, step, pmin.z + step, INFINITY_F);
    ImGui::PopItemWidth();
};

BoundingSphere::BoundingSphere(const Point& center, float radius) : center(center), radius(radius) {
}

void BoundingSphere::intersect(Particle& p, float restitution, float friction_wall) {
    Vector v = p.pos - center;
    float dist = length(v);

    if(dist > radius) {
        Vector normal = v / dist;
        p.pos = center + normal * radius;
        bounce(p.vel, normal, restitution, friction_wall);
        bounce(p.vel_half, normal, restitution, friction_wall);
    }
}

void BoundingSphere::init_particles(std::vector<Particle>& particles, float particle_radius, float particle_spacing) {
    float box_size = 2.0f * radius;

    std::size_t x_count = box_size / (2.0f * particle_radius + particle_spacing);
    std::size_t y_count = box_size / (2.0f * particle_radius + particle_spacing) / 2;
    std::size_t z_count = box_size / (2.0f * particle_radius + particle_spacing);

    Point corner = center + Vector(-radius + particle_radius + particle_spacing);

    std::cout << "Building " << x_count * y_count * z_count << " particles.\n";
    particles.clear();
    particles.reserve(x_count * y_count * z_count);

    for(std::size_t i = 0; i < x_count; ++i) {
        for(std::size_t j = 0; j < y_count; ++j) {
            for(std::size_t k = 0; k < z_count; ++k) {
                Point p = corner + (2.0f * particle_radius + particle_spacing) * Vector(i, j, k);
                if(length(p - center) <= radius - particle_radius) {
                    particles.emplace_back(p);
                }
            }
        }
    }
}

mat4 BoundingSphere::get_model_matrix() const {
    return mat4(radius, 0.0f, 0.0f, center.x, 0.0f, radius, 0.0f, center.y, 0.0f, 0.0f, radius, center.z);
}

void BoundingSphere::add_imgui_fields() {
}

void BoundingSphere::bounce(Vector& velocity, const Vector& normal, float restitution, float friction_wall) {
    float vel_dot_normal = dot(velocity, normal);
    Vector v_normal = vel_dot_normal * normal;
    Vector v_tangent = velocity - v_normal;

    if(vel_dot_normal > 0.0f) {
        v_normal *= -restitution;
    }

    velocity = v_normal + friction_wall * v_tangent;
};
