#include "cg/ui/GuiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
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

// Projeta um ponto 3D do mundo para coordenadas 2D de tela do widget ImGui::Image
bool projectWorldToScreen(const Camera& cam,
                          const Point3& worldPt,
                          const ImVec2& imgMin,
                          float imgW,
                          float imgH,
                          ImVec2& outScreen) {
    const Vec3   v  = worldPt - cam.eye();
    const double xe = dot(v, cam.right());
    const double ye = dot(v, cam.up());
    const double ze = dot(v, cam.back()); // Câmera olha em -kc -> frente tem ze < 0

    double xc = xe;
    double yc = ye;

    if (cam.projection() == ProjectionType::Perspective) {
        if (ze >= -0.05) {
            return false; // Atrás do olho ou muito colado no plano do olho
        }
        xc = (xe * cam.focalDistance()) / (-ze);
        yc = (ye * cam.focalDistance()) / (-ze);
    } else if (cam.projection() == ProjectionType::Oblique) {
        const double depth = -ze;
        const double sx    = cam.obliqueScaleL() * std::cos(cam.obliqueAngleRad());
        const double sy    = cam.obliqueScaleL() * std::sin(cam.obliqueAngleRad());
        xc = xe - depth * sx;
        yc = ye - depth * sy;
    }

    const double u = (xc - cam.xmin()) / std::max(1e-9, cam.xmax() - cam.xmin());
    const double w = (cam.ymax() - yc) / std::max(1e-9, cam.ymax() - cam.ymin());

    outScreen = ImVec2(
        imgMin.x + static_cast<float>(u) * imgW,
        imgMin.y + static_cast<float>(w) * imgH
    );
    return true;
}

void drawArrow2D(ImDrawList* dl, const ImVec2& p0, const ImVec2& p1, ImU32 color, float thickness = 2.0f) {
    dl->AddLine(p0, p1, color, thickness);
    const float dx  = p1.x - p0.x;
    const float dy  = p1.y - p0.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 6.0f) {
        return;
    }
    const float ux = dx / len;
    const float uy = dy / len;
    const float px = -uy;
    const float py = ux;
    const float headLen = 8.0f;
    const float headWid = 4.2f;
    const ImVec2 h1(p1.x - ux * headLen + px * headWid, p1.y - uy * headLen + py * headWid);
    const ImVec2 h2(p1.x - ux * headLen - px * headWid, p1.y - uy * headLen - py * headWid);
    dl->AddTriangleFilled(p1, h1, h2, color);
}

// Busca recursivamente o ponteiro mutável de uma sub-peça folha dentro de um CompositeObject
Object3D* findMutableNodeRecursive(Object3D* current, const Object3D* targetPtr, Transform* outParentChain = nullptr) {
    if (current == nullptr) {
        return nullptr;
    }
    if (current == targetPtr) {
        return current;
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(current)) {
        for (const auto& child : comp->children()) {
            Transform subChain = Transform::identity();
            if (Object3D* found = findMutableNodeRecursive(child.get(), targetPtr, &subChain)) {
                if (outParentChain != nullptr) {
                    *outParentChain = current->transform() * subChain;
                }
                return found;
            }
        }
    }
    return nullptr;
}

const Material* findFirstAvailableMaterial(const Object3D* obj) {
    if (obj == nullptr) {
        return nullptr;
    }
    if (obj->material() != nullptr) {
        return obj->material().get();
    }
    if (const auto* comp = dynamic_cast<const CompositeObject*>(obj)) {
        for (const auto& child : comp->children()) {
            if (const Material* m = findFirstAvailableMaterial(child.get())) {
                return m;
            }
        }
    }
    return nullptr;
}

} // namespace

GuiApp::~GuiApp() {
    shutdown();
}

int GuiApp::run(int smokeTestFrames, const std::string& smokeOutPath) {
    if (!initWindowAndImGui()) {
        return 1;
    }

    loadScene(SceneId::BlockedStreetFinal);

    int frameCounter  = 0;
    auto prevFrameTime = std::chrono::steady_clock::now();

    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();

        const auto now  = std::chrono::steady_clock::now();
        const double dt = std::chrono::duration<double>(now - prevFrameTime).count();
        prevFrameTime   = now;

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

        ++frameCounter;
        if (smokeTestFrames > 0 && frameCounter >= smokeTestFrames) {
            if (!smokeOutPath.empty()) {
                ImageWriter::savePPM(smokeOutPath, m_lastBuffer, true);
            }
            break;
        }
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

    m_window = glfwCreateWindow(1440, 860, "CG Ray Caster Studio - Edicao Completa em Tempo Real", nullptr, nullptr);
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

void GuiApp::refreshAllCompositeBounds() {
    for (const auto& obj : m_scene.objects()) {
        if (auto* comp = dynamic_cast<CompositeObject*>(obj.get())) {
            comp->refreshBounds();
        }
    }
}

void GuiApp::applyMaterialRecursive(Object3D* target, const std::shared_ptr<const Material>& mat) {
    if (target == nullptr) {
        return;
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(target)) {
        for (const auto& child : comp->children()) {
            applyMaterialRecursive(child.get(), mat);
        }
    } else {
        target->setMaterial(mat);
    }
}

void GuiApp::restoreMaterialsRecursive(Object3D* target) {
    if (target == nullptr) {
        return;
    }
    const auto it = m_baseMaterials.find(target->id());
    if (it != m_baseMaterials.end()) {
        target->setMaterial(it->second);
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(target)) {
        for (const auto& child : comp->children()) {
            restoreMaterialsRecursive(child.get());
        }
    }
}

void GuiApp::loadScene(SceneId id) {
    m_sceneId = id;
    m_baseTransforms.clear();
    m_baseMaterials.clear();
    m_spotTargets.clear();

    m_scene              = FinalScene::build(id, &m_camera);
    m_sceneDefaultCamera = m_camera;

    for (const auto& obj : m_scene.objects()) {
        saveOriginalStateRecursive(obj);
    }

    // Inicializa alvos padrão das SpotLights a 4.5 unidades ao longo de sua direção atual
    const auto& lights = m_scene.lights();
    for (std::size_t i = 0; i < lights.size(); ++i) {
        if (const auto* sp = dynamic_cast<const SpotLight*>(lights[i].get())) {
            m_spotTargets[i] = sp->position() + sp->direction() * 4.5;
        }
    }

    m_lastPick            = PickResult{};
    m_lastPickPx          = -1;
    m_lastPickPy          = -1;
    m_selectedObjectIndex = m_scene.objects().empty() ? -1 : 0;
    m_editWholeGroup      = true;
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

Object3D* GuiApp::findSelectedRootObject() {
    const auto& objs = m_scene.objects();
    if (m_selectedObjectIndex < 0 || m_selectedObjectIndex >= static_cast<int>(objs.size())) {
        return nullptr;
    }
    return objs[static_cast<std::size_t>(m_selectedObjectIndex)].get();
}

Object3D* GuiApp::findActiveTransformTarget() {
    Object3D* rootObj = findSelectedRootObject();
    if (rootObj == nullptr) {
        return nullptr;
    }
    if (!m_editWholeGroup &&
        m_lastPick.hit &&
        m_lastPick.record.rootObject == rootObj &&
        m_lastPick.record.object != nullptr) {
        if (Object3D* leaf = findMutableNodeRecursive(rootObj, m_lastPick.record.object)) {
            return leaf;
        }
    }
    return rootObj;
}

AABB GuiApp::computeTrueWorldBounds(const Object3D* target) const {
    if (target == nullptr) {
        return AABB::empty();
    }
    for (const auto& root : m_scene.objects()) {
        if (root.get() == target) {
            return root->worldBounds();
        }
        Transform parentChain = Transform::identity();
        if (Object3D* found = findMutableNodeRecursive(root.get(), target, &parentChain)) {
            const AABB local = found->worldBounds(); // Bounds no espaço do pai imediato/cadeia
            if (!local.isValid()) {
                return AABB::empty();
            }
            AABB world = AABB::empty();
            for (int ix = 0; ix < 2; ++ix) {
                for (int iy = 0; iy < 2; ++iy) {
                    for (int iz = 0; iz < 2; ++iz) {
                        world.expand(parentChain.transformPoint(Point3(
                            ix == 0 ? local.min.x : local.max.x,
                            iy == 0 ? local.min.y : local.max.y,
                            iz == 0 ? local.min.z : local.max.z
                        )));
                    }
                }
            }
            return world;
        }
    }
    return target->worldBounds();
}

void GuiApp::updatePivotFromPreset() {
    const Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }
    const AABB   b = computeTrueWorldBounds(target);
    const Point3 c = aabbCenter(b);

    Point3 p = c;
    switch (m_pivotPreset) {
        case PivotPreset::Center:
            p = c;
            break;
        case PivotPreset::BaseMinY:
            p = Point3(c.x, b.min.y, c.z);
            break;
        case PivotPreset::LeftMinX:
            p = Point3(b.min.x, c.y, c.z);
            break;
        case PivotPreset::RightMaxX:
            p = Point3(b.max.x, c.y, c.z);
            break;
        case PivotPreset::EdgeMaxXY:
            p = Point3(b.max.x, b.min.y, c.z);
            break;
        case PivotPreset::LastPick:
            p = m_lastPick.hit ? m_lastPick.record.point : c;
            break;
        case PivotPreset::Origin000:
            p = Point3(0.0, 0.0, 0.0);
            break;
        case PivotPreset::Custom:
            return; // Preserva valores digitados manualmente
    }

    m_pivotPoint[0] = static_cast<float>(p.x);
    m_pivotPoint[1] = static_cast<float>(p.y);
    m_pivotPoint[2] = static_cast<float>(p.z);
}

void GuiApp::syncObjectInputsFromSelection() {
    const Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }

    const AABB   bounds = computeTrueWorldBounds(target);
    const Point3 center = aabbCenter(bounds);
    m_targetPos[0]      = static_cast<float>(center.x);
    m_targetPos[1]      = static_cast<float>(center.y);
    m_targetPos[2]      = static_cast<float>(center.z);

    if (m_autoSyncPivot) {
        updatePivotFromPreset();
    }

    const Material* mat = nullptr;
    if (!m_editWholeGroup && m_lastPick.hit && m_lastPick.record.material != nullptr) {
        mat = m_lastPick.record.material;
    } else {
        mat = findFirstAvailableMaterial(target);
    }

    if (mat != nullptr) {
        m_matKa[0]      = static_cast<float>(mat->ka.r);
        m_matKa[1]      = static_cast<float>(mat->ka.g);
        m_matKa[2]      = static_cast<float>(mat->ka.b);
        m_matKd[0]      = static_cast<float>(mat->kd.r);
        m_matKd[1]      = static_cast<float>(mat->kd.g);
        m_matKd[2]      = static_cast<float>(mat->kd.b);
        m_matKs[0]      = static_cast<float>(mat->ks.r);
        m_matKs[1]      = static_cast<float>(mat->ks.g);
        m_matKs[2]      = static_cast<float>(mat->ks.b);
        m_matShininess  = static_cast<float>(mat->shininess);
        m_matUseTexture = (mat->diffuseTexture != nullptr);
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
        cfg.width           = 280;
        cfg.height          = std::max(140, static_cast<int>(std::lround(280.0 * aspect)));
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

    const auto t0  = std::chrono::steady_clock::now();
    m_lastBuffer   = m_renderer.render(m_scene, m_camera, cfg);
    const auto t1  = std::chrono::steady_clock::now();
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

    const float panelWidth = 460.0f;
    ImGui::BeginChild("LeftControlPanel", ImVec2(panelWidth, 0.0f), ImGuiChildFlags_Border);

    if (m_firstOctantValid) {
        ImGui::TextColored(ImVec4(0.25f, 0.95f, 0.38f, 1.0f), "[OK] 1o Octante Estrito (x, y, z > 0)");
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "[ALERTA] Violacao do 1o Octante!");
        if (ImGui::IsItemHovered() && !m_octantReport.empty()) {
            ImGui::SetTooltip("%s", m_octantReport.c_str());
        }
    }

    ImGui::Text("Render: %dx%d (%s, %dx%d SSAA) em %lld ms",
                m_texWidth, m_texHeight,
                m_isPreviewFrame ? "preview" : "final",
                m_isPreviewFrame ? 1 : m_targetSpp,
                m_isPreviewFrame ? 1 : m_targetSpp,
                m_lastRenderMs);

    if (!m_statusMessage.empty()) {
        const ImVec4 col = m_statusIsError
            ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f)
            : ImVec4(0.45f, 0.9f, 1.0f, 1.0f);
        ImGui::TextColored(col, "%s", m_statusMessage.c_str());
    }

    ImGui::Separator();

    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Cena")) {
            drawSceneAndRenderTab();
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
        if (ImGui::BeginTabItem("Camera")) {
            drawCameraTab();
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
    ImGui::SeparatorText("Cenarios Tematicos e de Teste (1o Octante)");
    const auto& scenes = FinalScene::catalog();
    int currentIdx = static_cast<int>(m_sceneId);
    std::vector<const char*> titles;
    titles.reserve(scenes.size());
    for (const auto& s : scenes) {
        titles.push_back(s.title);
    }

    if (ImGui::Combo("Cenario", &currentIdx, titles.data(), static_cast<int>(titles.size()))) {
        loadScene(scenes[static_cast<std::size_t>(currentIdx)].id);
    }
    ImGui::TextWrapped("%s", scenes[static_cast<std::size_t>(currentIdx)].description);

    if (ImGui::Button("Recarregar / Resetar Cenario Inteiro")) {
        loadScene(m_sceneId);
        m_statusMessage = "Cenario restaurado para o estado original.";
        m_statusIsError = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("Resetar Camera")) {
        m_camera = m_sceneDefaultCamera;
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }

    ImGui::SeparatorText("Guias Visuais no Viewport (Didaticos p/ Banca)");
    ImGui::Checkbox("Mostrar Origem (0,0,0) e Eixos +X / +Y / +Z", &m_showOriginAndAxes);
    ImGui::Checkbox("Mostrar Posicao e Seta de Direcao das Luzes", &m_showLightGizmos);
    ImGui::Checkbox("Destacar Caixa (AABB) e Pivo do Objeto Selecionado", &m_showSelectionBoundsAndPivot);

    ImGui::SeparatorText("Resolucao, Sombras e Anti-Aliasing");
    if (ImGui::Button("500x500")) { m_targetWidth = 500; m_targetHeight = 500; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("640x480")) { m_targetWidth = 640; m_targetHeight = 480; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("800x600")) { m_targetWidth = 800; m_targetHeight = 600; markSceneDirty(false); }
    ImGui::SameLine();
    if (ImGui::Button("1000x750")) { m_targetWidth = 1000; m_targetHeight = 750; markSceneDirty(false); }

    bool ssaa2x = (m_targetSpp >= 2);
    if (ImGui::Checkbox("SSAA 2x2 (4 raios/pixel - Alta Qualidade)", &ssaa2x)) {
        m_targetSpp = ssaa2x ? 2 : 1;
        markSceneDirty(false);
    }
    if (ImGui::Checkbox("Sombras Ativas (Shadow Rays + Bias)", &m_enableShadows)) {
        markSceneDirty(false);
    }

    if (ImGui::Button("Salvar Render Atual em output/gui_export.ppm")) {
        const std::string outFile = "output/gui_export.ppm";
        if (ImageWriter::savePPM(outFile, m_lastBuffer, true)) {
            m_statusMessage = "Imagem salva em: " + outFile;
            m_statusIsError = false;
        } else {
            m_statusMessage = "Falha ao salvar: " + outFile;
            m_statusIsError = true;
        }
    }

    if (!m_firstOctantValid && !m_octantReport.empty()) {
        ImGui::SeparatorText("Relatorio de Violacao do 1o Octante");
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", m_octantReport.c_str());
    }
}

void GuiApp::drawCameraTab() {
    ImGui::SeparatorText("Especificacao da Camera (Itens 2.1.1 - 2.1.3)");
    ImGui::InputFloat3("Eye (Posicao)", m_eyeInput, "%.3f");
    ImGui::InputFloat3("At (Visada)", m_atInput, "%.3f");
    ImGui::InputFloat3("Up point (Ponto!)", m_upInput, "%.3f");
    if (ImGui::Button("Aplicar LookAt")) {
        applyCameraLookAtFromInputs();
    }
    ImGui::SameLine();
    if (ImGui::Button("Nivelar Up = Eye + (0,1,0)")) {
        m_upInput[0] = m_eyeInput[0];
        m_upInput[1] = m_eyeInput[1] + 1.0f;
        m_upInput[2] = m_eyeInput[2];
        applyCameraLookAtFromInputs();
    }

    ImGui::SeparatorText("Distancia Focal, Janela e Zoom (Itens 2.2 e 3.1.1)");
    if (ImGui::InputFloat("Distancia focal (d)", &m_focalInput, 0.1f, 0.5f, "%.3f")) {
        if (m_focalInput > 0.05f) {
            applyCameraWindowFromInputs();
        }
    }
    ImGui::InputFloat2("xmin / xmax", &m_windowInput[0], "%.3f");
    ImGui::InputFloat2("ymin / ymax", &m_windowInput[2], "%.3f");
    if (ImGui::Button("Aplicar Janela")) {
        applyCameraWindowFromInputs();
    }
    ImGui::SameLine();
    if (ImGui::Button("Zoom In (+FOV menor)")) {
        m_camera.zoom(1.25);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Zoom Out (-FOV maior)")) {
        m_camera.zoom(0.8);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }

    ImGui::SeparatorText("Projecoes (Itens 3.1, 3.2 e 3.3)");
    const char* projNames[] = {"Perspectiva (3.1)", "Ortografica (3.2 +0.5)", "Obliqua (3.3 +0.5)"};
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
        changedOblique |= ImGui::SliderFloat("Escala L", &m_obliqueScaleL, 0.0f, 1.5f, "%.2f");
        changedOblique |= ImGui::SliderFloat("Angulo alpha (deg)", &m_obliqueAngleDeg, 0.0f, 360.0f, "%.1f");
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

    ImGui::SeparatorText("Presets de Pontos de Fuga & Projecoes (Itens 3.1.2)");
    if (ImGui::Button("Camera do Cenario")) {
        m_camera = m_sceneDefaultCamera;
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("1 Ponto Fuga")) { applyPreset(CameraPresetId::OnePointPerspective); }
    ImGui::SameLine();
    if (ImGui::Button("2 Pontos Fuga")) { applyPreset(CameraPresetId::TwoPointPerspective); }

    if (ImGui::Button("3+ Pontos Fuga")) { applyPreset(CameraPresetId::ThreePointPerspective); }
    ImGui::SameLine();
    if (ImGui::Button("Vista Ortografica")) { applyPreset(CameraPresetId::Orthographic); }
    ImGui::SameLine();
    if (ImGui::Button("Obliqua Cabinet")) { applyPreset(CameraPresetId::ObliqueCabinet); }

    ImGui::SeparatorText("Navegacao Fluida 6-DOF");
    ImGui::TextWrapped("W/S/A/D/Q/E: mover | Botao Direito + Arrastar ou Setas: girar | Scroll no viewport: Zoom | Shift + Arrastar Esquerdo: mover objeto!");
    ImGui::SliderFloat("Vel. Movimento", &m_navMoveSpeed, 0.5f, 18.0f, "%.1f");
    ImGui::SliderFloat("Vel. Rotacao (deg/s)", &m_navRotSpeedDeg, 10.0f, 120.0f, "%.0f");
}

void GuiApp::drawObjectAndPickTab() {
    ImGui::SeparatorText("Inspecao de Pick (Item 5.1 - Clique no Viewport)");
    if (m_lastPick.hit) {
        const HitRecord& rec = m_lastPick.record;
        ImGui::Text("Pixel: (%d, %d) em %dx%d", m_lastPickPx, m_lastPickPy, m_lastPickRefW, m_lastPickRefH);
        ImGui::Text("Grupo Raiz (rootObject): %s (id=%u)",
                    rec.rootObject ? rec.rootObject->name().c_str() : "<null>",
                    rec.rootObject ? rec.rootObject->id() : 0);
        ImGui::Text("Sub-peca (object): %s [%s]",
                    rec.object ? rec.object->name().c_str() : "<null>",
                    rec.object ? rec.object->typeName() : "<null>");
        ImGui::Text("Material: %s", rec.material ? rec.material->name.c_str() : "<null>");
        ImGui::TextColored(ImVec4(1.0f, 0.90f, 0.35f, 1.0f),
                           "Coordenada Exata (Mundo): (%.3f, %.3f, %.3f)",
                           rec.point.x, rec.point.y, rec.point.z);
        ImGui::Text("Normal: (%.3f, %.3f, %.3f) | UV: (%.3f, %.3f)",
                    rec.normal.x, rec.normal.y, rec.normal.z, rec.u, rec.v);
    } else {
        ImGui::TextDisabled("Clique com o botao esquerdo em qualquer objeto na imagem.");
    }

    ImGui::SeparatorText("Alvo de Selecao");
    const auto& objs = m_scene.objects();
    if (objs.empty()) {
        ImGui::TextDisabled("Cena vazia.");
        return;
    }

    const std::string previewLabel = (m_selectedObjectIndex >= 0 && m_selectedObjectIndex < static_cast<int>(objs.size()))
        ? (objs[static_cast<std::size_t>(m_selectedObjectIndex)]->name() + " (" +
           objs[static_cast<std::size_t>(m_selectedObjectIndex)]->typeName() + ")")
        : "<Selecione>";

    if (ImGui::BeginCombo("Objeto Raiz", previewLabel.c_str())) {
        for (int i = 0; i < static_cast<int>(objs.size()); ++i) {
            const bool isSelected = (i == m_selectedObjectIndex);
            const std::string itemLabel = objs[static_cast<std::size_t>(i)]->name() +
                                          " (" + objs[static_cast<std::size_t>(i)]->typeName() + ")";
            if (ImGui::Selectable(itemLabel.c_str(), isSelected)) {
                m_selectedObjectIndex = i;
                syncObjectInputsFromSelection();
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    Object3D* rootObj = findSelectedRootObject();
    if (rootObj == nullptr) {
        return;
    }

    // Permite escolher editar o CompositeObject inteiro (ex.: Cone/Poste/Casa/Rei inteiro)
    // ou apenas a sub-peça folha clicada no último Pick!
    if (dynamic_cast<CompositeObject*>(rootObj) != nullptr) {
        bool scopeChanged = false;
        if (ImGui::RadioButton("Grupo Inteiro", m_editWholeGroup)) {
            m_editWholeGroup = true;
            scopeChanged     = true;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("So Sub-peca do Pick", !m_editWholeGroup)) {
            m_editWholeGroup = false;
            scopeChanged     = true;
        }
        if (scopeChanged) {
            syncObjectInputsFromSelection();
        }
    }

    Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }

    const AABB   bounds = computeTrueWorldBounds(target);
    const Point3 center = aabbCenter(bounds);
    ImGui::Text("Editando: %s [%s]", target->name().c_str(), target->typeName());
    ImGui::Text("AABB Min: (%.2f, %.2f, %.2f) | Max: (%.2f, %.2f, %.2f)",
                bounds.min.x, bounds.min.y, bounds.min.z,
                bounds.max.x, bounds.max.y, bounds.max.z);

    // ==========================================================================
    // SELETOR DE PONTO DE REFERÊNCIA / PIVÔ (Exigência nº 1 das bancas do Creto!)
    // ==========================================================================
    ImGui::SeparatorText("Ponto de Referencia / Pivo (Rotacao, Escala, Shear)");
    auto selectPivotBtn = [&](const char* label, PivotPreset preset) {
        const bool active = (m_pivotPreset == preset);
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.58f, 0.72f, 1.0f));
        }
        if (ImGui::Button(label)) {
            m_pivotPreset = preset;
            updatePivotFromPreset();
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    };

    selectPivotBtn("Centro (Padrao)", PivotPreset::Center);
    ImGui::SameLine();
    selectPivotBtn("Base Chao (minY)", PivotPreset::BaseMinY);
    ImGui::SameLine();
    selectPivotBtn("Face Esq (minX)", PivotPreset::LeftMinX);

    selectPivotBtn("Face Dir (maxX)", PivotPreset::RightMaxX);
    ImGui::SameLine();
    selectPivotBtn("Quina Borda", PivotPreset::EdgeMaxXY);
    ImGui::SameLine();
    selectPivotBtn("Ponto do Pick", PivotPreset::LastPick);
    ImGui::SameLine();
    selectPivotBtn("(0,0,0)", PivotPreset::Origin000);

    if (ImGui::InputFloat3("Pivo (x,y,z)", m_pivotPoint, "%.3f")) {
        m_pivotPreset = PivotPreset::Custom;
    }
    ImGui::Checkbox("Manter Pivo sincronizado ao mover objeto", &m_autoSyncPivot);

    const Point3 activePivot(m_pivotPoint[0], m_pivotPoint[1], m_pivotPoint[2]);

    // Se o target for sub-peça filha de um CompositeObject, converte deslocamento/pivô para o espaço do pai
    Transform parentWorld = Transform::identity();
    if (target != rootObj) {
        findMutableNodeRecursive(rootObj, target, &parentWorld);
    }
    const Transform parentInv(parentWorld.inverse());
    const Point3 localPivot = parentInv.transformPoint(activePivot);
    const Point3 localCenter = parentInv.transformPoint(center);

    auto applyTransformOp = [&](const std::function<Transform()>& buildNext, bool interactive = false) {
        try {
            target->setTransform(buildNext());
            refreshAllCompositeBounds();
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            m_statusMessage.clear();
            m_statusIsError = false;
            markSceneDirty(interactive);
        } catch (const std::exception& e) {
            m_statusMessage = std::string("Erro na transformacao: ") + e.what();
            m_statusIsError = true;
        }
    };

    // ==========================================================================
    // 1.4.1 TRANSLAÇÃO (Valor Exato, Delta ou Passos Rápidos)
    // ==========================================================================
    ImGui::SeparatorText("1.4.1 Translacao (Posicionar em Qualquer Lugar)");
    ImGui::InputFloat3("Centro Alvo (x,y,z)", m_targetPos, "%.2f");
    if (ImGui::Button("Mover Centro p/ Coordenada Exata")) {
        applyTransformOp([&]() {
            const Point3 desiredLocal = parentInv.transformPoint(
                Point3(m_targetPos[0], m_targetPos[1], m_targetPos[2]));
            const Vec3 d = desiredLocal - localCenter;
            return Transform::translate(d.x, d.y, d.z) * target->transform();
        });
    }

    ImGui::InputFloat3("Delta (dx,dy,dz)", m_deltaTranslate, "%.2f");
    if (ImGui::Button("Somar Translacao Delta")) {
        applyTransformOp([&]() {
            const Vec3 dl = parentInv.transformVector(
                Vec3(m_deltaTranslate[0], m_deltaTranslate[1], m_deltaTranslate[2]));
            return Transform::translate(dl.x, dl.y, dl.z) * target->transform();
        });
    }

    ImGui::Text("Empurrar:");
    ImGui::SameLine();
    auto nudgeBtn = [&](const char* lbl, const Vec3& worldDelta) {
        if (ImGui::SmallButton(lbl)) {
            applyTransformOp([&]() {
                const Vec3 dl = parentInv.transformVector(worldDelta);
                return Transform::translate(dl.x, dl.y, dl.z) * target->transform();
            });
        }
    };
    nudgeBtn("-X", Vec3(-0.4, 0, 0)); ImGui::SameLine();
    nudgeBtn("+X", Vec3( 0.4, 0, 0)); ImGui::SameLine();
    nudgeBtn("-Y", Vec3(0, -0.4, 0)); ImGui::SameLine();
    nudgeBtn("+Y", Vec3(0,  0.4, 0)); ImGui::SameLine();
    nudgeBtn("-Z", Vec3(0, 0, -0.4)); ImGui::SameLine();
    nudgeBtn("+Z", Vec3(0, 0,  0.4));

    // ==========================================================================
    // 1.4.2 ROTAÇÃO X/Y/Z E EIXO ARBITRÁRIO (QUATÉRNIOS) EM TORNO DO PIVÔ
    // ==========================================================================
    ImGui::SeparatorText("1.4.2 Rotacao X/Y/Z e Eixo Arbitrario (Quaternios)");
    ImGui::InputFloat3("Angulos X/Y/Z (deg)", m_rotDegrees, "%.1f");
    if (ImGui::Button("Rotacionar X/Y/Z em torno do Pivo")) {
        applyTransformOp([&]() {
            const Transform r =
                Transform::rotateZ(degToRad(m_rotDegrees[2])) *
                Transform::rotateY(degToRad(m_rotDegrees[1])) *
                Transform::rotateX(degToRad(m_rotDegrees[0]));
            return Transform::translate(localPivot.x, localPivot.y, localPivot.z) *
                   r *
                   Transform::translate(-localPivot.x, -localPivot.y, -localPivot.z) *
                   target->transform();
        });
    }

    ImGui::InputFloat3("Eixo P0 (x,y,z)", m_arbOrigin, "%.2f");
    ImGui::SameLine();
    if (ImGui::SmallButton("Copiar Pivo##arb")) {
        m_arbOrigin[0] = m_pivotPoint[0];
        m_arbOrigin[1] = m_pivotPoint[1];
        m_arbOrigin[2] = m_pivotPoint[2];
    }
    ImGui::InputFloat3("Eixo Dir (ux,uy,uz)", m_arbDir, "%.2f");
    ImGui::InputFloat("Angulo Quat (deg)", &m_arbAngleDeg, 5.0f, 15.0f, "%.1f");
    if (ImGui::Button("Rotacionar em Eixo Arbitrario (Quaternion)")) {
        applyTransformOp([&]() {
            const Point3 p0Local  = parentInv.transformPoint(Point3(m_arbOrigin[0], m_arbOrigin[1], m_arbOrigin[2]));
            const Vec3   dirLocal = parentInv.transformVector(Vec3(m_arbDir[0], m_arbDir[1], m_arbDir[2]));
            return Transform::rotateArbitraryAxis(p0Local, dirLocal, degToRad(m_arbAngleDeg)) *
                   target->transform();
        });
    }

    // ==========================================================================
    // 1.4.3 ESCALA, 1.4.4 CISALHAMENTO (+0.5) E 1.4.5 ESPELHO ARBITRÁRIO (+0.5)
    // ==========================================================================
    ImGui::SeparatorText("1.4.3 Escala, 1.4.4 Cisalhamento e 1.4.5 Espelho");
    ImGui::InputFloat3("Fatores (sx,sy,sz)", m_scaleVec, "%.2f");
    if (ImGui::Button("Aplicar Escala em torno do Pivo")) {
        applyTransformOp([&]() {
            return Transform::scaleAround(localPivot, m_scaleVec[0], m_scaleVec[1], m_scaleVec[2]) *
                   target->transform();
        });
    }

    ImGui::InputFloat3("Shear XY / XZ / YX", &m_shearParams[0], "%.2f");
    ImGui::InputFloat3("Shear YZ / ZX / ZY", &m_shearParams[3], "%.2f");
    if (ImGui::Button("Aplicar Cisalhamento no Pivo (+0.5)")) {
        applyTransformOp([&]() {
            return Transform::shear(
                m_shearParams[0], m_shearParams[1],
                m_shearParams[2], m_shearParams[3],
                m_shearParams[4], m_shearParams[5],
                localPivot
            ) * target->transform();
        });
    }

    ImGui::InputFloat3("Plano P0 (x,y,z)", m_mirrorPoint, "%.2f");
    ImGui::SameLine();
    if (ImGui::SmallButton("Copiar Pivo##mir")) {
        m_mirrorPoint[0] = m_pivotPoint[0];
        m_mirrorPoint[1] = m_pivotPoint[1];
        m_mirrorPoint[2] = m_pivotPoint[2];
    }
    ImGui::InputFloat3("Normal (nx,ny,nz)", m_mirrorNormal, "%.2f");
    if (ImGui::Button("Espelhar em Plano Arbitrario (+0.5)")) {
        applyTransformOp([&]() {
            const Point3 p0Local = parentInv.transformPoint(Point3(m_mirrorPoint[0], m_mirrorPoint[1], m_mirrorPoint[2]));
            const Vec3   nLocal  = parentInv.transformVector(Vec3(m_mirrorNormal[0], m_mirrorNormal[1], m_mirrorNormal[2]));
            return Transform::mirror(p0Local, nLocal) * target->transform();
        });
    }

    if (ImGui::Button("Resetar Transformacao Deste Objeto")) {
        const auto it = m_baseTransforms.find(target->id());
        if (it != m_baseTransforms.end()) {
            target->setTransform(it->second);
            refreshAllCompositeBounds();
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            markSceneDirty(false);
        }
    }

    // ==========================================================================
    // 1.3.2 & 1.3.3 EDIÇÃO DE COR / MATERIAL / TEXTURA AO VIVO
    // ==========================================================================
    ImGui::SeparatorText("Cor, Material Phong e Textura (Itens 1.3.2 e 1.3.3)");
    const Material* refMat = findFirstAvailableMaterial(target);
    if (refMat != nullptr) {
        bool matChanged = false;
        matChanged |= ImGui::ColorEdit3("Cor Difusa (Kd)", m_matKd);
        matChanged |= ImGui::ColorEdit3("Especular (Ks)", m_matKs);
        matChanged |= ImGui::ColorEdit3("Ambiente (Ka)", m_matKa);
        matChanged |= ImGui::SliderFloat("Brilho (Shininess)", &m_matShininess, 1.0f, 220.0f, "%.1f");

        // Localiza textura original caso o objeto tivesse uma
        std::shared_ptr<const Texture> origTex = refMat->diffuseTexture;
        const auto baseIt = m_baseMaterials.find(target->id());
        if (baseIt != m_baseMaterials.end() && baseIt->second->diffuseTexture != nullptr) {
            origTex = baseIt->second->diffuseTexture;
        }
        if (origTex != nullptr) {
            matChanged |= ImGui::Checkbox("Usar Textura UV Difusa", &m_matUseTexture);
        }

        if (matChanged) {
            auto edited       = std::make_shared<Material>(*refMat);
            edited->name      = target->name() + "_Editado";
            edited->ka        = Color(m_matKa[0], m_matKa[1], m_matKa[2]);
            edited->kd        = Color(m_matKd[0], m_matKd[1], m_matKd[2]);
            edited->ks        = Color(m_matKs[0], m_matKs[1], m_matKs[2]);
            edited->shininess = static_cast<double>(m_matShininess);
            if (origTex != nullptr) {
                edited->diffuseTexture = m_matUseTexture ? origTex : nullptr;
            }
            applyMaterialRecursive(target, edited);
            markSceneDirty(true);
        }

        if (ImGui::Button("Restaurar Material Original")) {
            restoreMaterialsRecursive(target);
            syncObjectInputsFromSelection();
            markSceneDirty(false);
        }
    }
}

void GuiApp::drawLightsTab() {
    ImGui::SeparatorText("Luz Ambiente (1.5.4) e Controle Geral");
    float amb[3] = {
        static_cast<float>(m_scene.ambientLight().r),
        static_cast<float>(m_scene.ambientLight().g),
        static_cast<float>(m_scene.ambientLight().b)
    };
    if (ImGui::ColorEdit3("Luz Ambiente (Ia)", amb)) {
        m_scene.setAmbientLight(Color(amb[0], amb[1], amb[2]));
        markSceneDirty(true);
    }

    float bg[3] = {
        static_cast<float>(m_scene.backgroundColor().r),
        static_cast<float>(m_scene.backgroundColor().g),
        static_cast<float>(m_scene.backgroundColor().b)
    };
    if (ImGui::ColorEdit3("Cor do Ceu / Fundo", bg)) {
        m_scene.setBackgroundColor(Color(bg[0], bg[1], bg[2]));
        markSceneDirty(true);
    }

    const auto& lights = m_scene.lights();
    if (ImGui::Button("Acender Todas")) {
        for (const auto& l : lights) { if (l) l->setEnabled(true); }
        markSceneDirty(false);
    }
    ImGui::SameLine();
    if (ImGui::Button("Apagar Todas (Deixar so Ambiente)")) {
        for (const auto& l : lights) { if (l) l->setEnabled(false); }
        markSceneDirty(false);
    }

    ImGui::SeparatorText("Fontes Luminosas (1.5.1 Pontual | 1.5.2 Spot | 1.5.3 Direcional)");
    for (std::size_t i = 0; i < lights.size(); ++i) {
        Light* light = lights[i].get();
        if (light == nullptr) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        const std::string header = light->name() + " [" + light->typeName() + "]";
        if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            bool enabled = light->enabled();
            if (ImGui::Checkbox("Luz Acesa (Ativa)", &enabled)) {
                light->setEnabled(enabled);
                markSceneDirty(false);
            }

            if (auto* pt = dynamic_cast<PointLight*>(light)) {
                float col[3] = {
                    static_cast<float>(pt->intensity().r),
                    static_cast<float>(pt->intensity().g),
                    static_cast<float>(pt->intensity().b)
                };
                if (ImGui::ColorEdit3("Intensidade RGB", col, ImGuiColorEditFlags_Float)) {
                    pt->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(pt->position().x),
                    static_cast<float>(pt->position().y),
                    static_cast<float>(pt->position().z)
                };
                if (ImGui::DragFloat3("Posicao (x,y,z)", pos, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    pt->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
            } else if (auto* sp = dynamic_cast<SpotLight*>(light)) {
                float col[3] = {
                    static_cast<float>(sp->intensity().r),
                    static_cast<float>(sp->intensity().g),
                    static_cast<float>(sp->intensity().b)
                };
                if (ImGui::ColorEdit3("Intensidade RGB", col, ImGuiColorEditFlags_Float)) {
                    sp->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(sp->position().x),
                    static_cast<float>(sp->position().y),
                    static_cast<float>(sp->position().z)
                };
                if (ImGui::DragFloat3("Posicao (x,y,z)", pos, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    sp->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(sp->direction().x),
                    static_cast<float>(sp->direction().y),
                    static_cast<float>(sp->direction().z)
                };
                if (ImGui::DragFloat3("Vetor Direcao", dir, 0.03f, -1.0f, 1.0f, "%.3f")) {
                    sp->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    m_spotTargets[i] = sp->position() + sp->direction() * 4.5;
                    markSceneDirty(true);
                }

                // Campo de Ponto Alvo Exato (resolve Ben Áudio 4: apontar spot p/ outra parede sem errar sinal!)
                Point3& tgt = m_spotTargets[i];
                float tgtArr[3] = {static_cast<float>(tgt.x), static_cast<float>(tgt.y), static_cast<float>(tgt.z)};
                if (ImGui::DragFloat3("Ponto Alvo (x,y,z)", tgtArr, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    tgt = Point3(tgtArr[0], tgtArr[1], tgtArr[2]);
                    sp->setTarget(tgt);
                    markSceneDirty(true);
                }
                if (m_lastPick.hit && ImGui::SmallButton("Mirar Spot no Ultimo Ponto Clicado (Pick)")) {
                    tgt = m_lastPick.record.point;
                    sp->setTarget(tgt);
                    markSceneDirty(false);
                }

                // Controle ao vivo da abertura/foco do cone (resolve Dan, Dav e Daniel Ítalo!)
                float outerDeg = static_cast<float>(radToDeg(sp->outerCutoffRadians()));
                float innerDeg = static_cast<float>(radToDeg(sp->innerCutoffRadians()));
                bool angleChanged = false;
                angleChanged |= ImGui::SliderFloat("Foco Interno (deg)", &innerDeg, 1.0f, 85.0f, "%.1f");
                angleChanged |= ImGui::SliderFloat("Abertura Cone (deg)", &outerDeg, 1.0f, 89.0f, "%.1f");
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
                if (ImGui::ColorEdit3("Intensidade RGB", col, ImGuiColorEditFlags_Float)) {
                    dl->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(dl->direction().x),
                    static_cast<float>(dl->direction().y),
                    static_cast<float>(dl->direction().z)
                };
                if (ImGui::DragFloat3("Direcao dos Raios", dir, 0.03f, -1.0f, 1.0f, "%.3f")) {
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

        const ImGuiIO& io      = ImGui::GetIO();
        const bool     hovered = ImGui::IsItemHovered();
        const bool     shiftDown = io.KeyShift;
        const bool     ctrlDown  = io.KeyCtrl;
        const bool     altDown   = io.KeyAlt;

        // Scroll no viewport faz Zoom In / Zoom Out suave
        if (hovered && std::abs(io.MouseWheel) > 0.0f) {
            m_camera.zoom(io.MouseWheel > 0.0f ? 1.12 : (1.0 / 1.12));
            syncCameraInputsFromCamera();
            markSceneDirty(true);
        }

        // Clique esquerdo: Pick do objeto (Alt+Clique já alterna automaticamente para modo Sub-peça!)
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
                if (altDown) {
                    m_editWholeGroup = false;
                }
                syncObjectInputsFromSelection();
                if (shiftDown) {
                    m_isDraggingObject = true;
                }
            }
        }

        if (hovered && shiftDown && ImGui::IsMouseDown(ImGuiMouseButton_Left) && findActiveTransformTarget() != nullptr) {
            m_isDraggingObject = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            m_isDraggingObject = false;
        }

        // Shift + Arrastar Esquerdo no Viewport move o objeto selecionado ao vivo!
        if (m_isDraggingObject) {
            const ImVec2 delta = io.MouseDelta;
            if (std::abs(delta.x) > 0.0f || std::abs(delta.y) > 0.0f) {
                Object3D* target  = findActiveTransformTarget();
                Object3D* rootObj = findSelectedRootObject();
                if (target != nullptr && rootObj != nullptr) {
                    const AABB   b    = computeTrueWorldBounds(target);
                    const Point3 c    = aabbCenter(b);
                    const double dist = std::max(1.0, -dot(c - m_camera.eye(), m_camera.back()));
                    const double winH = m_camera.ymax() - m_camera.ymin();
                    const double unitsPerPx = (winH * dist) / (m_camera.focalDistance() * std::max(1.0f, imgH));

                    Vec3 worldMove(0.0, 0.0, 0.0);
                    if (ctrlDown) {
                        worldMove = (-m_camera.back()) * (-static_cast<double>(delta.y) * unitsPerPx * 1.5);
                    } else {
                        worldMove = m_camera.right() * (static_cast<double>(delta.x) * unitsPerPx) +
                                    m_camera.up() * (-static_cast<double>(delta.y) * unitsPerPx);
                    }

                    Transform parentWorld = Transform::identity();
                    if (target != rootObj) {
                        findMutableNodeRecursive(rootObj, target, &parentWorld);
                    }
                    const Vec3 localMove = Transform(parentWorld.inverse()).transformVector(worldMove);
                    target->setTransform(Transform::translate(localMove.x, localMove.y, localMove.z) * target->transform());
                    refreshAllCompositeBounds();
                    syncObjectInputsFromSelection();
                    revalidateFirstOctant();
                    markSceneDirty(true);
                }
            }
        }

        // Botão direito gira a câmera (yaw/pitch)
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = false;
        }
        if (m_isDraggingCamera) {
            const ImVec2 delta = io.MouseDelta;
            if (std::abs(delta.x) > 0.0f || std::abs(delta.y) > 0.0f) {
                m_camera.yaw(-static_cast<double>(delta.x) * 0.005);
                m_camera.pitch(-static_cast<double>(delta.y) * 0.005);
                syncCameraInputsFromCamera();
                markSceneDirty(true);
            }
        }

        // ======================================================================
        // OVERLAYS DIDÁTICOS 2D NO VIEWPORT (Clipados ao retângulo da imagem)
        // ======================================================================
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PushClipRect(imgMin, imgMax, true);

        // 1. Origem (0,0,0) e Eixos do Mundo (+X Vermelho, +Y Verde, +Z Azul) — Resolve Ben Áudio 8!
        if (m_showOriginAndAxes) {
            ImVec2 o2d, x2d, y2d, z2d;
            if (projectWorldToScreen(m_camera, Point3(0.0, 0.0, 0.0), imgMin, imgW, imgH, o2d)) {
                if (projectWorldToScreen(m_camera, Point3(2.5, 0.0, 0.0), imgMin, imgW, imgH, x2d)) {
                    drawArrow2D(dl, o2d, x2d, IM_COL32(255, 85, 85, 235), 2.2f);
                    dl->AddText(ImVec2(x2d.x + 4, x2d.y - 6), IM_COL32(255, 110, 110, 255), "+X");
                }
                if (projectWorldToScreen(m_camera, Point3(0.0, 2.5, 0.0), imgMin, imgW, imgH, y2d)) {
                    drawArrow2D(dl, o2d, y2d, IM_COL32(85, 245, 110, 235), 2.2f);
                    dl->AddText(ImVec2(y2d.x + 4, y2d.y - 6), IM_COL32(110, 255, 130, 255), "+Y");
                }
                if (projectWorldToScreen(m_camera, Point3(0.0, 0.0, 2.5), imgMin, imgW, imgH, z2d)) {
                    drawArrow2D(dl, o2d, z2d, IM_COL32(95, 165, 255, 235), 2.2f);
                    dl->AddText(ImVec2(z2d.x + 4, z2d.y - 6), IM_COL32(125, 185, 255, 255), "+Z");
                }
                dl->AddCircleFilled(o2d, 4.5f, IM_COL32(255, 255, 255, 255));
                dl->AddText(ImVec2(o2d.x + 6, o2d.y + 3), IM_COL32(255, 255, 255, 245), "Origem (0,0,0)");
            }

            // Bússola 3D sempre visível no canto inferior esquerdo do viewport
            const ImVec2 compassCenter(imgMin.x + 48.0f, imgMax.y - 48.0f);
            dl->AddCircleFilled(compassCenter, 36.0f, IM_COL32(15, 18, 26, 185), 24);
            const Vec3 axes[3] = {Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1)};
            const ImU32 cols[3] = {IM_COL32(255, 90, 90, 255), IM_COL32(90, 245, 115, 255), IM_COL32(100, 175, 255, 255)};
            const char* names[3] = {"+X", "+Y", "+Z"};
            for (int a = 0; a < 3; ++a) {
                const float sx = static_cast<float>(dot(axes[a], m_camera.right())) * 26.0f;
                const float sy = -static_cast<float>(dot(axes[a], m_camera.up())) * 26.0f;
                const ImVec2 tip(compassCenter.x + sx, compassCenter.y + sy);
                drawArrow2D(dl, compassCenter, tip, cols[a], 2.0f);
                dl->AddText(ImVec2(tip.x + 2, tip.y - 6), cols[a], names[a]);
            }
        }

        // 2. Posição e Seta de Direção das Fontes Luminosas — Resolve Die Áudio 5!
        if (m_showLightGizmos) {
            for (const auto& l : m_scene.lights()) {
                if (!l || !l->enabled()) {
                    continue;
                }
                if (const auto* sp = dynamic_cast<const SpotLight*>(l.get())) {
                    ImVec2 p0, p1;
                    if (projectWorldToScreen(m_camera, sp->position(), imgMin, imgW, imgH, p0)) {
                        dl->AddCircleFilled(p0, 5.5f, IM_COL32(255, 225, 90, 245));
                        dl->AddText(ImVec2(p0.x + 7, p0.y - 8), IM_COL32(255, 235, 130, 245), sp->name().c_str());
                        if (projectWorldToScreen(m_camera, sp->position() + sp->direction() * 2.6, imgMin, imgW, imgH, p1)) {
                            drawArrow2D(dl, p0, p1, IM_COL32(255, 210, 65, 235), 2.2f);
                        }
                    }
                } else if (const auto* pt = dynamic_cast<const PointLight*>(l.get())) {
                    ImVec2 p0;
                    if (projectWorldToScreen(m_camera, pt->position(), imgMin, imgW, imgH, p0)) {
                        dl->AddCircleFilled(p0, 5.0f, IM_COL32(110, 235, 255, 245));
                        dl->AddCircle(p0, 9.0f, IM_COL32(110, 235, 255, 180), 12, 1.5f);
                        dl->AddText(ImVec2(p0.x + 9, p0.y - 7), IM_COL32(150, 240, 255, 245), pt->name().c_str());
                    }
                } else if (const auto* dirL = dynamic_cast<const DirectionalLight*>(l.get())) {
                    // Indicador de direção dos raios paralelos (Sol/Luar) no canto superior direito do viewport
                    const ImVec2 sunCenter(imgMax.x - 68.0f, imgMin.y + 52.0f);
                    dl->AddCircleFilled(sunCenter, 34.0f, IM_COL32(15, 18, 26, 185), 24);
                    const float dx = static_cast<float>(dot(dirL->direction(), m_camera.right())) * 24.0f;
                    const float dy = -static_cast<float>(dot(dirL->direction(), m_camera.up())) * 24.0f;
                    drawArrow2D(dl, ImVec2(sunCenter.x - dx * 0.5f, sunCenter.y - dy * 0.5f),
                                ImVec2(sunCenter.x + dx * 0.5f, sunCenter.y + dy * 0.5f),
                                IM_COL32(180, 210, 255, 245), 2.2f);
                    dl->AddText(ImVec2(sunCenter.x - 28.0f, sunCenter.y + 18.0f),
                                IM_COL32(190, 215, 255, 240), "Dir. Luz");
                }
            }
        }

        // 3. Wireframe 3D da AABB do Objeto Selecionado + Diamante Ciano do PIVÔ
        if (m_showSelectionBoundsAndPivot) {
            if (const Object3D* target = findActiveTransformTarget()) {
                const AABB b = computeTrueWorldBounds(target);
                if (b.isValid()) {
                    ImVec2 corners[8];
                    bool   vis[8];
                    for (int i = 0; i < 8; ++i) {
                        const Point3 c(
                            (i & 1) ? b.max.x : b.min.x,
                            (i & 2) ? b.max.y : b.min.y,
                            (i & 4) ? b.max.z : b.min.z
                        );
                        vis[i] = projectWorldToScreen(m_camera, c, imgMin, imgW, imgH, corners[i]);
                    }
                    const int edges[12][2] = {
                        {0,1},{0,2},{0,4},{1,3},{1,5},{2,3},
                        {2,6},{3,7},{4,5},{4,6},{5,7},{6,7}
                    };
                    for (const auto& e : edges) {
                        if (vis[e[0]] && vis[e[1]]) {
                            dl->AddLine(corners[e[0]], corners[e[1]], IM_COL32(255, 195, 45, 210), 1.6f);
                        }
                    }
                }

                ImVec2 piv2d;
                const Point3 pivPt(m_pivotPoint[0], m_pivotPoint[1], m_pivotPoint[2]);
                if (projectWorldToScreen(m_camera, pivPt, imgMin, imgW, imgH, piv2d)) {
                    const float r = 6.5f;
                    const ImVec2 dPts[4] = {
                        ImVec2(piv2d.x, piv2d.y - r),
                        ImVec2(piv2d.x + r, piv2d.y),
                        ImVec2(piv2d.x, piv2d.y + r),
                        ImVec2(piv2d.x - r, piv2d.y)
                    };
                    dl->AddQuadFilled(dPts[0], dPts[1], dPts[2], dPts[3], IM_COL32(0, 240, 255, 240));
                    dl->AddText(ImVec2(piv2d.x + 8, piv2d.y - 7), IM_COL32(80, 250, 255, 255), "PIVO");
                }
            }
        }

        // 4. Mira Amarela do Último Pick
        if (m_lastPick.hit && m_lastPickRefW > 0 && m_lastPickRefH > 0) {
            const float cx = imgMin.x + ((static_cast<float>(m_lastPickPx) + 0.5f) / static_cast<float>(m_lastPickRefW)) * imgW;
            const float cy = imgMin.y + ((static_cast<float>(m_lastPickPy) + 0.5f) / static_cast<float>(m_lastPickRefH)) * imgH;
            const ImU32 markerCol = IM_COL32(255, 235, 55, 240);
            dl->AddCircle(ImVec2(cx, cy), 8.0f, markerCol, 16, 2.0f);
            dl->AddLine(ImVec2(cx - 12.0f, cy), ImVec2(cx + 12.0f, cy), markerCol, 1.5f);
            dl->AddLine(ImVec2(cx, cy - 12.0f), ImVec2(cx, cy + 12.0f), markerCol, 1.5f);
        }

        dl->PopClipRect();
    }

    ImGui::EndChild();
}

} // namespace cg
