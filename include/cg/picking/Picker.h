#pragma once

#include "cg/camera/Camera.h"
#include "cg/geometry/HitRecord.h"
#include "cg/scene/Scene.h"

namespace cg {

struct PickResult {
    bool      hit{false};
    HitRecord record;
};

class Picker {
public:
    static PickResult pick(int pixelX,
                           int pixelY,
                           int imageWidth,
                           int imageHeight,
                           const Camera& camera,
                           const Scene& scene);
};

} // namespace cg
