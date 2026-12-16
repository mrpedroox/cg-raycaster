#pragma once

#include <memory>
#include <string>
#include "cg/camera/Camera.h"
#include "cg/scene/Material.h"
#include "cg/scene/Scene.h"
#include "cg/scene/Texture.h"

namespace cg {

// Catálogo padronizado de materiais de Phong (Requisito 1.3.2: >= 4 materiais distintos)
struct MaterialLibrary {
    // 1. Fosco (Lambertiano puro / argila terracota: ks = 0)
    static std::shared_ptr<Material> makeMatteTerracotta(std::string name = "Matte_Terracotta");

    // 2. Plástico Polido Vermelho (inspirado em scene1.txt do Prof. Creto: ks branco = (1,1,1), m = 64)
    static std::shared_ptr<Material> makeGlossyRedPlastic(std::string name = "Glossy_Red_Plastic");

    // 3. Metal Ouro/Bronze Polido (inspirado em SphereSubdivision do Prof. Creto: ks dourado, m = 100)
    static std::shared_ptr<Material> makePolishedGold(std::string name = "Polished_Gold_Metal");

    // 4. Cerâmica Esmeralda Suave (m = 32)
    static std::shared_ptr<Material> makeEmeraldCeramic(std::string name = "Emerald_Ceramic");

    // 5. Material Texturizado UV (Requisito 1.3.3: diffuseTexture aplicada)
    static std::shared_ptr<Material> makeTexturedMaterial(std::shared_ptr<const Texture> texture,
                                                          std::string name = "UV_Textured_Surface",
                                                          const Color& ks = Color(0.25, 0.25, 0.25),
                                                          double shininess = 24.0);
};

// Cenas técnicas de calibração do Ray Caster estritamente no 1º octante (x > 0, y > 0, z > 0),
// conforme especificado na Seção 1.2 do PLANO.md.
class TestScenes {
public:
    // Cena 1: Piso finito em y = 1.0 + 4 objetos com 4+ materiais distintos (fosco, plástico,
    // ouro metálico, imagem UV test_grid.ppm e piso xadrez), luz ambiente + pontual + sombras.
    static Scene buildPrimitivesAndTexture(Camera* outDefaultCamera = nullptr);

    // Cena 2: Laboratório de iluminação e calibração ortogonal no 1º octante com as 4 fontes:
    // AmbientLight (1.5.4), PointLight (1.5.1), SpotLight (1.5.2, +1.0) e DirectionalLight (1.5.3, +0.5).
    static Scene buildCalibrationBox(Camera* outDefaultCamera = nullptr);
};

} // namespace cg
