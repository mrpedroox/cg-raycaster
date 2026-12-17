#include "cg/scene/TestScenes.h"

#include <utility>

namespace cg {

// ==============================================================================
// MaterialLibrary — 5 Materiais Distintos (Requisito 1.3.2 >= 4 materiais)
// ==============================================================================

std::shared_ptr<Material> MaterialLibrary::makeMatteTerracotta(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.18, 0.08, 0.05);
    mat->kd        = Color(0.82, 0.36, 0.22);
    mat->ks        = Color(0.00, 0.00, 0.00); // Puramente difuso (sem brilho especular)
    mat->shininess = 1.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeGlossyRedPlastic(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.15, 0.02, 0.02);
    mat->kd        = Color(0.80, 0.10, 0.10);
    mat->ks        = Color(1.00, 1.00, 1.00); // Dielétrico/plástico: reflexo especular branco!
    mat->shininess = 64.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makePolishedGold(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.25, 0.20, 0.07);
    mat->kd        = Color(0.75, 0.61, 0.23);
    mat->ks        = Color(0.85, 0.72, 0.40); // Condutor/metal: reflexo especular colorido (dourado)!
    mat->shininess = 110.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeEmeraldCeramic(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.03, 0.14, 0.06);
    mat->kd        = Color(0.12, 0.68, 0.30);
    mat->ks        = Color(0.75, 0.80, 0.75);
    mat->shininess = 32.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeTexturedMaterial(std::shared_ptr<const Texture> texture,
                                                                std::string name,
                                                                const Color& ks,
                                                                double shininess) {
    auto mat            = std::make_shared<Material>();
    mat->name           = std::move(name);
    mat->ka             = Color(0.25, 0.25, 0.25); // Escala física consistente (~25%) modulada por kd da textura
    mat->kd             = Color(1.00, 1.00, 1.00);
    mat->ks             = ks;
    mat->shininess      = shininess;
    mat->diffuseTexture = std::move(texture);
    return mat;
}

} // namespace cg
