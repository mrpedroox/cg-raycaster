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
    const int sppAxis = std::max(1, cfg.samplesPerAxis);
    const double invTotalSamples = 1.0 / static_cast<double>(sppAxis * sppAxis);

    ImageBuffer buffer(width, height);

    // Prepara o cache de AABBs de topo na thread principal antes da região paralela OpenMP
    // e limpa logo ao término (100% thread-safe, zero risco de cache defasado fora do render).
    struct ScopedSceneCache {
        const Scene& s;
        explicit ScopedSceneCache(const Scene& sceneRef) : s(sceneRef) { s.rebuildBoundsCache(); }
        ~ScopedSceneCache() { s.clearBoundsCache(); }
    } cacheGuard(scene);

    // Paralelização CPU com OpenMP: cada linha da imagem é independente das demais,
    // e schedule(dynamic, 4) balanceia carga reduzindo contenção em resoluções de preview.
#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Color accumulatedColor(0.0, 0.0, 0.0);

            // Supersampling Anti-Aliasing regular (SSAA N x N):
            // - samplesPerAxis == 1: 1 raio central em (x + 0.5, y + 0.5) (preview rápido na GUI)
            // - samplesPerAxis == 2: 4 sub-raios regulares por pixel (bordas suaves na entrega final)
            for (int sy = 0; sy < sppAxis; ++sy) {
                const double offsetY = (static_cast<double>(sy) + 0.5) / static_cast<double>(sppAxis);
                for (int sx = 0; sx < sppAxis; ++sx) {
                    const double offsetX = (static_cast<double>(sx) + 0.5) / static_cast<double>(sppAxis);

                    const Ray primaryRay = camera.generateRay(
                        static_cast<double>(x) + offsetX,
                        static_cast<double>(y) + offsetY,
                        width,
                        height
                    );

                    HitRecord rec;
                    if (scene.intersect(primaryRay, EPSILON, INF, rec)) {
                        accumulatedColor += PhongShader::shade(rec, scene, cfg.enableShadows);
                    } else {
                        accumulatedColor += scene.backgroundColor();
                    }
                }
            }

            buffer.setPixel(x, y, clampColor(accumulatedColor * invTotalSamples));
        }
    }

    return buffer;
}

} // namespace cg
