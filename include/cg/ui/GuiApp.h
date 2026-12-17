#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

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
struct ImFont;

namespace cg {

class GuiApp {
public:
    GuiApp() = default;
    ~GuiApp();

    GuiApp(const GuiApp&) = delete;
    GuiApp& operator=(const GuiApp&) = delete;

    // Se smokeTestFrames > 0, renderiza N frames, salva render (e opcionalmente captura da UI) e encerra
    int run(int smokeTestFrames = 0,
            const std::string& smokeOutPath = "",
            const std::string& uiScreenshotPath = "");

private:
    enum class PivotPreset {
        Center      = 0, // Centroide da AABB (padrão)
        BaseMinY    = 1, // Base apoiada no chão (cx, min.y, cz) -> cresce/cisalha sem atravessar o chão
        TopMaxY     = 2, // Topo superior (cx, max.y, cz)
        LeftMinX    = 3, // Face esquerda (min.x, cy, cz) -> estica só para a direita (+X)
        RightMaxX   = 4, // Face direita (max.x, cy, cz) -> estica só para a esquerda (-X)
        EdgeMinXMinY = 5,// Quina esquerda-base (min.x, min.y, cz)
        EdgeMaxXY   = 6, // Quina direita-base (max.x, min.y, cz) -> tomba garrafa/cone pela borda
        TopLeft     = 7, // Quina esquerda-topo (min.x, max.y, cz)
        TopRight    = 8, // Quina direita-topo (max.x, max.y, cz)
        LastPick    = 9, // Ponto exato clicado no último Pick
        Origin000   = 10,// Origem (0, 0, 0) do mundo
        Custom      = 11 // Digitado livremente pelo usuário
    };

    enum class InspectorSection {
        Geometry   = 0,
        Appearance = 1,
        Lighting   = 2,
        Camera     = 3
    };

    enum class TransformTool {
        Move   = 0,
        Rotate = 1,
        Scale  = 2,
        Shear  = 3,
        Mirror = 4
    };

    enum class OutlinerFilter {
        Objects = 0,
        Lights  = 1
    };

    bool initWindowAndImGui();
    void loadTypography();
    void applyTheme(bool lightPaperTheme);
    void captureWindowFramebufferPPM(const std::string& outPath) const;
    void shutdown();

    void loadScene(SceneId id);
    void syncCameraInputsFromCamera();
    void syncObjectInputsFromSelection();
    void updatePivotFromPreset();
    void applyCameraLookAtFromInputs();
    void applyCameraWindowFromInputs();
    void applyPreset(CameraPresetId id);
    void applyClampedZoom(double factor);

    void markSceneDirty(bool interactiveMove);
    void updateRenderIfNeeded();
    void uploadBufferToTexture(const ImageBuffer& buffer);

    void handleKeyboardNavigation(double dtSeconds);
    void drawMainUi();
    void drawTopHeaderBar();
    void drawWorkspaceLeftStage(float width);
    void drawViewportCanvas(float height);
    void drawQuickProjectionRibbon();
    void drawPickTelemetryStrip();
    void drawWorkspaceRightDock();
    void drawSceneOutlinerCard(float height);
    void drawInspectorCard();
    void drawPivotAnchorWidget(const AABB& bounds);
    void drawGeometryInspector();
    void drawAppearanceInspector();
    void drawLightingInspector();
    void drawCameraInspector();
    void drawCreateObjectModal();

    Object3D* findSelectedRootObject();
    Object3D* findActiveTransformTarget();
    AABB      computeTrueWorldBounds(const Object3D* target) const;
    void      applyMaterialRecursive(Object3D* target, const std::shared_ptr<const Material>& mat);
    void      restoreMaterialsRecursive(Object3D* target);
    void      saveOriginalStateRecursive(const std::shared_ptr<Object3D>& obj);
    void      refreshAllCompositeBounds();
    void      revalidateFirstOctant();

    GLFWwindow*  m_window{nullptr};
    ImFont*      m_fontRegular{nullptr};
    ImFont*      m_fontBold{nullptr};
    unsigned int m_glTexture{0};
    int          m_texWidth{0};
    int          m_texHeight{0};

    // Tema e navegação visual da bancada
    bool             m_lightPaperTheme{false}; // Default: Papel Técnico & Terracota (diferente do padrão dark de IA)
    InspectorSection m_inspectorSection{InspectorSection::Geometry};
    TransformTool    m_transformTool{TransformTool::Move};
    OutlinerFilter   m_outlinerFilter{OutlinerFilter::Objects};
    int              m_focusedLightIndex{0};

    SceneId     m_sceneId{SceneId::StreetNightV2};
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
    bool      m_isNavigatingKeyboard{false};
    long long m_lastRenderMs{0};
    long long m_lastPreviewRenderMs{0};
    std::chrono::steady_clock::time_point m_lastInteractionTime{};
    std::vector<uint8_t>                  m_rgbaScratch;

    // Overlays didáticos no Viewport 2D (Origem (0,0,0), Direção das Luzes, AABB e Pivô)
    bool m_showOriginAndAxes{true};
    bool m_showLightGizmos{true};
    bool m_showSelectionBoundsAndPivot{true};

    // Validação do 1º octante
    bool        m_firstOctantValid{true};
    std::string m_octantReport;
    std::string m_statusMessage;
    bool        m_statusIsError{false};

    // Seleção e Pick (suporta seleção tanto por clique no canvas quanto pela Árvore da Cena)
    PickResult      m_lastPick;
    int             m_lastPickPx{-1};
    int             m_lastPickPy{-1};
    int             m_lastPickRefW{0};
    int             m_lastPickRefH{0};
    int             m_selectedObjectIndex{-1};
    const Object3D* m_selectedSubObject{nullptr};
    bool            m_editWholeGroup{true}; // true = CompositeObject inteiro; false = sub-peça selecionada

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
    bool                                    m_forceOpenFocusedLight{false};

    // Buffers de UI para criação dinâmica de novas fontes de luz na cena
    int   m_newLightType{0}; // 0 = PointLight, 1 = SpotLight, 2 = DirectionalLight
    int   m_createdLightCount{0};
    float m_newLightColor[3]{1.00f, 0.92f, 0.72f};
    float m_newLightPos[3]{6.80f, 3.40f, 11.20f};
    float m_newSpotTarget[3]{6.10f, 1.20f, 11.40f};
    float m_newSpotInnerDeg{18.0f};
    float m_newSpotOuterDeg{32.0f};
    float m_newDirVec[3]{-0.50f, -1.00f, -0.40f};

    // Buffers de UI para criação dinâmica de novos objetos na cena
    bool     m_openCreateObjectPopup{false};
    int      m_newObjType{0}; // 0 = Esfera, 1 = Caixa, 2 = Cilindro, 3 = Cone, 4 = Pirâmide, 5 = Plano
    int      m_createdObjectCount{0};
    uint32_t m_nextDynamicObjectId{10000};
    char     m_newObjName[64]{""};
    float    m_newObjPos[3]{5.20f, 1.35f, 10.80f};
    float    m_newObjRadius{0.45f};
    float    m_newObjHeight{1.20f};
    float    m_newObjSize[3]{0.80f, 0.80f, 0.80f};
    int      m_newObjMatPreset{0}; // 0 = Cor Personalizada, 1..4 = MaterialLibrary
    float    m_newObjColor[3]{0.85f, 0.32f, 0.22f};

    float m_matKa[3]{0.1f, 0.1f, 0.1f};
    float m_matKd[3]{0.7f, 0.7f, 0.7f};
    float m_matKs[3]{0.2f, 0.2f, 0.2f};
    float m_matShininess{32.0f};
    bool  m_matUseTexture{true};
};

} // namespace cg
