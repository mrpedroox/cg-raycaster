#include "cg/ui/GuiApp.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <type_traits>
#include <vector>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#include "cg/geometry/CompositeObject.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/MathUtils.h"
#include "cg/scene/DirectionalLight.h"
#include "cg/scene/PointLight.h"
#include "cg/scene/SpotLight.h"
#include "cg/scene/TestScenes.h"

namespace cg {

namespace {

template <typename TexId = ImTextureID>
inline TexId toImTextureId(GLuint tex) {
    if constexpr (std::is_pointer_v<TexId>) {
        return reinterpret_cast<TexId>(static_cast<std::uintptr_t>(tex));
    } else {
        return static_cast<TexId>(tex);
    }
}

void glfwErrorCallback(int error, const char* description) {
    std::cerr << "[GLFW Erro " << error << "] " << description << "\n";
}

Point3 aabbCenter(const AABB& b) {
    if (!b.isValid()) {
        return Point3(0.0, 0.0, 0.0);
    }
    return Point3(
        0.5 * (b.min.x + b.max.x),
        0.5 * (b.min.y + b.max.y),
        0.5 * (b.min.z + b.max.z)
    );
}

bool primaryButton(const char* label, const ImVec2& size = ImVec2(-FLT_MIN, 0.0f)) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.49f, 0.45f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.61f, 0.56f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.09f, 0.39f, 0.35f, 1.00f));
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return clicked;
}

bool selectableSegmentButton(const char* label, bool active, const ImVec2& size = ImVec2(-FLT_MIN, 0.0f)) {
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.55f, 0.50f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.19f, 0.64f, 0.59f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.45f, 0.41f, 1.00f));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.21f, 0.27f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.28f, 0.36f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.18f, 0.23f, 1.00f));
    }
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return clicked;
}

void sectionHeader(const char* title) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.87f, 0.82f, 1.00f));
    ImGui::TextUnformatted(title);
    ImGui::PopStyleColor();
    ImGui::Separator();
}

const char* projectionLabel(ProjectionType type) {
    switch (type) {
        case ProjectionType::Perspective:  return "Perspectiva";
        case ProjectionType::Orthographic: return "Ortografica";
        case ProjectionType::Oblique:      return "Obliqua";
    }
    return "Perspectiva";
}

} // namespace

GuiApp::~GuiApp() {
    shutdown();
}

int GuiApp::run() {
    if (!initWindowAndImGui()) {
        return 1;
    }

    loadScene(SceneKind::PrimitivesAndTexture);

    auto prevFrameTime = std::chrono::steady_clock::now();
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();

        const auto now = std::chrono::steady_clock::now();
        const double dt = std::chrono::duration<double>(now - prevFrameTime).count();
        prevFrameTime = now;

        handleKeyboardNavigation(dt);
        updateRenderIfNeeded();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        drawMainUi();

        ImGui::Render();
        int fbWidth  = 0;
        int fbHeight = 0;
        glfwGetFramebufferSize(m_window, &fbWidth, &fbHeight);
        glViewport(0, 0, fbWidth, fbHeight);
        glClearColor(0.086f, 0.098f, 0.125f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(m_window);
    }

    shutdown();
    return 0;
}

bool GuiApp::initWindowAndImGui() {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "Falha ao inicializar GLFW.\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    m_window = glfwCreateWindow(1440, 860, "CG Ray Caster - Interface Interativa", nullptr, nullptr);
    if (m_window == nullptr) {
        std::cerr << "Falha ao criar janela GLFW.\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    applyCustomStyle();

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    glGenTextures(1, &m_glTexture);
    glBindTexture(GL_TEXTURE_2D, m_glTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
}

void GuiApp::applyCustomStyle() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowRounding    = 0.0f;
    style.ChildRounding     = 8.0f;
    style.FrameRounding     = 6.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 5.0f;

    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize  = 1.0f;
    style.FrameBorderSize  = 0.0f;

    style.WindowPadding    = ImVec2(10.0f, 10.0f);
    style.FramePadding     = ImVec2(9.0f, 5.5f);
    style.ItemSpacing      = ImVec2(8.0f, 6.5f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.ScrollbarSize    = 12.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.92f, 0.94f, 0.97f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.55f, 0.60f, 0.68f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.09f, 0.10f, 0.13f, 1.00f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.13f, 0.15f, 0.20f, 0.98f);
    c[ImGuiCol_Border]               = ImVec4(0.22f, 0.26f, 0.33f, 0.85f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.17f, 0.20f, 0.25f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.22f, 0.26f, 0.33f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.25f, 0.30f, 0.38f, 1.00f);
    c[ImGuiCol_TitleBg]              = ImVec4(0.11f, 0.13f, 0.17f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.14f, 0.17f, 0.22f, 1.00f);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.10f, 0.11f, 0.14f, 1.00f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.26f, 0.31f, 0.39f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.32f, 0.38f, 0.48f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.22f, 0.72f, 0.65f, 1.00f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.26f, 0.78f, 0.70f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.22f, 0.68f, 0.61f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.28f, 0.80f, 0.72f, 1.00f);
    c[ImGuiCol_Button]               = ImVec4(0.19f, 0.23f, 0.29f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.26f, 0.31f, 0.39f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.16f, 0.19f, 0.25f, 1.00f);
    c[ImGuiCol_Header]               = ImVec4(0.16f, 0.22f, 0.27f, 1.00f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.20f, 0.30f, 0.35f, 1.00f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.15f, 0.36f, 0.38f, 1.00f);
    c[ImGuiCol_Separator]            = ImVec4(0.23f, 0.27f, 0.35f, 0.90f);
}

void GuiApp::shutdown() {
    if (m_glTexture != 0) {
        glDeleteTextures(1, &m_glTexture);
        m_glTexture = 0;
    }
    if (m_window != nullptr) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(m_window);
        glfwTerminate();
        m_window = nullptr;
    }
}

void GuiApp::saveOriginalStateRecursive(const std::shared_ptr<Object3D>& obj) {
    if (!obj) {
        return;
    }
    m_baseTransforms[obj->id()] = obj->transform();
    if (obj->material()) {
        m_baseMaterials[obj->id()] = obj->material();
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(obj.get())) {
        for (const auto& child : comp->children()) {
            saveOriginalStateRecursive(child);
        }
    }
}

void GuiApp::loadScene(SceneKind kind) {
    m_sceneKind = kind;
    m_baseTransforms.clear();
    m_baseMaterials.clear();
    m_spotTargets.clear();

    if (kind == SceneKind::CalibrationBox) {
        m_scene = TestScenes::buildCalibrationBox(&m_camera);
    } else {
        m_scene = TestScenes::buildPrimitivesAndTexture(&m_camera);
    }

    for (const auto& obj : m_scene.objects()) {
        saveOriginalStateRecursive(obj);
    }

    const auto& lights = m_scene.lights();
    for (std::size_t i = 0; i < lights.size(); ++i) {
        if (const auto* sp = dynamic_cast<const SpotLight*>(lights[i].get())) {
            const Point3 tgt = sp->position() + sp->direction() * 5.0;
            m_spotTargets[i] = {
                static_cast<float>(tgt.x),
                static_cast<float>(tgt.y),
                static_cast<float>(tgt.z)
            };
        }
    }

    m_lastPick              = PickResult{};
    m_lastPickPx            = -1;
    m_lastPickPy            = -1;
    m_selectedObjectIndex   = m_scene.objects().empty() ? -1 : 0;
    m_autoSyncPivotToCenter = true;
    m_statusMessage.clear();
    m_statusIsError = false;

    syncCameraInputsFromCamera();
    syncObjectInputsFromSelection();
    revalidateFirstOctant();
    markSceneDirty(false);
}

void GuiApp::syncCameraInputsFromCamera() {
    const Point3& e = m_camera.eye();
    const Point3& a = m_camera.at();
    const Point3& u = m_camera.upPoint();

    m_eyeInput[0] = static_cast<float>(e.x);
    m_eyeInput[1] = static_cast<float>(e.y);
    m_eyeInput[2] = static_cast<float>(e.z);

    m_atInput[0] = static_cast<float>(a.x);
    m_atInput[1] = static_cast<float>(a.y);
    m_atInput[2] = static_cast<float>(a.z);

    m_upInput[0] = static_cast<float>(u.x);
    m_upInput[1] = static_cast<float>(u.y);
    m_upInput[2] = static_cast<float>(u.z);

    m_focalInput     = static_cast<float>(m_camera.focalDistance());
    m_windowInput[0] = static_cast<float>(m_camera.xmin());
    m_windowInput[1] = static_cast<float>(m_camera.xmax());
    m_windowInput[2] = static_cast<float>(m_camera.ymin());
    m_windowInput[3] = static_cast<float>(m_camera.ymax());

    switch (m_camera.projection()) {
        case ProjectionType::Perspective:  m_projectionIdx = 0; break;
        case ProjectionType::Orthographic: m_projectionIdx = 1; break;
        case ProjectionType::Oblique:      m_projectionIdx = 2; break;
    }
    m_obliqueScaleL   = static_cast<float>(m_camera.obliqueScaleL());
    m_obliqueAngleDeg = static_cast<float>(radToDeg(m_camera.obliqueAngleRad()));
}

void GuiApp::syncObjectInputsFromSelection() {
    Object3D* rootObj = findSelectedRootObject();
    if (rootObj == nullptr) {
        return;
    }

    const Point3 center = aabbCenter(rootObj->worldBounds());
    m_targetPos[0]      = static_cast<float>(center.x);
    m_targetPos[1]      = static_cast<float>(center.y);
    m_targetPos[2]      = static_cast<float>(center.z);

    if (m_autoSyncPivotToCenter) {
        m_pivotPos[0] = static_cast<float>(center.x);
        m_pivotPos[1] = static_cast<float>(center.y);
        m_pivotPos[2] = static_cast<float>(center.z);
    }

    Object3D* matTarget = findEditableMaterialTarget(rootObj);
    if (matTarget != nullptr && matTarget->material() != nullptr) {
        const Material* mat = matTarget->material().get();
        m_matKa[0]          = static_cast<float>(mat->ka.r);
        m_matKa[1]          = static_cast<float>(mat->ka.g);
        m_matKa[2]          = static_cast<float>(mat->ka.b);
        m_matKd[0]          = static_cast<float>(mat->kd.r);
        m_matKd[1]          = static_cast<float>(mat->kd.g);
        m_matKd[2]          = static_cast<float>(mat->kd.b);
        m_matKs[0]          = static_cast<float>(mat->ks.r);
        m_matKs[1]          = static_cast<float>(mat->ks.g);
        m_matKs[2]          = static_cast<float>(mat->ks.b);
        m_matShininess      = static_cast<float>(mat->shininess);
        m_matUseTexture     = (mat->diffuseTexture != nullptr);
    }
}

void GuiApp::applyCameraLookAtFromInputs() {
    try {
        m_camera.setLookAt(
            Point3(m_eyeInput[0], m_eyeInput[1], m_eyeInput[2]),
            Point3(m_atInput[0], m_atInput[1], m_atInput[2]),
            Point3(m_upInput[0], m_upInput[1], m_upInput[2])
        );
        m_statusMessage.clear();
        m_statusIsError = false;
        markSceneDirty(false);
    } catch (const std::exception& e) {
        m_statusMessage = e.what();
        m_statusIsError = true;
    }
}

void GuiApp::applyCameraWindowFromInputs() {
    try {
        m_camera.setWindow(
            m_focalInput,
            m_windowInput[0],
            m_windowInput[1],
            m_windowInput[2],
            m_windowInput[3]
        );
        m_statusMessage.clear();
        m_statusIsError = false;
        markSceneDirty(false);
    } catch (const std::exception& e) {
        m_statusMessage = e.what();
        m_statusIsError = true;
    }
}

void GuiApp::applyPreset(CameraPresetId id) {
    m_camera = CameraPresets::make(id);
    syncCameraInputsFromCamera();
    markSceneDirty(false);
}

void GuiApp::markSceneDirty(bool interactiveMove) {
    m_dirty = true;
    if (interactiveMove) {
        m_isPreviewDirty      = true;
        m_lastInteractionTime = std::chrono::steady_clock::now();
    } else {
        m_isPreviewDirty = false;
    }
}

void GuiApp::updateRenderIfNeeded() {
    const auto now = std::chrono::steady_clock::now();

    bool shouldRenderPreview = false;
    bool shouldRenderFull    = false;

    if (m_dirty) {
        if (m_isPreviewDirty) {
            shouldRenderPreview = true;
        } else {
            shouldRenderFull = true;
        }
    } else if (m_isPreviewFrame) {
        const auto idleMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastInteractionTime).count();
        if (idleMs >= 150) {
            shouldRenderFull = true;
        }
    }

    if (!shouldRenderPreview && !shouldRenderFull) {
        return;
    }

    RenderConfig cfg;
    if (shouldRenderPreview) {
        const double aspect = static_cast<double>(m_targetHeight) / static_cast<double>(std::max(1, m_targetWidth));
        cfg.width           = 240;
        cfg.height          = std::max(120, static_cast<int>(std::lround(240.0 * aspect)));
        cfg.enableShadows   = m_enableShadows;
        m_isPreviewFrame    = true;
    } else {
        cfg.width         = m_targetWidth;
        cfg.height        = m_targetHeight;
        cfg.enableShadows = m_enableShadows;
        m_isPreviewFrame  = false;
    }

    const auto t0 = std::chrono::steady_clock::now();
    m_lastBuffer  = m_renderer.render(m_scene, m_camera, cfg);
    const auto t1 = std::chrono::steady_clock::now();
    m_lastRenderMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    uploadBufferToTexture(m_lastBuffer);
    m_dirty          = false;
    m_isPreviewDirty = false;
}

void GuiApp::uploadBufferToTexture(const ImageBuffer& buffer) {
    const std::vector<uint8_t> rgba = buffer.toRGBA8();
    glBindTexture(GL_TEXTURE_2D, m_glTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (buffer.width() != m_texWidth || buffer.height() != m_texHeight) {
        m_texWidth  = buffer.width();
        m_texHeight = buffer.height();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_texWidth, m_texHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texWidth, m_texHeight, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    }

    glBindTexture(GL_TEXTURE_2D, 0);
}

void GuiApp::handleKeyboardNavigation(double dtSeconds) {
    if (ImGui::GetIO().WantTextInput) {
        return;
    }

    const double stepMove = m_navMoveSpeed * clamp(dtSeconds, 0.001, 0.1);
    const double stepRot  = degToRad(m_navRotSpeedDeg) * clamp(dtSeconds, 0.001, 0.1);
    bool moved            = false;

    if (ImGui::IsKeyDown(ImGuiKey_W)) { m_camera.moveLocal(0.0, 0.0, stepMove); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_S)) { m_camera.moveLocal(0.0, 0.0, -stepMove); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_D)) { m_camera.moveLocal(stepMove, 0.0, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_A)) { m_camera.moveLocal(-stepMove, 0.0, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_E)) { m_camera.moveLocal(0.0, stepMove, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_Q)) { m_camera.moveLocal(0.0, -stepMove, 0.0); moved = true; }

    if (ImGui::IsKeyDown(ImGuiKey_LeftArrow))  { m_camera.yaw(stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) { m_camera.yaw(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_UpArrow))    { m_camera.pitch(stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_DownArrow))  { m_camera.pitch(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_Z))          { m_camera.roll(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_X))          { m_camera.roll(stepRot); moved = true; }

    if (moved) {
        syncCameraInputsFromCamera();
        markSceneDirty(true);
    }
}

Object3D* GuiApp::findSelectedRootObject() {
    const auto& objs = m_scene.objects();
    if (m_selectedObjectIndex < 0 || m_selectedObjectIndex >= static_cast<int>(objs.size())) {
        return nullptr;
    }
    return objs[static_cast<std::size_t>(m_selectedObjectIndex)].get();
}

Object3D* GuiApp::findEditableMaterialTarget(Object3D* rootObj) {
    if (rootObj == nullptr) {
        return nullptr;
    }
    if (m_lastPick.hit && m_lastPick.record.rootObject == rootObj && m_lastPick.record.object != nullptr) {
        if (m_lastPick.record.object == rootObj) {
            return rootObj;
        }
        if (auto* comp = dynamic_cast<CompositeObject*>(rootObj)) {
            for (const auto& child : comp->children()) {
                if (child.get() == m_lastPick.record.object) {
                    return child.get();
                }
            }
        }
    }
    if (rootObj->material() != nullptr) {
        return rootObj;
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(rootObj)) {
        if (!comp->children().empty()) {
            return comp->children().front().get();
        }
    }
    return rootObj;
}

void GuiApp::revalidateFirstOctant() {
    m_octantReport.clear();
    m_firstOctantValid = m_scene.validateFirstOctant(&m_octantReport);
}

void GuiApp::drawMainUi() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    const ImGuiWindowFlags hostFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::Begin("CG Ray Caster Studio", nullptr, hostFlags);

    drawTopToolbar();

    const float availW  = ImGui::GetContentRegionAvail().x;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float leftW   = std::clamp(availW * 0.245f, 300.0f, 360.0f);
    const float rightW  = std::clamp(availW * 0.255f, 310.0f, 375.0f);
    const float centerW = std::max(220.0f, availW - leftW - rightW - 2.0f * spacing);

    drawLeftCameraAndLightsPanel(leftW);
    ImGui::SameLine();
    drawCenterViewportPanel(centerW);
    ImGui::SameLine();
    drawRightPickAndObjectPanel(rightW);

    ImGui::End();
}

void GuiApp::drawTopToolbar() {
    ImGui::BeginChild("TopToolbar", ImVec2(0.0f, 48.0f), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Cenario:");
    ImGui::SameLine();
    const char* sceneNames[] = {"Primitivas & Textura", "Estudio de Iluminacao & Fuga"};
    int sceneIdx = static_cast<int>(m_sceneKind);
    ImGui::SetNextItemWidth(220.0f);
    if (ImGui::Combo("##CenaAtiva", &sceneIdx, sceneNames, 2)) {
        loadScene(static_cast<SceneKind>(sceneIdx));
    }

    ImGui::SameLine(0.0f, 14.0f);
    ImGui::TextDisabled("Resolucao:");
    ImGui::SameLine();

    struct ResOption {
        const char* label;
        int         w;
        int         h;
    };
    const ResOption resOptions[] = {
        {"500x500", 500, 500},
        {"600x600", 600, 600},
        {"800x600", 800, 600},
        {"1000x800", 1000, 800}
    };
    for (int i = 0; i < 4; ++i) {
        const bool isActive = (m_targetWidth == resOptions[i].w && m_targetHeight == resOptions[i].h);
        if (selectableSegmentButton(resOptions[i].label, isActive, ImVec2(76.0f, 0.0f))) {
            m_targetWidth  = resOptions[i].w;
            m_targetHeight = resOptions[i].h;
            markSceneDirty(false);
        }
        ImGui::SameLine(0.0f, 4.0f);
    }

    ImGui::SameLine(0.0f, 10.0f);
    if (ImGui::Checkbox("Sombras", &m_enableShadows)) {
        markSceneDirty(false);
    }

    ImGui::SameLine(0.0f, 12.0f);
    if (primaryButton("Renderizar", ImVec2(96.0f, 0.0f))) {
        markSceneDirty(false);
    }

    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Button("Exportar PPM", ImVec2(108.0f, 0.0f))) {
        const std::string outFile = "output/gui_export.ppm";
        if (ImageWriter::savePPM(outFile, m_lastBuffer, true)) {
            m_statusMessage = "Imagem exportada em: " + outFile;
            m_statusIsError = false;
        } else {
            m_statusMessage = "Falha ao exportar: " + outFile;
            m_statusIsError = true;
        }
    }

    ImGui::SameLine(0.0f, 14.0f);
    if (m_firstOctantValid) {
        ImGui::TextColored(ImVec4(0.26f, 0.85f, 0.48f, 1.0f), "[1o Octante OK]");
    } else {
        ImGui::TextColored(ImVec4(0.98f, 0.36f, 0.36f, 1.0f), "[Violacao 1o Octante]");
        if (ImGui::IsItemHovered() && !m_octantReport.empty()) {
            ImGui::SetTooltip("%s", m_octantReport.c_str());
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("| %lld ms", m_lastRenderMs);

    ImGui::EndChild();
}

void GuiApp::drawLeftCameraAndLightsPanel(float width) {
    ImGui::BeginChild("LeftPanel", ImVec2(width, 0.0f), ImGuiChildFlags_Border);

    if (ImGui::CollapsingHeader("Camera (Posicao, Visada & Janela)", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawCameraSection();
    }
    if (ImGui::CollapsingHeader("Projecoes, Zoom & Pontos de Fuga", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawProjectionSection();
    }
    if (ImGui::CollapsingHeader("Fontes Luminosas", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawLightsSection();
    }

    ImGui::EndChild();
}

void GuiApp::drawCameraSection() {
    ImGui::TextDisabled("Posicao (Eye)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Eye", m_eyeInput, "%.3f");

    ImGui::TextDisabled("Direcionamento (At point)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##At", m_atInput, "%.3f");

    ImGui::TextDisabled("Orientacao (Up point)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Up", m_upInput, "%.3f");

    if (primaryButton("Aplicar Posicao e Visada")) {
        applyCameraLookAtFromInputs();
    }

    sectionHeader("Janela & Distancia Focal");
    ImGui::TextDisabled("Distancia focal (d)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat("##Focal", &m_focalInput, 0.1f, 0.5f, "%.3f");

    if (ImGui::BeginTable("WindowLimits", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("xmin / xmax");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputFloat2("##WinX", &m_windowInput[0], "%.2f");

        ImGui::TableSetColumnIndex(1);
        ImGui::TextDisabled("ymin / ymax");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputFloat2("##WinY", &m_windowInput[2], "%.2f");
        ImGui::EndTable();
    }

    if (ImGui::Button("Aplicar Janela de Visao", ImVec2(-FLT_MIN, 0.0f))) {
        applyCameraWindowFromInputs();
    }
}

void GuiApp::drawProjectionSection() {
    ImGui::TextDisabled("Campo de Visao (Zoom)");
    if (ImGui::BeginTable("ZoomGrid", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Zoom Out (+ FOV)", ImVec2(-FLT_MIN, 0.0f))) {
            m_camera.zoom(0.8);
            syncCameraInputsFromCamera();
            markSceneDirty(false);
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("Zoom In (- FOV)", ImVec2(-FLT_MIN, 0.0f))) {
            m_camera.zoom(1.25);
            syncCameraInputsFromCamera();
            markSceneDirty(false);
        }
        ImGui::EndTable();
    }

    sectionHeader("Tipo de Projecao");
    if (ImGui::BeginTable("ProjTypeGrid", 3, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (selectableSegmentButton("Perspectiva", m_projectionIdx == 0)) {
            m_projectionIdx = 0;
            m_camera.setProjection(ProjectionType::Perspective);
            markSceneDirty(false);
        }
        ImGui::TableSetColumnIndex(1);
        if (selectableSegmentButton("Ortografica", m_projectionIdx == 1)) {
            m_projectionIdx = 1;
            m_camera.setProjection(ProjectionType::Orthographic);
            markSceneDirty(false);
        }
        ImGui::TableSetColumnIndex(2);
        if (selectableSegmentButton("Obliqua", m_projectionIdx == 2)) {
            m_projectionIdx = 2;
            m_camera.setProjection(ProjectionType::Oblique);
            markSceneDirty(false);
        }
        ImGui::EndTable();
    }

    if (m_projectionIdx == 2) {
        bool changedOblique = false;
        ImGui::SetNextItemWidth(-95.0f);
        changedOblique |= ImGui::SliderFloat("Fator L", &m_obliqueScaleL, 0.0f, 1.5f, "%.2f");
        ImGui::SetNextItemWidth(-95.0f);
        changedOblique |= ImGui::SliderFloat("Angulo (deg)", &m_obliqueAngleDeg, 0.0f, 360.0f, "%.1f");

        if (ImGui::BeginTable("ObliquePresets", 2, ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (selectableSegmentButton("Cavalier (L=1.0)", std::abs(m_obliqueScaleL - 1.0f) < 0.02f)) {
                m_obliqueScaleL = 1.0f;
                changedOblique  = true;
            }
            ImGui::TableSetColumnIndex(1);
            if (selectableSegmentButton("Cabinet (L=0.5)", std::abs(m_obliqueScaleL - 0.5f) < 0.02f)) {
                m_obliqueScaleL = 0.5f;
                changedOblique  = true;
            }
            ImGui::EndTable();
        }
        if (changedOblique) {
            m_camera.setObliqueParams(m_obliqueScaleL, degToRad(m_obliqueAngleDeg));
            markSceneDirty(false);
        }
    }

    sectionHeader("Pontos de Fuga & Vistas Calibradas");
    if (ImGui::BeginTable("VanishingGrid", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Perspectiva Padrao", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::DefaultPerspective);
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("1 Ponto de Fuga", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::OnePointPerspective);
        }

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("2 Pontos de Fuga", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::TwoPointPerspective);
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("3+ Pontos de Fuga", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::ThreePointPerspective);
        }
        ImGui::EndTable();
    }

    if (ImGui::BeginTable("ParallelGrid", 3, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Ortografica", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::Orthographic);
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("Cavalier", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::ObliqueCavalier);
        }
        ImGui::TableSetColumnIndex(2);
        if (ImGui::Button("Cabinet", ImVec2(-FLT_MIN, 0.0f))) {
            applyPreset(CameraPresetId::ObliqueCabinet);
        }
        ImGui::EndTable();
    }

    if (ImGui::TreeNode("Navegacao Interativa (Teclado / Mouse)")) {
        ImGui::TextWrapped("W/S: frente/tras | A/D: esq/dir | Q/E: baixo/cima | Setas ou Botao Dir: girar | Z/X: roll");
        ImGui::SetNextItemWidth(-105.0f);
        ImGui::SliderFloat("Vel. Mov.", &m_navMoveSpeed, 0.5f, 15.0f, "%.1f");
        ImGui::SetNextItemWidth(-105.0f);
        ImGui::SliderFloat("Vel. Rot.", &m_navRotSpeedDeg, 10.0f, 120.0f, "%.0f deg/s");
        ImGui::TreePop();
    }
}

void GuiApp::drawLightsSection() {
    float amb[3] = {
        static_cast<float>(m_scene.ambientLight().r),
        static_cast<float>(m_scene.ambientLight().g),
        static_cast<float>(m_scene.ambientLight().b)
    };
    ImGui::TextDisabled("Luz Ambiente");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::ColorEdit3("##LuzAmbiente", amb)) {
        m_scene.setAmbientLight(Color(amb[0], amb[1], amb[2]));
        markSceneDirty(true);
    }

    float bg[3] = {
        static_cast<float>(m_scene.backgroundColor().r),
        static_cast<float>(m_scene.backgroundColor().g),
        static_cast<float>(m_scene.backgroundColor().b)
    };
    ImGui::TextDisabled("Cor de Fundo");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::ColorEdit3("##CorFundo", bg)) {
        m_scene.setBackgroundColor(Color(bg[0], bg[1], bg[2]));
        markSceneDirty(true);
    }

    const auto& lights = m_scene.lights();
    for (std::size_t i = 0; i < lights.size(); ++i) {
        Light* light = lights[i].get();
        if (light == nullptr) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        const std::string header = light->name() + " (" + light->typeName() + ")";
        if (ImGui::TreeNodeEx(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            bool enabled = light->enabled();
            if (ImGui::Checkbox("Ativa", &enabled)) {
                light->setEnabled(enabled);
                markSceneDirty(false);
            }

            if (auto* pt = dynamic_cast<PointLight*>(light)) {
                float col[3] = {
                    static_cast<float>(pt->intensity().r),
                    static_cast<float>(pt->intensity().g),
                    static_cast<float>(pt->intensity().b)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    pt->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(pt->position().x),
                    static_cast<float>(pt->position().y),
                    static_cast<float>(pt->position().z)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::DragFloat3("Posicao", pos, 0.1f)) {
                    pt->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
            } else if (auto* sp = dynamic_cast<SpotLight*>(light)) {
                float col[3] = {
                    static_cast<float>(sp->intensity().r),
                    static_cast<float>(sp->intensity().g),
                    static_cast<float>(sp->intensity().b)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    sp->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(sp->position().x),
                    static_cast<float>(sp->position().y),
                    static_cast<float>(sp->position().z)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::DragFloat3("Posicao", pos, 0.1f)) {
                    sp->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(sp->direction().x),
                    static_cast<float>(sp->direction().y),
                    static_cast<float>(sp->direction().z)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::DragFloat3("Direcao", dir, 0.05f)) {
                    sp->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    const Point3 syncTgt = sp->position() + sp->direction() * 5.0;
                    m_spotTargets[i]     = {
                        static_cast<float>(syncTgt.x),
                        static_cast<float>(syncTgt.y),
                        static_cast<float>(syncTgt.z)
                    };
                    markSceneDirty(true);
                }

                const Point3 defaultTgt = sp->position() + sp->direction() * 5.0;
                auto [tgtIt, inserted]  = m_spotTargets.try_emplace(
                    i,
                    std::array<float, 3>{
                        static_cast<float>(defaultTgt.x),
                        static_cast<float>(defaultTgt.y),
                        static_cast<float>(defaultTgt.z)
                    }
                );
                (void)inserted;
                auto& target = tgtIt->second;
                ImGui::SetNextItemWidth(-90.0f);
                ImGui::InputFloat3("Alvo", target.data(), "%.2f");

                if (ImGui::BeginTable("SpotTargetBtns", 2, ImGuiTableFlags_SizingStretchSame)) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    if (ImGui::Button("Apontar Alvo", ImVec2(-FLT_MIN, 0.0f))) {
                        sp->setTarget(Point3(target[0], target[1], target[2]));
                        markSceneDirty(false);
                    }
                    ImGui::TableSetColumnIndex(1);
                    ImGui::BeginDisabled(!m_lastPick.hit);
                    if (ImGui::Button("Apontar Pick", ImVec2(-FLT_MIN, 0.0f))) {
                        const Point3 p = m_lastPick.record.point;
                        target[0]      = static_cast<float>(p.x);
                        target[1]      = static_cast<float>(p.y);
                        target[2]      = static_cast<float>(p.z);
                        sp->setTarget(p);
                        markSceneDirty(false);
                    }
                    ImGui::EndDisabled();
                    ImGui::EndTable();
                }

                float outerDeg = static_cast<float>(radToDeg(sp->outerCutoffRadians()));
                float innerDeg = static_cast<float>(radToDeg(sp->innerCutoffRadians()));
                bool angleChanged = false;
                ImGui::SetNextItemWidth(-90.0f);
                angleChanged |= ImGui::SliderFloat("Inner (deg)", &innerDeg, 1.0f, 80.0f, "%.1f");
                ImGui::SetNextItemWidth(-90.0f);
                angleChanged |= ImGui::SliderFloat("Outer (deg)", &outerDeg, 1.0f, 89.0f, "%.1f");
                if (angleChanged) {
                    if (outerDeg < innerDeg) {
                        outerDeg = innerDeg;
                    }
                    sp->setCutoffAnglesDegrees(outerDeg, innerDeg);
                    markSceneDirty(true);
                }
            } else if (auto* dl = dynamic_cast<DirectionalLight*>(light)) {
                float col[3] = {
                    static_cast<float>(dl->intensity().r),
                    static_cast<float>(dl->intensity().g),
                    static_cast<float>(dl->intensity().b)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    dl->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(dl->direction().x),
                    static_cast<float>(dl->direction().y),
                    static_cast<float>(dl->direction().z)
                };
                ImGui::SetNextItemWidth(-90.0f);
                if (ImGui::DragFloat3("Direcao", dir, 0.05f)) {
                    dl->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    markSceneDirty(true);
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

void GuiApp::drawCenterViewportPanel(float width) {
    ImGui::BeginChild("CenterViewportPanel", ImVec2(width, 0.0f), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    const float footerHeight = m_statusMessage.empty() ? 32.0f : 54.0f;
    const ImVec2 fullAvail   = ImGui::GetContentRegionAvail();
    const ImVec2 imageAvail(fullAvail.x, std::max(60.0f, fullAvail.y - footerHeight));

    if (m_texWidth > 0 && m_texHeight > 0 && imageAvail.x > 1.0f && imageAvail.y > 1.0f) {
        const float imgAspect   = static_cast<float>(m_texWidth) / static_cast<float>(m_texHeight);
        const float availAspect = imageAvail.x / imageAvail.y;

        ImVec2 drawSize = imageAvail;
        if (availAspect > imgAspect) {
            drawSize.x = imageAvail.y * imgAspect;
        } else {
            drawSize.y = imageAvail.x / imgAspect;
        }

        const ImVec2 cursorStart = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(
            cursorStart.x + 0.5f * (imageAvail.x - drawSize.x),
            cursorStart.y + 0.5f * (imageAvail.y - drawSize.y)
        ));

        ImGui::Image(toImTextureId(m_glTexture), drawSize);

        const ImVec2 imgMin = ImGui::GetItemRectMin();
        const ImVec2 imgMax = ImGui::GetItemRectMax();
        const float  imgW   = std::max(1.0f, imgMax.x - imgMin.x);
        const float  imgH   = std::max(1.0f, imgMax.y - imgMin.y);

        const bool hovered = ImGui::IsItemHovered();
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImVec2 mouse = ImGui::GetMousePos();
            const double normX = clamp((mouse.x - imgMin.x) / imgW, 0.0, 0.999999);
            const double normY = clamp((mouse.y - imgMin.y) / imgH, 0.0, 0.999999);

            const int px = static_cast<int>(normX * static_cast<double>(m_targetWidth));
            const int py = static_cast<int>(normY * static_cast<double>(m_targetHeight));

            m_lastPick     = Picker::pick(px, py, m_targetWidth, m_targetHeight, m_camera, m_scene);
            m_lastPickPx   = px;
            m_lastPickPy   = py;
            m_lastPickRefW = m_targetWidth;
            m_lastPickRefH = m_targetHeight;

            if (m_lastPick.hit && m_lastPick.record.rootObject != nullptr) {
                const auto& objs = m_scene.objects();
                for (int i = 0; i < static_cast<int>(objs.size()); ++i) {
                    if (objs[static_cast<std::size_t>(i)].get() == m_lastPick.record.rootObject) {
                        m_selectedObjectIndex = i;
                        break;
                    }
                }
                syncObjectInputsFromSelection();
            }
        }

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = false;
        }
        if (m_isDraggingCamera) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            if (std::abs(delta.x) > 0.0f || std::abs(delta.y) > 0.0f) {
                m_camera.yaw(-static_cast<double>(delta.x) * 0.005);
                m_camera.pitch(-static_cast<double>(delta.y) * 0.005);
                syncCameraInputsFromCamera();
                markSceneDirty(true);
            }
        }

        if (m_lastPick.hit && m_lastPickRefW > 0 && m_lastPickRefH > 0) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->PushClipRect(imgMin, imgMax, true);
            const float cx = imgMin.x + ((static_cast<float>(m_lastPickPx) + 0.5f) / static_cast<float>(m_lastPickRefW)) * imgW;
            const float cy = imgMin.y + ((static_cast<float>(m_lastPickPy) + 0.5f) / static_cast<float>(m_lastPickRefH)) * imgH;
            const ImU32 markerCol = IM_COL32(255, 225, 65, 235);
            dl->AddCircle(ImVec2(cx, cy), 8.0f, markerCol, 16, 2.0f);
            dl->AddLine(ImVec2(cx - 12.0f, cy), ImVec2(cx + 12.0f, cy), markerCol, 1.5f);
            dl->AddLine(ImVec2(cx, cy - 12.0f), ImVec2(cx, cy + 12.0f), markerCol, 1.5f);
            dl->PopClipRect();
        }

        ImGui::SetCursorPos(ImVec2(cursorStart.x, cursorStart.y + imageAvail.y + 4.0f));
    }

    ImGui::Separator();
    ImGui::TextDisabled("Resolucao: %dx%d px  |  Projecao: %s  |  Clique Esq: Pick  |  Botao Dir + WASD/QE: Camera",
                        m_targetWidth,
                        m_targetHeight,
                        projectionLabel(m_camera.projection()));

    if (!m_statusMessage.empty()) {
        const ImVec4 col = m_statusIsError ? ImVec4(1.0f, 0.42f, 0.35f, 1.0f) : ImVec4(0.32f, 0.86f, 0.78f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, col);
        ImGui::TextWrapped("%s", m_statusMessage.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::EndChild();
}

void GuiApp::drawRightPickAndObjectPanel(float width) {
    ImGui::BeginChild("RightPanel", ImVec2(width, 0.0f), ImGuiChildFlags_Border);

    if (ImGui::CollapsingHeader("Funcao de Pick", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawPickSection();
    }
    if (ImGui::CollapsingHeader("Objeto, Material & Textura", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawObjectMaterialSection();
    }
    if (ImGui::CollapsingHeader("Transformacoes Geometricas", ImGuiTreeNodeFlags_DefaultOpen)) {
        drawTransformsSection();
    }

    ImGui::EndChild();
}

void GuiApp::drawPickSection() {
    if (m_lastPick.hit) {
        const HitRecord& rec = m_lastPick.record;
        ImGui::BeginChild("PickCard", ImVec2(0.0f, 122.0f), ImGuiChildFlags_Border);
        ImGui::Text("Pixel: (%d, %d) em %dx%d", m_lastPickPx, m_lastPickPy, m_lastPickRefW, m_lastPickRefH);
        ImGui::Text("Objeto: %s", rec.rootObject ? rec.rootObject->name().c_str() : "<null>");
        ImGui::Text("Primitiva: %s (%s)",
                    rec.object ? rec.object->name().c_str() : "<null>",
                    rec.object ? rec.object->typeName() : "<null>");
        ImGui::Text("Material: %s", rec.material ? rec.material->name.c_str() : "<null>");
        ImGui::Text("Ponto (x,y,z): (%.3f, %.3f, %.3f)", rec.point.x, rec.point.y, rec.point.z);
        ImGui::Text("Normal: (%.3f, %.3f, %.3f) | UV: (%.2f, %.2f)",
                    rec.normal.x, rec.normal.y, rec.normal.z, rec.u, rec.v);
        ImGui::EndChild();
    } else {
        ImGui::TextDisabled("Clique em um objeto na imagem para inspecionar.");
    }
}

void GuiApp::drawObjectMaterialSection() {
    const auto& objs = m_scene.objects();
    if (objs.empty()) {
        ImGui::TextDisabled("Cena sem objetos.");
        return;
    }

    const std::string previewLabel = (m_selectedObjectIndex >= 0 && m_selectedObjectIndex < static_cast<int>(objs.size()))
        ? objs[static_cast<std::size_t>(m_selectedObjectIndex)]->name()
        : "<Selecione>";

    ImGui::TextDisabled("Objeto Ativo");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##ObjetoAtivo", previewLabel.c_str())) {
        for (int i = 0; i < static_cast<int>(objs.size()); ++i) {
            const bool isSelected = (i == m_selectedObjectIndex);
            if (ImGui::Selectable(objs[static_cast<std::size_t>(i)]->name().c_str(), isSelected)) {
                m_selectedObjectIndex = i;
                syncObjectInputsFromSelection();
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    Object3D* obj = findSelectedRootObject();
    if (obj == nullptr) {
        return;
    }

    const AABB bounds = obj->worldBounds();
    ImGui::TextDisabled("Limites (1o Octante): (%.2f, %.2f, %.2f) .. (%.2f, %.2f, %.2f)",
                        bounds.min.x, bounds.min.y, bounds.min.z,
                        bounds.max.x, bounds.max.y, bounds.max.z);

    Object3D* matTarget = findEditableMaterialTarget(obj);
    if (matTarget != nullptr && matTarget->material() != nullptr) {
        sectionHeader("Propriedades do Material");
        bool matChanged = false;
        ImGui::SetNextItemWidth(-105.0f);
        matChanged |= ImGui::ColorEdit3("Ka (Ambiente)", m_matKa);
        ImGui::SetNextItemWidth(-105.0f);
        matChanged |= ImGui::ColorEdit3("Kd (Difusa)", m_matKd);
        ImGui::SetNextItemWidth(-105.0f);
        matChanged |= ImGui::ColorEdit3("Ks (Especular)", m_matKs);
        ImGui::SetNextItemWidth(-105.0f);
        matChanged |= ImGui::SliderFloat("Shininess (m)", &m_matShininess, 1.0f, 200.0f, "%.1f");

        const auto baseIt         = m_baseMaterials.find(matTarget->id());
        const bool hasOriginalTex = (baseIt != m_baseMaterials.end() && baseIt->second->diffuseTexture != nullptr);
        if (hasOriginalTex) {
            matChanged |= ImGui::Checkbox("Aplicar Textura", &m_matUseTexture);
        }

        if (matChanged) {
            auto edited       = std::make_shared<Material>(*matTarget->material());
            edited->ka        = Color(m_matKa[0], m_matKa[1], m_matKa[2]);
            edited->kd        = Color(m_matKd[0], m_matKd[1], m_matKd[2]);
            edited->ks        = Color(m_matKs[0], m_matKs[1], m_matKs[2]);
            edited->shininess = static_cast<double>(m_matShininess);
            if (hasOriginalTex) {
                edited->diffuseTexture = m_matUseTexture ? baseIt->second->diffuseTexture : nullptr;
            }
            matTarget->setMaterial(edited);
            markSceneDirty(true);
        }
    }
}

void GuiApp::drawTransformsSection() {
    Object3D* obj = findSelectedRootObject();
    if (obj == nullptr) {
        return;
    }

    const AABB bounds   = obj->worldBounds();
    const Point3 center = aabbCenter(bounds);

    auto applyTransformOp = [&](const std::function<Transform()>& buildNext) {
        try {
            obj->setTransform(buildNext());
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            m_statusMessage.clear();
            m_statusIsError = false;
            markSceneDirty(false);
        } catch (const std::exception& e) {
            m_statusMessage = std::string("Transform indisponivel: ") + e.what();
            m_statusIsError = true;
        }
    };

    ImGui::TextDisabled("Pivo de Referencia (x, y, z)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputFloat3("##Pivo", m_pivotPos, "%.3f")) {
        m_autoSyncPivotToCenter = false;
    }
    ImGui::Checkbox("Centralizar pivo no objeto", &m_autoSyncPivotToCenter);

    auto setPivotPoint = [&](const Point3& pt, bool autoSync) {
        m_pivotPos[0]           = static_cast<float>(pt.x);
        m_pivotPos[1]           = static_cast<float>(pt.y);
        m_pivotPos[2]           = static_cast<float>(pt.z);
        m_autoSyncPivotToCenter = autoSync;
    };

    if (ImGui::BeginTable("PivotPresets", 3, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Centro", ImVec2(-FLT_MIN, 0.0f))) {
            setPivotPoint(center, true);
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("Base (minY)", ImVec2(-FLT_MIN, 0.0f))) {
            setPivotPoint(Point3(center.x, bounds.min.y, center.z), false);
        }
        ImGui::TableSetColumnIndex(2);
        ImGui::BeginDisabled(!m_lastPick.hit);
        if (ImGui::Button("Ponto Pick", ImVec2(-FLT_MIN, 0.0f))) {
            setPivotPoint(m_lastPick.record.point, false);
        }
        ImGui::EndDisabled();
        ImGui::EndTable();
    }

    const Point3 pivot(m_pivotPos[0], m_pivotPos[1], m_pivotPos[2]);

    sectionHeader("Translacao");
    ImGui::TextDisabled("Deslocamento (dx, dy, dz)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Delta", m_deltaTranslate, "%.2f");
    if (primaryButton("Aplicar Translacao")) {
        applyTransformOp([&]() {
            return Transform::translate(m_deltaTranslate[0], m_deltaTranslate[1], m_deltaTranslate[2]) * obj->transform();
        });
    }

    ImGui::TextDisabled("Mover Centro para Coordenada (x, y, z)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##CentroAlvo", m_targetPos, "%.2f");
    if (ImGui::Button("Mover para Coordenada", ImVec2(-FLT_MIN, 0.0f))) {
        applyTransformOp([&]() {
            const double dx = static_cast<double>(m_targetPos[0]) - center.x;
            const double dy = static_cast<double>(m_targetPos[1]) - center.y;
            const double dz = static_cast<double>(m_targetPos[2]) - center.z;
            return Transform::translate(dx, dy, dz) * obj->transform();
        });
    }

    sectionHeader("Rotacao (Eixos X, Y, Z)");
    ImGui::TextDisabled("Angulos em graus (rx, ry, rz)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##RotXYZ", m_rotDegrees, "%.1f");
    if (primaryButton("Aplicar Rotacao X / Y / Z")) {
        applyTransformOp([&]() {
            const Transform rx = Transform::rotateX(degToRad(m_rotDegrees[0]));
            const Transform ry = Transform::rotateY(degToRad(m_rotDegrees[1]));
            const Transform rz = Transform::rotateZ(degToRad(m_rotDegrees[2]));
            const Transform r  = rz * ry * rx;
            return Transform::translate(pivot.x, pivot.y, pivot.z) *
                   r *
                   Transform::translate(-pivot.x, -pivot.y, -pivot.z) *
                   obj->transform();
        });
    }

    sectionHeader("Rotacao em Eixo Arbitrario (Quaternios)");
    ImGui::TextDisabled("Ponto P0 do Eixo");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##EixoP0", m_arbOrigin, "%.2f");
    ImGui::TextDisabled("Direcao do Eixo");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##EixoDir", m_arbDir, "%.2f");
    ImGui::SetNextItemWidth(-105.0f);
    ImGui::InputFloat("Angulo (deg)", &m_arbAngleDeg, 5.0f, 15.0f, "%.1f");

    if (ImGui::BeginTable("ArbRotGrid", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Usar Pivo##Arb", ImVec2(-FLT_MIN, 0.0f))) {
            m_arbOrigin[0] = m_pivotPos[0];
            m_arbOrigin[1] = m_pivotPos[1];
            m_arbOrigin[2] = m_pivotPos[2];
        }
        ImGui::TableSetColumnIndex(1);
        if (primaryButton("Rotacionar Eixo")) {
            applyTransformOp([&]() {
                return Transform::rotateArbitraryAxis(
                    Point3(m_arbOrigin[0], m_arbOrigin[1], m_arbOrigin[2]),
                    Vec3(m_arbDir[0], m_arbDir[1], m_arbDir[2]),
                    degToRad(m_arbAngleDeg)
                ) * obj->transform();
            });
        }
        ImGui::EndTable();
    }

    sectionHeader("Escala");
    ImGui::TextDisabled("Fatores (sx, sy, sz)");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Escala", m_scaleVec, "%.2f");
    if (primaryButton("Aplicar Escala")) {
        applyTransformOp([&]() {
            return Transform::scaleAround(pivot, m_scaleVec[0], m_scaleVec[1], m_scaleVec[2]) * obj->transform();
        });
    }

    sectionHeader("Cisalhamento");
    ImGui::TextDisabled("XY / XZ / YX");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Shear1", &m_shearParams[0], "%.2f");
    ImGui::TextDisabled("YZ / ZX / ZY");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##Shear2", &m_shearParams[3], "%.2f");
    if (ImGui::Button("Aplicar Cisalhamento", ImVec2(-FLT_MIN, 0.0f))) {
        applyTransformOp([&]() {
            return Transform::shear(
                m_shearParams[0], m_shearParams[1],
                m_shearParams[2], m_shearParams[3],
                m_shearParams[4], m_shearParams[5],
                pivot
            ) * obj->transform();
        });
    }

    sectionHeader("Espelho em Plano Arbitrario");
    ImGui::TextDisabled("Ponto do Plano");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##PlanoP0", m_mirrorPoint, "%.2f");
    ImGui::TextDisabled("Normal do Plano");
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputFloat3("##PlanoN", m_mirrorNormal, "%.2f");

    if (ImGui::BeginTable("MirrorGrid", 2, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        if (ImGui::Button("Usar Pivo##Mirror", ImVec2(-FLT_MIN, 0.0f))) {
            m_mirrorPoint[0] = m_pivotPos[0];
            m_mirrorPoint[1] = m_pivotPos[1];
            m_mirrorPoint[2] = m_pivotPos[2];
        }
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Button("Aplicar Espelho", ImVec2(-FLT_MIN, 0.0f))) {
            applyTransformOp([&]() {
                return Transform::mirror(
                    Point3(m_mirrorPoint[0], m_mirrorPoint[1], m_mirrorPoint[2]),
                    Vec3(m_mirrorNormal[0], m_mirrorNormal[1], m_mirrorNormal[2])
                ) * obj->transform();
            });
        }
        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (ImGui::Button("Restaurar Transformacao Original", ImVec2(-FLT_MIN, 0.0f))) {
        const auto it = m_baseTransforms.find(obj->id());
        if (it != m_baseTransforms.end()) {
            obj->setTransform(it->second);
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            markSceneDirty(false);
        }
    }

    if (!m_firstOctantValid && !m_octantReport.empty()) {
        sectionHeader("Aviso: 1o Octante");
        ImGui::TextWrapped("%s", m_octantReport.c_str());
    }
}

} // namespace cg
