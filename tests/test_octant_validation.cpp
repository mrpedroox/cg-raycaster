#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

#include "cg/camera/Camera.h"
#include "cg/geometry/CompositeObject.h"
#include "cg/geometry/Object3D.h"
#include "cg/io/ImageTexture.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/MathUtils.h"
#include "cg/render/PhongShader.h"
#include "cg/render/Renderer.h"
#include "cg/scene/DirectionalLight.h"
#include "cg/scene/FinalScene.h"
#include "cg/scene/Material.h"
#include "cg/scene/PointLight.h"
#include "cg/scene/Scene.h"
#include "cg/scene/SpotLight.h"
#include "cg/scene/TestScenes.h"
#include "cg/scene/Texture.h"

namespace {

int g_failures = 0;

bool approx(double a, double b, double tol = 1e-6) {
    return std::abs(a - b) <= tol;
}

#define CHECK(cond)                                                                         \
    do {                                                                                    \
        if (!(cond)) {                                                                      \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " #cond << "\n"; \
            ++g_failures;                                                                   \
        }                                                                                   \
    } while (0)

// Esfera local mínima para testes unitários isolados de iluminação, sombra e 1º octante
class DummySphere final : public cg::Object3D {
public:
    DummySphere(uint32_t id,
                std::string name,
                const cg::Point3& center,
                double radius,
                std::shared_ptr<const cg::Material> mat)
        : Object3D(id, std::move(name), std::move(mat)),
          m_center(center),
          m_radius(radius) {}

    bool intersectLocal(const cg::Ray& ray, double tMin, double tMax, cg::HitRecord& rec) const override {
        const cg::Vec3 oc    = ray.origin - m_center;
        const double   a     = cg::dot(ray.direction, ray.direction);
        const double   halfB = cg::dot(oc, ray.direction);
        const double   c     = cg::dot(oc, oc) - m_radius * m_radius;
        const double   disc  = halfB * halfB - a * c;
        if (disc < 0.0) {
            return false;
        }
        const double s = std::sqrt(disc);
        double       t = (-halfB - s) / a;
        if (t < tMin || t > tMax) {
            t = (-halfB + s) / a;
            if (t < tMin || t > tMax) {
                return false;
            }
        }
        rec.t      = t;
        rec.point  = ray.at(t);
        rec.normal = (rec.point - m_center) / m_radius;
        rec.u      = 0.25;
        rec.v      = 0.75;
        return true;
    }

    cg::AABB localBounds() const override {
        const cg::Vec3 r(m_radius, m_radius, m_radius);
        return cg::AABB(m_center - r, m_center + r);
    }

    const char* typeName() const override { return "DummySphere"; }

private:
    cg::Point3 m_center;
    double     m_radius;
};

void testFirstOctantValidation() {
    auto mat = cg::MaterialLibrary::makeGlossyRedPlastic();

    // 1. Cenário oficial do Sahur DEVE estar 100% no 1º octante (x,y,z > 0)
    cg::Camera cam1;
    const cg::Scene s1 = cg::FinalScene::buildStreetNightV2(&cam1);
    std::string report1;
    CHECK(s1.validateFirstOctant(&report1));
    CHECK(report1.empty());

    // 2. Objeto tocando zero (min.y == 0.0) DEVE falhar (1º octante exige estritamente > 0)
    cg::Scene touchingZeroScene;
    touchingZeroScene.addObject(std::make_shared<DummySphere>(1, "TouchingZero", cg::Point3(3.0, 1.0, 3.0), 1.0, mat));
    std::string errZero;
    CHECK(!touchingZeroScene.validateFirstOctant(&errZero));
    CHECK(!errZero.empty());

    // 3. Objeto cruzando coordenada negativa DEVE falhar
    cg::Scene negativeScene;
    negativeScene.addObject(std::make_shared<DummySphere>(2, "NegativeX", cg::Point3(0.5, 3.0, 3.0), 1.0, mat));
    std::string errNeg;
    CHECK(!negativeScene.validateFirstOctant(&errNeg));
    CHECK(!errNeg.empty());
}

void testAllFourLightSourcesAndRuntimeSetters() {
    // 1. PointLight (1.5.1): direção, distância, atenuação e edição em tempo real
    cg::PointLight ptLight(cg::Point3(3.0, 7.0, 5.0), cg::Color(1.0, 1.0, 1.0), 1.0, 0.0, 0.0, "Lamp");
    const cg::LightSample sPt = ptLight.sampleLi(cg::Point3(3.0, 3.0, 5.0));
    CHECK(approx(sPt.distance, 4.0));
    CHECK(approx(sPt.directionToLight.x, 0.0));
    CHECK(approx(sPt.directionToLight.y, 1.0));
    CHECK(approx(sPt.directionToLight.z, 0.0));
    CHECK(approx(sPt.radiance.r, 1.0));

    // Edição ao vivo (como exigido pelo professor na GUI): posição, intensidade, atenuação e on/off
    ptLight.setPosition(cg::Point3(5.0, 3.0, 5.0));
    ptLight.setIntensity(cg::Color(0.8, 0.4, 0.2));
    ptLight.setAttenuation(1.0, 0.5, 0.0); // dist = 2 -> denom = 1 + 0.5*2 = 2.0 -> fator 0.5
    const cg::LightSample sPtEdited = ptLight.sampleLi(cg::Point3(3.0, 3.0, 5.0));
    CHECK(approx(sPtEdited.distance, 2.0));
    CHECK(approx(sPtEdited.directionToLight.x, 1.0));
    CHECK(approx(sPtEdited.radiance.r, 0.4));

    ptLight.setEnabled(false);
    CHECK(approx(ptLight.sampleLi(cg::Point3(3.0, 3.0, 5.0)).radiance.r, 0.0));

    // 2. DirectionalLight (1.5.3 Bônus): raios vindos de cima (0, -1, 0) -> L = (0, +1, 0), dist = +INF
    cg::DirectionalLight dirLight(cg::Vec3(0.0, -2.0, 0.0), cg::Color(0.6, 0.7, 0.8));
    const cg::LightSample sDir = dirLight.sampleLi(cg::Point3(10.0, 20.0, 30.0));
    CHECK(std::isinf(sDir.distance));
    CHECK(approx(sDir.directionToLight.y, 1.0));
    CHECK(approx(sDir.radiance.g, 0.7));

    // 3. SpotLight (1.5.2 Bônus): centro do cone iluminado, penumbra intermediária e exterior zerado
    cg::SpotLight spot = cg::SpotLight::fromDegrees(
        cg::Point3(5.0, 9.0, 5.0),
        cg::Vec3(0.0, -1.0, 0.0),
        cg::Color(1.0, 1.0, 1.0),
        30.0, // outer
        15.0  // inner
    );
    const cg::LightSample centerHit = spot.sampleLi(cg::Point3(5.0, 3.0, 5.0)); // 0° < 15°
    CHECK(approx(centerHit.radiance.r, 1.0));

    const cg::LightSample penumbraHit = spot.sampleLi(cg::Point3(5.0 + 6.0 * std::tan(cg::degToRad(22.5)), 3.0, 5.0));
    CHECK(penumbraHit.radiance.r > 0.05 && penumbraHit.radiance.r < 0.95);

    const cg::LightSample outsideHit = spot.sampleLi(cg::Point3(15.0, 3.0, 5.0)); // > 30°
    CHECK(approx(outsideHit.radiance.r, 0.0));

    // 4. Criação e remoção dinâmica de fontes de luz e objetos em Scene (suporte à GUI)
    cg::Scene dynScene;
    dynScene.addLight(std::make_shared<cg::PointLight>(cg::Point3(4.0, 4.0, 4.0), cg::Color(1.0, 1.0, 1.0), 1.0, 0.0, 0.0, "Extra1"));
    dynScene.addLight(std::make_shared<cg::PointLight>(cg::Point3(6.0, 4.0, 6.0), cg::Color(0.5, 0.8, 1.0), 1.0, 0.0, 0.0, "Extra2"));
    CHECK(dynScene.lights().size() == 2);
    CHECK(dynScene.removeLight(0));
    CHECK(dynScene.lights().size() == 1);
    CHECK(dynScene.lights()[0]->name() == "Extra2");
    CHECK(!dynScene.removeLight(5));

    auto dynMat = cg::MaterialLibrary::makeGlossyRedPlastic();
    dynScene.addObject(std::make_shared<DummySphere>(10, "Obj1", cg::Point3(3.0, 3.0, 3.0), 0.5, dynMat));
    dynScene.addObject(std::make_shared<DummySphere>(11, "Obj2", cg::Point3(5.0, 3.0, 5.0), 0.5, dynMat));
    CHECK(dynScene.objects().size() == 2);
    CHECK(dynScene.removeObject(0));
    CHECK(dynScene.objects().size() == 1);
    CHECK(dynScene.objects()[0]->name() == "Obj2");
    CHECK(!dynScene.removeObject(4));

    // Remoção de sub-peça individual dentro de um CompositeObject
    auto compGroup = std::make_shared<cg::CompositeObject>(20, "GrupoTeste");
    auto subA      = std::make_shared<DummySphere>(21, "SubA", cg::Point3(2.0, 2.0, 2.0), 0.4, dynMat);
    auto subB      = std::make_shared<DummySphere>(22, "SubB", cg::Point3(4.0, 2.0, 4.0), 0.4, dynMat);
    compGroup->addChild(subA);
    compGroup->addChild(subB);
    CHECK(compGroup->children().size() == 2);
    CHECK(compGroup->removeChild(subA.get()));
    CHECK(compGroup->children().size() == 1);
    CHECK(compGroup->children()[0]->name() == "SubB");
    CHECK(compGroup->worldBounds().isStrictlyInFirstOctant());
    CHECK(!compGroup->removeChild(subA.get()));
}

void testPhongShaderAndHardShadows() {
    auto mat       = std::make_shared<cg::Material>();
    mat->ka        = cg::Color(0.2, 0.2, 0.2);
    mat->kd        = cg::Color(0.6, 0.0, 0.0);
    mat->ks        = cg::Color(0.4, 0.4, 0.4);
    mat->shininess = 32.0;

    cg::Scene scene;
    scene.setAmbientLight(cg::Color(0.5, 0.5, 0.5)); // I_amb = 0.2 * 0.5 = 0.1

    // Esfera alvo em (5, 2, 5), raio 1 -> topo em (5, 3, 5) com normal (0, 1, 0)
    scene.addObject(std::make_shared<DummySphere>(1, "Target", cg::Point3(5.0, 2.0, 5.0), 1.0, mat));
    // Luz diretamente acima em (5, 9, 5)
    scene.addLight(std::make_shared<cg::PointLight>(cg::Point3(5.0, 9.0, 5.0), cg::Color(1.0, 1.0, 1.0)));

    // Raio olhando de cima para baixo acertando o topo (5, 3, 5): N=(0,1,0), L=(0,1,0), V=(0,1,0), R=(0,1,0)
    const cg::Ray viewRay(cg::Point3(5.0, 8.0, 5.0), cg::Vec3(0.0, -1.0, 0.0));
    cg::HitRecord rec;
    CHECK(scene.intersect(viewRay, cg::EPSILON, cg::INF, rec));

    // Sem obstáculo: I_r = amb(0.1) + diff(0.6*1) + spec(0.4*1) = 1.0 (clampado); I_g = 0.1 + 0 + 0.4 = 0.5
    const cg::Color litColor = cg::PhongShader::shade(rec, scene, true);
    CHECK(approx(litColor.r, 1.0));
    CHECK(approx(litColor.g, 0.5));

    // Adiciona esfera bloqueadora ENTRE o alvo e a luz em (5, 6, 5) -> sombra dura!
    scene.addObject(std::make_shared<DummySphere>(2, "Blocker", cg::Point3(5.0, 6.0, 5.0), 0.8, mat));
    const cg::Color shadowedColor = cg::PhongShader::shade(rec, scene, true);
    // Na sombra, sobra APENAS a luz ambiente (0.1, 0.1, 0.1) — e sem Shadow Acne no caso sem bloqueador!
    CHECK(approx(shadowedColor.r, 0.1));
    CHECK(approx(shadowedColor.g, 0.1));
    CHECK(approx(shadowedColor.b, 0.1));
}

void testTexturesAndRenderer500x500() {
    // 1. CheckerTexture procedural
    const cg::CheckerTexture checker(cg::Color(1.0, 1.0, 1.0), cg::Color(0.0, 0.0, 0.0), 2.0, 2.0, false);
    const cg::Color c0 = checker.sample(0.1, 0.1, cg::Point3()); // iu=0, iv=0 -> par
    const cg::Color c1 = checker.sample(0.6, 0.1, cg::Point3()); // iu=1, iv=0 -> ímpar
    CHECK(approx(c0.r, 1.0));
    CHECK(approx(c1.r, 0.0));

    // 2. Round-trip PPM -> ImageTexture com verificação da inversão vertical (1 - v)
    cg::ImageBuffer tiny(2, 2);
    tiny.setPixel(0, 0, cg::Color(1.0, 0.0, 0.0)); // Topo-esquerda (u=0, v=1) = Vermelho
    tiny.setPixel(0, 1, cg::Color(0.0, 1.0, 0.0)); // Base-esquerda (u=0, v=0) = Verde
    tiny.setPixel(1, 0, cg::Color(0.0, 0.0, 1.0));
    tiny.setPixel(1, 1, cg::Color(1.0, 1.0, 0.0));

    const std::string tempPpm = "output/test_uv_roundtrip.ppm";
    CHECK(cg::ImageWriter::savePPM(tempPpm, tiny, true));

    const cg::ImageTexture loadedTex(tempPpm, false);
    CHECK(loadedTex.isValid());
    const cg::Color bottomLeft = loadedTex.sample(0.0, 0.0, cg::Point3()); // v=0 -> linha inferior (Verde)
    const cg::Color topLeft    = loadedTex.sample(0.0, 0.999, cg::Point3()); // v~1 -> linha superior (Vermelho)
    CHECK(bottomLeft.g > 0.95 && bottomLeft.r < 0.05);
    CHECK(topLeft.r > 0.95 && topLeft.g < 0.05);

    // 3. Renderer OpenMP >= 500x500 (Requisito 6) + SSAA no cenário do Sahur
    cg::Camera cam;
    const cg::Scene sahurScene = cg::FinalScene::buildStreetNightV2(&cam);
    cg::Renderer renderer;

    cg::RenderConfig cfg;
    cfg.width          = 500;
    cfg.height         = 500;
    cfg.samplesPerAxis = 1;
    cfg.enableShadows  = true;

    const cg::ImageBuffer rendered = renderer.render(sahurScene, cam, cfg);
    CHECK(rendered.width() == 500 && rendered.height() == 500);
    CHECK(cg::ImageWriter::savePPM("output/m2_sahur_500x500.ppm", rendered, true));

    // Render adicional 800x600 com SSAA 2x2 (SpotLight + DirectionalLight + PointLight + Ambiente)
    cg::RenderConfig hqCfg;
    hqCfg.width          = 800;
    hqCfg.height         = 600;
    hqCfg.samplesPerAxis = 2; // SSAA 2x2 (4 sub-raios por pixel)
    hqCfg.enableShadows  = true;

    const cg::ImageBuffer hqRendered = renderer.render(sahurScene, cam, hqCfg);
    CHECK(hqRendered.width() == 800 && hqRendered.height() == 600);
    CHECK(cg::ImageWriter::savePPM("output/m3_sahur_ssaa.ppm", hqRendered, true));
}

} // namespace

int main() {
    testFirstOctantValidation();
    testAllFourLightSourcesAndRuntimeSetters();
    testPhongShaderAndHardShadows();
    testTexturesAndRenderer500x500();

    if (g_failures == 0) {
        std::cout << "[PASS] Todos os testes de Membro B (1o octante, 4 luzes, Phong, sombras, texturas e render >=500x500) passaram!\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failures << " falha(s) encontrada(s).\n";
    return 1;
}
