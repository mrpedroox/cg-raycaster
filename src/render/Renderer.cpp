#include "cg/render/Renderer.h"

#include <algorithm>
#include "cg/math/MathUtils.h"
#include "cg/render/PhongShader.h"

namespace cg {

ImageBuffer Renderer::render(const Scene& scene,
                             const Camera& camera,
                             const RenderConfig& cfg) const {
    const int width  = std::max(1, cfg.width);
    const int height = std::max(1, cfg.height);

    ImageBuffer buffer(width, height);

    // Paralelização CPU com OpenMP: cada linha da imagem é independente das demais,
    // e schedule(dynamic) balanceia linhas com muitas interseções vs linhas de céu vazio.
#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic)
#endif
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const Ray primaryRay = camera.generateRay(
                static_cast<double>(x) + 0.5,
                static_cast<double>(y) + 0.5,
                width,
                height
            );

            HitRecord rec;
            const Color pixelColor = scene.intersect(primaryRay, EPSILON, INF, rec)
                ? PhongShader::shade(rec, scene, cfg.enableShadows)
                : scene.backgroundColor();

            buffer.setPixel(x, y, clampColor(pixelColor));
        }
    }

    return buffer;
}

} // namespace cg
