#include "LilEditor.hpp"
#include <raymath.h>
#include <utils/FileHelper.hpp>
#include "Components/InstancedModelComponent.hpp"
#include "Heightmap.hpp"
#include "FileDialogHelper.hpp"
#include "configparser.hpp"
#include "Assets/Font.hpp"
#include <algorithm>
#include <array>
#include <filesystem>

namespace fs = std::filesystem;

Lil::Editor &Lil::Editor::Get() {
    static Lil::Editor instance;
    return instance;
}

void ResizeTarget(RenderTexture2D& target, int w, int h) {
    if (target.texture.width != w || target.texture.height != h) {
        UnloadRenderTexture(target);
        target = LoadRenderTexture(w, h);
    }
}

void BeginRenderContext(RenderTexture2D& target, int topleftX, int topleftY, int width, int height) {
    SetMouseOffset(-topleftX, -topleftY);
    ResizeTarget(target, width, height);
    SetGizmoRenderSize(width, height);
}

void EndRenderContext() {
    EndTextureMode();
    SetMouseOffset(0, 0);
}

#define TOGGLE_CURSOR_KEY KEY_P
#define TOGGLE_SIMULATION_KEY KEY_F
#define TOGGLE_DEBUG_KEY KEY_V
#define TOGGLE_FULLSCREEN_KEY KEY_F11
#define CONFIG_PATH "lil_config.ini"

// if the file doesn't exist, the vector just will be empty
#define PARSE_FIELD(type, section, field, variable, fallback) \
{\
auto v = parser.aConfigVec<type>(section, field);\
if (v.size() > 0) variable = v[0];\
else variable = fallback;\
}

#define FOCUS_KEY KEY_C
#define CARRY_KEY KEY_G
#define FOCUS_DISTANCE 8.0f

void Lil::Editor::UpdateViewportCamera() {
    static float speed = 10.0f;
    static bool flying = false, carrying = false;
    Camera3D& cam = m_viewport_camera;
    float dt = GetFrameTime();
    float mult = IsKeyDown(KEY_LEFT_SHIFT) ? 4.0f : 1.0f;

    if (!m_selected_actor) flying = carrying = false;
    else {
        if (IsKeyPressed(CARRY_KEY)) carrying = !carrying;
        if (IsKeyPressed(FOCUS_KEY)) flying = true;
    }

    Vector3 move{0.0f, 0.0f, 0.0f};
    Vector2 look{0.0f, 0.0f};
    if (!m_cursor_enabled) {
        speed = Clamp(speed * powf(1.15f, GetMouseWheelMove()), 0.5f, 500.0f);
        move = {
            float(IsKeyDown(KEY_W) - IsKeyDown(KEY_S)),
            float(IsKeyDown(KEY_D) - IsKeyDown(KEY_A)),
            float(IsKeyDown(KEY_SPACE) - IsKeyDown(KEY_LEFT_CONTROL))
        };
        look = Vector2Scale(GetMouseDelta(), 0.05f);
    }
    if (Vector3Length(move) > 0.0f) flying = false;

    Vector3 before = cam.position;
    UpdateCameraPro(&cam, move * speed * mult * dt, {look.x, look.y, 0.0f}, 0.0f);
    if (!m_selected_actor) return;

    Vector3 pos = m_selected_actor->GetTransform().translation;
    if (carrying) {
        pos += cam.position - before;
        m_selected_actor->SetPosition(pos);
    }

    // never move the camera under the mouse while the gizmo may be dragged
    if (!flying || (m_cursor_enabled && IsMouseButtonDown(MOUSE_BUTTON_LEFT))) return;

    Vector3 goal = pos - Vector3Normalize(cam.target - cam.position) * FOCUS_DISTANCE;
    Vector3 d = goal - cam.position;
    flying = Vector3Length(d) > 0.01f;
    d = d * (1.0f - expf(-6.0f * mult * dt));
    cam.position = cam.position + d;
    cam.target   = cam.target + d;
}

void Lil::Editor::ReadConfig() {
    ConfigParser parser = ConfigParser(CONFIG_PATH);
    
    PARSE_FIELD(std::string, "Editor", "scene", m_loaded_scene, "")

    int wx;
    int wy;
    PARSE_FIELD(int, "Editor", "window_x", wx, 0)
    PARSE_FIELD(int, "Editor", "window_y", wy, 0)
    SetWindowPosition(wx, wy);

    int ww;
    int wh;
    PARSE_FIELD(int, "Editor", "window_w", ww, 1920)
    PARSE_FIELD(int, "Editor", "window_h", wh, 1080)
    SetWindowSize(ww, wh);

    float cx;
    float cy;
    float cz;
    PARSE_FIELD(float, "Editor", "cam_x", cx, 10.0f)
    PARSE_FIELD(float, "Editor", "cam_y", cy, 10.0f)
    PARSE_FIELD(float, "Editor", "cam_z", cz, 10.0f)

    float tx;
    float ty;
    float tz;
    PARSE_FIELD(float, "Editor", "cam_target_x", tx, 0.0f)
    PARSE_FIELD(float, "Editor", "cam_target_y", ty, 0.0f)
    PARSE_FIELD(float, "Editor", "cam_target_z", tz, 0.0f)

    m_viewport_camera.position = Vector3{cx, cy, cz};
    m_viewport_camera.target = Vector3{tx, ty, tz};
}

void Lil::Editor::WriteConfig() {
    std::string content = TextFormat(
        "[Editor]\n"
        "window_x = %f\n"
        "window_y = %f\n"
        "window_w = %i\n"
        "window_h = %i\n"
        "scene = %s\n"
        "cam_x = %f\n"
        "cam_y = %f\n"
        "cam_z = %f\n"
        "cam_target_x = %f\n"
        "cam_target_y = %f\n"
        "cam_target_z = %f",
        GetWindowPosition().x, GetWindowPosition().y,
        GetScreenWidth(), GetScreenHeight(),
        m_loaded_scene.c_str(),        
        m_viewport_camera.position.x, m_viewport_camera.position.y, m_viewport_camera.position.z,
        m_viewport_camera.target.x,   m_viewport_camera.target.y,   m_viewport_camera.target.z
    );
    WriteFile(
        content,
        CONFIG_PATH
    );
}

void Lil::Editor::DropSelectedActor() {
    m_selected_actor = nullptr;
    DropSelectedComponent();
}

void Lil::Editor::DropSelectedComponent() {
    m_selected_component = nullptr;
}

void Lil::Editor::SelectActor(Actor *actor) {
    if (!actor) return;
    if (actor == m_selected_actor) return;
    m_selected_component = nullptr;
    m_selected_actor = actor;
}

void Lil::Editor::LoadEditor(std::string filename) {
    std::ifstream is(filename);
    ArchiveIn a_in(is);
    a_in(*this);
}

void Lil::Editor::SaveEditor(std::string filename) {
    std::ofstream os(filename);
    ArchiveOut a_out(os);
    a_out(*this);
}

bool Lil::Editor::LoadScene(std::string filename) {
    TraceLog(LOG_TRACE, "Loading scene from editor");
    try {
        Lil::SceneManager().LoadScene(filename);
        DropSelectedActor();
        Notify("Loaded file: " + filename);
        m_loaded_scene = filename;
    }
    catch (const std::exception& e) {
        std::string msg = std::string("Failed to load: ") + e.what();
        Notify(msg);
        TraceLog(LOG_ERROR, msg.c_str());
        return false;
    }

    try {
        LoadEditor(filename + ".edtr");
    }
    catch (const std::exception& e) {
        std::string msg = std::string("Failed to load editor info: ") + e.what();
        Notify(msg);
        TraceLog(LOG_ERROR, msg.c_str());
    }
    return true;
}

void Lil::Editor::SaveScene(std::string filename) {
    try {
        Lil::SceneManager().SaveScene(filename);
        Notify("Saved file: " + filename);
    }
    catch (const std::exception& e) {
        Notify(std::string("Failed to save: ") + e.what());
        return;
    }

    try {
        SaveEditor(filename + ".edtr");
    }
    catch (const std::exception& e) {
        Notify(std::string("Failed to save editor info: ") + e.what());
        return;
    }
}

void Lil::Editor::ClearScene() {
    Lil::SceneManager().ClearScene();
    Notify("Cleared scene");
    DropSelectedActor();
}

void Lil::Editor::LoadScene() {
    const char* source = BrowseSceneDialog();
    if (source) {
        LoadScene(source);
    }
    else {
        Notify("Aborted");
    }
}

void Lil::Editor::SaveScene() {
    const char* source = SaveSceneDialog();
    if (source) {
        SaveScene(source);
    }
    else {
        Notify("Aborted");
    }
}

void Lil::Editor::InitUI() {
    rlImGuiBeginInitImGui();
    ImGui::StyleColorsDark();

    ImGuiIO& io = ImGui::GetIO();

    float s = 3.0f;
    io.DisplayFramebufferScale = ImVec2(s, s);
    io.FontGlobalScale = s; 

#ifdef IMGUI_HAS_DOCK
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#endif

    float fontSize = 16.0f;
    ImFont* customFont = io.Fonts->AddFontFromFileTTF("assets/JetBrainsMono-Medium.ttf", fontSize);
    
    if (customFont == nullptr) {
        LIL_LOG_WARN("ImGui failed to load custom font! Falling back to default.");
    }

    io.FontDefault = customFont;
    
    rlImGuiEndInitImGui();
    Lil::UIStyle::InitGlobalTheme();
}

void Lil::Editor::DrawMenuBar() {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Load Scene", "Ctrl+Shift+L")) LoadScene();
            if (ImGui::MenuItem("Save Scene", "Ctrl+Shift+S")) SaveScene();
            if (ImGui::MenuItem("Clear Scene", "")) ClearScene();
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Disk")) {
            if (ImGui::MenuItem("Import Files...")) {
                for (const auto& path : BrowseAssetFilesDialog()) ImportAsset(path);
            }
            if (ImGui::MenuItem("Import Folder...")) {
                if (auto path = BrowseAssetFolderDialog()) ImportAsset(path);
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

void Lil::Editor::Init() {
    m_viewport_render_target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    m_layout_render_target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    InitUI();
    SetExitKey(KEY_NULL);

    ReadConfig();
    if (m_loaded_scene != "" && LoadScene(m_loaded_scene)) {
        // The first EndDrawing reports the startup load in the second update's delta.
        Lil::World().ResetSimulationTiming(2);
    }
}

void Lil::Editor::DrawInspector() {
    if (ImGui::Begin("Inspector")) {
        if (m_selected_actor) {
            if (ImGui::SmallButton(ICON_FA_TRASH)) {
                Lil::World().DestroyActor(m_selected_actor);
                DropSelectedActor();
            }
            else {
                ImGui::SameLine();
                m_editor.SetCurrentObjectName(m_selected_actor->GetTypeInfo().Name());
                m_editor.VisitObject(m_selected_actor->GetTypeInfo(), m_selected_actor);
            }
        }
    }
    ImGui::End();
}

void Lil::Editor::DrawComponents() {
    if (ImGui::Begin("Components")) {
        if (m_selected_actor) {
            float availWidth = ImGui::GetContentRegionAvail().x;
            ImGui::SameLine(availWidth - 30.0f);
            if (ImGui::Button(ICON_FA_PLUS)) {
                ImGui::OpenPopup("AddComponentPopup");
            }
            ImGui::Separator();
            
            for (auto& component : m_selected_actor->Components()) {            
                ImGui::PushID(component);

                if (component->IsRequired()) {
                    ImGui::BeginDisabled(true);
                    ImGui::SmallButton(ICON_FA_LOCK);
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("This component is required");
                    }
                } else {
                    if (ImGui::SmallButton(ICON_FA_TRASH)) {
                        m_selected_actor->DeattachComponent(component);
                        Lil::World().DestroyComponent(component);
                        ImGui::PopID();
                        if (component == m_selected_component) DropSelectedComponent();
                        continue;
                    }
                }

                ImGui::SameLine();
                m_editor.SetCurrentObjectName(component->GetTypeInfo().Name());

                ImVec2 min = ImGui::GetCursorScreenPos();
                m_editor.VisitObject(component->GetTypeInfo(), component);
                ImVec2 max = ImGui::GetCursorScreenPos();

                float height = max.y - min.y;
                float width = ImGui::GetContentRegionAvail().x;
                ImVec2 rectMax(min.x + width, max.y);
                
                if (ImGui::IsMouseHoveringRect(min, rectMax) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    m_selected_component = component;
                }

                ImGui::PopID();
            }
            
            if (ImGui::BeginPopup("AddComponentPopup")) {
                ImGui::Text("Available components:");
                ImGui::Separator();
                
                for (auto& [name, ti] : Lil::Reflection::Get().Types()) {
                    if (ti->IsA<Component>() && *ti != TypeInfo::Get<Component>()) {
                        if (ImGui::MenuItem(name.c_str())) {
                            Component* component = Lil::World().CreateComponent(ti);
                            if (component) {
                                m_selected_actor->AttachComponent(component);
                            }                        
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
                
                ImGui::EndPopup();
            }
        }
    }
    ImGui::End();
}

void Lil::Editor::DrawLayout() {
    if (ImGui::Begin("Layout")) {
        ImVec2 contentSize = ImGui::GetContentRegionAvail();
        // Docking can leave a panel without any drawable area for a frame.
        if (contentSize.x < 1 || contentSize.y < 1) {
            ImGui::End();
            return;
        }
        ImVec2 viewerTopLeft = ImGui::GetCursorScreenPos();

        int size = fmin(contentSize.x, contentSize.y);
        ResizeTarget(m_layout_render_target, size, size);

        BeginTextureMode(m_layout_render_target);
        ClearBackground(RAYBLACK);
        EndTextureMode();

        BeginRenderContext(m_layout_render_target, viewerTopLeft.x, viewerTopLeft.y, size, size);
        Lil::Render::BeginView(m_layout_camera, {0, 0, float(size), float(size)}, &m_layout_render_target);
        Lil::Render::BeginScene();
            if (m_selected_actor) {
                Transform old_actor_transform = m_selected_actor->GetTransform();
                m_selected_actor->SetPosition(Vector3{0.0f, 0.0f, 0.0f});
                m_selected_actor->SetRotation(QuaternionIdentity());
                m_selected_actor->LayoutUpdate();
                m_selected_actor->Draw();
                m_selected_actor->SetTransform(old_actor_transform);
                m_selected_actor->LayoutUpdate();
            }
        Lil::Render::EndScene();

        if (m_selected_actor) {
            Transform old_actor_transform = m_selected_actor->GetTransform();
            m_selected_actor->SetPosition(Vector3{0.0f, 0.0f, 0.0f});
            m_selected_actor->SetRotation(QuaternionIdentity());
            m_selected_actor->LayoutUpdate();

            Lil::Render::BeginOverlay();
                if (m_physics_debug) {
                    m_selected_actor->DebugUpdate();
                    m_selected_actor->DebugDraw();
                }
                if (m_selected_component) {
                    Transform t = m_selected_component->GetTransform();
                    DrawGizmo3D(m_gizmo_mode | m_gizmo_space, &t);
                    m_selected_component->Local() = GetLocalTransform(m_selected_actor->GetTransform(), t);
                }
            Lil::Render::EndOverlay();
            m_selected_actor->SetTransform(old_actor_transform);
            m_selected_actor->LayoutUpdate();
        }
        Lil::Render::EndView();
        EndRenderContext();
        
        rlImGuiImageRenderTexture(&m_layout_render_target);
    }

    ImGui::End();
}

void Lil::Editor::DrawPainter() {
    if (ImGui::Begin("Painter")) {
        m_editor.SetCurrentObjectName("Brush");
        InstancedModelComponent* instanced_model = dynamic_cast<InstancedModelComponent*>(m_selected_component);
        Brush& brush = m_painter.GetBrush(instanced_model);
        m_editor.VisitObject(TypeInfo::Get<Brush>(), &(brush));
        if (ImGui::Button("Update")) {
            instanced_model->Update();
        }
    }

    ImGui::End();
}


void Lil::Editor::Update(float delta_time, float physics_step_time) {
    ImGuiIO& io = ImGui::GetIO();
    if (m_cursor_enabled) io.ConfigFlags = (io.ConfigFlags & ~ImGuiConfigFlags_NoMouseCursorChange) | ImGuiConfigFlags_NavEnableKeyboard;
    else io.ConfigFlags = (io.ConfigFlags | ImGuiConfigFlags_NoMouseCursorChange) & ~ImGuiConfigFlags_NavEnableKeyboard;
    if (!m_cursor_enabled && !IsCursorHidden()) DisableCursor();

    if (!io.WantTextInput) UpdateViewportCamera();
    Lil::Engine::Get().Update(delta_time, physics_step_time);
    Lil::Environment().Update();

    for (const auto& path : CollectDroppedFiles()) ImportAsset(path);

    // typing into a text field: no editor shortcuts
    if (io.WantTextInput) return;

    UpdateGizmoMode();
    
    if (IsKeyPressed(TOGGLE_SIMULATION_KEY)) {
        Lil::World().ToggleSimulationGoing();
    }
    if (IsKeyPressed(TOGGLE_DEBUG_KEY)) {
        m_physics_debug = !m_physics_debug;
    }

    #ifndef __EMSCRIPTEN__
    if (IsKeyPressed(TOGGLE_FULLSCREEN_KEY)) {
        SetWindowSize(GetMonitorWidth(GetCurrentMonitor()), GetMonitorHeight(GetCurrentMonitor()));
        ToggleFullscreen();
    }
    #endif
    if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyDown(KEY_LEFT_SHIFT)) {
        if (IsKeyPressed(KEY_S)) SaveScene();
        else if (IsKeyPressed(KEY_L)) LoadScene();
    }
    if (IsKeyPressed(KEY_U) && m_selected_actor) {
        if (Actor* copy = Lil::World().CopyActor(m_selected_actor->GetID())) {
            SelectActor(copy);
            Notify("Copied actor");
        }
        else {
            Notify("Failed to copy actor");
        }
    }
}

void Lil::Editor::UpdateGizmoMode() {
    if (IsKeyPressed(KEY_ONE)) m_gizmo_mode = GIZMO_TRANSLATE;
    if (IsKeyPressed(KEY_TWO)) m_gizmo_mode = GIZMO_ROTATE;
    if (IsKeyPressed(KEY_THREE)) m_gizmo_mode = GIZMO_SCALE;
}

void Lil::Editor::HandleViewportInput() {
    ImGuiIO& io = ImGui::GetIO();

    if (!io.WantTextInput) {
        if (IsKeyPressed(KEY_ESCAPE)) DropSelectedActor();

        if (IsKeyPressed(TOGGLE_CURSOR_KEY)) {
            if (m_cursor_enabled) DisableCursor();
            else EnableCursor();
            m_cursor_enabled = !m_cursor_enabled;
        }
    }

    if (m_cursor_enabled && ImGui::IsWindowHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        // A focused viewport can receive releases from an inspector or dock resize.
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 press = io.MouseClickedPos[ImGuiMouseButton_Left];
        const Rectangle bounds{0, 0, float(m_viewport_render_target.texture.width), float(m_viewport_render_target.texture.height)};
        if (!CheckCollisionPointRec({press.x - origin.x, press.y - origin.y}, bounds) ||
            !CheckCollisionPointRec(GetMousePosition(), bounds)) return;
        Actor* pick = Lil::World().PickActor(GetMousePosition(), m_viewport_render_target.texture.width, m_viewport_render_target.texture.height, m_viewport_camera);
        if (pick) SelectActor(pick);
    }
}

void Lil::Editor::DrawViewport() {
    if (ImGui::Begin("Viewport", nullptr, ImGuiWindowFlags_MenuBar)) {
        if (ImGui::BeginMenuBar())  {
            bool isLocalGizmo = (m_gizmo_space == GIZMO_LOCAL); 
            if (ImGui::Button(isLocalGizmo ? "Local" : "World")) {
                isLocalGizmo = !isLocalGizmo;
                if (!isLocalGizmo) m_gizmo_space = GIZMO_DISABLED; 
                else m_gizmo_space = GIZMO_LOCAL; 
            }
            ImGui::SameLine();

            bool isSimulating = Lil::World().IsSumulationGoing();
            ImGui::PushStyleColor(ImGuiCol_Button, isSimulating ? IM_COL32(255, 80, 80, 255) : IM_COL32(80, 180, 80, 255));
            if (ImGui::Button(isSimulating ? "Stop" : "Play")) {
                isSimulating = !isSimulating;
                Lil::World().SetSimulationGoing(isSimulating);
            }
            ImGui::PopStyleColor();
            
            ImGui::SameLine(ImGui::GetWindowWidth() - 230.0f);
            ImGui::Text("FPS: %d", GetFPS());

            ImGui::EndMenuBar();
        }


        ImVec2 contentSize = ImGui::GetContentRegionAvail();
        // Docking can leave a panel without any drawable area for a frame.
        if (contentSize.x < 1 || contentSize.y < 1) {
            ImGui::End();
            return;
        }
        ImVec2 viewerTopLeft = ImGui::GetCursorScreenPos();

        if (IsWindowResized()) {
            Lil::Render::SetResolution(contentSize.x, contentSize.y);
        }

        BeginRenderContext(m_viewport_render_target, viewerTopLeft.x, viewerTopLeft.y, contentSize.x, contentSize.y);
        Lil::Render::BeginView(m_viewport_camera, {0, 0, float(contentSize.x), float(contentSize.y)}, &m_viewport_render_target);
        Lil::Render::BeginScene();
            Lil::World().Draw();
        Lil::Render::EndScene();
        
        ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsWindowHovered() || ImGui::IsWindowFocused() || !m_cursor_enabled) HandleViewportInput();

        Lil::Render::BeginOverlay();
            if (m_physics_debug) Lil::World().DebugDraw();
            if (m_selected_actor) {
                Transform t = m_selected_actor->GetTransform();
                DrawGizmo3D(m_gizmo_mode | m_gizmo_space, &t);
                m_selected_actor->SetTransform(t);

                if (m_selected_actor->GetTypeInfo().Name() == "Heightmap" &&
                    m_selected_component &&
                    m_selected_component->GetTypeInfo().Name() == "InstancedModelComponent"
                ) {
                    float mx = GetMousePosition().x;
                    float my = GetMousePosition().y;
                    if (mx >= 0 && mx <= contentSize.x && my >= 0 && my <= contentSize.y) {
                        m_painter.DrawBrush(
                            GetMousePosition(),
                            m_viewport_render_target.texture.width,
                            m_viewport_render_target.texture.height,
                            m_viewport_camera,
                            dynamic_cast<Heightmap*>(m_selected_actor),
                            dynamic_cast<InstancedModelComponent*>(m_selected_component)
                        );
                    }
                }
            }
        Lil::Render::EndOverlay();
        Lil::Render::EndView();
        EndRenderContext();

        rlImGuiImageRenderTexture(&m_viewport_render_target);
    }
    
    ImGui::End();
}

void Lil::Editor::ImportAsset(const std::string& path) {
    try {
        const auto source = fs::canonical(path);
        const auto key = Assets::AssetKey(source.generic_string());
        const fs::path root = "assets";
        std::error_code error;
        if (fs::equivalent(source, root, error) || fs::equivalent(source, root / key, error)) {
            Notify("Already on disk: " + key);
        }
        else if (fs::is_directory(source)) {
            auto keys = Assets::ImportFolder(source.string());
            Notify("Imported " + std::to_string(keys.size()) + " files from " + key);
        }
        else {
            Notify("Imported " + Assets::ImportFile(source.string()));
        }
        m_next_asset_scan = 0;
    }
    catch (const std::exception& e) {
        Notify(std::string("Import failed: ") + e.what());
    }
}

void Lil::Editor::RefreshAssetFiles() {
    const double now = GetTime();
    if (now < m_next_asset_scan) return;
    m_next_asset_scan = now + 1;
    m_asset_files.clear();

    const fs::path root = "assets";
    std::error_code error;
    if (fs::is_symlink(root, error)) return;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error), end;
         it != end && !error; it.increment(error)) {
        std::error_code entry_error;
        if (!it->is_symlink(entry_error) && it->is_regular_file(entry_error)) {
            auto key = it->path().lexically_relative(root).generic_string();
            if (!IsAssetGenerated(key) && DetectAssetFileType(key) != AssetFileType::Unsupported)
                m_asset_files.push_back(std::move(key));
        }
    }
    std::sort(m_asset_files.begin(), m_asset_files.end());
}

void Lil::Editor::DrawResources() {
    static std::array<ImGuiTextFilter, static_cast<size_t>(AssetFileType::Unsupported)> filters;
    auto panel = [&]<class Handle, class Settings>(const char* title, AssetFileType type,
                                                 std::unordered_map<Handle, Settings>& assets,
                                                 auto exists, auto load, auto drawAsset) {
        ImGui::SetNextWindowSize(ImVec2(760, 460), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin(title)) {
            ImGui::End();
            return;
        }

        ImVec2 space = ImGui::GetContentRegionAvail();
        bool wide = space.x >= 42 * ImGui::GetFontSize();
        float width = std::clamp(space.x * 0.32f, 16 * ImGui::GetFontSize(), 24 * ImGui::GetFontSize());
        ImVec2 size = wide ? ImVec2(width, 0) : ImVec2(0, space.y * 0.4f);
        if (ImGui::BeginChild("On Disk", size, ImGuiChildFlags_Borders)) {
            RefreshAssetFiles();
            ImGui::SeparatorText("On Disk");
            auto& filter = filters[static_cast<size_t>(type)];
            filter.Draw("Search", -ImGui::CalcTextSize("Search").x - ImGui::GetStyle().ItemSpacing.x);
            bool visible = false;
            for (const auto& key : m_asset_files) {
                if (DetectAssetFileType(key) != type || !filter.PassFilter(key.c_str())) continue;
                visible = true;
                ImGui::PushID(key.c_str());
                Handle handle(key);
                if (exists(handle)) ImGui::TextDisabled("Loaded");
                else if (ImGui::SmallButton("Load")) {
                    try {
                        load(handle, Assets::AssetPath(key));
                        if (!exists(handle)) Notify("Failed to load " + key);
                    }
                    catch (const std::exception& e) {
                        Notify("Failed to load " + key + " (" + e.what() + ")");
                    }
                }
                ImGui::SameLine();
                ImGui::TextWrapped("%s", key.c_str());
                ImGui::PopID();
            }
            if (!visible) ImGui::TextDisabled("No matching files");
        }
        ImGui::EndChild();
        if (wide) ImGui::SameLine();

        if (ImGui::BeginChild("Resources")) {
            ImGui::SeparatorText("Loaded");
            std::vector<Handle> loaded, generated;
            for (const auto& [handle, _] : assets) {
                if (!handle.IsSet() || !exists(handle)) continue;
                (IsAssetGenerated(handle.Key()) ? generated : loaded).push_back(handle);
            }

            auto drawGroup = [&](std::vector<Handle>& handles) {
                std::sort(handles.begin(), handles.end(), [](const auto& a, const auto& b) {
                    return a.Key() < b.Key();
                });
                for (const auto& handle : handles) {
                    auto& settings = assets.at(handle);
                    ImGui::PushID(&settings);
                    m_editor.SetCurrentObjectName(handle.Key());
                    drawAsset(handle, settings);
                    ImGui::PopID();
                }
            };

            if (loaded.empty()) ImGui::TextDisabled("No loaded %s", TextToLower(title));
            drawGroup(loaded);
            if (!generated.empty()) {
                ImGui::Spacing();
                ImGui::Separator();
                if (ImGui::CollapsingHeader(TextFormat("Generated assets (%d)###Generated", int(generated.size())))) {
                    ImGui::Indent();
                    drawGroup(generated);
                    ImGui::Unindent();
                }
            }
        }
        ImGui::EndChild();
        ImGui::End();
    };

    panel("Models", AssetFileType::Model, Assets::ModelSettingsMap(), Assets::ModelExists,
        [](const Assets::Model& handle, const std::string& path) { Assets::ModelAdd(handle, path); },
        [&](const Assets::Model& handle, ModelSettings& settings) {
            if (!IsAssetGenerated(handle.Key()) && !Assets::AnimationLibExists(handle.Key())) {
                if (ImGui::Button("Load animations")) Assets::AnimationLibAdd(Assets::AssetPath(handle.Key()));
                ImGui::SameLine();
            }
            m_editor.VisitObject(TypeInfo::Get<ModelSettings>(), &settings);
            Assets::ApplyModelSettings(handle);
        });

    panel("Textures", AssetFileType::Texture, Assets::TextureSettingsMap(), Assets::TextureExists,
        [](const Assets::Texture& handle, const std::string& path) { Assets::TextureAdd(handle, path); },
        [&](const Assets::Texture& handle, TextureSettings& settings) {
            Texture2D* texture = Assets::GetTextureData(handle);
            if (texture && texture->id) {
                rlImGuiImageSize(texture, 128, 128);
                ImGui::SameLine();
            }
            m_editor.VisitObject(TypeInfo::Get<TextureSettings>(), &settings);
            if (texture) Assets::ApplyTextureSettings(handle);
        });

    panel("Sounds", AssetFileType::Sound, Assets::SoundSettingsMap(), Assets::SoundExists,
        [](const Assets::Sound& handle, const std::string& path) { Assets::SoundAdd(handle, path); },
        [&](const Assets::Sound& handle, SoundSettings& settings) {
            auto* sound = Assets::GetSoundData(handle);
            ImGui::BeginDisabled(!sound);
            if (ImGui::Button("Play " ICON_FA_PLAY)) sound->Play();
            ImGui::SameLine();
            if (ImGui::Button("Stop " ICON_FA_STOP)) sound->Stop();
            ImGui::EndDisabled();
            ImGui::SameLine();
            m_editor.VisitObject(TypeInfo::Get<SoundSettings>(), &settings);
            if (sound) Assets::ApplySoundSettings(handle);
        });

    panel("Fonts", AssetFileType::Font, Assets::FontSettingsMap(), Assets::FontExists,
        [](const Assets::Font& handle, const std::string& path) { Assets::FontAdd(handle, path, Assets::default_font_settings); },
        [&](const Assets::Font& handle, FontSettings& settings) {
            if (ImGui::Button("Reload " ICON_FA_ARROWS_ROTATE)) Assets::ApplyFontSettings(handle);
            ImGui::SameLine();
            m_editor.VisitObject(TypeInfo::Get<FontSettings>(), &settings);
        });
}

void Lil::Editor::DrawEnvironment() {
    if (ImGui::Begin("Environment")) {
        m_editor.SetCurrentObjectName("Environment");
        m_editor.VisitObject(Lil::Environment().GetTypeInfo(), &Lil::Environment());
    }
    ImGui::End();
}

void Lil::Editor::Notify(const std::string &message, float duration, const ImVec4 &color) {
    if (m_notifications.size() > 5) m_notifications.erase(m_notifications.begin());
    m_notifications.emplace_back(message, duration, color);
}

void Lil::Editor::DrawNotifications() {
    if (m_notifications.empty()) return;

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 screenPos = ImVec2(viewport->Size.x - 20.0f, viewport->Size.y - 20.0f); 

    for (int i = (int)m_notifications.size() - 1; i >= 0; --i) {
        Notification& notif = m_notifications[i];

        float alpha = 1.0f;
        if (notif.TimeLeft() < 0.5f) alpha = notif.TimeLeft() / 0.5f;

        ImVec2 windowPos = ImVec2(screenPos.x, screenPos.y - (i * 65.0f)); 
        ImGui::SetNextWindowPos(windowPos, ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
                                 ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoScrollbar |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav |
                                 ImGuiWindowFlags_NoInputs;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.1f, 0.1f, 0.15f, 0.85f * alpha));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(notif.color.x, notif.color.y, notif.color.z, alpha));

        if (ImGui::Begin(("##notification_" + std::to_string(i)).c_str(), nullptr, flags)) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(notif.color.x, notif.color.y, notif.color.z, alpha));
            ImGui::TextUnformatted(notif.message.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::End();

        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);
    }

    m_notifications.erase(
        std::remove_if(m_notifications.begin(), m_notifications.end(),
            [](const Notification& n) { return n.TimeLeft() <= 0; }),
        m_notifications.end()
    );
}

void Lil::Editor::Close() {
    WriteConfig();
}

void Lil::Editor::Draw() {
    ClearBackground(RAYBLACK);
    rlImGuiBegin();

#ifdef IMGUI_HAS_DOCK
    ImGui::DockSpaceOverViewport(0,  NULL, ImGuiDockNodeFlags_PassthruCentralNode); // set ImGuiDockNodeFlags_PassthruCentralNode so that we can see the raylib contents behind the dockspace
#endif
    DrawInspector();
    DrawComponents();
    DrawResources();
    DrawViewport();
    DrawLayout();
    DrawEnvironment();
    DrawMenuBar();

    if (m_selected_actor && m_selected_actor->GetTypeInfo().Name() == "Heightmap" &&
        m_selected_component &&
        m_selected_component->GetTypeInfo().Name() == "InstancedModelComponent"
    ) {
        DrawPainter();
    }

    if (ImGui::Begin("Creation")) {
        for (auto& [name, ti] : Lil::Reflection::Get().Types()) {
            if (ti->IsA<Actor>()) {
                const char* typeName = name.c_str();

                if (ImGui::Selectable(typeName, false, ImGuiSelectableFlags_AllowDoubleClick)) {
                    if (ImGui::IsMouseDoubleClicked(0)) {
                        Actor* actor = Lil::World().CreateActor(ti);
                        if (actor) {
                            Vector3 fwd = Vector3Normalize(m_viewport_camera.target - m_viewport_camera.position);
                            Vector3 p = m_viewport_camera.position + fwd * FOCUS_DISTANCE;
                            actor->SetPosition(p);
                            SelectActor(actor);
                        }
                    }
                }
            }        
        }
    }
    ImGui::End();

    if (ImGui::Begin("Actors")) {
        for (auto& [id, actor] : Lil::World().Actors()) {
            std::string typeName = actor->GetTypeInfo().Name();

            bool isSelected = (m_selected_actor == actor.get());
            if (ImGui::Selectable((typeName+"__"+actor->GetIDString()).c_str(), isSelected)) {
                SelectActor(actor.get());
            }
        }
    }
    ImGui::End();
    
    DrawNotifications();

    rlImGuiEnd();
}
