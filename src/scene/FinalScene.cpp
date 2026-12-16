#include "cg/scene/FinalScene.h"

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cg/geometry/BoundedPlane.h"
#include "cg/geometry/CompositeObject.h"
#include "cg/geometry/Cone.h"
#include "cg/geometry/Cylinder.h"
#include "cg/geometry/Mesh.h"
#include "cg/geometry/Sphere.h"
#include "cg/io/ImageTexture.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/MathUtils.h"
#include "cg/scene/DirectionalLight.h"
#include "cg/scene/PointLight.h"
#include "cg/scene/SpotLight.h"
#include "cg/scene/TestScenes.h"
#include "cg/scene/Texture.h"
#include "cg/transform/Transform.h"

namespace cg {

namespace {

std::shared_ptr<Material> makeCustomMaterial(std::string name,
                                             const Color& ka,
                                             const Color& kd,
                                             const Color& ks,
                                             double shininess,
                                             std::shared_ptr<const Texture> tex = nullptr) {
    auto m            = std::make_shared<Material>();
    m->name           = std::move(name);
    m->ka             = ka;
    m->kd             = kd;
    m->ks             = ks;
    m->shininess      = shininess;
    m->diffuseTexture = std::move(tex);
    return m;
}

// Material com ka elevado para simular lâmpadas/LEDs acesos no modelo de Phong
std::shared_ptr<Material> makeGlowingLedMaterial(std::string name, const Color& ledColor) {
    return makeCustomMaterial(
        std::move(name),
        Color(ledColor.r * 3.8, ledColor.g * 3.8, ledColor.b * 3.8),
        ledColor,
        Color(0.9, 0.9, 0.9),
        64.0
    );
}

// Gera e salva textura listrada amarela/preta de "RUA INTERDITADA" em assets/textures/hazard_stripes.ppm
std::string ensureHazardStripeTexture() {
    const std::string relPath  = "textures/hazard_stripes.ppm";
    const std::string resolved = ImageTexture::resolveAssetPath(relPath);
    if (std::filesystem::exists(resolved)) {
        return resolved;
    }

#ifdef CG_ASSETS_DIR
    const std::filesystem::path target = std::filesystem::path(CG_ASSETS_DIR) / relPath;
#else
    const std::filesystem::path target = std::filesystem::path("assets") / relPath;
#endif

    const int   W = 256;
    const int   H = 128;
    ImageBuffer buf(W, H);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const bool border = (x < 6 || x >= W - 6 || y < 6 || y >= H - 6);
            if (border) {
                buf.setPixel(x, y, Color(0.10, 0.10, 0.12));
                continue;
            }
            const int stripe = ((x + y) / 22) & 1;
            if (stripe == 0) {
                buf.setPixel(x, y, Color(0.96, 0.76, 0.08)); // Amarelo alerta viário
            } else {
                buf.setPixel(x, y, Color(0.10, 0.10, 0.12)); // Preto fosco
            }
        }
    }
    ImageWriter::savePPM(target.string(), buf, true);
    return target.string();
}

// Constrói um cone de trânsito completo (CompositeObject): base quadrada + corpo laranja + faixa refletiva branca
std::shared_ptr<CompositeObject> makeTrafficCone(uint32_t& nextId,
                                                 const std::string& name,
                                                 const Point3& baseCenterOnGround,
                                                 const std::shared_ptr<const Material>& rubberMat,
                                                 const std::shared_ptr<const Material>& orangeMat,
                                                 const std::shared_ptr<const Material>& whiteReflectiveMat,
                                                 const Transform& extraLocalTransform = Transform::identity()) {
    const Transform rootT =
        Transform::translate(baseCenterOnGround.x, baseCenterOnGround.y, baseCenterOnGround.z) *
        extraLocalTransform;

    auto coneGroup = std::make_shared<CompositeObject>(nextId++, name, rootT);

    // Base quadrada de borracha preta apoiada em y_local = 0
    coneGroup->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, name + "_Base_Borracha", rubberMat,
        0.58, 0.07, 0.58,
        Transform::translate(0.0, 0.035, 0.0)
    )));

    // Tronco inferior laranja
    coneGroup->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, name + "_Corpo_Inferior", orangeMat,
        Transform::translate(0.0, 0.25, 0.0),
        0.22, 0.135, 0.36, true, false
    )));

    // Faixa refletiva branca central
    coneGroup->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, name + "_Faixa_Refletiva", whiteReflectiveMat,
        Transform::translate(0.0, 0.515, 0.0),
        0.135, 0.090, 0.17, false, false
    )));

    // Ponta superior laranja
    coneGroup->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, name + "_Topo_Cone", orangeMat,
        Transform::translate(0.0, 0.70, 0.0),
        0.090, 0.032, 0.20, false, true
    )));

    return coneGroup;
}

// Constrói um poste de iluminação urbana (CompositeObject): pedestal + mastro + braço + cúpula cônica + bulbo esférico
std::shared_ptr<CompositeObject> makeStreetLampPost(uint32_t& nextId,
                                                    const std::string& name,
                                                    const Point3& baseOnSidewalk,
                                                    double armReachPositiveX,
                                                    const std::shared_ptr<const Material>& poleMat,
                                                    const std::shared_ptr<const Material>& hoodMat,
                                                    const std::shared_ptr<const Material>& bulbMat) {
    auto post = std::make_shared<CompositeObject>(
        nextId++,
        name,
        Transform::translate(baseOnSidewalk.x, baseOnSidewalk.y, baseOnSidewalk.z)
    );

    // Pedestal cilíndrico na calçada (y_local in [0, 0.36])
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Pedestal", poleMat,
        Transform::translate(0.0, 0.18, 0.0),
        0.22, 0.36
    )));

    // Mastro vertical principal (y_local in [0.36, 4.76])
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Mastro_Vertical", poleMat,
        Transform::translate(0.0, 2.56, 0.0),
        0.095, 4.40
    )));

    // Braço horizontal avançando sobre o asfalto
    const double armLen = std::abs(armReachPositiveX);
    const double signX  = (armReachPositiveX >= 0.0) ? 1.0 : -1.0;
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Braco_Horizontal", poleMat,
        Transform::translate(signX * 0.5 * armLen, 4.68, 0.0) *
            Transform::rotateZ(degToRad(90.0)),
        0.065, armLen
    )));

    // Cúpula cônica da luminária (Cone / Frustum)
    post->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, name + "_Cupula_Spot", hoodMat,
        Transform::translate(armReachPositiveX, 4.54, 0.0),
        0.40, 0.12, 0.32, false, true
    )));

    // Lâmpada esférica interna brilhante (Sphere)
    post->addChild(std::make_shared<Sphere>(
        nextId++, name + "_Bulbo_Esfera", bulbMat,
        Transform::translate(armReachPositiveX, 4.40, 0.0),
        0.15
    ));

    return post;
}

// Constrói uma casa com telhado .obj, porta, janela acesa e fita de LEDs no beiral
std::shared_ptr<CompositeObject> makeHouseWithLed(uint32_t& nextId,
                                                  const std::string& name,
                                                  const Point3& groundCenter,
                                                  const std::shared_ptr<const Material>& wallMat,
                                                  const std::shared_ptr<const Material>& roofMat,
                                                  const std::shared_ptr<const Material>& doorMat,
                                                  const std::shared_ptr<const Material>& windowGlowMat,
                                                  const std::shared_ptr<const Material>& ledBulbMat) {
    auto house = std::make_shared<CompositeObject>(
        nextId++,
        name,
        Transform::translate(groundCenter.x, groundCenter.y, groundCenter.z)
    );

    // Corpo de alvenaria da casa (3.2 x 2.2 x 3.0 -> y_local in [0, 2.2])
    house->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, name + "_Paredes", wallMat,
        3.20, 2.20, 3.00,
        Transform::translate(0.0, 1.10, 0.0)
    )));

    // Telhado de duas águas carregado de arquivo Wavefront .obj (Item 1.3.1 Malha .obj!)
    // house_roof.obj tem [-1,1] x [-0.5,0.5] x [-1,1]; rotacionado 90° em Y para a fachada
    // triangular (oitão com LEDs) olhar diretamente para a rua (-X)!
    const Transform roofT =
        Transform::translate(0.0, 2.78, 0.0) *
        Transform::rotateY(degToRad(90.0)) *
        Transform::scale(1.68, 1.16, 1.76);
    house->addChild(std::make_shared<Mesh>(Mesh::loadOBJ(
        nextId++, name + "_Telhado_OBJ", roofMat,
        "models/house_roof.obj",
        false,
        roofT
    )));

    // Porta voltada para a rua (face -X em x_local = -1.62)
    house->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, name + "_Porta", doorMat,
        0.08, 1.32, 0.68,
        Transform::translate(-1.61, 0.66, -0.35)
    )));

    // Janela acesa ao lado da porta (face -X)
    house->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, name + "_Janela_Acesa", windowGlowMat,
        0.08, 0.68, 0.82,
        Transform::translate(-1.61, 1.35, 0.68)
    )));

    // Fita de bulbos de LED acompanhando as duas águas do beiral frontal (-X), igual ao desenho do Vinicius!
    const int numLedsPerSide = 5;
    for (int side = -1; side <= 1; side += 2) {
        for (int k = 0; k < numLedsPerSide; ++k) {
            const double t  = static_cast<double>(k) / static_cast<double>(numLedsPerSide - 1);
            const double lz = side * (0.18 + t * 1.42);
            const double ly = 3.34 - t * 1.10;
            house->addChild(std::make_shared<Sphere>(
                nextId++,
                name + "_LED_" + (side < 0 ? "Esq_" : "Dir_") + std::to_string(k + 1),
                ledBulbMat,
                Transform::translate(-1.74, ly, lz),
                0.075
            ));
        }
    }

    return house;
}

} // namespace

const std::vector<SceneDescriptor>& FinalScene::catalog() {
    static const std::vector<SceneDescriptor> kCatalog = {
        {SceneId::StreetNightV2, "street-v2",
         "0. Rua Interditada v2 (Final Refinada + Tung Tung Sahur)",
         "Copia revisada da rua: sem formas soltas; arvores, banco, lixeira, hidrante, caixa de correio, placa PARE cisalhada, casa espelhada, lua e o Tung Tung Tung Sahur."},
        {SceneId::BlockedStreetFinal, "street",
         "1. Rua Interditada: Postes Spot, Cones e Casas LED (Principal)",
         "Cenario tematico no 1o octante com postes SpotLight, 5 cones bloqueando a via, placa texturizada, casas com telhado .obj + LEDs PointLight e luar Direcional."},
        {SceneId::PrimitivesAndUV, "primitives",
         "2. Primitivas Obrigatorias & Textura UV (M2)",
         "Esfera, Cilindro com tampas, Cone com tampa e Malha .obj sobre piso xadrez com 5 materiais distintos."},
        {SceneId::TransformsAndPivot, "transforms",
         "3. Lab de Transformacoes & Pivos (Poste, Garrafa na Mesa, Shear, Espelho)",
         "Cena ideal para testar escala de poste pela base (sem entrar no chao), garrafa tombando pela borda da mesa, cisalhamento e espelho em plano arbitrario."},
        {SceneId::CalibrationStudio, "box",
         "4. Caixa de Calibracao (1/2/3 Pontos de Fuga, Orto & Obliqua)",
         "Sala ortogonal quadriculada alinhada aos eixos X, Y, Z para demonstrar 1, 2 e 3 pontos de fuga, projecoes e cone da SpotLight."},
        {SceneId::ChessCornerPick, "chess",
         "5. Canto de Xadrez (Teste de Pick Composto & Crista do Rei)",
         "Tabuleiro no 1o octante com Rei (incluindo Crista no topo), Rainha, Torre e Peao espelhado para testar Pick de grupo vs sub-peca."}
    };
    return kCatalog;
}

bool FinalScene::parseSlug(const std::string& slug, SceneId& outId) {
    for (const auto& entry : catalog()) {
        if (slug == entry.slug) {
            outId = entry.id;
            return true;
        }
    }
    if (slug == "v2" || slug == "sahur") {
        outId = SceneId::StreetNightV2;
        return true;
    }
    if (slug == "final" || slug == "rua") {
        outId = SceneId::BlockedStreetFinal;
        return true;
    }
    return false;
}

Scene FinalScene::build(SceneId id, Camera* outDefaultCamera) {
    switch (id) {
        case SceneId::BlockedStreetFinal:
            return buildBlockedStreet(outDefaultCamera);
        case SceneId::PrimitivesAndUV:
            return TestScenes::buildPrimitivesAndTexture(outDefaultCamera);
        case SceneId::TransformsAndPivot:
            return buildTransformsAndPivotLab(outDefaultCamera);
        case SceneId::CalibrationStudio:
            return TestScenes::buildCalibrationBox(outDefaultCamera);
        case SceneId::ChessCornerPick:
            return buildChessCorner(outDefaultCamera);
        case SceneId::StreetNightV2:
            return buildStreetNightV2(outDefaultCamera);
    }
    return buildBlockedStreet(outDefaultCamera);
}

// ==============================================================================
// 1. CENÁRIO PRINCIPAL: Rua Interditada com Postes Spot, Cones e Casas com LED
// ==============================================================================
Scene FinalScene::buildBlockedStreet(Camera* outDefaultCamera) {
    uint32_t nextId = 100;
    Scene    scene;
    scene.setAmbientLight(Color(0.16, 0.18, 0.25));    // 1.5.4 Luz Ambiente noturna azulada
    scene.setBackgroundColor(Color(0.03, 0.04, 0.09)); // Céu noturno profundo

    // Materiais distintos (superando com folga os >= 4 obrigatórios do item 1.3.2)
    const auto asphaltChecker = std::make_shared<CheckerTexture>(
        Color(0.17, 0.18, 0.21), Color(0.14, 0.15, 0.18), 16.0, 32.0, false);
    const auto asphaltMat = MaterialLibrary::makeTexturedMaterial(
        asphaltChecker, "Asfalto_Texturizado", Color(0.10, 0.10, 0.12), 16.0);

    const auto sidewalkMat = makeCustomMaterial(
        "Concreto_Fosco_Calcada", Color(0.22, 0.22, 0.24), Color(0.56, 0.57, 0.60), Color(0.04, 0.04, 0.04), 8.0);
    const auto yellowLaneMat = makeCustomMaterial(
        "Faixa_Viaria_Amarela", Color(0.30, 0.24, 0.04), Color(0.95, 0.78, 0.12), Color(0.20, 0.20, 0.15), 16.0);
    const auto darkSteelMat = makeCustomMaterial(
        "Aco_Escovado_Poste", Color(0.18, 0.20, 0.24), Color(0.36, 0.40, 0.46), Color(0.75, 0.78, 0.85), 96.0);
    const auto goldHoodMat  = MaterialLibrary::makePolishedGold("Metal_Cupula_Luminaria");
    const auto warmBulbMat  = makeGlowingLedMaterial("Bulbo_Spot_Quente", Color(1.0, 0.92, 0.68));
    const auto rubberMat    = makeCustomMaterial(
        "Borracha_Preta_Fosca", Color(0.06, 0.06, 0.07), Color(0.12, 0.12, 0.14), Color(0.05, 0.05, 0.05), 8.0);
    const auto coneOrangeMat = makeCustomMaterial(
        "Plastico_Laranja_Cone", Color(0.25, 0.09, 0.02), Color(0.96, 0.36, 0.05), Color(0.85, 0.85, 0.85), 56.0);
    const auto reflectiveWhiteMat = makeCustomMaterial(
        "Faixa_Refletiva_Branca", Color(0.35, 0.35, 0.38), Color(0.95, 0.96, 0.98), Color(1.0, 1.0, 1.0), 80.0);

    const std::string hazardPath = ensureHazardStripeTexture();
    const auto hazardTex = std::make_shared<ImageTexture>(hazardPath, true);
    const auto hazardSignMat = MaterialLibrary::makeTexturedMaterial(
        hazardTex, "Placa_Listrada_UV", Color(0.35, 0.35, 0.35), 32.0);

    const auto house1WallMat = makeCustomMaterial(
        "Alvenaria_Creme_Casa1", Color(0.24, 0.21, 0.17), Color(0.84, 0.76, 0.64), Color(0.05, 0.05, 0.05), 8.0);
    const auto house2WallMat = makeCustomMaterial(
        "Alvenaria_Azul_Casa2", Color(0.14, 0.19, 0.26), Color(0.48, 0.64, 0.82), Color(0.08, 0.08, 0.10), 12.0);
    const auto terracottaRoofMat = MaterialLibrary::makeMatteTerracotta("Telha_Ceramica_Fosca");
    const auto woodDoorMat = makeCustomMaterial(
        "Madeira_Porta", Color(0.16, 0.09, 0.05), Color(0.46, 0.25, 0.12), Color(0.15, 0.12, 0.10), 20.0);
    const auto warmWindowMat = makeGlowingLedMaterial("Vidro_Janela_Iluminada", Color(1.0, 0.82, 0.45));
    const auto cyanLedMat    = makeGlowingLedMaterial("LED_Neon_Ciano", Color(0.22, 0.92, 1.00));
    const auto magentaLedMat = makeGlowingLedMaterial("LED_Neon_Magenta", Color(1.00, 0.30, 0.78));
    const auto emeraldBushMat = MaterialLibrary::makeEmeraldCeramic("Esfera_Jardim_Esmeralda");

    // --------------------------------------------------------------------------
    // 1. Piso da Rua (Asfalto) e Calçadas Laterais (100% em x,y,z > 0: [1.4, 15.6])
    // --------------------------------------------------------------------------
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Rua_Asfalto", asphaltMat,
        5.60, 0.20, 14.50,
        Transform::translate(6.80, 0.70, 8.85) // x in [4.0, 9.6], y in [0.60, 0.80], z in [1.6, 16.1]
    )));

    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Calcada_Esquerda", sidewalkMat,
        2.60, 0.36, 14.50,
        Transform::translate(2.70, 0.78, 8.85) // x in [1.4, 4.0], y in [0.60, 0.96]
    )));

    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Calcada_Direita", sidewalkMat,
        6.00, 0.36, 14.50,
        Transform::translate(12.60, 0.78, 8.85) // x in [9.6, 15.6], y in [0.60, 0.96]
    )));

    // Faixas tracejadas centrais da via (BoundedPlane)
    for (int i = 0; i < 4; ++i) {
        const double zCenter = 3.4 + i * 3.4;
        scene.addObject(std::make_shared<BoundedPlane>(BoundedPlane::rectangle(
            nextId++, "Faixa_Viaria_" + std::to_string(i + 1), yellowLaneMat,
            0.22, 1.55,
            Transform::translate(6.80, 0.805, zCenter)
        )));
    }

    // --------------------------------------------------------------------------
    // 2. Postes de Iluminação Urbana com SpotLight + Poste Balizador p/ Teste de Pivô
    // --------------------------------------------------------------------------
    scene.addObject(makeStreetLampPost(
        nextId, "Poste_Spot_Frente", Point3(3.35, 0.96, 9.50), 1.85,
        darkSteelMat, goldHoodMat, warmBulbMat));

    scene.addObject(makeStreetLampPost(
        nextId, "Poste_Spot_Fundo", Point3(3.35, 0.96, 4.40), 1.85,
        darkSteelMat, goldHoodMat, warmBulbMat));

    // Poste cilíndrico individual apoiado exatamente em y = 0.96 na calçada esquerda:
    // perfeito para demonstrar Escala em Y com Pivô na Base (min Y = 0.96) sem atravessar o chão!
    scene.addObject(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Poste_Balizador_Teste_Pivo", goldHoodMat,
        Transform::translate(2.25, 1.71, 11.40), // base = 0.96, topo = 2.46
        0.16, 1.50
    )));

    // --------------------------------------------------------------------------
    // 3. Linha de 5 Cones Bloqueando a Rua + Cavalete Texturizado "RUA INTERDITADA"
    // --------------------------------------------------------------------------
    const double coneXs[5] = {4.65, 5.72, 6.80, 7.88, 8.95};
    for (int i = 0; i < 5; ++i) {
        Transform extra = Transform::identity();
        if (i == 4) {
            // 5º cone levemente inclinado em eixo arbitrário (Quatérnios - Item 1.4.2!)
            // apoiado pela borda da própria base, sem entrar no asfalto!
            extra = Transform::rotateArbitraryAxis(
                Point3(0.29, 0.0, 0.0), Vec3(0.25, 0.0, 1.0), degToRad(-16.0));
        }
        scene.addObject(makeTrafficCone(
            nextId,
            "Cone_Bloqueio_" + std::to_string(i + 1),
            Point3(coneXs[i], 0.80, 9.55),
            rubberMat, coneOrangeMat, reflectiveWhiteMat, extra
        ));
    }

    // Cavalete com textura UV listrada (Item 1.3.3 ImageTexture!) atrás da barreira de cones
    auto barricade = std::make_shared<CompositeObject>(
        nextId++, "Cavalete_Placa_Interditada", Transform::translate(6.80, 0.80, 7.55));
    barricade->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Cavalete_Pe_Esq", darkSteelMat, Transform::translate(-1.05, 0.55, 0.0), 0.06, 1.10)));
    barricade->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Cavalete_Pe_Dir", darkSteelMat, Transform::translate( 1.05, 0.55, 0.0), 0.06, 1.10)));
    barricade->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Placa_Textura_UV", hazardSignMat, 2.50, 0.64, 0.10, Transform::translate(0.0, 0.86, 0.0))));
    scene.addObject(barricade);

    // Marco viário cisalhado (Item 1.4.4 Bônus +0.5: Cisalhamento em torno da base y = 0.96)
    const Point3 shearBase(3.55, 0.96, 11.75);
    const Transform shearT =
        Transform::shear(0.38, 0.0, 0.0, 0.0, 0.0, 0.15, shearBase) *
        Transform::translate(shearBase.x, shearBase.y + 0.45, shearBase.z);
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Marco_Cisalhado_Shear", yellowLaneMat, 0.36, 0.90, 0.36, shearT)));

    // Objeto espelhado em plano arbitrário inclinado (Item 1.4.5 Bônus +0.5: Householder afim)
    // Reflete uma pirâmide sinalizadora em relação a um plano inclinado (normal não paralela aos eixos!)
    const auto mirrorMat = MaterialLibrary::makeGlossyRedPlastic("Plastico_Sinalizador_Espelhado");
    const Transform origSignalT = Transform::translate(5.30, 1.16, 11.65);
    const Transform arbitraryMirror = Transform::mirror(Point3(6.80, 1.16, 11.65), Vec3(1.0, 0.0, 0.22));
    scene.addObject(std::make_shared<Mesh>(Mesh::createPyramid(
        nextId++, "Sinalizador_Original", mirrorMat, 0.55, 0.72, 0.55, origSignalT)));
    scene.addObject(std::make_shared<Mesh>(Mesh::createPyramid(
        nextId++, "Objeto_Espelhado_Plano_Arbitrario", mirrorMat, 0.55, 0.72, 0.55,
        arbitraryMirror * origSignalT)));

    // --------------------------------------------------------------------------
    // 4. Casas com Telhado .obj, Fita de LED e Esfera de Jardim (Desenho do Vinicius!)
    // --------------------------------------------------------------------------
    scene.addObject(makeHouseWithLed(
        nextId, "Casa_1_Com_LED", Point3(12.55, 0.96, 9.85),
        house1WallMat, terracottaRoofMat, woodDoorMat, warmWindowMat, cyanLedMat));

    // Esfera ornamental no jardim em frente à Casa 1 (exatamente como no desenho do Vinicius!)
    scene.addObject(std::make_shared<Sphere>(
        nextId++, "Esfera_Jardim_Casa1", emeraldBushMat,
        Transform::translate(10.25, 1.44, 10.95),
        0.48
    ));

    // Segunda casa ao fundo com LEDs magenta
    scene.addObject(makeHouseWithLed(
        nextId, "Casa_2_Com_LED_Fundo", Point3(12.75, 0.96, 4.85),
        house2WallMat, terracottaRoofMat, woodDoorMat, warmWindowMat, magentaLedMat));

    // --------------------------------------------------------------------------
    // 5. As 4 Fontes Luminosas: Ambiente (acima) + Spot (1.5.2) + Pontual LED (1.5.1) + Direcional Luar (1.5.3)
    // --------------------------------------------------------------------------
    // SpotLight #1 no Poste Principal iluminando os cones de bloqueio no asfalto (+1.0)
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.20, 5.18, 9.50),
        Point3(6.65, 0.80, 9.55) - Point3(5.20, 5.18, 9.50),
        Color(1.00, 0.90, 0.66),
        36.0, // outer cutoff
        20.0, // inner cutoff (penumbra suave!)
        1.0, 0.015, 0.0015,
        "Spot_Poste_Principal"
    )));

    // SpotLight #2 no Poste do Fundo iluminando o cavalete e o cruzamento
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.20, 5.18, 4.40),
        Point3(6.80, 0.80, 5.60) - Point3(5.20, 5.18, 4.40),
        Color(0.90, 0.82, 0.62),
        38.0, 22.0,
        1.0, 0.02, 0.002,
        "Spot_Poste_Fundo"
    )));

    // PointLight #1 (Item 1.5.1): Luz Pontual de LED da varanda da Casa 1 (como no desenho!)
    scene.addLight(std::make_shared<PointLight>(
        Point3(10.35, 3.10, 9.85),
        Color(0.32, 0.82, 0.96),
        1.0, 0.06, 0.012,
        "Pontual_LED_Ciano_Casa1"
    ));

    // PointLight #2: Luz Pontual de LED quente/magenta na Casa 2
    scene.addLight(std::make_shared<PointLight>(
        Point3(10.50, 3.10, 4.85),
        Color(0.85, 0.36, 0.68),
        1.0, 0.07, 0.015,
        "Pontual_LED_Magenta_Casa2"
    ));

    // DirectionalLight (Item 1.5.3, +0.5): Luar vindo do alto à esquerda (como o círculo no canto superior esquerdo do rascunho!)
    scene.addLight(std::make_shared<DirectionalLight>(
        Vec3(0.55, -1.0, -0.40),
        Color(0.24, 0.28, 0.38),
        "Direcional_Luar_Noturno"
    ));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(6.30, 3.85, 16.40), // Eye no 1º octante olhando a rua interditada
            Point3(7.40, 2.05, 8.20),  // At
            Point3(6.30, 4.85, 16.40)  // Up point
        );
        outDefaultCamera->setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }

    return scene;
}

// ==============================================================================
// 1b. RUA INTERDITADA v2 — cópia refinada: nada de formas soltas; cada transformação
//     do edital está aplicada a um objeto que faz sentido na rua.
//     - Translação: todos os objetos            - Rotação Z: braços dos postes
//     - Quatérnio: cone derrubado (eixo arbitr.) - Escala: telhados .obj / copas
//     - Cisalhamento: placa PARE entortada       - Espelho: Casa 2 = reflexo da Casa 1
// ==============================================================================
Scene FinalScene::buildStreetNightV2(Camera* outDefaultCamera) {
    uint32_t nextId = 2000;
    Scene    scene;
    scene.setAmbientLight(Color(0.15, 0.17, 0.24));
    scene.setBackgroundColor(Color(0.025, 0.035, 0.08));

    // ---------------- Materiais ----------------
    const auto asphaltChecker = std::make_shared<CheckerTexture>(
        Color(0.17, 0.18, 0.21), Color(0.14, 0.15, 0.18), 16.0, 32.0, false);
    const auto asphaltMat = MaterialLibrary::makeTexturedMaterial(
        asphaltChecker, "Asfalto_Texturizado", Color(0.10, 0.10, 0.12), 16.0);
    const auto sidewalkMat = makeCustomMaterial(
        "Concreto_Calcada", Color(0.22, 0.22, 0.24), Color(0.56, 0.57, 0.60), Color(0.04, 0.04, 0.04), 8.0);
    const auto yellowLaneMat = makeCustomMaterial(
        "Faixa_Amarela", Color(0.30, 0.24, 0.04), Color(0.95, 0.78, 0.12), Color(0.20, 0.20, 0.15), 16.0);
    const auto steelMat = makeCustomMaterial(
        "Aco_Escovado", Color(0.18, 0.20, 0.24), Color(0.36, 0.40, 0.46), Color(0.75, 0.78, 0.85), 96.0);
    const auto goldHoodMat  = MaterialLibrary::makePolishedGold("Metal_Cupula");
    const auto warmBulbMat  = makeGlowingLedMaterial("Bulbo_Quente", Color(1.0, 0.92, 0.68));
    const auto rubberMat    = makeCustomMaterial(
        "Borracha_Preta", Color(0.06, 0.06, 0.07), Color(0.12, 0.12, 0.14), Color(0.05, 0.05, 0.05), 8.0);
    const auto coneOrangeMat = makeCustomMaterial(
        "Plastico_Laranja", Color(0.25, 0.09, 0.02), Color(0.96, 0.36, 0.05), Color(0.85, 0.85, 0.85), 56.0);
    const auto reflectiveMat = makeCustomMaterial(
        "Faixa_Refletiva", Color(0.35, 0.35, 0.38), Color(0.95, 0.96, 0.98), Color(1.0, 1.0, 1.0), 80.0);
    const std::string hazardPath = ensureHazardStripeTexture();
    const auto hazardSignMat = MaterialLibrary::makeTexturedMaterial(
        std::make_shared<ImageTexture>(hazardPath, true), "Placa_Listrada_UV", Color(0.35, 0.35, 0.35), 32.0);
    const auto houseWallMat = makeCustomMaterial(
        "Alvenaria_Creme", Color(0.24, 0.21, 0.17), Color(0.84, 0.76, 0.64), Color(0.05, 0.05, 0.05), 8.0);
    const auto roofMat   = MaterialLibrary::makeMatteTerracotta("Telha_Ceramica");
    const auto doorMat   = makeCustomMaterial(
        "Madeira_Porta", Color(0.16, 0.09, 0.05), Color(0.46, 0.25, 0.12), Color(0.15, 0.12, 0.10), 20.0);
    const auto windowMat = makeGlowingLedMaterial("Janela_Acesa", Color(1.0, 0.82, 0.45));
    const auto cyanLedMat = makeGlowingLedMaterial("LED_Ciano", Color(0.22, 0.92, 1.00));
    const auto barkMat   = makeCustomMaterial(
        "Casca_Arvore", Color(0.10, 0.06, 0.03), Color(0.36, 0.22, 0.12), Color(0.02, 0.02, 0.02), 4.0);
    const auto leafMat   = makeCustomMaterial(
        "Folhagem_Fosca", Color(0.04, 0.12, 0.05), Color(0.16, 0.46, 0.20), Color(0.05, 0.08, 0.05), 6.0);
    const auto benchWoodMat = makeCustomMaterial(
        "Madeira_Banco", Color(0.18, 0.11, 0.05), Color(0.58, 0.36, 0.17), Color(0.20, 0.16, 0.12), 24.0);
    const auto binGreenMat = makeCustomMaterial(
        "Plastico_Lixeira", Color(0.04, 0.12, 0.08), Color(0.12, 0.42, 0.28), Color(0.60, 0.60, 0.60), 40.0);
    const auto hydrantMat = MaterialLibrary::makeGlossyRedPlastic("Hidrante_Vermelho");
    const auto mailBlueMat = makeCustomMaterial(
        "Correio_Azul", Color(0.04, 0.07, 0.16), Color(0.14, 0.28, 0.62), Color(0.70, 0.70, 0.75), 64.0);
    const auto stopRedMat = makeCustomMaterial(
        "Placa_PARE", Color(0.22, 0.03, 0.03), Color(0.82, 0.08, 0.08), Color(0.9, 0.9, 0.9), 72.0);
    const auto moonMat = makeCustomMaterial(
        "Lua_Cheia", Color(2.4, 2.4, 2.2), Color(0.85, 0.85, 0.80), Color(0.0, 0.0, 0.0), 1.0);
    // Tung Tung Tung Sahur: tronco de madeira clara, olhos, sobrancelhas e taco de baseball
    const auto sahurWoodMat = makeCustomMaterial(
        "Madeira_Sahur", Color(0.26, 0.17, 0.09), Color(0.80, 0.58, 0.34), Color(0.22, 0.18, 0.12), 18.0);
    const auto batWoodMat = makeCustomMaterial(
        "Madeira_Taco", Color(0.20, 0.12, 0.05), Color(0.62, 0.40, 0.18), Color(0.35, 0.30, 0.22), 40.0);
    const auto eyeWhiteMat = makeCustomMaterial(
        "Olho_Branco", Color(0.30, 0.30, 0.30), Color(0.96, 0.96, 0.96), Color(0.8, 0.8, 0.8), 64.0);
    const auto pupilMat = makeCustomMaterial(
        "Pupila_Preta", Color(0.01, 0.01, 0.01), Color(0.03, 0.03, 0.03), Color(0.6, 0.6, 0.6), 96.0);

    // ---------------- 1. Rua, calçadas e faixas ----------------
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Rua_Asfalto", asphaltMat, 5.60, 0.20, 14.50, Transform::translate(6.80, 0.70, 8.85))));
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Calcada_Esquerda", sidewalkMat, 2.60, 0.36, 14.50, Transform::translate(2.70, 0.78, 8.85))));
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Calcada_Direita", sidewalkMat, 6.00, 0.36, 14.50, Transform::translate(12.60, 0.78, 8.85))));
    for (int i = 0; i < 4; ++i) {
        scene.addObject(std::make_shared<BoundedPlane>(BoundedPlane::rectangle(
            nextId++, "Faixa_Viaria_" + std::to_string(i + 1), yellowLaneMat,
            0.22, 1.55, Transform::translate(6.80, 0.805, 3.4 + i * 3.4))));
    }

    // ---------------- 2. Postes com SpotLight ----------------
    scene.addObject(makeStreetLampPost(nextId, "Poste_Spot_Frente", Point3(3.35, 0.96, 9.50), 1.85,
                                       steelMat, goldHoodMat, warmBulbMat));
    scene.addObject(makeStreetLampPost(nextId, "Poste_Spot_Fundo", Point3(3.35, 0.96, 4.40), 1.85,
                                       steelMat, goldHoodMat, warmBulbMat));

    // ---------------- 3. Bloqueio: 5 cones (o 5º derrubado via Quatérnio) + cavalete UV ----------------
    const double coneXs[5] = {4.65, 5.72, 6.80, 7.88, 8.95};
    for (int i = 0; i < 5; ++i) {
        Transform extra = Transform::identity();
        if (i == 4) {
            extra = Transform::rotateArbitraryAxis(Point3(0.29, 0.0, 0.0), Vec3(0.25, 0.0, 1.0), degToRad(-16.0));
        }
        scene.addObject(makeTrafficCone(nextId, "Cone_Bloqueio_" + std::to_string(i + 1),
                                        Point3(coneXs[i], 0.80, 9.55), rubberMat, coneOrangeMat, reflectiveMat, extra));
    }
    auto barricade = std::make_shared<CompositeObject>(
        nextId++, "Cavalete_Placa_Interditada", Transform::translate(6.80, 0.80, 7.55));
    barricade->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Cavalete_Pe_Esq", steelMat, Transform::translate(-1.05, 0.55, 0.0), 0.06, 1.10)));
    barricade->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Cavalete_Pe_Dir", steelMat, Transform::translate(1.05, 0.55, 0.0), 0.06, 1.10)));
    barricade->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Placa_Textura_UV", hazardSignMat, 2.50, 0.64, 0.10, Transform::translate(0.0, 0.86, 0.0))));
    scene.addObject(barricade);

    // ---------------- 4. Casas: Casa 2 é o ESPELHO da Casa 1 (item 1.4.5) ----------------
    scene.addObject(makeHouseWithLed(nextId, "Casa_1_Com_LED", Point3(12.55, 0.96, 9.85),
                                     houseWallMat, roofMat, doorMat, windowMat, cyanLedMat));
    {
        auto house2 = makeHouseWithLed(nextId, "Casa_2_Espelhada", Point3(12.55, 0.96, 9.85),
                                       houseWallMat, roofMat, doorMat, windowMat, cyanLedMat);
        // Plano z = 7.35 entre as casas: reflete a Casa 1 para z = 4.85 (porta/janela invertidas, como gêmeas)
        house2->setTransform(Transform::mirror(Point3(12.55, 0.96, 7.35), Vec3(0.0, 0.0, 1.0)) * house2->transform());
        house2->refreshBounds();
        scene.addObject(house2);
    }

    // ---------------- 5. Mobiliário urbano ----------------
    // Árvores na calçada esquerda (tronco Cilindro + copa Esfera escalada = elipsoide)
    const double treeZs[2] = {7.00, 14.00};
    for (int i = 0; i < 2; ++i) {
        auto tree = std::make_shared<CompositeObject>(
            nextId++, "Arvore_" + std::to_string(i + 1), Transform::translate(2.10, 0.96, treeZs[i]));
        tree->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Arvore_Tronco_" + std::to_string(i + 1), barkMat, Transform::translate(0.0, 0.90, 0.0), 0.14, 1.80)));
        tree->addChild(std::make_shared<Sphere>(
            nextId++, "Arvore_Copa_" + std::to_string(i + 1), leafMat,
            Transform::translate(0.0, 2.35, 0.0) * Transform::scale(1.0, 1.25, 1.0), 0.70));
        scene.addObject(tree);
    }

    // Banco de praça (caixas de madeira + pés de aço)
    {
        auto bench = std::make_shared<CompositeObject>(nextId++, "Banco_Praca", Transform::translate(2.05, 0.96, 11.20));
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Assento", benchWoodMat, 0.48, 0.06, 1.40, Transform::translate(0.0, 0.45, 0.0))));
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Encosto", benchWoodMat, 0.06, 0.42, 1.40, Transform::translate(-0.22, 0.75, 0.0))));
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Pe_A", steelMat, 0.40, 0.42, 0.06, Transform::translate(0.0, 0.21, -0.60))));
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Pe_B", steelMat, 0.40, 0.42, 0.06, Transform::translate(0.0, 0.21, 0.60))));
        scene.addObject(bench);
    }

    // Lixeira (Cilindro + tampa tronco de Cone)
    {
        auto bin = std::make_shared<CompositeObject>(nextId++, "Lixeira", Transform::translate(10.15, 0.96, 12.70));
        bin->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Lixeira_Corpo", binGreenMat, Transform::translate(0.0, 0.38, 0.0), 0.25, 0.76)));
        bin->addChild(std::make_shared<Cone>(Cone::frustum(
            nextId++, "Lixeira_Tampa", binGreenMat, Transform::translate(0.0, 0.81, 0.0), 0.28, 0.20, 0.10, true, true)));
        scene.addObject(bin);
    }

    // Hidrante (Cilindro + domo Esfera + bocais Cilindro rotacionados em Z)
    {
        auto hyd = std::make_shared<CompositeObject>(nextId++, "Hidrante", Transform::translate(10.05, 0.96, 7.35));
        hyd->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Hidrante_Corpo", hydrantMat, Transform::translate(0.0, 0.28, 0.0), 0.14, 0.56)));
        hyd->addChild(std::make_shared<Sphere>(
            nextId++, "Hidrante_Domo", hydrantMat, Transform::translate(0.0, 0.56, 0.0), 0.14));
        hyd->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Hidrante_Bocais", hydrantMat,
            Transform::translate(0.0, 0.38, 0.0) * Transform::rotateZ(degToRad(90.0)), 0.05, 0.40)));
        scene.addObject(hyd);
    }

    // Caixa de correio diante da casa espelhada
    {
        auto mail = std::make_shared<CompositeObject>(nextId++, "Caixa_Correio", Transform::translate(10.20, 0.96, 2.90));
        mail->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Correio_Haste", steelMat, Transform::translate(0.0, 0.45, 0.0), 0.04, 0.90)));
        mail->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Correio_Caixa", mailBlueMat, 0.30, 0.26, 0.46, Transform::translate(0.0, 1.02, 0.0))));
        scene.addObject(mail);
    }

    // Placa PARE entortada (Cisalhamento com pivô na base — base fixa na calçada, item 1.4.4)
    {
        const Point3 base(3.70, 0.96, 12.60);
        auto stop = std::make_shared<CompositeObject>(nextId++, "Placa_PARE_Cisalhada", Transform::identity());
        stop->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "PARE_Haste", steelMat, Transform::translate(0.0, 1.00, 0.0), 0.04, 2.00)));
        stop->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "PARE_Disco", stopRedMat,
            Transform::translate(0.0, 2.05, 0.03) * Transform::rotateX(degToRad(90.0)), 0.32, 0.04)));
        stop->setTransform(Transform::shear(0.22, 0.0, 0.0, 0.0, 0.0, 0.0, base) *
                           Transform::translate(base.x, base.y, base.z));
        stop->refreshBounds();
        scene.addObject(stop);
    }

    // Lua no céu (Esfera com Ka alto = autoiluminada) alinhada ao luar direcional
    scene.addObject(std::make_shared<Sphere>(
        nextId++, "Lua_Cheia", moonMat, Transform::translate(2.60, 9.60, 1.30), 0.70));

    // ---------------- 6. TUNG TUNG TUNG SAHUR (tronco de madeira com taco) ----------------
    {
        auto sahur = std::make_shared<CompositeObject>(
            nextId++, "Tung_Tung_Tung_Sahur", Transform::translate(6.10, 0.80, 11.40));
        // Pernas
        sahur->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Sahur_Perna_Esq", sahurWoodMat, Transform::translate(-0.15, 0.25, 0.0), 0.09, 0.50)));
        sahur->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Sahur_Perna_Dir", sahurWoodMat, Transform::translate(0.15, 0.25, 0.0), 0.09, 0.50)));
        // Corpo-tronco
        sahur->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Sahur_Corpo_Tronco", sahurWoodMat, Transform::translate(0.0, 1.30, 0.0), 0.38, 1.60)));
        // Olhos (esclera + pupila) voltados para +Z (câmera)
        for (int s = -1; s <= 1; s += 2) {
            const char* lado = (s < 0) ? "Esq" : "Dir";
            sahur->addChild(std::make_shared<Sphere>(
                nextId++, std::string("Sahur_Olho_") + lado, eyeWhiteMat,
                Transform::translate(0.14 * s, 1.68, 0.32), 0.11));
            sahur->addChild(std::make_shared<Sphere>(
                nextId++, std::string("Sahur_Pupila_") + lado, pupilMat,
                Transform::translate(0.14 * s, 1.68, 0.42), 0.05));
            sahur->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, std::string("Sahur_Sobrancelha_") + lado, pupilMat, 0.20, 0.04, 0.05,
                Transform::translate(0.14 * s, 1.86, 0.36) * Transform::rotateZ(degToRad(-14.0 * s)))));
        }
        // Boca séria
        sahur->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Sahur_Boca", pupilMat, 0.24, 0.05, 0.05, Transform::translate(0.0, 1.40, 0.37))));
        // Braço esquerdo caído e braço direito estendido segurando o taco
        sahur->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Sahur_Braco_Esq", sahurWoodMat,
            Transform::translate(-0.50, 1.25, 0.0) * Transform::rotateZ(degToRad(-20.0)), 0.06, 0.70)));
        sahur->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Sahur_Braco_Dir", sahurWoodMat,
            Transform::translate(0.58, 1.45, 0.0) * Transform::rotateZ(degToRad(90.0)), 0.06, 0.48)));
        // Taco de baseball (tronco de Cone invertido: ponta grossa para cima)
        sahur->addChild(std::make_shared<Cone>(Cone::frustum(
            nextId++, "Sahur_Taco_Baseball", batWoodMat,
            Transform::translate(0.88, 1.85, 0.0) * Transform::rotateZ(degToRad(-18.0)) * Transform::rotateX(PI),
            0.10, 0.04, 1.10, true, true)));
        scene.addObject(sahur);
    }

    // ---------------- 7. Luzes (Ambiente acima + 2 Spot + Pontual + Direcional) ----------------
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.20, 5.18, 9.50), Point3(6.40, 0.80, 10.40) - Point3(5.20, 5.18, 9.50),
        Color(1.00, 0.90, 0.66), 38.0, 20.0, 1.0, 0.015, 0.0015, "Spot_Poste_Principal")));
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.20, 5.18, 4.40), Point3(6.80, 0.80, 5.60) - Point3(5.20, 5.18, 4.40),
        Color(0.90, 0.82, 0.62), 38.0, 22.0, 1.0, 0.02, 0.002, "Spot_Poste_Fundo")));
    scene.addLight(std::make_shared<PointLight>(
        Point3(10.35, 3.10, 9.85), Color(0.32, 0.82, 0.96), 1.0, 0.06, 0.012, "Pontual_LED_Casa1"));
    scene.addLight(std::make_shared<PointLight>(
        Point3(10.35, 3.10, 4.85), Color(0.32, 0.82, 0.96), 1.0, 0.06, 0.012, "Pontual_LED_Casa2"));
    scene.addLight(std::make_shared<DirectionalLight>(
        Vec3(0.40, -0.85, 0.70), Color(0.24, 0.28, 0.40), "Direcional_Luar"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(Point3(6.30, 3.85, 16.40), Point3(7.20, 2.05, 8.20), Point3(6.30, 4.85, 16.40));
        outDefaultCamera->setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }
    return scene;
}

// ==============================================================================
// 3. LABORATÓRIO DE TRANSFORMAÇÕES & PIVÔS (Poste, Garrafa na Borda da Mesa, Shear, Espelho)
// ==============================================================================
Scene FinalScene::buildTransformsAndPivotLab(Camera* outDefaultCamera) {
    uint32_t nextId = 300;
    Scene    scene;
    scene.setAmbientLight(Color(0.16, 0.16, 0.18));
    scene.setBackgroundColor(Color(0.04, 0.05, 0.09));

    const auto floorChecker = std::make_shared<CheckerTexture>(
        Color(0.84, 0.85, 0.88), Color(0.26, 0.29, 0.36), 12.0, 12.0, false);
    const auto floorMat   = MaterialLibrary::makeTexturedMaterial(floorChecker, "Piso_Lab_Xadrez", Color(0.15, 0.15, 0.15), 16.0);
    const auto woodMat    = makeCustomMaterial("Madeira_Mesa", Color(0.20, 0.12, 0.06), Color(0.62, 0.38, 0.18), Color(0.25, 0.22, 0.18), 28.0);
    const auto emeraldMat = MaterialLibrary::makeEmeraldCeramic("Vidro_Garrafa_Verde");
    const auto goldMat    = MaterialLibrary::makePolishedGold("Ouro_Poste_Escala");
    const auto plasticMat = MaterialLibrary::makeGlossyRedPlastic("Plastico_Vermelho");
    const auto matteMat   = MaterialLibrary::makeMatteTerracotta("Terracota_Fosca");

    // Piso finito em y = 1.0 (x,z in [1.0, 13.0])
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Piso_Laboratorio", floorMat,
        12.0, 0.20, 12.0, Transform::translate(7.0, 0.90, 7.0))));

    // CASO 1 (Max Áudio 2): Poste apoiado exatamente em y = 1.0 -> Escalar Y com Pivô [Base Chão (min Y)]!
    scene.addObject(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Poste_Escala_Base_Chao", goldMat,
        Transform::translate(3.0, 2.10, 6.2), // y in [1.0, 3.2]
        0.32, 2.20)));

    // CASO 2 (Ben Áudio 6): Mesa + Garrafa posicionada bem na borda direita da mesa (x = 6.2, topo da mesa y = 2.30)
    // Para tombar a garrafa pela quina da mesa sem atravessar o tampo: Pivô [Borda/Quina (max X, min Y)] e Rotação Z negativa!
    auto table = std::make_shared<CompositeObject>(nextId++, "Mesa_Madeira", Transform::translate(5.3, 1.0, 6.2));
    table->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Mesa_Tampo", woodMat, 2.0, 0.14, 1.5, Transform::translate(0.0, 1.23, 0.0)))); // topo y_mundo = 2.30
    table->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Mesa_Coluna", woodMat, Transform::translate(0.0, 0.58, 0.0), 0.18, 1.16)));
    scene.addObject(table);

    auto bottle = std::make_shared<CompositeObject>(
        nextId++, "Garrafa_Na_Borda_Da_Mesa", Transform::translate(6.05, 2.30, 6.2));
    bottle->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Garrafa_Corpo", emeraldMat, Transform::translate(0.0, 0.42, 0.0), 0.20, 0.84)));
    bottle->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, "Garrafa_Ombro", emeraldMat, Transform::translate(0.0, 0.96, 0.0), 0.20, 0.08, 0.24, false, false)));
    bottle->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Garrafa_Gargalo", emeraldMat, Transform::translate(0.0, 1.20, 0.0), 0.075, 0.24)));
    scene.addObject(bottle);

    // CASO 3 (Die Áudio 3): Bloco para esticar SÓ para a direita (+X) com Pivô [Face Esq (min X)]
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Bloco_Esticar_Para_Direita", matteMat,
        1.10, 1.10, 1.10, Transform::translate(8.2, 1.55, 6.2))));

    // CASO 4 (1.4.4 Cisalhamento +0.5): Coluna já cisalhada pela base y = 1.0 (sem entrar no chão!)
    const Point3 shearPivot(10.5, 1.0, 5.5);
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Coluna_Cisalhada_Base_Fixa", plasticMat,
        0.95, 1.90, 0.95,
        Transform::shear(0.42, 0.0, 0.0, 0.0, 0.0, 0.0, shearPivot) *
            Transform::translate(10.5, 1.95, 5.5))));

    // CASO 5 (1.4.5 Espelho em Plano Arbitrário +0.5): Cone original + Cone espelhado em plano inclinado
    const Transform origConeT =
        Transform::translate(7.2, 1.65, 8.6) *
        Transform::rotateArbitraryAxis(Point3(0.0, 0.0, 0.0), Vec3(1.0, 1.0, 0.0), degToRad(25.0));
    const Transform tiltedMirror = Transform::mirror(Point3(8.4, 1.65, 8.6), Vec3(1.0, 0.0, 0.35));
    scene.addObject(std::make_shared<Cone>(Cone::complete(
        nextId++, "Cone_Rot_Quaternion", goldMat, origConeT, 0.48, 1.30, true)));
    scene.addObject(std::make_shared<Cone>(Cone::complete(
        nextId++, "Cone_Espelhado_Plano_Arbitrario", plasticMat, tiltedMirror * origConeT, 0.48, 1.30, true)));

    scene.addLight(std::make_shared<PointLight>(
        Point3(10.5, 9.5, 11.5), Color(0.95, 0.93, 0.88), 1.0, 0.012, 0.001, "Luz_Principal_Lab"));
    scene.addLight(std::make_shared<DirectionalLight>(
        Vec3(-0.6, -1.0, -0.5), Color(0.28, 0.32, 0.40), "Luz_Direcional_Lab"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(7.0, 4.9, 14.2),
            Point3(6.8, 2.1, 6.5),
            Point3(7.0, 5.9, 14.2)
        );
        outDefaultCamera->setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }
    return scene;
}

// ==============================================================================
// 5. CANTO DE XADREZ (Teste de Pick Hierárquico — "Crista do Rei" & Grupo Inteiro)
// ==============================================================================
Scene FinalScene::buildChessCorner(Camera* outDefaultCamera) {
    uint32_t nextId = 500;
    Scene    scene;
    scene.setAmbientLight(Color(0.15, 0.15, 0.17));
    scene.setBackgroundColor(Color(0.04, 0.05, 0.09));

    const auto boardChecker = std::make_shared<CheckerTexture>(
        Color(0.90, 0.87, 0.78), Color(0.18, 0.16, 0.15), 8.0, 8.0, false);
    const auto boardMat = MaterialLibrary::makeTexturedMaterial(
        boardChecker, "Tabuleiro_Xadrez_8x8", Color(0.35, 0.35, 0.35), 48.0);
    const auto woodBorderMat = makeCustomMaterial(
        "Moldura_Mogno", Color(0.18, 0.08, 0.04), Color(0.48, 0.22, 0.11), Color(0.30, 0.25, 0.20), 36.0);
    const auto goldKingMat   = MaterialLibrary::makePolishedGold("Ouro_Rei_Branco");
    const auto redQueenMat   = MaterialLibrary::makeGlossyRedPlastic("Rubi_Rainha");
    const auto emeraldRookMat = MaterialLibrary::makeEmeraldCeramic("Esmeralda_Torre");
    const auto darkPieceMat  = makeCustomMaterial(
        "Ebano_Peca_Adversaria", Color(0.08, 0.08, 0.10), Color(0.20, 0.22, 0.28), Color(0.75, 0.78, 0.85), 80.0);

    // Moldura e tampo do tabuleiro em y = 1.20
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Moldura_Tabuleiro", woodBorderMat, 8.6, 0.24, 8.6, Transform::translate(6.0, 1.02, 6.0))));
    scene.addObject(std::make_shared<BoundedPlane>(BoundedPlane::rectangle(
        nextId++, "Superficie_Tabuleiro_8x8", boardMat, 8.0, 8.0, Transform::translate(6.0, 1.145, 6.0))));

    // REI DOURADO (CompositeObject com sub-peça explícita "Rei_Crista_Topo" para Pick da coordenada exata!)
    auto king = std::make_shared<CompositeObject>(nextId++, "Rei_Dourado", Transform::translate(5.5, 1.15, 6.5));
    king->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Rei_Base_Cilindro", goldKingMat, Transform::translate(0.0, 0.14, 0.0), 0.46, 0.28)));
    king->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, "Rei_Corpo_Cone", goldKingMat, Transform::translate(0.0, 0.88, 0.0), 0.36, 0.20, 1.20)));
    king->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Rei_Colarinho", goldKingMat, Transform::translate(0.0, 1.54, 0.0), 0.30, 0.12)));
    king->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, "Rei_Coroa", goldKingMat,
        Transform::translate(0.0, 1.78, 0.0) * Transform::rotateX(PI),
        0.30, 0.20, 0.36)));
    king->addChild(std::make_shared<Sphere>(
        nextId++, "Rei_Orbe_Esfera", goldKingMat, Transform::translate(0.0, 2.04, 0.0), 0.14));
    // A famosa "Crista do Rei" (cruz no topo em y_mundo = 1.15 + 2.34 = 3.49!)
    king->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Rei_Crista_Topo_Vertical", goldKingMat, 0.09, 0.36, 0.09, Transform::translate(0.0, 2.30, 0.0))));
    king->addChild(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Rei_Crista_Topo_Horizontal", goldKingMat, 0.28, 0.09, 0.09, Transform::translate(0.0, 2.34, 0.0))));
    scene.addObject(king);

    // RAINHA RUBI
    auto queen = std::make_shared<CompositeObject>(nextId++, "Rainha_Rubi", Transform::translate(4.5, 1.15, 6.5));
    queen->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Rainha_Base", redQueenMat, Transform::translate(0.0, 0.13, 0.0), 0.44, 0.26)));
    queen->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, "Rainha_Corpo", redQueenMat, Transform::translate(0.0, 0.82, 0.0), 0.34, 0.18, 1.12)));
    queen->addChild(std::make_shared<Sphere>(
        nextId++, "Rainha_Topo_Esfera", redQueenMat, Transform::translate(0.0, 1.58, 0.0), 0.24));
    scene.addObject(queen);

    // TORRE ESMERALDA
    auto rook = std::make_shared<CompositeObject>(nextId++, "Torre_Esmeralda", Transform::translate(7.5, 1.15, 6.5));
    rook->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Torre_Base", emeraldRookMat, Transform::translate(0.0, 0.14, 0.0), 0.44, 0.28)));
    rook->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, "Torre_Coluna", emeraldRookMat, Transform::translate(0.0, 0.72, 0.0), 0.32, 0.88)));
    rook->addChild(std::make_shared<Cylinder>(Cylinder::hollow(
        nextId++, "Torre_Coroa_Oca", emeraldRookMat, Transform::translate(0.0, 1.28, 0.0), 0.38, 0.22, 0.26)));
    scene.addObject(rook);

    // PEÃO ORIGINAL E PEÃO ADVERSÁRIO ESPELHADO EM PLANO ARBITRÁRIO (Item 1.4.5!)
    auto makePawn = [&](const std::string& pName,
                        const std::shared_ptr<const Material>& pMat,
                        const Transform& pTrans) {
        auto pawn = std::make_shared<CompositeObject>(nextId++, pName, pTrans);
        pawn->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, pName + "_Base", pMat, Transform::translate(0.0, 0.10, 0.0), 0.34, 0.20)));
        pawn->addChild(std::make_shared<Cone>(Cone::frustum(
            nextId++, pName + "_Corpo", pMat, Transform::translate(0.0, 0.50, 0.0), 0.26, 0.12, 0.60)));
        pawn->addChild(std::make_shared<Sphere>(
            nextId++, pName + "_Cabeca", pMat, Transform::translate(0.0, 0.96, 0.0), 0.20));
        return pawn;
    };

    const Transform whitePawnT = Transform::translate(5.5, 1.15, 7.5);
    const Transform chessMirror = Transform::mirror(Point3(6.0, 1.15, 6.0), Vec3(0.18, 0.0, 1.0));
    scene.addObject(makePawn("Peao_Branco", goldKingMat, whitePawnT));
    scene.addObject(makePawn("Peao_Adversario_Espelhado", darkPieceMat, chessMirror * whitePawnT));

    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.8, 8.2, 8.5), Point3(5.8, 1.5, 6.2) - Point3(5.8, 8.2, 8.5),
        Color(1.0, 0.94, 0.80), 35.0, 20.0, 1.0, 0.01, 0.001, "Spot_Mesa_Xadrez")));
    scene.addLight(std::make_shared<PointLight>(
        Point3(10.2, 6.0, 10.5), Color(0.40, 0.45, 0.58), 1.0, 0.02, 0.002, "Pontual_Preenchimento"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(5.8, 4.6, 11.8),
            Point3(5.8, 2.1, 6.2),
            Point3(5.8, 5.6, 11.8)
        );
        outDefaultCamera->setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }
    return scene;
}

} // namespace cg
