#pragma once

#include <string>
#include <vector>
#include "cg/camera/Camera.h"
#include "cg/scene/Scene.h"

namespace cg {

enum class SceneId {
    StreetNightV2 = 0 // Cenário único: Rua Interditada Noturna com o Tung Tung Sahur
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

    // Cenário Temático Único (Item 1.1): Rua Interditada Noturna com Tung Tung Sahur
    static Scene buildStreetNightV2(Camera* outDefaultCamera = nullptr);
};

} // namespace cg
