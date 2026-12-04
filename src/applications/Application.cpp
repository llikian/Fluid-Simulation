/***************************************************************************************************
 * @file  Application.cpp
 * @brief Implementation of the Application class
 **************************************************************************************************/

#include "applications/Application.hpp"

#include "engine/Context.hpp"
#include "glad/glad.h"
#include "maths/constants.hpp"
#include "maths/transforms.hpp"
#include "mesh/primitives.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "imgui_internal.h"

Application::Application()
    : camera(Point(0.0f, 1.0f, 3.0f), Point(0.0f, 1.0f, 0.0f), PI_HALF_F, 0.1f, 1024.0f),
      framebuffer(Context::window().get_width(), Context::window().get_height()),
      background_shader({ "shaders/vertex/position_only-no_mvp.vert", "shaders/fragment/background.frag" },
                        "background"),
      lambert_shader({ "shaders/vertex/position_and_normal.vert", "shaders/fragment/lambert.frag" }, "lambert"),
      line_mesh_shader({ "shaders/line_mesh/line_mesh.vert", "shaders/line_mesh/line_mesh.frag" }, "line mesh"),
      sky_color_low(0.0f, 0.105f, 0.191f),
      sky_color_high(0.123f, 0.285f, 0.583f) {
    /* ---- Event Handler ---- */
    EventHandler& event_handler = Context::event_handler();

    // event_handler.add_event_listener(WINDOW_SIZE_EVENT, [this]() { camera.update_projection_matrix(); });

    event_handler.bind_key(GLFW_KEY_W, true, [this] { camera.move_around(MovementDirection::FORWARD); });
    event_handler.bind_key(GLFW_KEY_A, true, [this] { camera.move_around(MovementDirection::LEFT); });
    event_handler.bind_key(GLFW_KEY_S, true, [this] { camera.move_around(MovementDirection::BACKWARD); });
    event_handler.bind_key(GLFW_KEY_D, true, [this] { camera.move_around(MovementDirection::RIGHT); });
    event_handler.bind_key(GLFW_KEY_SPACE, true, [this] { camera.move_around(MovementDirection::UPWARD); });
    event_handler.bind_key(GLFW_KEY_C, true, [this] { camera.move_around(MovementDirection::DOWNWARD); });

    event_handler.add_event_listener(CURSOR_POSITION_EVENT, [this] {
        EventHandler& event_handler = Context::event_handler();
        vec2 offset = event_handler.get_mouse_offset();
        if(!event_handler.is_cursor_visible()) {
            camera.look_around(offset.y, offset.x);
        }
    });

    /* ---- ImGui ---- */
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui::GetIO().IniFilename = "data/imgui.ini";
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui_ImplGlfw_InitForOpenGL(Context::window().get_glfw_window(), true);
    ImGui_ImplOpenGL3_Init();

    /* ---- Other ---- */
    // glfwSwapInterval(0); // disable vsync

    create_screen_mesh(screen_mesh);
    create_sphere_mesh(sphere, 4, 8);
    create_icosphere_mesh(icosphere, 0);
    create_wireframe_cube_mesh(wireframe_cube);
}

Application::~Application() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void Application::run() {
    ImGui::FocusWindow(ImGui::FindWindowByName("Main"));

    /* Main Loop */
    while(!Context::window().should_close()) {
        Context::event_handler().poll_and_handle_events();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        handle_dockspace();

        frustum.update(camera);
        vp_matrix = camera.get_view_projection_matrix();

        draw_imgui_windows();
        draw_imgui_main_window(); // last so the main window is focused on startup

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        Context::window().swap_buffers();
    }
}

void Application::draw() {
    lambert_shader.use();
    lambert_shader.set_uniform("u_light.position", Point(0.0f, 10.0f, 0.0f));
    lambert_shader.set_uniform("u_light.color", Color(1.0f));

    fluid_sim.update();
    fluid_sim.draw(lambert_shader, vp_matrix, icosphere);
    fluid_sim.draw_box(line_mesh_shader, vp_matrix, wireframe_cube, Color(1.0f, 0.0f, 0.0f));
}

void Application::draw_imgui_main_window() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Main", nullptr, ImGuiWindowFlags_NoTitleBar);
    ImGui::PopStyleVar(1);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.x = avail.x < 1.0f ? 1.0f : avail.x;
    avail.y = avail.y < 1.0f ? 1.0f : avail.y;

    vec2 res = framebuffer.get_resolution();
    if(static_cast<int>(avail.x) != res.x || static_cast<int>(avail.y) != res.y) {
        framebuffer.resize(avail.x, avail.y);
        glViewport(0, 0, avail.x, avail.y);
        camera.update_projection_matrix(avail.x, avail.y);
    }

    framebuffer.bind();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* ---- Background ---- */
    background_shader.use();
    background_shader.set_uniform("u_resolution", Context::window().get_resolution());
    background_shader.set_uniform("u_camera_direction", camera.get_direction());
    background_shader.set_uniform("u_camera_right", camera.get_right_vector());
    background_shader.set_uniform("u_camera_up", camera.get_up_vector());
    background_shader.set_uniform("u_sky_color_low", sky_color_low);
    background_shader.set_uniform("u_sky_color_high", sky_color_high);

    if(Context::event_handler().is_wireframe_enabled()) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    screen_mesh.draw();
    if(Context::event_handler().is_wireframe_enabled()) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }

    draw();

    Framebuffer::bind_default();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    ImGui::Image(framebuffer.get_texture_id(), avail, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

    ImGui::End();
}

void Application::draw_imgui_windows() {
    ImGui::Begin("Debug");

    Point camera_pos = camera.get_position();

    ImGui::Text("fps: %f f/s", 1.0f / Context::event_handler().get_delta());
    ImGui::Text("delta: %fs", Context::event_handler().get_delta());
    ImGui::Text("pos: ( %.3f ; %.3f ; %.3f )", camera_pos.x, camera_pos.y, camera_pos.z);

    ImGui::End();

    ImGui::Begin("Environment");
    ImGui::ColorEdit3("Low Sky Color", &sky_color_low.r);
    ImGui::ColorEdit3("High Sky Color", &sky_color_high.r);
    ImGui::End();

    ImGui::Begin("Camera");
    ImGui::Text("Camera:");
    ImGui::SliderFloat("Sensitivity", &camera.sensitivity, 0.05f, 1.0f);
    ImGui::SliderFloat("Movement Speed", &camera.movement_speed, 1.0f, 100.0f);
    ImGui::End();
}

void Application::update_mvp(const Shader& shader, const mat4& model) {
    shader.set_uniform("u_mvp", vp_matrix * model);
    shader.set_uniform("u_model", model);
    shader.set_uniform("u_normals_model_matrix", transpose_inverse_3x3(model));
}

void Application::handle_dockspace() const {
    ImGuiID dockspace_id = ImGui::DockSpaceOverViewport(0, nullptr);

    static bool init_dock = !std::filesystem::exists("data/imgui.ini");
    if(init_dock) {
        ImGuiID id_left = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Left, 0.2f, nullptr, &dockspace_id);
        ImGuiID id_left_top = ImGui::DockBuilderSplitNode(id_left, ImGuiDir_Up, 0.1f, nullptr, &id_left);

        ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->Size);

        ImGui::DockBuilderDockWindow("Main", dockspace_id);

        ImGui::DockBuilderDockWindow("Environment", id_left);
        ImGui::DockBuilderDockWindow("Camera", id_left);

        ImGui::DockBuilderDockWindow("Debug", id_left_top);

        ImGui::DockBuilderFinish(dockspace_id);

        init_dock = false;
    }
}
