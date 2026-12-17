#include "cg/scene/FinalScene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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

// Material com ka elevado para simular lâmpadas acesas no modelo de Phong
std::shared_ptr<Material> makeGlowingLedMaterial(std::string name, const Color& ledColor) {
    return makeCustomMaterial(
        std::move(name),
        Color(ledColor.r * 5.2, ledColor.g * 5.2, ledColor.b * 5.2),
        ledColor,
        Color(0.95, 0.95, 0.90),
        64.0
    );
}

// Hash determinístico [0, 1] para ruído procedural de cascalho, concreto e madeira
double hash2D(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u +
                 static_cast<uint32_t>(y) * 668265263u +
                 seed * 2147483647u;
    h = (h ^ (h >> 13u)) * 1274126177u;
    h = h ^ (h >> 16u);
    return static_cast<double>(h & 0xFFFFu) / 65535.0;
}

// Glifos 5x7 em caixa alta para a placa "PENTUNGAN / POS RONDA"
std::array<uint8_t, 7> glyph5x7(char c) {
    switch (c) {
        case 'A': return {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
        case 'D': return {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E};
        case 'E': return {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F};
        case 'G': return {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E};
        case 'N': return {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11};
        case 'O': return {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        case 'P': return {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10};
        case 'R': return {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11};
        case 'S': return {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E};
        case 'T': return {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04};
        case 'U': return {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E};
        default:  return {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    }
}

void drawTextLine(ImageBuffer& buf,
                  const std::string& text,
                  int startX,
                  int startY,
                  int cellW,
                  int cellH,
                  const Color& fg) {
    for (std::size_t idx = 0; idx < text.size(); ++idx) {
        const auto rows  = glyph5x7(text[idx]);
        const int  baseX = startX + static_cast<int>(idx) * (6 * cellW);
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if ((rows[static_cast<std::size_t>(r)] & (1u << (4 - c))) == 0) {
                    continue;
                }
                for (int dy = 0; dy < cellH; ++dy) {
                    for (int dx = 0; dx < cellW; ++dx) {
                        const int px = baseX + c * cellW + dx;
                        const int py = startY + r * cellH + dy;
                        if (px >= 0 && px < buf.width() && py >= 0 && py < buf.height()) {
                            buf.setPixel(px, py, fg);
                        }
                    }
                }
            }
        }
    }
}

// Gera textura da placa "PENTUNGAN / POS RONDA" (e salva em assets/textures/pos_ronda_sign.ppm)
std::shared_ptr<ImageTexture> makePosRondaSignTexture() {
    const int   W = 512;
    const int   H = 192;
    ImageBuffer buf(W, H);

    const Color bgBase(0.065, 0.062, 0.068);
    const Color borderCol(0.86, 0.80, 0.64);
    const Color outerCol(0.14, 0.10, 0.07);
    const Color textCol(0.96, 0.89, 0.66);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const bool outer = (x < 6 || x >= W - 6 || y < 6 || y >= H - 6);
            if (outer) {
                buf.setPixel(x, y, outerCol);
                continue;
            }
            const bool frame = (x < 12 || x >= W - 12 || y < 12 || y >= H - 12);
            if (frame) {
                buf.setPixel(x, y, borderCol);
                continue;
            }
            const double grain = (hash2D(x / 2, y / 2, 11u) - 0.5) * 0.025;
            buf.setPixel(x, y, clampColor(Color(bgBase.r + grain, bgBase.g + grain, bgBase.b + grain)));
        }
    }

    drawTextLine(buf, "PENTUNGAN", 40, 26, 8, 9, textCol);
    drawTextLine(buf, "POS RONDA", 40, 104, 8, 9, textCol);

#ifdef CG_ASSETS_DIR
    const std::filesystem::path target = std::filesystem::path(CG_ASSETS_DIR) / "textures/pos_ronda_sign.ppm";
#else
    const std::filesystem::path target = std::filesystem::path("assets/textures/pos_ronda_sign.ppm");
#endif
    ImageWriter::savePPM(target.string(), buf, true);
    return std::make_shared<ImageTexture>(buf, true);
}

// Textura procedural de tábuas verticais de madeira para a parede do Pos Ronda
std::shared_ptr<ImageTexture> makeWoodPlankTexture() {
    const int   W = 256;
    const int   H = 256;
    ImageBuffer buf(W, H);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const int    plankIdx   = x / 32;
            const int    inPlank    = x % 32;
            const bool   seam       = (inPlank == 0 || inPlank == 31);
            const double plankShade = 0.88 + 0.22 * hash2D(plankIdx, 0, 31u);
            const double streak     = 0.94 + 0.12 * std::sin(static_cast<double>(x) * 0.65 +
                                                             hash2D(x, y / 12, 47u) * 3.0);
            const double fine       = (hash2D(x, y / 4, 59u) - 0.5) * 0.05;
            double       k          = plankShade * streak + fine;
            if (seam) {
                k *= 0.35;
            }
            const Color col(0.56 * k, 0.34 * k, 0.17 * k);
            buf.setPixel(x, y, clampColor(col));
        }
    }
    return std::make_shared<ImageTexture>(buf, true);
}

// Textura procedural de cascalho/terra noturna para a rua fora da varanda
std::shared_ptr<ImageTexture> makeGravelTexture() {
    const int   W = 512;
    const int   H = 512;
    ImageBuffer buf(W, H);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const double coarse = hash2D(x / 6, y / 6, 71u);
            const double med    = hash2D(x / 2, y / 2, 83u);
            const double fine   = hash2D(x, y, 97u);
            const double pebble = (fine > 0.86) ? 0.18 : 0.0;
            const double val    = 0.20 + 0.14 * coarse + 0.12 * med + 0.08 * fine + pebble;
            const Color  col(val * 1.05, val * 0.84, val * 0.62);
            buf.setPixel(x, y, clampColor(col));
        }
    }
    return std::make_shared<ImageTexture>(buf, true);
}

// Textura procedural de concreto desgastado para o piso da varanda do Pos Ronda
std::shared_ptr<ImageTexture> makeConcreteTexture() {
    const int   W = 256;
    const int   H = 256;
    ImageBuffer buf(W, H);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const double patch = hash2D(x / 16, y / 16, 113u);
            const double med   = hash2D(x / 4, y / 4, 127u);
            const double fine  = hash2D(x, y, 139u);
            double       val   = 0.56 + 0.08 * (patch - 0.5) + 0.06 * (med - 0.5) + 0.05 * (fine - 0.5);
            // Leve junta de dilatação no piso
            if (std::abs(x - 128) <= 1) {
                val *= 0.72;
            }
            const Color col(val * 1.02, val * 0.96, val * 0.86);
            buf.setPixel(x, y, clampColor(col));
        }
    }
    return std::make_shared<ImageTexture>(buf, true);
}

// Textura procedural de telha ondulada (zinco/fibrocimento) para o beiral e casas ao fundo
std::shared_ptr<ImageTexture> makeCorrugatedRoofTexture() {
    const int   W = 256;
    const int   H = 256;
    ImageBuffer buf(W, H);

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const double wave  = 0.5 + 0.5 * std::sin(static_cast<double>(x) * (2.0 * PI / 16.0));
            const double rust  = (hash2D(x / 4, y / 8, 151u) - 0.5) * 0.08;
            const double shade = 0.52 + 0.48 * wave + rust;
            const Color  col(0.42 * shade, 0.27 * shade, 0.18 * shade);
            buf.setPixel(x, y, clampColor(col));
        }
    }
    return std::make_shared<ImageTexture>(buf, true);
}

// Constrói o poste de iluminação esquerdo com braço curvado/angulado, tirante (Quatérnio) e cúpula cônica
std::shared_ptr<CompositeObject> makePosRondaStreetLamp(uint32_t& nextId,
                                                        const std::string& name,
                                                        const Point3& baseOnRoad,
                                                        const std::shared_ptr<const Material>& poleMat,
                                                        const std::shared_ptr<const Material>& hoodMat,
                                                        const std::shared_ptr<const Material>& bulbMat) {
    auto post = std::make_shared<CompositeObject>(
        nextId++,
        name,
        Transform::translate(baseOnRoad.x, baseOnRoad.y, baseOnRoad.z)
    );

    // Pedestal discreto no chão
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Base", poleMat,
        Transform::translate(0.0, 0.09, 0.0),
        0.10, 0.18
    )));

    // Mastro vertical fino (y_local in [0.18, 2.74])
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Mastro", poleMat,
        Transform::translate(0.0, 1.46, 0.0),
        0.048, 2.56
    )));

    // Pescoço inclinado para -X (como na imagem de referência)
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Pescoco_Inclinado", poleMat,
        Transform::translate(-0.17, 2.97, 0.0) * Transform::rotateZ(degToRad(34.0)),
        0.044, 0.62
    )));

    // Braço superior estendendo-se para -X até a luminária
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Braco_Topo", poleMat,
        Transform::translate(-0.56, 3.22, 0.0) * Transform::rotateZ(degToRad(84.0)),
        0.036, 0.56
    )));

    // Tirante diagonal (mão-francesa) rotacionado via Quatérnio em eixo arbitrário (item 1.4.2)
    post->addChild(std::make_shared<Cylinder>(Cylinder::solid(
        nextId++, name + "_Tirante_Quaternio", poleMat,
        Transform::translate(-0.32, 2.96, 0.0) *
            Transform::rotateArbitraryAxis(Point3(0.0, 0.0, 0.0), Vec3(0.05, 0.0, 1.0), degToRad(56.0)),
        0.024, 0.72
    )));

    // Cúpula cônica larga da luminária (Cone / Frustum)
    post->addChild(std::make_shared<Cone>(Cone::frustum(
        nextId++, name + "_Cupula", hoodMat,
        Transform::translate(-0.82, 3.08, 0.0),
        0.34, 0.075, 0.17, false, true
    )));

    // Lâmpada esférica quente brilhante (Sphere)
    post->addChild(std::make_shared<Sphere>(
        nextId++, name + "_Bulbo_Quente", bulbMat,
        Transform::translate(-0.82, 2.96, 0.0),
        0.135
    ));

    return post;
}

// Constrói cabana/warung rústico ao fundo com telhado .obj
std::shared_ptr<CompositeObject> makeRusticBackHouse(uint32_t& nextId,
                                                     const std::string& name,
                                                     const Point3& groundCenter,
                                                     double bodyW,
                                                     double bodyH,
                                                     double bodyD,
                                                     bool openPorchFront,
                                                     const std::shared_ptr<const Material>& wallMat,
                                                     const std::shared_ptr<const Material>& darkInteriorMat,
                                                     const std::shared_ptr<const Material>& roofMat,
                                                     const std::shared_ptr<const Material>& postMat) {
    auto house = std::make_shared<CompositeObject>(
        nextId++,
        name,
        Transform::translate(groundCenter.x, groundCenter.y, groundCenter.z)
    );

    if (openPorchFront) {
        // Parede de fundo recuada (varanda aberta na frente como na casa da esquerda da foto)
        house->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, name + "_Parede_Fundo", wallMat,
            bodyW, bodyH, bodyD * 0.45,
            Transform::translate(0.0, 0.5 * bodyH, -0.28 * bodyD)
        )));
        // Pilares frontais de madeira
        const double px[3] = {-0.46 * bodyW, 0.0, 0.46 * bodyW};
        for (int i = 0; i < 3; ++i) {
            house->addChild(std::make_shared<Cylinder>(Cylinder::solid(
                nextId++, name + "_Pilar_" + std::to_string(i + 1), postMat,
                Transform::translate(px[i], 0.5 * bodyH, 0.42 * bodyD),
                0.055, bodyH
            )));
        }
    } else {
        // Corpo fechado de madeira com vão de porta escuro
        house->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, name + "_Paredes", wallMat,
            bodyW, bodyH, bodyD,
            Transform::translate(0.0, 0.5 * bodyH, 0.0)
        )));
        house->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, name + "_Porta_Escura", darkInteriorMat,
            0.55, 1.15, 0.08,
            Transform::translate(-0.22 * bodyW, 0.58, 0.5 * bodyD + 0.02)
        )));
    }

    // Telhado de duas águas carregado de Wavefront .obj (Item 1.3.1)
    const Transform roofT =
        Transform::translate(0.0, bodyH + 0.36, 0.05) *
        Transform::scale(0.58 * bodyW, 0.78, 0.64 * bodyD);
    house->addChild(std::make_shared<Mesh>(Mesh::loadOBJ(
        nextId++, name + "_Telhado_OBJ", roofMat,
        "models/house_roof.obj",
        false,
        roofT
    )));

    return house;
}

} // namespace

const std::vector<SceneDescriptor>& FinalScene::catalog() {
    static const std::vector<SceneDescriptor> kCatalog = {
        {SceneId::StreetNightV2, "sahur",
         "Pos Ronda (Tung Tung Sahur)",
         "Cenario diurno do Pos Ronda no 1o octante: varanda de concreto, cabana completa de madeira com janela gradeada e teto, placa PENTUNGAN POS RONDA, banco ripado, telhado de caibros, poste com SpotLight, casas .obj ao fundo e Tung Tung Tung Sahur."}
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
    if (slug == "street-v2" || slug == "v2" || slug == "street" ||
        slug == "rua" || slug == "final" || slug == "default" || slug == "pos-ronda") {
        outId = SceneId::StreetNightV2;
        return true;
    }
    return false;
}

Scene FinalScene::build(SceneId /*id*/, Camera* outDefaultCamera) {
    return buildStreetNightV2(outDefaultCamera);
}

// ==============================================================================
// CENÁRIO ÚNICO: POS RONDA NOTURNO COM TUNG TUNG SAHUR
//     Cada transformação do edital aplicada a um objeto temático da cena:
//     - Translação: todos os objetos            - Rotação X/Y/Z: telhado, braço do poste
//     - Quatérnio: tirante diagonal do poste    - Escala: telhados .obj das casas ao fundo
//     - Cisalhamento: estaca de cerca inclinada - Espelho: casa distante espelhada
// ==============================================================================
Scene FinalScene::buildStreetNightV2(Camera* outDefaultCamera) {
    uint32_t nextId = 2000;
    Scene    scene;
    scene.setAmbientLight(Color(0.88, 0.90, 0.95));
    scene.setBackgroundColor(Color(0.55, 0.78, 0.96));

    // ---------------- Materiais & Texturas ----------------
    const auto gravelTex     = makeGravelTexture();
    const auto concreteTex   = makeConcreteTexture();
    const auto woodPlankTex  = makeWoodPlankTexture();
    const auto signTex       = makePosRondaSignTexture();
    const auto corrugatedTex = makeCorrugatedRoofTexture();

    const auto gravelMat = MaterialLibrary::makeTexturedMaterial(
        gravelTex, "Cascalho_Rua_Noturna", Color(0.06, 0.05, 0.04), 8.0);
    const auto concreteMat = MaterialLibrary::makeTexturedMaterial(
        concreteTex, "Concreto_Varanda", Color(0.07, 0.06, 0.05), 10.0);
    const auto curbMat = makeCustomMaterial(
        "Borda_Concreto", Color(0.12, 0.10, 0.09), Color(0.28, 0.25, 0.22), Color(0.03, 0.03, 0.03), 6.0);
    const auto posRondaWallMat = MaterialLibrary::makeTexturedMaterial(
        woodPlankTex, "Madeira_Pos_Ronda", Color(0.10, 0.08, 0.06), 14.0);
    const auto posRondaSignMat = MaterialLibrary::makeTexturedMaterial(
        signTex, "Placa_Pentungan_Pos_Ronda", Color(0.18, 0.16, 0.14), 24.0);
    const auto corrugatedRoofMat = MaterialLibrary::makeTexturedMaterial(
        corrugatedTex, "Telha_Ondulada", Color(0.20, 0.14, 0.09), 20.0);
    const auto rafterWoodMat = makeCustomMaterial(
        "Madeira_Caibros", Color(0.14, 0.09, 0.05), Color(0.42, 0.25, 0.13), Color(0.10, 0.07, 0.05), 12.0);

    const auto trimWoodMat = makeCustomMaterial(
        "Madeira_Moldura", Color(0.16, 0.10, 0.05), Color(0.56, 0.34, 0.16), Color(0.14, 0.10, 0.07), 16.0);
    const auto benchWoodMat = makeCustomMaterial(
        "Madeira_Banco_Pos_Ronda", Color(0.15, 0.09, 0.05), Color(0.50, 0.30, 0.15), Color(0.16, 0.12, 0.08), 18.0);
    const auto darkInteriorMat = makeCustomMaterial(
        "Interior_Escuro", Color(0.02, 0.015, 0.01), Color(0.05, 0.035, 0.025), Color(0.01, 0.01, 0.01), 4.0);
    const auto ironMat = makeCustomMaterial(
        "Ferro_Poste", Color(0.08, 0.07, 0.06), Color(0.20, 0.18, 0.16), Color(0.45, 0.42, 0.38), 48.0);
    const auto hoodMat = makeCustomMaterial(
        "Cupula_Luminaria", Color(0.10, 0.08, 0.06), Color(0.24, 0.20, 0.16), Color(0.55, 0.48, 0.36), 56.0);
    const auto warmBulbMat = makeGlowingLedMaterial("Bulbo_Poste_Quente", Color(1.00, 0.93, 0.72));
    const auto backHouseWallMat = makeCustomMaterial(
        "Madeira_Casa_Fundo", Color(0.12, 0.08, 0.05), Color(0.42, 0.27, 0.15), Color(0.05, 0.04, 0.03), 8.0);
    const auto matSlatsTex = std::make_shared<CheckerTexture>(
        Color(0.06, 0.05, 0.04), Color(0.18, 0.15, 0.12), 16.0, 2.0, false);
    const auto floorMatMaterial = MaterialLibrary::makeTexturedMaterial(
        matSlatsTex, "Tapete_Ripado", Color(0.04, 0.04, 0.04), 6.0);

    // Tung Tung Tung Sahur: tronco de madeira clara, olhos, sobrancelhas e taco de baseball
    const auto sahurWoodMat = makeCustomMaterial(
        "Madeira_Sahur", Color(0.26, 0.17, 0.09), Color(0.80, 0.58, 0.34), Color(0.22, 0.18, 0.12), 18.0);
    const auto batWoodMat = makeCustomMaterial(
        "Madeira_Taco", Color(0.20, 0.12, 0.05), Color(0.62, 0.40, 0.18), Color(0.35, 0.30, 0.22), 40.0);
    const auto eyeWhiteMat = makeCustomMaterial(
        "Olho_Branco", Color(0.30, 0.30, 0.30), Color(0.96, 0.96, 0.96), Color(0.8, 0.8, 0.8), 64.0);
    const auto pupilMat = makeCustomMaterial(
        "Pupila_Preta", Color(0.01, 0.01, 0.01), Color(0.03, 0.03, 0.03), Color(0.6, 0.6, 0.6), 96.0);

    // ---------------- 1. Rua de cascalho e varanda de concreto do Pos Ronda ----------------
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Rua_Cascalho", gravelMat,
        12.20, 0.20, 13.80,
        Transform::translate(6.50, 0.58, 7.90))));

    // Varanda elevada de concreto: topo exatamente em y = 0.80 sob os pés do Sahur
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Varanda_Pos_Ronda", concreteMat,
        9.20, 0.12, 4.55,
        Transform::translate(6.80, 0.74, 12.525))));

    // Borda/meio-fio escuro delimitando a varanda e a rua de cascalho
    scene.addObject(std::make_shared<Mesh>(Mesh::createBox(
        nextId++, "Meio_Fio_Varanda", curbMat,
        9.20, 0.128, 0.06,
        Transform::translate(6.80, 0.744, 10.23))));

    // ---------------- 2. Cabine do Pos Ronda (parede, placa PENTUNGAN POS RONDA e janela gradeada) ----------------
    {
        auto cabin = std::make_shared<CompositeObject>(
            nextId++, "Pos_Ronda_Cabine", Transform::identity());

        // Parede frontal de tábuas voltada para -X (x in [8.18, 8.42], y in [0.80, 3.85], z in [10.25, 14.05])
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Parede_Madeira_Pos_Ronda", posRondaWallMat,
            0.24, 3.05, 3.80,
            Transform::translate(8.30, 2.325, 12.15))));

        // Parede traseira fechando o volume do Pos Ronda (-Z)
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Parede_Fundo_Pos_Ronda", posRondaWallMat,
            3.10, 3.05, 0.22,
            Transform::translate(9.75, 2.325, 10.25))));

        // Parede direita fechando a lateral oposta da cabana (+X)
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Parede_Direita_Pos_Ronda", posRondaWallMat,
            0.24, 3.05, 3.80,
            Transform::translate(11.18, 2.325, 12.15))));

        // Parede frontal (+Z) fechando o volume completo das 4 paredes da cabana
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Parede_Frente_Pos_Ronda", posRondaWallMat,
            3.10, 3.05, 0.22,
            Transform::translate(9.75, 2.325, 13.94))));

        // Pilares de quina de madeira nas 4 arestas da cabana
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Pilar_Quina_Pos_Ronda", rafterWoodMat,
            0.14, 3.05, 0.14,
            Transform::translate(8.16, 2.325, 10.28))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Pilar_Quina_Frente_Esq", rafterWoodMat,
            0.14, 3.05, 0.14,
            Transform::translate(8.16, 2.325, 14.02))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Pilar_Quina_Fundo_Dir", rafterWoodMat,
            0.14, 3.05, 0.14,
            Transform::translate(11.30, 2.325, 10.28))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Pilar_Quina_Frente_Dir", rafterWoodMat,
            0.14, 3.05, 0.14,
            Transform::translate(11.30, 2.325, 14.02))));

        // Teto completo da cabana: laje/forro de madeira + telhado de duas águas (.obj)
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Teto_Laje_Pos_Ronda", rafterWoodMat,
            3.30, 0.14, 4.06,
            Transform::translate(9.74, 3.92, 12.10))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::loadOBJ(
            nextId++, "Teto_Telhado_Pos_Ronda", corrugatedRoofMat,
            "models/house_roof.obj",
            false,
            Transform::translate(9.74, 4.54, 12.10) * Transform::scale(1.78, 1.10, 2.15))));

        // Placa "PENTUNGAN / POS RONDA" acima da janela (face -X)
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Placa_Pos_Ronda", posRondaSignMat,
            0.06, 0.58, 2.10,
            Transform::translate(8.15, 2.95, 11.55))));

        // Janela gradeada recuada abaixo da placa (y in [1.50, 2.58], z in [10.65, 12.50])
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Fundo_Escuro", darkInteriorMat,
            0.04, 1.00, 1.72,
            Transform::translate(8.16, 2.04, 11.58))));

        // Moldura externa de madeira (topo, base, laterais)
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Moldura_Topo", trimWoodMat,
            0.09, 0.08, 1.88,
            Transform::translate(8.14, 2.56, 11.58))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Moldura_Base", trimWoodMat,
            0.09, 0.08, 1.88,
            Transform::translate(8.14, 1.52, 11.58))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Moldura_Esq", trimWoodMat,
            0.09, 1.12, 0.09,
            Transform::translate(8.14, 2.04, 10.68))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Moldura_Dir", trimWoodMat,
            0.09, 1.12, 0.09,
            Transform::translate(8.14, 2.04, 12.48))));

        // Travessa horizontal (bandeira superior com 2 vãos) + montante superior central
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Travessa_Bandeira", trimWoodMat,
            0.08, 0.07, 1.76,
            Transform::translate(8.14, 2.24, 11.58))));
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Montante_Superior", trimWoodMat,
            0.07, 0.28, 0.06,
            Transform::translate(8.14, 2.40, 11.58))));

        // 5 barras verticais da grade de madeira no vão inferior
        const double barZs[5] = {10.94, 11.26, 11.58, 11.90, 12.22};
        for (int i = 0; i < 5; ++i) {
            cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Janela_Barra_" + std::to_string(i + 1), trimWoodMat,
                0.06, 0.66, 0.06,
                Transform::translate(8.14, 1.88, barZs[i]))));
        }

        // Pequeno trinco escuro na lateral esquerda da moldura
        cabin->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Janela_Trinco", ironMat,
            0.05, 0.14, 0.04,
            Transform::translate(8.08, 1.76, 10.68))));

        scene.addObject(cabin);
    }

    // ---------------- 3. Banco de madeira ripado + tapete sob o banco ----------------
    {
        auto bench = std::make_shared<CompositeObject>(
            nextId++, "Banco_Pos_Ronda", Transform::translate(7.75, 0.80, 11.68));

        // 4 pés (dianteiros até o apoio de braço y=0.68; traseiros até o topo do encosto y=0.98)
        const double legZs[2] = {-1.10, 1.10};
        for (int i = 0; i < 2; ++i) {
            const std::string side = (i == 0) ? "Tras" : "Frente";
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Pe_Esq_" + side, benchWoodMat,
                0.08, 0.68, 0.08,
                Transform::translate(-0.29, 0.34, legZs[i]))));
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Pe_Dir_" + side, benchWoodMat,
                0.08, 0.98, 0.08,
                Transform::translate(0.29, 0.49, legZs[i]))));
            // Apoio de braço lateral
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Braco_" + side, benchWoodMat,
                0.68, 0.06, 0.09,
                Transform::translate(-0.02, 0.69, legZs[i]))));
            // Travessa lateral inferior
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Travessa_Lat_" + side, benchWoodMat,
                0.56, 0.06, 0.05,
                Transform::translate(0.0, 0.18, legZs[i]))));
        }

        // 3 tábuas horizontais do assento (y_local = 0.44) + saia frontal
        for (int s = 0; s < 3; ++s) {
            const double sx = -0.22 + s * 0.21;
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Assento_" + std::to_string(s + 1), benchWoodMat,
                0.18, 0.05, 2.34,
                Transform::translate(sx, 0.44, 0.0))));
        }
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Saia_Frontal", benchWoodMat,
            0.05, 0.08, 2.22,
            Transform::translate(-0.28, 0.38, 0.0))));

        // Travessas superior e inferior do encosto + 8 ripas verticais com vãos visíveis
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Encosto_Topo", benchWoodMat,
            0.06, 0.07, 2.26,
            Transform::translate(0.28, 0.96, 0.0))));
        bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Banco_Encosto_Base", benchWoodMat,
            0.06, 0.06, 2.26,
            Transform::translate(0.28, 0.50, 0.0))));

        const int numSlats = 8;
        for (int k = 0; k < numSlats; ++k) {
            const double t  = static_cast<double>(k) / static_cast<double>(numSlats - 1);
            const double sz = -0.92 + t * 1.84;
            bench->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Banco_Ripa_" + std::to_string(k + 1), benchWoodMat,
                0.04, 0.44, 0.11,
                Transform::translate(0.28, 0.73, sz))));
        }

        scene.addObject(bench);
    }

    // Tapete escuro ripado sob o banco (BoundedPlane)
    scene.addObject(std::make_shared<BoundedPlane>(BoundedPlane::rectangle(
        nextId++, "Tapete_Banco", floorMatMaterial,
        0.74, 2.25,
        Transform::translate(7.76, 0.804, 11.68))));

    // ---------------- 4. Telhado/Beiral inclinado do Pos Ronda com caibros aparentes ----------------
    {
        // Pivô em (5.75, 3.60, 12.25) inclinado +6.5° em Z e -7.5° em X para expor o forro e os caibros à câmera
        auto roof = std::make_shared<CompositeObject>(
            nextId++,
            "Telhado_Pos_Ronda",
            Transform::translate(5.75, 3.60, 12.25) *
                Transform::rotateZ(degToRad(6.5)) *
                Transform::rotateX(degToRad(-7.5))
        );

        // Folha ondulada superior
        roof->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Telhado_Chapa_Ondulada", corrugatedRoofMat,
            7.40, 0.06, 4.50,
            Transform::translate(0.0, 0.10, 0.0))));

        // 11 caibros longitudinais aparentes em perspectiva (eixo Z local, convergindo ao fundo como na foto)
        const int numZBeams = 11;
        for (int i = 0; i < numZBeams; ++i) {
            const double t  = static_cast<double>(i) / static_cast<double>(numZBeams - 1);
            const double rx = -3.35 + t * 6.70;
            roof->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Telhado_Caibro_Z_" + std::to_string(i + 1), rafterWoodMat,
                0.085, 0.12, 4.44,
                Transform::translate(rx, 0.01, 0.0))));
        }

        // 5 ripas/vigas transversais (eixo X local)
        const int numXBeams = 5;
        for (int i = 0; i < numXBeams; ++i) {
            const double t  = static_cast<double>(i) / static_cast<double>(numXBeams - 1);
            const double rz = -2.02 + t * 4.04;
            roof->addChild(std::make_shared<Mesh>(Mesh::createBox(
                nextId++, "Telhado_Viga_X_" + std::to_string(i + 1), rafterWoodMat,
                7.30, 0.085, 0.09,
                Transform::translate(0.0, -0.04, rz))));
        }

        // Testeiras de madeira nas bordas do beiral (-X e -Z) + acabamento recortado decorativo
        roof->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Telhado_Testeira_Esq", trimWoodMat,
            0.07, 0.16, 4.50,
            Transform::translate(-3.68, -0.02, 0.0))));
        roof->addChild(std::make_shared<Mesh>(Mesh::createBox(
            nextId++, "Telhado_Testeira_Fundo", trimWoodMat,
            7.40, 0.14, 0.06,
            Transform::translate(0.0, -0.02, -2.23))));

        // Ondulações decorativas (recorte do beiral) ao longo da borda traseira (-Z) visível acima do poste
        const int numScallops = 16;
        for (int i = 0; i < numScallops; ++i) {
            const double t  = static_cast<double>(i) / static_cast<double>(numScallops - 1);
            const double sx = -3.45 + t * 6.30;
            roof->addChild(std::make_shared<Cylinder>(Cylinder::solid(
                nextId++, "Telhado_Recorte_" + std::to_string(i + 1), trimWoodMat,
                Transform::translate(sx, -0.10, -2.23) * Transform::rotateX(degToRad(90.0)),
                0.105, 0.05)));
        }

        scene.addObject(roof);
    }

    // ---------------- 5. Poste de iluminação esquerdo + casas rústicas ao fundo ----------------
    scene.addObject(makePosRondaStreetLamp(
        nextId, "Poste_Iluminacao_Rua", Point3(4.18, 0.68, 6.95),
        ironMat, hoodMat, warmBulbMat));

    // Casa / abrigo rústico à esquerda ao fundo (varanda aberta + telhado .obj)
    scene.addObject(makeRusticBackHouse(
        nextId, "Casa_Fundo_Esquerda", Point3(2.20, 0.68, 3.80),
        3.20, 1.48, 1.90, true,
        backHouseWallMat, darkInteriorMat, corrugatedRoofMat, rafterWoodMat));

    // Casa rústica central-esquerda logo atrás do poste
    scene.addObject(makeRusticBackHouse(
        nextId, "Casa_Fundo_Centro", Point3(4.70, 0.68, 3.55),
        2.10, 1.60, 1.80, false,
        backHouseWallMat, darkInteriorMat, corrugatedRoofMat, rafterWoodMat));

    // Casa distante espelhada (Transform::mirror - item 1.4.5) visível na penumbra atrás do Sahur
    {
        auto mirroredHouse = makeRusticBackHouse(
            nextId, "Casa_Fundo_Espelhada", Point3(4.70, 0.68, 3.55),
            2.10, 1.60, 1.80, false,
            backHouseWallMat, darkInteriorMat, corrugatedRoofMat, rafterWoodMat);
        mirroredHouse->setTransform(
            Transform::mirror(Point3(6.18, 0.68, 4.10), Vec3(1.0, 0.0, -0.10)) * mirroredHouse->transform());
        mirroredHouse->refreshBounds();
        scene.addObject(mirroredHouse);
    }

    // Estaca de madeira inclinada na margem esquerda (Transform::shear com pivô na base - item 1.4.4)
    {
        const Point3 base(1.25, 0.68, 5.80);
        auto fencePost = std::make_shared<CompositeObject>(
            nextId++, "Poste_Cerca_Cisalhado", Transform::identity());
        fencePost->addChild(std::make_shared<Cylinder>(Cylinder::solid(
            nextId++, "Cerca_Estaca", rafterWoodMat,
            Transform::translate(0.0, 0.55, 0.0), 0.06, 1.10)));
        fencePost->setTransform(
            Transform::shear(0.14, 0.0, 0.0, 0.0, 0.0, 0.0, base) *
            Transform::translate(base.x, base.y, base.z));
        fencePost->refreshBounds();
        scene.addObject(fencePost);
    }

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

    // ---------------- 7. Iluminação diurna (Ambiente claro + Sol Direcional + 2 Spot + Pontual) ----------------
    // 1. Spot principal do poste esquerdo iluminando a rua de cascalho e a cabana ao fundo
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(3.36, 3.46, 6.95),
        Point3(3.85, 0.68, 7.25) - Point3(3.36, 3.46, 6.95),
        Color(1.05, 0.88, 0.58), 60.0, 26.0, 1.0, 0.032, 0.006, "Spot_Poste_Rua")));

    // 2. Halo pontual suave logo abaixo da luminária
    scene.addLight(std::make_shared<PointLight>(
        Point3(3.36, 3.32, 6.95),
        Color(0.75, 0.62, 0.40), 1.0, 0.11, 0.016, "Pontual_Poste_Halo"));

    // 3. Luz da varanda do Pos Ronda iluminando o Sahur, o piso de concreto, o banco, a janela e a placa
    scene.addLight(std::make_shared<SpotLight>(SpotLight::fromDegrees(
        Point3(5.60, 3.22, 13.15),
        Point3(6.75, 1.70, 11.40) - Point3(5.60, 3.22, 13.15),
        Color(0.85, 0.76, 0.60), 72.0, 36.0, 1.0, 0.050, 0.009, "Spot_Varanda_Pos_Ronda")));

    // 4. Luz direcional solar de dia
    scene.addLight(std::make_shared<DirectionalLight>(
        Vec3(0.45, -0.72, -0.48), Color(0.72, 0.70, 0.64), "Direcional_Sol_Dia"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(5.60, 1.78, 13.90),
            Point3(6.14, 1.90, 11.40),
            Point3(5.60, 2.78, 13.90)
        );
        outDefaultCamera->setWindow(1.38, -1.28, 1.28, -0.96, 0.96);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }
    return scene;
}

} // namespace cg
