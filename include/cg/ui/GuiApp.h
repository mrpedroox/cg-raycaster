#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "cg/camera/Camera.h"
#include "cg/camera/CameraPresets.h"
#include "cg/picking/Picker.h"
#include "cg/render/ImageBuffer.h"
#include "cg/render/Renderer.h"
#include "cg/scene/FinalScene.h"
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

    // Se smokeTestFrames > 0, renderiza N frames, salva screenshot/render e encerra automaticamente
    int run(int smokeTestFrames = 0, const std::string& smokeOutPath = "");

private:
    enum class PivotPreset {
        Center    = 0, // Centroide da AABB (padrão)
        BaseMinY  = 1, // Base apoiada no chão (cx, min.y, cz) -> cresce/cisalha sem atravessar o chão!
        LeftMinX  = 2, // Face esquerda (min.x, cy, cz) -> estica só para a direita (+X)!
        RightMaxX = 3, // Face direita (max.x, cy, cz) -> estica só para a esquerda (-X)!
        EdgeMaxXY = 4, // Quina direita-base (max.x, min.y, cz) -> tomba garrafa/cone pela borda!
        LastPick  = 5, // Ponto exato clicado no último Pick
        Origin000 = 6, // Origem (0, 0, 0) do mundo
        Custom    = 7  // Digitado livremente pelo usuário
    };

    bool initWindowAndImGui();
    void shutdown();

    void loadScene(SceneId id);
    void syncCameraInputsFromCamera();
    void syncObjectInputsFromSelection();
    void updatePivotFromPreset();
    void applyCameraLookAtFromInputs();
    void applyCameraWindowFromInputs();
    void applyPreset(CameraPresetId id);

    void markSceneDirty(bool interactiveMove);
    void updateRenderIfNeeded();
    void uploadBufferToTexture(const ImageBuffer& buffer);

    void handleKeyboardNavigation(double dtSeconds);
    void drawMainUi();
    void drawSceneAndRenderTab();
    void drawCameraTab();
    void drawObjectAndPickTab();
    void drawLightsTab();
    void drawViewportPanel();

    Object3D* findSelectedRootObject();
    Object3D* findActiveTransformTarget();
    AABB      computeTrueWorldBounds(const Object3D* target) const;
    void      applyMaterialRecursive(Object3D* target, const std::shared_ptr<const Material>& mat);
    void      restoreMaterialsRecursive(Object3D* target);
    void      saveOriginalStateRecursive(const std::shared_ptr<Object3D>& obj);
    void      refreshAllCompositeBounds();
    void      revalidateFirstOctant();

    GLFWwindow*  m_window{nullptr};
    unsigned int m_glTexture{0};
    int          m_texWidth{0};
    int          m_texHeight{0};

    SceneId     m_sceneId{SceneId::BlockedStreetFinal};
    Scene       m_scene;
    Camera      m_camera;
    Camera      m_sceneDefaultCamera;
    Renderer    m_renderer;
    ImageBuffer m_lastBuffer{800, 600};

    // Estado de renderização adaptativa (preview rápido durante movimento -> alta qualidade ao parar)
    int       m_targetWidth{800};
    int       m_targetHeight{600};
    int       m_targetSpp{1};
    bool      m_enableShadows{true};
    bool      m_dirty{true};
    bool      m_isPreviewDirty{false};
    bool      m_isPreviewFrame{false};
    bool      m_isDraggingCamera{false};
    bool      m_isDraggingObject{false};
    long long m_lastRenderMs{0};
    std::chrono::steady_clock::time_point m_lastInteractionTime{};

    // Overlays didáticos no Viewport 2D (Origem (0,0,0), Direção das Luzes, AABB e Pivô)
    bool m_showOriginAndAxes{true};
    bool m_showLightGizmos{true};
    bool m_showSelectionBoundsAndPivot{true};

    // Validação do 1º octante
    bool        m_firstOctantValid{true};
    std::string m_octantReport;
    std::string m_statusMessage;
    bool        m_statusIsError{false};

    // Seleção e Pick
    PickResult m_lastPick;
    int        m_lastPickPx{-1};
    int        m_lastPickPy{-1};
    int        m_lastPickRefW{0};
    int        m_lastPickRefH{0};
    int        m_selectedObjectIndex{-1};
    bool       m_editWholeGroup{true}; // true = move/pinta CompositeObject inteiro; false = sub-peça folha

    // Snapshots originais para reset de transformação e restauração de material/textura
    std::unordered_map<uint32_t, Transform>                       m_baseTransforms;
    std::unordered_map<uint32_t, std::shared_ptr<const Material>> m_baseMaterials;

    // Buffers de UI da Câmera
    float m_eyeInput[3]{6.3f, 3.85f, 16.4f};
    float m_atInput[3]{7.4f, 2.05f, 8.2f};
    float m_upInput[3]{6.3f, 4.85f, 16.4f};
    float m_focalInput{1.2f};
    float m_windowInput[4]{-1.28f, 1.28f, -0.96f, 0.96f};
    int   m_projectionIdx{0};
    float m_obliqueScaleL{0.5f};
    float m_obliqueAngleDeg{45.0f};
    float m_navMoveSpeed{5.0f};
    float m_navRotSpeedDeg{50.0f};

    // Buffers de UI de Transformações, Pivô Customizado & Material
    PivotPreset m_pivotPreset{PivotPreset::Center};
    bool        m_autoSyncPivot{true};
    float       m_pivotPoint[3]{5.0f, 1.0f, 5.0f};

    float m_targetPos[3]{5.0f, 2.0f, 5.0f};
    float m_deltaTranslate[3]{0.5f, 0.0f, 0.0f};
    float m_rotDegrees[3]{0.0f, 25.0f, 0.0f};
    float m_arbOrigin[3]{5.0f, 1.0f, 5.0f};
    float m_arbDir[3]{0.0f, 0.0f, 1.0f};
    float m_arbAngleDeg{25.0f};
    float m_scaleVec[3]{1.0f, 1.4f, 1.0f};
    float m_shearParams[6]{0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    float m_mirrorPoint[3]{6.8f, 1.0f, 8.5f};
    float m_mirrorNormal[3]{1.0f, 0.0f, 0.25f};

    // Buffer de Ponto Alvo para cada SpotLight (indexado pela ordem em scene.lights())
    std::unordered_map<std::size_t, Point3> m_spotTargets;

    float m_matKa[3]{0.1f, 0.1f, 0.1f};
    float m_matKd[3]{0.7f, 0.7f, 0.7f};
    float m_matKs[3]{0.2f, 0.2f, 0.2f};
    float m_matShininess{32.0f};
    bool  m_matUseTexture{true};
};

} // namespace cg
