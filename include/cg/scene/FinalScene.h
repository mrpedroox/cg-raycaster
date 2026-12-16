#pragma once

#include <string>
#include <vector>
#include "cg/camera/Camera.h"
#include "cg/scene/Scene.h"

namespace cg {

enum class SceneId {
    BlockedStreetFinal = 0, // Ideia do Vinicius: Rua interditada c/ postes Spot, cones e casas c/ LED
    PrimitivesAndUV    = 1, // As 4 primitivas obrigatórias + 5 materiais + textura UV
    TransformsAndPivot = 2, // Lab de pivôs: Poste no chão, Garrafa na borda da mesa, Shear e Espelho
    CalibrationStudio  = 3, // Caixa ortogonal xadrez p/ 1/2/3 Pontos de Fuga, Orto, Oblíqua e Spot
    ChessCornerPick    = 4, // Tabuleiro c/ Rei (Crista), Rainha, Torre e Peão p/ teste de Pick/Grupo
    StreetNightV2      = 5  // Cópia revisada da Rua: sem formas soltas, mais mobiliário urbano + Tung Tung Sahur
};

struct SceneDescriptor {
    SceneId     id;
    const char* slug;
    const char* title;
    const char* description;
};

class FinalScene {
public:
    static const std::vector<SceneDescriptor>& catalog();
    static bool parseSlug(const std::string& slug, SceneId& outId);
    static Scene build(SceneId id, Camera* outDefaultCamera = nullptr);

    // 1. Cenário Temático Principal (Item 1.1): Rua Interditada à Noite
    static Scene buildBlockedStreet(Camera* outDefaultCamera = nullptr);

    // 1b. Rua Interditada v2 (cópia refinada): toda transformação aplicada a um objeto temático
    static Scene buildStreetNightV2(Camera* outDefaultCamera = nullptr);

    // 3. Laboratório de Transformações e Pontos de Referência (Pivôs)
    static Scene buildTransformsAndPivotLab(Camera* outDefaultCamera = nullptr);

    // 5. Canto de Tabuleiro de Xadrez (Teste de Pick Hierárquico / Crista do Rei)
    static Scene buildChessCorner(Camera* outDefaultCamera = nullptr);
};

} // namespace cg
