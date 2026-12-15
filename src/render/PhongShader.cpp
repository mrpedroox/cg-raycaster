#include "cg/render/PhongShader.h"

#include <algorithm>
#include <cmath>
#include "cg/geometry/Ray.h"
#include "cg/math/MathUtils.h"
#include "cg/scene/Material.h"

namespace cg {

Color PhongShader::shade(const HitRecord& rec,
                         const Scene& scene,
                         bool enableShadows) {
    static const Material kFallbackMaterial{};
    const Material& mat = (rec.material != nullptr) ? *rec.material : kFallbackMaterial;

    // Coeficiente difuso efetivo: usa textura UV se o material possuir diffuseTexture (item 1.3.3),
    // caso contrário usa a cor difusa constante mat.kd (item 1.3.2).
    const Color kd = mat.evaluateKd(rec.u, rec.v, rec.point);

    // Se o material tem textura mas ka padrão muito neutro, modulamos o ambiente suavemente
    // quando diffuseTexture está presente para não lavar as áreas sombreadas da textura.
    const Color effectiveKa = mat.diffuseTexture ? hadamard(mat.ka, kd) : mat.ka;

    // 1. Parcela Ambiente (Requisito 1.5.4): I_amb = Ka ⊙ I_a
    Color totalColor = hadamard(effectiveKa, scene.ambientLight());

    const Vec3 N = rec.normal.normalized();
    const Vec3 V = rec.viewDir.normalized();

    // Origem deslocada do raio de sombra ao longo da normal para eliminar Shadow Acne (Armadilha #1)
    const Point3 shadowOrigin = rec.point + N * SHADOW_BIAS;

    // 2. Soma sobre todas as fontes luminosas ativas da cena (Pontual, Spot, Direcional)
    for (const auto& light : scene.lights()) {
        if (!light || !light->enabled()) {
            continue;
        }

        const LightSample sample = light->sampleLi(rec.point);

        // Ignora luzes com radiância nula (ex.: ponto fora do cone da SpotLight ou luz apagada)
        if (sample.radiance.r <= 0.0 && sample.radiance.g <= 0.0 && sample.radiance.b <= 0.0) {
            continue;
        }

        const Vec3   L     = sample.directionToLight;
        const double ndotl = dot(N, L);

        // Se a luz incide por trás da superfície (cos θ <= 0), não há contribuição direta
        // (evita vazamento especular na borda traseira, alinhado ao PyRayCasting do Prof. Creto)
        if (ndotl <= 0.0) {
            continue;
        }

        // 3. Teste de Sombra (Requisito 4): verifica se há qualquer obstáculo entre P e a fonte
        if (enableShadows) {
            const double maxShadowDist = std::isinf(sample.distance)
                                             ? INF
                                             : (sample.distance - SHADOW_BIAS);
            if (maxShadowDist > SHADOW_BIAS) {
                const Ray shadowRay(shadowOrigin, L);
                if (scene.occluded(shadowRay, SHADOW_BIAS, maxShadowDist)) {
                    continue; // Ponto está na sombra desta fonte luminosa!
                }
            }
        }

        // 4. Parcela Difusa de Lambert: I_diff = (Kd ⊙ I_L) * max(0, N · L)
        const Color diffuse = hadamard(kd, sample.radiance) * ndotl;

        // 5. Parcela Especular de Phong: I_spec = (Ks ⊙ I_L) * max(0, R · V)^m
        // onde R = 2 * (N · L) * N - L é o reflexo espelhado unitário da direção da luz.
        // Só existe brilho especular se Ks > 0 e o reflexo R apontar para o hemisfério do observador (R · V > 0).
        Color specular(0.0, 0.0, 0.0);
        if (mat.ks.r > 0.0 || mat.ks.g > 0.0 || mat.ks.b > 0.0) {
            const Vec3   R     = (N * (2.0 * ndotl) - L).normalized();
            const double rdotv = dot(R, V);
            if (rdotv > 0.0) {
                const double specTerm = std::pow(rdotv, std::max(0.0, mat.shininess));
                specular = hadamard(mat.ks, sample.radiance) * specTerm;
            }
        }

        totalColor += diffuse + specular;
    }

    return clampColor(totalColor);
}

} // namespace cg
