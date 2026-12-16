#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "cg/camera/Camera.h"
#include "cg/camera/CameraPresets.h"
#include "cg/picking/Picker.h"
#include "cg/render/ImageBuffer.h"
#include "cg/render/Renderer.h"
#include "cg/scene/Material.h"
#include "cg/scene/Scene.h"
#include "cg/transform/Transform.h"

struct GLFWwindow;

namespace cg {

class GuiApp {
public:
    GuiApp() = default;
    ~GuiApp();

    GuiApp(const GuiApp&) = delete;
    GuiApp& operator=(const GuiApp&) = delete;

    int run();

private:
    enum class SceneKind {
        PrimitivesAndTexture = 0,
        CalibrationBox       = 1
    };

    bool initWindowAndImGui();
    void shutdown();

    void loadScene(SceneKind kind);
    void syncCameraInputsFromCamera();
    void syncObjectInputsFromSelection();
    void applyCameraLookAtFromInputs();
    void applyCameraWindowFromInputs();
    void applyPreset(CameraPresetId id);

    void markSceneDirty(bool interactiveMove);
    void updateRenderIfNeeded();
    void uploadBufferToTexture(const ImageBuffer& buffer);

    void handleKeyboardNavigation(double dtSeconds);
    void applyCustomStyle();
    void drawMainUi();
    void drawTopToolbar();
    void drawLeftCameraAndLightsPanel(float width);
    void drawCenterViewportPanel(float width);
    void drawRightPickAndObjectPanel(float width);
    void drawCameraSection();
    void drawProjectionSection();
    void drawLightsSection();
    void drawPickSection();
    void drawObjectMaterialSection();
    void drawTransformsSection();

    Object3D* findSelectedRootObject();
    Object3D* findEditableMaterialTarget(Object3D* rootObj);
    void      saveOriginalStateRecursive(const std::shared_ptr<Object3D>& obj);
    void      revalidateFirstOctant();

    GLFWwindow* m_window{nullptr};
    unsigned int m_glTexture{0};
    int          m_texWidth{0};
    int          m_texHeight{0};

    SceneKind   m_sceneKind{SceneKind::PrimitivesAndTexture};
    Scene       m_scene;
    Camera      m_camera;
    Renderer    m_renderer;
    ImageBuffer m_lastBuffer{800, 600};

    // Estado de renderizacao adaptativa (preview rapido durante movimento -> resolucao final ao parar)
    int  m_targetWidth{800};
    int  m_targetHeight{600};
    bool m_enableShadows{true};
    bool m_dirty{true};
    bool m_isPreviewDirty{false};
    bool m_isPreviewFrame{false};
    bool m_isDraggingCamera{false};
    long long m_lastRenderMs{0};
    std::chrono::steady_clock::time_point m_lastInteractionTime{};

    // Validacao do 1o octante
    bool        m_firstOctantValid{true};
    std::string m_octantReport;
    std::string m_statusMessage;
    bool        m_statusIsError{false};

    // Selecao e Pick
    PickResult m_lastPick;
    int        m_lastPickPx{-1};
    int        m_lastPickPy{-1};
    int        m_lastPickRefW{0};
    int        m_lastPickRefH{0};
    int        m_selectedObjectIndex{-1};

    // Snapshots originais para reset de transformacao e toggle de textura
    std::unordered_map<uint32_t, Transform>                       m_baseTransforms;
    std::unordered_map<uint32_t, std::shared_ptr<const Material>> m_baseMaterials;

    // Buffers de UI da Camera
    float m_eyeInput[3]{6.0f, 4.4f, 13.2f};
    float m_atInput[3]{6.0f, 2.0f, 5.5f};
    float m_upInput[3]{6.0f, 5.4f, 13.2f};
    float m_focalInput{1.2f};
    float m_windowInput[4]{-1.2f, 1.2f, -0.9f, 0.9f};
    int   m_projectionIdx{0};
    float m_obliqueScaleL{0.5f};
    float m_obliqueAngleDeg{45.0f};
    float m_navMoveSpeed{4.0f};
    float m_navRotSpeedDeg{45.0f};

    // Buffers de UI de Transformacoes & Material
    float m_targetPos[3]{5.0f, 2.0f, 5.0f};
    float m_deltaTranslate[3]{0.0f, 0.0f, 0.0f};
    float m_rotDegrees[3]{0.0f, 0.0f, 0.0f};
    float m_pivotPos[3]{5.0f, 2.0f, 5.0f};
    bool  m_autoSyncPivotToCenter{true};
    float m_arbOrigin[3]{5.0f, 2.0f, 5.0f};
    float m_arbDir[3]{0.0f, 1.0f, 0.0f};
    float m_arbAngleDeg{30.0f};
    float m_scaleVec[3]{1.0f, 1.0f, 1.0f};
    float m_shearParams[6]{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float m_mirrorPoint[3]{6.0f, 1.0f, 6.0f};
    float m_mirrorNormal[3]{1.0f, 0.0f, 0.0f};

    // Alvos das SpotLights
    std::unordered_map<std::size_t, std::array<float, 3>> m_spotTargets;

    float m_matKa[3]{0.1f, 0.1f, 0.1f};
    float m_matKd[3]{0.7f, 0.7f, 0.7f};
    float m_matKs[3]{0.2f, 0.2f, 0.2f};
    float m_matShininess{32.0f};
    bool  m_matUseTexture{true};
};

} // namespace cg
