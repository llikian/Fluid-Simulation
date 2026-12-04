/***************************************************************************************************
 * @file  Application.hpp
 * @brief Declaration of the Application class
 **************************************************************************************************/

#pragma once

#include "assets/Camera.hpp"
#include "assets/Shader.hpp"
#include "culling/Frustum.hpp"
#include "engine/Framebuffer.hpp"
#include "mesh/Mesh.hpp"
#include "FluidSimulation.hpp"

/**
 * @class Application
 * @brief Core of the project. Assembles everything together and handles the main loop.
 */
class Application {
public:
    /**
     * @brief Constructor.
     */
    Application();

    /**
     * @brief Frees all resources.
     */
    ~Application();

    /**
     * @brief Executes the main loop of the application.
     */
    void run();

private:
    void draw();

    void draw_imgui_main_window();

    /**
     * @brief Draws the imgui debug window.
     */
    void draw_imgui_windows();

    void update_mvp(const Shader& shader, const mat4& model);

    void handle_dockspace() const;

    Camera camera;           ///< The camera.
    Frustum frustum;         ///< The frustum used for culling.
    Framebuffer framebuffer; ///< The framebuffer used to render.

    mat4 vp_matrix;

    Shader background_shader;
    Shader lambert_shader;
    Shader line_mesh_shader;

    Color sky_color_low;
    Color sky_color_high;

    FluidSimulation fluid_sim;

    Mesh screen_mesh;
    Mesh sphere;
    Mesh icosphere;
    Mesh wireframe_cube;
};
