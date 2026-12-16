#include "cg/ui/GuiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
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
        glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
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

    m_window = glfwCreateWindow(1360, 820, "CG Ray Caster - Interface Interativa (Membro C)", nullptr, nullptr);
    if (m_window == nullptr) {
        std::cerr << "Falha ao criar janela GLFW.\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    glGenTextures(1, &m_glTexture);
    glBindTexture(GL_TEXTURE_2D, m_glTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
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

    if (kind == SceneKind::CalibrationBox) {
        m_scene = TestScenes::buildCalibrationBox(&m_camera);
    } else {
        m_scene = TestScenes::buildPrimitivesAndTexture(&m_camera);
    }

    for (const auto& obj : m_scene.objects()) {
        saveOriginalStateRecursive(obj);
    }

    m_lastPick            = PickResult{};
    m_lastPickPx          = -1;
    m_lastPickPy          = -1;
    m_selectedObjectIndex = m_scene.objects().empty() ? -1 : 0;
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
        cfg.samplesPerAxis  = 1;
        cfg.enableShadows   = m_enableShadows;
        m_isPreviewFrame    = true;
    } else {
        cfg.width          = m_targetWidth;
        cfg.height         = m_targetHeight;
        cfg.samplesPerAxis = m_targetSpp;
        cfg.enableShadows  = m_enableShadows;
        m_isPreviewFrame   = false;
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

    const float panelWidth = 430.0f;
    ImGui::BeginChild("LeftControlPanel", ImVec2(panelWidth, 0.0f), ImGuiChildFlags_Border);

    if (m_firstOctantValid) {
        ImGui::TextColored(ImVec4(0.25f, 0.9f, 0.35f, 1.0f), "[OK] 1o Octante (x, y, z > 0)");
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "[ALERTA] Violacao do 1o Octante!");
        if (ImGui::IsItemHovered() && !m_octantReport.empty()) {
            ImGui::SetTooltip("%s", m_octantReport.c_str());
        }
    }
    ImGui::SameLine();
    ImGui::Text("| Render: %lld ms (%s)", m_lastRenderMs, m_isPreviewFrame ? "preview" : "final");

    if (!m_statusMessage.empty()) {
        const ImVec4 col = m_statusIsError ? ImVec4(1.0f, 0.4f, 0.3f, 1.0f) : ImVec4(0.3f, 0.85f, 1.0f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, col);
        ImGui::TextWrapped("%s", m_statusMessage.c_str());
        ImGui::PopStyleColor();
    }

    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Cena")) {
            drawSceneAndRenderTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Camera")) {
            drawCameraTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Objeto / Pick")) {
            drawObjectAndPickTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Luzes")) {
            drawLightsTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    drawViewportPanel();

    ImGui::End();
}

void GuiApp::drawSceneAndRenderTab() {
    ImGui::SeparatorText("Cena de Teste");
    const char* sceneNames[] = {"Primitivas & Textura UV", "Caixa de Calibracao (Spot + Dir)"};
    int sceneIdx = static_cast<int>(m_sceneKind);
    if (ImGui::Combo("Cena Ativa", &sceneIdx, sceneNames, 2)) {
        loadScene(static_cast<SceneKind>(sceneIdx));
    }

    ImGui::SeparatorText("Resolucao e Qualidade");
    if (ImGui::Button("500x500")) { m_targetWidth = 500; m_targetHeight = 500; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("640x480")) { m_targetWidth = 640; m_targetHeight = 480; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("800x600")) { m_targetWidth = 800; m_targetHeight = 600; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("1000x800")) { m_targetWidth = 1000; m_targetHeight = 800; markSceneDirty(false); }

    bool ssaa2x = (m_targetSpp >= 2);
    if (ImGui::Checkbox("SSAA 2x2 (Alta Qualidade)", &ssaa2x)) {
        m_targetSpp = ssaa2x ? 2 : 1;
        markSceneDirty(false);
    }
    if (ImGui::Checkbox("Sombras (Shadow Rays)", &m_enableShadows)) {
        markSceneDirty(false);
    }

    if (ImGui::Button("Forcar Re-render Completo")) {
        markSceneDirty(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Exportar PPM")) {
        const std::string outFile = "output/gui_export.ppm";
        if (ImageWriter::savePPM(outFile, m_lastBuffer, true)) {
            m_statusMessage = "Imagem exportada em: " + outFile;
            m_statusIsError = false;
        } else {
            m_statusMessage = "Falha ao exportar: " + outFile;
            m_statusIsError = true;
        }
    }

    if (!m_firstOctantValid && !m_octantReport.empty()) {
        ImGui::SeparatorText("Detalhes da Violacao do 1o Octante");
        ImGui::TextWrapped("%s", m_octantReport.c_str());
    }
}

void GuiApp::drawCameraTab() {
    ImGui::SeparatorText("Parametros LookAt (Item 2.1)");
    ImGui::InputFloat3("Eye", m_eyeInput, "%.3f");
    ImGui::InputFloat3("At", m_atInput, "%.3f");
    ImGui::InputFloat3("Up point", m_upInput, "%.3f");
    if (ImGui::Button("Aplicar LookAt")) {
        applyCameraLookAtFromInputs();
    }

    ImGui::SeparatorText("Janela e Zoom (Itens 2.2 e 3.1.1)");
    ImGui::InputFloat("Distancia focal (d)", &m_focalInput, 0.1f, 0.5f, "%.3f");
    ImGui::InputFloat2("xmin / xmax", &m_windowInput[0], "%.3f");
    ImGui::InputFloat2("ymin / ymax", &m_windowInput[2], "%.3f");
    if (ImGui::Button("Aplicar Janela")) {
        applyCameraWindowFromInputs();
    }
    ImGui::SameLine();
    if (ImGui::Button("Zoom In (1.25x)")) {
        m_camera.zoom(1.25);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Zoom Out (0.8x)")) {
        m_camera.zoom(0.8);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }

    ImGui::SeparatorText("Projecao (Itens 3.1 - 3.3)");
    const char* projNames[] = {"Perspectiva", "Ortografica (+0.5)", "Obliqua (+0.5)"};
    if (ImGui::Combo("Tipo de Projecao", &m_projectionIdx, projNames, 3)) {
        switch (m_projectionIdx) {
            case 0: m_camera.setProjection(ProjectionType::Perspective); break;
            case 1: m_camera.setProjection(ProjectionType::Orthographic); break;
            case 2: m_camera.setProjection(ProjectionType::Oblique); break;
        }
        markSceneDirty(false);
    }

    if (m_projectionIdx == 2) {
        bool changedOblique = false;
        changedOblique |= ImGui::SliderFloat("Fator L", &m_obliqueScaleL, 0.0f, 1.5f, "%.2f");
        changedOblique |= ImGui::SliderFloat("Angulo (graus)", &m_obliqueAngleDeg, 0.0f, 360.0f, "%.1f");
        if (ImGui::Button("Cavalier (L=1.0)")) {
            m_obliqueScaleL = 1.0f;
            changedOblique  = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cabinet (L=0.5)")) {
            m_obliqueScaleL = 0.5f;
            changedOblique  = true;
        }
        if (changedOblique) {
            m_camera.setObliqueParams(m_obliqueScaleL, degToRad(m_obliqueAngleDeg));
            markSceneDirty(false);
        }
    }

    ImGui::SeparatorText("Presets (Pontos de Fuga & Projecoes)");
    if (ImGui::Button("Padrao")) { applyPreset(CameraPresetId::DefaultPerspective); }
    ImGui::SameLine();
    if (ImGui::Button("1 Ponto Fuga")) { applyPreset(CameraPresetId::OnePointPerspective); }
    ImGui::SameLine();
    if (ImGui::Button("2 Pontos Fuga")) { applyPreset(CameraPresetId::TwoPointPerspective); }

    if (ImGui::Button("3+ Pontos Fuga")) { applyPreset(CameraPresetId::ThreePointPerspective); }
    ImGui::SameLine();
    if (ImGui::Button("Ortografica")) { applyPreset(CameraPresetId::Orthographic); }
    ImGui::SameLine();
    if (ImGui::Button("Cavalier")) { applyPreset(CameraPresetId::ObliqueCavalier); }
    if (ImGui::Button("Cabinet")) { applyPreset(CameraPresetId::ObliqueCabinet); }

    ImGui::SeparatorText("Navegacao 6-DOF (Teclado / Mouse Direito)");
    ImGui::TextWrapped("W/S: frente/tras | A/D: esq/dir | Q/E: baixo/cima | Setas ou Botao Direito: girar | Z/X: roll");
    ImGui::SliderFloat("Vel. Movimento", &m_navMoveSpeed, 0.5f, 15.0f, "%.1f");
    ImGui::SliderFloat("Vel. Rotacao (deg/s)", &m_navRotSpeedDeg, 10.0f, 120.0f, "%.0f");
}

void GuiApp::drawObjectAndPickTab() {
    ImGui::SeparatorText("Ultimo Pick (Clique na Imagem)");
    if (m_lastPick.hit) {
        const HitRecord& rec = m_lastPick.record;
        ImGui::Text("Pixel: (%d, %d) em %dx%d", m_lastPickPx, m_lastPickPy, m_lastPickRefW, m_lastPickRefH);
        ImGui::Text("rootObject: %s (id=%u)",
                    rec.rootObject ? rec.rootObject->name().c_str() : "<null>",
                    rec.rootObject ? rec.rootObject->id() : 0);
        ImGui::Text("object: %s (%s)",
                    rec.object ? rec.object->name().c_str() : "<null>",
                    rec.object ? rec.object->typeName() : "<null>");
        ImGui::Text("material: %s", rec.material ? rec.material->name.c_str() : "<null>");
        ImGui::Text("Ponto (mundo): (%.3f, %.3f, %.3f)", rec.point.x, rec.point.y, rec.point.z);
        ImGui::Text("Normal: (%.3f, %.3f, %.3f) | t=%.3f", rec.normal.x, rec.normal.y, rec.normal.z, rec.t);
        ImGui::Text("UV: (%.3f, %.3f)", rec.u, rec.v);
    } else {
        ImGui::TextDisabled("Clique em um objeto no viewport para inspecionar.");
    }

    ImGui::SeparatorText("Objeto Selecionado");
    const auto& objs = m_scene.objects();
    if (objs.empty()) {
        ImGui::TextDisabled("Cena sem objetos.");
        return;
    }

    const std::string previewLabel = (m_selectedObjectIndex >= 0 && m_selectedObjectIndex < static_cast<int>(objs.size()))
        ? objs[static_cast<std::size_t>(m_selectedObjectIndex)]->name()
        : "<Selecione>";

    if (ImGui::BeginCombo("Objeto", previewLabel.c_str())) {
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

    const AABB bounds   = obj->worldBounds();
    const Point3 center = aabbCenter(bounds);
    ImGui::Text("AABB Min: (%.2f, %.2f, %.2f)", bounds.min.x, bounds.min.y, bounds.min.z);
    ImGui::Text("AABB Max: (%.2f, %.2f, %.2f)", bounds.max.x, bounds.max.y, bounds.max.z);
    ImGui::Text("Centro Atual: (%.2f, %.2f, %.2f)", center.x, center.y, center.z);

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

    ImGui::SeparatorText("Transformacoes ao Vivo (Itens 1.4.1 - 1.4.5)");
    ImGui::Checkbox("Aplicar rotacao/escala/shear em torno do centro", &m_transformAroundCenter);

    ImGui::InputFloat3("Centro Alvo (x,y,z)", m_targetPos, "%.2f");
    if (ImGui::Button("Mover para Coordenada")) {
        applyTransformOp([&]() {
            const double dx = static_cast<double>(m_targetPos[0]) - center.x;
            const double dy = static_cast<double>(m_targetPos[1]) - center.y;
            const double dz = static_cast<double>(m_targetPos[2]) - center.z;
            return Transform::translate(dx, dy, dz) * obj->transform();
        });
    }

    ImGui::InputFloat3("Delta (dx,dy,dz)", m_deltaTranslate, "%.2f");
    if (ImGui::Button("Aplicar Translacao")) {
        applyTransformOp([&]() {
            return Transform::translate(m_deltaTranslate[0], m_deltaTranslate[1], m_deltaTranslate[2]) * obj->transform();
        });
    }

    ImGui::InputFloat3("Rotacao X/Y/Z (deg)", m_rotDegrees, "%.1f");
    if (ImGui::Button("Aplicar Rotacao X/Y/Z")) {
        applyTransformOp([&]() {
            const Transform rx = Transform::rotateX(degToRad(m_rotDegrees[0]));
            const Transform ry = Transform::rotateY(degToRad(m_rotDegrees[1]));
            const Transform rz = Transform::rotateZ(degToRad(m_rotDegrees[2]));
            const Transform r  = rz * ry * rx;
            if (!m_transformAroundCenter) {
                return r * obj->transform();
            }
            return Transform::translate(center.x, center.y, center.z) *
                   r *
                   Transform::translate(-center.x, -center.y, -center.z) *
                   obj->transform();
        });
    }

    if (ImGui::TreeNode("Eixo Arbitrario / Escala / Shear / Espelho")) {
        ImGui::InputFloat3("Eixo P0", m_arbOrigin, "%.2f");
        ImGui::InputFloat3("Eixo Dir", m_arbDir, "%.2f");
        ImGui::InputFloat("Angulo (deg)", &m_arbAngleDeg, 5.0f, 15.0f, "%.1f");
        if (ImGui::Button("Rotacionar Eixo Arbitrario")) {
            applyTransformOp([&]() {
                return Transform::rotateArbitraryAxis(
                    Point3(m_arbOrigin[0], m_arbOrigin[1], m_arbOrigin[2]),
                    Vec3(m_arbDir[0], m_arbDir[1], m_arbDir[2]),
                    degToRad(m_arbAngleDeg)
                ) * obj->transform();
            });
        }

        ImGui::Separator();
        ImGui::InputFloat3("Escala (sx,sy,sz)", m_scaleVec, "%.2f");
        if (ImGui::Button("Aplicar Escala")) {
            applyTransformOp([&]() {
                if (m_transformAroundCenter) {
                    return Transform::scaleAround(center, m_scaleVec[0], m_scaleVec[1], m_scaleVec[2]) * obj->transform();
                }
                return Transform::scale(m_scaleVec[0], m_scaleVec[1], m_scaleVec[2]) * obj->transform();
            });
        }

        ImGui::Separator();
        ImGui::InputFloat3("Shear XY/XZ/YX", &m_shearParams[0], "%.2f");
        ImGui::InputFloat3("Shear YZ/ZX/ZY", &m_shearParams[3], "%.2f");
        if (ImGui::Button("Aplicar Cisalhamento (+0.5)")) {
            applyTransformOp([&]() {
                const Point3 pivot = m_transformAroundCenter ? center : Point3(0.0, 0.0, 0.0);
                return Transform::shear(
                    m_shearParams[0], m_shearParams[1],
                    m_shearParams[2], m_shearParams[3],
                    m_shearParams[4], m_shearParams[5],
                    pivot
                ) * obj->transform();
            });
        }

        ImGui::Separator();
        ImGui::InputFloat3("Plano P0", m_mirrorPoint, "%.2f");
        ImGui::InputFloat3("Plano Normal", m_mirrorNormal, "%.2f");
        if (ImGui::Button("Aplicar Espelho Arbitrario (+0.5)")) {
            applyTransformOp([&]() {
                return Transform::mirror(
                    Point3(m_mirrorPoint[0], m_mirrorPoint[1], m_mirrorPoint[2]),
                    Vec3(m_mirrorNormal[0], m_mirrorNormal[1], m_mirrorNormal[2])
                ) * obj->transform();
            });
        }
        ImGui::TreePop();
    }

    if (ImGui::Button("Resetar Transformacao")) {
        const auto it = m_baseTransforms.find(obj->id());
        if (it != m_baseTransforms.end()) {
            obj->setTransform(it->second);
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            markSceneDirty(false);
        }
    }

    ImGui::SeparatorText("Cor e Material ao Vivo");
    Object3D* matTarget = findEditableMaterialTarget(obj);
    if (matTarget != nullptr && matTarget->material() != nullptr) {
        bool matChanged = false;
        matChanged |= ImGui::ColorEdit3("Ka (Ambiente)", m_matKa);
        matChanged |= ImGui::ColorEdit3("Kd (Cor Difusa)", m_matKd);
        matChanged |= ImGui::ColorEdit3("Ks (Especular)", m_matKs);
        matChanged |= ImGui::SliderFloat("Shininess (m)", &m_matShininess, 1.0f, 200.0f, "%.1f");

        const auto baseIt = m_baseMaterials.find(matTarget->id());
        const bool hasOriginalTex = (baseIt != m_baseMaterials.end() && baseIt->second->diffuseTexture != nullptr);
        if (hasOriginalTex) {
            matChanged |= ImGui::Checkbox("Usar Textura Original", &m_matUseTexture);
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

void GuiApp::drawLightsTab() {
    ImGui::SeparatorText("Ambiente e Fundo");
    float amb[3] = {
        static_cast<float>(m_scene.ambientLight().r),
        static_cast<float>(m_scene.ambientLight().g),
        static_cast<float>(m_scene.ambientLight().b)
    };
    if (ImGui::ColorEdit3("Luz Ambiente", amb)) {
        m_scene.setAmbientLight(Color(amb[0], amb[1], amb[2]));
        markSceneDirty(true);
    }

    float bg[3] = {
        static_cast<float>(m_scene.backgroundColor().r),
        static_cast<float>(m_scene.backgroundColor().g),
        static_cast<float>(m_scene.backgroundColor().b)
    };
    if (ImGui::ColorEdit3("Cor de Fundo", bg)) {
        m_scene.setBackgroundColor(Color(bg[0], bg[1], bg[2]));
        markSceneDirty(true);
    }

    ImGui::SeparatorText("Fontes Luminosas");
    const auto& lights = m_scene.lights();
    for (std::size_t i = 0; i < lights.size(); ++i) {
        Light* light = lights[i].get();
        if (light == nullptr) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        const std::string header = light->name() + " [" + light->typeName() + "]";
        if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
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
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    pt->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(pt->position().x),
                    static_cast<float>(pt->position().y),
                    static_cast<float>(pt->position().z)
                };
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
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    sp->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(sp->position().x),
                    static_cast<float>(sp->position().y),
                    static_cast<float>(sp->position().z)
                };
                if (ImGui::DragFloat3("Posicao", pos, 0.1f)) {
                    sp->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(sp->direction().x),
                    static_cast<float>(sp->direction().y),
                    static_cast<float>(sp->direction().z)
                };
                if (ImGui::DragFloat3("Direcao", dir, 0.05f)) {
                    sp->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    markSceneDirty(true);
                }
                float outerDeg = static_cast<float>(radToDeg(sp->outerCutoffRadians()));
                float innerDeg = static_cast<float>(radToDeg(sp->innerCutoffRadians()));
                bool angleChanged = false;
                angleChanged |= ImGui::SliderFloat("Inner (deg)", &innerDeg, 1.0f, 80.0f, "%.1f");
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
                if (ImGui::ColorEdit3("Intensidade", col)) {
                    dl->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(dl->direction().x),
                    static_cast<float>(dl->direction().y),
                    static_cast<float>(dl->direction().z)
                };
                if (ImGui::DragFloat3("Direcao", dir, 0.05f)) {
                    dl->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    markSceneDirty(true);
                }
            }
        }
        ImGui::PopID();
    }
}

void GuiApp::drawViewportPanel() {
    ImGui::BeginChild("ViewportPanel", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Border);

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (m_texWidth > 0 && m_texHeight > 0 && avail.x > 1.0f && avail.y > 1.0f) {
        const float imgAspect   = static_cast<float>(m_texWidth) / static_cast<float>(m_texHeight);
        const float availAspect = avail.x / avail.y;

        ImVec2 drawSize = avail;
        if (availAspect > imgAspect) {
            drawSize.x = avail.y * imgAspect;
        } else {
            drawSize.y = avail.x / imgAspect;
        }

        const ImVec2 cursorStart = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(
            cursorStart.x + 0.5f * (avail.x - drawSize.x),
            cursorStart.y + 0.5f * (avail.y - drawSize.y)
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
            const float cx = imgMin.x + ((static_cast<float>(m_lastPickPx) + 0.5f) / static_cast<float>(m_lastPickRefW)) * imgW;
            const float cy = imgMin.y + ((static_cast<float>(m_lastPickPy) + 0.5f) / static_cast<float>(m_lastPickRefH)) * imgH;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImU32 markerCol = IM_COL32(255, 230, 50, 230);
            dl->AddCircle(ImVec2(cx, cy), 8.0f, markerCol, 16, 2.0f);
            dl->AddLine(ImVec2(cx - 12.0f, cy), ImVec2(cx + 12.0f, cy), markerCol, 1.5f);
            dl->AddLine(ImVec2(cx, cy - 12.0f), ImVec2(cx, cy + 12.0f), markerCol, 1.5f);
        }
    }

    ImGui::EndChild();
}

} // namespace cg
