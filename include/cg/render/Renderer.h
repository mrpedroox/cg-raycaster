#pragma once

#include "cg/camera/Camera.h"
#include "cg/render/ImageBuffer.h"
#include "cg/scene/Scene.h"

namespace cg {

struct RenderConfig {
    int  width{800};
    int  height{600};
    bool enableShadows{true};
};

class Renderer {
public:
    ImageBuffer render(const Scene& scene, const Camera& camera, const RenderConfig& cfg) const;
};

} // namespace cg
