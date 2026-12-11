#pragma once

#include "cg/camera/Camera.h"
#include "cg/render/ImageBuffer.h"
#include "cg/scene/Scene.h"

namespace cg {

struct RenderConfig {
    int  width{800};
    int  height{600};
    int  samplesPerAxis{1}; // 1 = rápido; 2 = SSAA 2x2 para entrega final
    bool enableShadows{true};
};

class Renderer {
public:
    ImageBuffer render(const Scene& scene, const Camera& camera, const RenderConfig& cfg) const;
};

} // namespace cg
