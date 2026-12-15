#include "cg/picking/Picker.h"

#include "cg/math/MathUtils.h"

namespace cg {

PickResult Picker::pick(int pixelX,
                        int pixelY,
                        int imageWidth,
                        int imageHeight,
                        const Camera& camera,
                        const Scene& scene) {
    PickResult result;
    if (imageWidth <= 0 || imageHeight <= 0 ||
        pixelX < 0 || pixelX >= imageWidth ||
        pixelY < 0 || pixelY >= imageHeight) {
        return result;
    }

    const Ray ray = camera.generateRay(
        static_cast<double>(pixelX) + 0.5,
        static_cast<double>(pixelY) + 0.5,
        imageWidth,
        imageHeight
    );

    result.hit = scene.intersect(ray, EPSILON, INF, result.record);
    return result;
}

} // namespace cg
