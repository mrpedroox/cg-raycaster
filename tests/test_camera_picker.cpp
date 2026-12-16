#include <cmath>
#include <iostream>
#include "cg/camera/Camera.h"
#include "cg/camera/CameraPresets.h"
#include "cg/math/MathUtils.h"
#include "cg/picking/Picker.h"
#include "cg/scene/TestScenes.h"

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

void testWindowGettersAndZoom() {
    cg::Camera cam;
    const cg::Point3 eye(8.0, 5.0, 12.0);
    const cg::Point3 at(5.0, 3.0, 5.0);
    const cg::Point3 up(8.0, 6.0, 12.0);
    cam.setLookAt(eye, at, up);
    cam.setWindow(1.5, -2.0, 4.0, -1.0, 3.0);

    CHECK(approx(cam.eye().x, 8.0) && approx(cam.eye().y, 5.0) && approx(cam.eye().z, 12.0));
    CHECK(approx(cam.at().x, 5.0) && approx(cam.at().y, 3.0) && approx(cam.at().z, 5.0));
    CHECK(approx(cam.upPoint().x, 8.0) && approx(cam.upPoint().y, 6.0) && approx(cam.upPoint().z, 12.0));
    CHECK(approx(cam.focalDistance(), 1.5));
    CHECK(approx(cam.xmin(), -2.0) && approx(cam.xmax(), 4.0));
    CHECK(approx(cam.ymin(), -1.0) && approx(cam.ymax(), 3.0));

    // Centro da janela = (1.0, 1.0), largura = 6.0, altura = 4.0
    cam.zoom(2.0); // Zoom in -> largura = 3.0, altura = 2.0
    CHECK(approx(0.5 * (cam.xmin() + cam.xmax()), 1.0));
    CHECK(approx(0.5 * (cam.ymin() + cam.ymax()), 1.0));
    CHECK(approx(cam.xmax() - cam.xmin(), 3.0));
    CHECK(approx(cam.ymax() - cam.ymin(), 2.0));

    cam.zoom(0.5); // Zoom out -> restaura largura = 6.0, altura = 4.0
    CHECK(approx(cam.xmin(), -2.0) && approx(cam.xmax(), 4.0));
    CHECK(approx(cam.ymin(), -1.0) && approx(cam.ymax(), 3.0));
}

void testOrthographicProjection() {
    cg::Camera cam;
    cam.setLookAt(cg::Point3(5.0, 4.0, 10.0), cg::Point3(5.0, 4.0, 3.0), cg::Point3(5.0, 5.0, 10.0));
    cam.setWindow(1.0, -2.0, 2.0, -1.5, 1.5);
    cam.setProjection(cg::ProjectionType::Orthographic);

    const cg::Ray rCenter = cam.generateRay(200.0, 150.0, 400, 300);
    const cg::Ray rTopRight = cam.generateRay(400.0, 0.0, 400, 300);
    const cg::Ray rBottomLeft = cam.generateRay(0.0, 300.0, 400, 300);

    // Todos os raios ortograficos sao paralelos a -kc = (0, 0, -1)
    CHECK(approx(rCenter.direction.x, 0.0) && approx(rCenter.direction.y, 0.0) && approx(rCenter.direction.z, -1.0));
    CHECK(approx(rTopRight.direction.x, 0.0) && approx(rTopRight.direction.y, 0.0) && approx(rTopRight.direction.z, -1.0));
    CHECK(approx(rBottomLeft.direction.x, 0.0) && approx(rBottomLeft.direction.y, 0.0) && approx(rBottomLeft.direction.z, -1.0));

    CHECK(approx(rCenter.origin.x, 5.0) && approx(rCenter.origin.y, 4.0) && approx(rCenter.origin.z, 10.0));
    CHECK(approx(rTopRight.origin.x, 7.0) && approx(rTopRight.origin.y, 5.5) && approx(rTopRight.origin.z, 10.0));
    CHECK(approx(rBottomLeft.origin.x, 3.0) && approx(rBottomLeft.origin.y, 2.5) && approx(rBottomLeft.origin.z, 10.0));
}

void testObliqueProjection() {
    cg::Camera cam;
    cam.setLookAt(cg::Point3(5.0, 5.0, 10.0), cg::Point3(5.0, 5.0, 5.0), cg::Point3(5.0, 6.0, 10.0));
    cam.setWindow(1.0, -2.0, 2.0, -2.0, 2.0);
    cam.setProjection(cg::ProjectionType::Oblique);

    // 1. L = 0 deve degenerar exatamente para Ortografica
    cam.setObliqueParams(0.0, cg::degToRad(45.0));
    const cg::Ray rDeg = cam.generateRay(100.0, 50.0, 200, 200);
    CHECK(approx(rDeg.direction.x, 0.0) && approx(rDeg.direction.y, 0.0) && approx(rDeg.direction.z, -1.0));

    // 2. Cavalier (L = 1.0, 45 graus): raio no pixel correspondente a (L*cos(a), L*sin(a)) atinge (5, 5, 9)
    const double L = 1.0;
    const double angle = cg::degToRad(45.0);
    cam.setObliqueParams(L, angle);
    CHECK(approx(cam.obliqueScaleL(), L));
    CHECK(approx(cam.obliqueAngleRad(), angle));

    const double xc = L * std::cos(angle);
    const double yc = L * std::sin(angle);
    const double px = ((xc - cam.xmin()) / (cam.xmax() - cam.xmin())) * 400.0;
    const double py = ((cam.ymax() - yc) / (cam.ymax() - cam.ymin())) * 400.0;

    const cg::Ray r0 = cam.generateRay(px, py, 400, 400);
    const cg::Ray r1 = cam.generateRay(50.0, 350.0, 400, 400);
    // Raios paralelos entre si
    CHECK(approx(r0.direction.x, r1.direction.x) && approx(r0.direction.y, r1.direction.y) && approx(r0.direction.z, r1.direction.z));

    // Intersecao do raio r0 com o plano z = 9.0 deve cair exatamente em (5.0, 5.0, 9.0)
    const double t = (9.0 - r0.origin.z) / r0.direction.z;
    const cg::Point3 hit = r0.at(t);
    CHECK(approx(hit.x, 5.0) && approx(hit.y, 5.0) && approx(hit.z, 9.0));
}

void testSixDofNavigation() {
    cg::Camera cam;
    cam.setLookAt(cg::Point3(6.0, 4.0, 12.0), cg::Point3(6.0, 4.0, 5.0), cg::Point3(6.0, 5.0, 12.0));

    cam.moveLocal(1.0, 2.0, 3.0);
    CHECK(approx(cam.eye().x, 7.0) && approx(cam.eye().y, 6.0) && approx(cam.eye().z, 9.0));
    CHECK(approx(cam.at().x, 7.0) && approx(cam.at().y, 6.0) && approx(cam.at().z, 2.0));

    const cg::Vec3 origRight = cam.right();
    const cg::Vec3 origUp    = cam.up();
    const cg::Vec3 origBack  = cam.back();

    for (int i = 0; i < 4; ++i) {
        cam.yaw(cg::degToRad(90.0));
        CHECK(approx(cam.right().length(), 1.0));
        CHECK(approx(cam.up().length(), 1.0));
        CHECK(approx(cam.back().length(), 1.0));
        CHECK(approx(cg::dot(cam.right(), cam.up()), 0.0));
        CHECK(approx(cg::dot(cam.up(), cam.back()), 0.0));
        CHECK(approx(cg::dot(cam.right(), cam.back()), 0.0));
    }
    CHECK(approx(cam.right().x, origRight.x) && approx(cam.right().y, origRight.y) && approx(cam.right().z, origRight.z));
    CHECK(approx(cam.back().x, origBack.x) && approx(cam.back().y, origBack.y) && approx(cam.back().z, origBack.z));

    for (int i = 0; i < 4; ++i) {
        cam.pitch(cg::degToRad(90.0));
    }
    CHECK(approx(cam.up().x, origUp.x) && approx(cam.up().y, origUp.y) && approx(cam.up().z, origUp.z));

    for (int i = 0; i < 4; ++i) {
        cam.roll(cg::degToRad(90.0));
    }
    CHECK(approx(cam.right().x, origRight.x) && approx(cam.right().y, origRight.y) && approx(cam.right().z, origRight.z));
    CHECK(approx(cam.up().x, origUp.x) && approx(cam.up().y, origUp.y) && approx(cam.up().z, origUp.z));
}

void testCameraPresetsVanishingPointsAndOctant() {
    const cg::CameraPresetId allPresets[] = {
        cg::CameraPresetId::DefaultPerspective,
        cg::CameraPresetId::ZoomIn,
        cg::CameraPresetId::ZoomOut,
        cg::CameraPresetId::OnePointPerspective,
        cg::CameraPresetId::TwoPointPerspective,
        cg::CameraPresetId::ThreePointPerspective,
        cg::CameraPresetId::Orthographic,
        cg::CameraPresetId::ObliqueCavalier,
        cg::CameraPresetId::ObliqueCabinet
    };

    for (const auto id : allPresets) {
        const cg::Camera c = cg::CameraPresets::make(id);
        CHECK(c.eye().x > 0.0 && c.eye().y > 0.0 && c.eye().z > 0.0);

        cg::CameraPresetId parsed = cg::CameraPresetId::DefaultPerspective;
        CHECK(cg::CameraPresets::parseSlug(cg::CameraPresets::presetSlug(id), parsed));
        CHECK(parsed == id);
    }

    const cg::Camera p1 = cg::CameraPresets::make(cg::CameraPresetId::OnePointPerspective);
    CHECK(approx(p1.back().x, 0.0) && approx(p1.back().y, 0.0) && std::abs(p1.back().z) > 0.99);

    const cg::Camera p2 = cg::CameraPresets::make(cg::CameraPresetId::TwoPointPerspective);
    CHECK(std::abs(p2.back().x) > 0.1 && approx(p2.back().y, 0.0) && std::abs(p2.back().z) > 0.1);

    const cg::Camera p3 = cg::CameraPresets::make(cg::CameraPresetId::ThreePointPerspective);
    CHECK(std::abs(p3.back().x) > 0.1 && std::abs(p3.back().y) > 0.1 && std::abs(p3.back().z) > 0.1);
}

void testPicker() {
    cg::Camera cam;
    const cg::Scene scene = cg::TestScenes::buildPrimitivesAndTexture(&cam);

    const int W = 800;
    const int H = 600;

    // Centro da tela mira perto da esfera dourada central
    const cg::PickResult centerPick = cg::Picker::pick(W / 2, H / 2, W, H, cam, scene);
    CHECK(centerPick.hit);
    CHECK(centerPick.record.object != nullptr);
    CHECK(centerPick.record.rootObject != nullptr);
    CHECK(centerPick.record.material != nullptr);
    CHECK(centerPick.record.point.x > 0.0 && centerPick.record.point.y > 0.0 && centerPick.record.point.z > 0.0);

    // Canto superior esquerdo mira o fundo
    const cg::PickResult missPick = cg::Picker::pick(5, 5, W, H, cam, scene);
    CHECK(!missPick.hit);

    // Fora dos limites retorna hit = false
    const cg::PickResult oobPick = cg::Picker::pick(-1, -1, W, H, cam, scene);
    CHECK(!oobPick.hit);
}

void testProjectPointRoundTrip() {
    cg::Camera cam;
    cam.setLookAt(
        cg::Point3(6.0, 4.4, 13.2),
        cg::Point3(6.0, 2.0, 5.5),
        cg::Point3(6.0, 5.4, 13.2)
    );
    cam.setWindow(1.2, -1.2, 1.2, -0.9, 0.9);

    const cg::Point3 target(7.2, 3.1, 4.8);
    const cg::ProjectionType modes[] = {
        cg::ProjectionType::Perspective,
        cg::ProjectionType::Orthographic,
        cg::ProjectionType::Oblique
    };

    for (const auto mode : modes) {
        cam.setProjection(mode);
        if (mode == cg::ProjectionType::Oblique) {
            cam.setObliqueParams(0.5, cg::degToRad(45.0));
        }

        double px = 0.0;
        double py = 0.0;
        CHECK(cam.projectPoint(target, 800, 600, px, py));

        const cg::Ray r = cam.generateRay(px, py, 800, 600);
        const double t  = cg::dot(target - r.origin, r.direction);
        CHECK(t > 0.0);
        CHECK((r.at(t) - target).length() < 1e-6);
    }

    // Ponto atras da camera deve retornar false
    double pxBack = 0.0;
    double pyBack = 0.0;
    cam.setProjection(cg::ProjectionType::Perspective);
    CHECK(!cam.projectPoint(cg::Point3(6.0, 4.4, 15.0), 800, 600, pxBack, pyBack));
}

} // namespace

int main() {
    testWindowGettersAndZoom();
    testOrthographicProjection();
    testObliqueProjection();
    testSixDofNavigation();
    testCameraPresetsVanishingPointsAndOctant();
    testPicker();
    testProjectPointRoundTrip();

    if (g_failures == 0) {
        std::cout << "[PASS] Todos os testes de Membro C (Camera, Projecoes, 6-DOF, Presets e Picker) passaram!\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failures << " falha(s) encontrada(s).\n";
    return 1;
}
