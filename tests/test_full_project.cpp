#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <string>

#include "cg/camera/Camera.h"
#include "cg/geometry/BoundedPlane.h"
#include "cg/geometry/CompositeObject.h"
#include "cg/geometry/Cone.h"
#include "cg/geometry/Cylinder.h"
#include "cg/geometry/Mesh.h"
#include "cg/geometry/Sphere.h"
#include "cg/geometry/Triangle.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/Mat4.h"
#include "cg/math/MathUtils.h"
#include "cg/math/Quaternion.h"
#include "cg/picking/Picker.h"
#include "cg/render/Renderer.h"
#include "cg/scene/FinalScene.h"
#include "cg/scene/TestScenes.h"
#include "cg/transform/Transform.h"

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

void collectLeafTypesAndMaterials(const cg::Object3D* obj,
                                  std::set<std::string>& types,
                                  std::set<std::string>& materials,
                                  bool& hasTexture) {
    if (obj == nullptr) {
        return;
    }
    if (const auto* comp = dynamic_cast<const cg::CompositeObject*>(obj)) {
        for (const auto& c : comp->children()) {
            collectLeafTypesAndMaterials(c.get(), types, materials, hasTexture);
        }
        return;
    }
    types.insert(obj->typeName());
    if (obj->material()) {
        materials.insert(obj->material()->name);
        if (obj->material()->diffuseTexture != nullptr) {
            hasTexture = true;
        }
    }
}

void testMat4QuaternionAndAllTransforms() {
    // 1. Mat4::inverse e composição de Transform
    const cg::Transform t =
        cg::Transform::translate(4.0, 2.0, 5.0) *
        cg::Transform::rotateY(cg::degToRad(37.0)) *
        cg::Transform::scale(1.5, 2.0, 0.75);

    const cg::Mat4 prod = t.matrix() * t.inverse();
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            CHECK(approx(prod.m[r][c], (r == c) ? 1.0 : 0.0, 1e-9));
        }
    }

    // 2. Quaternion: rotação de 90° em torno de +Z leva (1, 0, 0) -> (0, 1, 0)
    const cg::Quaternion qz = cg::Quaternion::fromAxisAngle(cg::Vec3(0.0, 0.0, 1.0), cg::degToRad(90.0));
    const cg::Vec3       rz = qz.rotate(cg::Vec3(1.0, 0.0, 0.0));
    CHECK(approx(rz.x, 0.0) && approx(rz.y, 1.0) && approx(rz.z, 0.0));

    // 3. Rotação em eixo arbitrário passando por P0 preserva o próprio P0
    const cg::Point3 p0(3.5, 1.0, 6.2);
    const cg::Transform arbRot = cg::Transform::rotateArbitraryAxis(p0, cg::Vec3(1.0, 2.0, -1.0), cg::degToRad(53.0));
    const cg::Point3 p0After   = arbRot.transformPoint(p0);
    CHECK(approx(p0After.x, p0.x) && approx(p0After.y, p0.y) && approx(p0After.z, p0.z));

    // 4. Escala e Cisalhamento com Pivô na Base (Max Áudio 2 / Darlan): a base y = 1.0 NÃO sai do lugar!
    const cg::Point3 basePivot(3.0, 1.0, 5.0);
    const cg::Transform scaleBase = cg::Transform::scaleAround(basePivot, 1.0, 2.5, 1.0);
    const cg::Point3 baseAfterScale = scaleBase.transformPoint(basePivot);
    const cg::Point3 topAfterScale  = scaleBase.transformPoint(cg::Point3(3.0, 3.0, 5.0));
    CHECK(approx(baseAfterScale.y, 1.0)); // Não atravessa o chão!
    CHECK(approx(topAfterScale.y, 6.0));  // Cresce 2.5x para cima (1 + 2.5 * 2 = 6)

    const cg::Transform shearBase = cg::Transform::shear(0.5, 0.0, 0.0, 0.0, 0.0, 0.0, basePivot);
    const cg::Point3 baseAfterShear = shearBase.transformPoint(basePivot);
    const cg::Point3 topAfterShear  = shearBase.transformPoint(cg::Point3(3.0, 3.0, 5.0));
    CHECK(approx(baseAfterShear.x, 3.0) && approx(baseAfterShear.y, 1.0));
    CHECK(approx(topAfterShear.x, 4.0) && approx(topAfterShear.y, 3.0));

    // 5. Espelho em plano arbitrário inclinado (Householder): involução (M * M = I) e flipsHandedness = true
    const cg::Transform mir = cg::Transform::mirror(cg::Point3(6.0, 2.0, 6.0), cg::Vec3(1.0, 0.3, 0.5));
    CHECK(mir.flipsHandedness());
    const cg::Point3 origPt(4.2, 3.1, 7.4);
    const cg::Point3 twiceReflected = mir.transformPoint(mir.transformPoint(origPt));
    CHECK(approx(twiceReflected.x, origPt.x) && approx(twiceReflected.y, origPt.y) && approx(twiceReflected.z, origPt.z));
}

void testAllFourPrimitivesAndObjMesh() {
    const auto mat = cg::MaterialLibrary::makeGlossyRedPlastic();

    // Esfera, Cilindro, Cone e Malha .obj transladados para o 1º octante
    cg::Sphere sph(1, "Sph", mat, cg::Transform::translate(5.0, 3.0, 5.0), 1.0);
    cg::HitRecord rec;
    CHECK(sph.intersect(cg::Ray(cg::Point3(5.0, 3.0, 9.0), cg::Vec3(0.0, 0.0, -1.0)), cg::EPSILON, cg::INF, rec));
    CHECK(approx(rec.point.z, 6.0));

    cg::Cylinder cyl = cg::Cylinder::solid(2, "Cyl", mat, cg::Transform::translate(5.0, 3.0, 5.0), 1.0, 2.0);
    CHECK(cyl.intersect(cg::Ray(cg::Point3(5.0, 7.0, 5.0), cg::Vec3(0.0, -1.0, 0.0)), cg::EPSILON, cg::INF, rec));
    CHECK(approx(rec.point.y, 4.0) && approx(rec.normal.y, 1.0));

    cg::Cone cone = cg::Cone::complete(3, "Cone", mat, cg::Transform::translate(5.0, 3.0, 5.0), 1.0, 2.0, true);
    CHECK(cone.intersect(cg::Ray(cg::Point3(5.0, 0.5, 5.0), cg::Vec3(0.0, 1.0, 0.0)), cg::EPSILON, cg::INF, rec));
    CHECK(approx(rec.point.y, 2.0) && approx(rec.normal.y, -1.0));

    cg::Mesh roofMesh = cg::Mesh::loadOBJ(
        4, "RoofOBJ", mat, "models/house_roof.obj", false, cg::Transform::translate(6.0, 3.0, 6.0));
    CHECK(roofMesh.vertexCount() == 6);
    CHECK(roofMesh.triangleCount() >= 8);
    CHECK(roofMesh.worldBounds().isStrictlyInFirstOctant());
    CHECK(approx(roofMesh.worldHighestPoint().y, 3.5));
    CHECK(roofMesh.intersect(cg::Ray(cg::Point3(6.0, 3.0, 10.0), cg::Vec3(0.0, 0.0, -1.0)), cg::EPSILON, cg::INF, rec));
}

void testSahurSceneChecklistAndOctant() {
    CHECK(cg::FinalScene::catalog().size() == 1);
    for (const auto& desc : cg::FinalScene::catalog()) {
        cg::Camera cam;
        const cg::Scene s = cg::FinalScene::build(desc.id, &cam);
        std::string report;
        const bool ok = s.validateFirstOctant(&report);
        if (!ok) {
            std::cerr << "Violacao na cena " << desc.slug << ":\n" << report << "\n";
        }
        CHECK(ok);
        CHECK(cam.eye().x > 0.0 && cam.eye().y > 0.0 && cam.eye().z > 0.0);
    }

    // Verifica que o cenário único "Rua Interditada + Tung Tung Sahur" contém TODOS os requisitos obrigatórios e bônus:
    // Esfera, Cilindro, Cone, Malha, >= 4 materiais, >= 1 textura e 4 tipos de fontes de luz!
    cg::Camera streetCam;
    const cg::Scene street = cg::FinalScene::buildStreetNightV2(&streetCam);
    std::set<std::string> types;
    std::set<std::string> materials;
    bool hasTexture = false;
    for (const auto& obj : street.objects()) {
        collectLeafTypesAndMaterials(obj.get(), types, materials, hasTexture);
    }

    CHECK(types.count("Sphere") >= 1);
    CHECK(types.count("Cylinder") >= 1);
    CHECK(types.count("Cone") >= 1);
    CHECK(types.count("Mesh") >= 1);
    CHECK(materials.size() >= 4);
    CHECK(hasTexture);

    std::set<std::string> lightTypes;
    for (const auto& l : street.lights()) {
        if (l) { lightTypes.insert(l->typeName()); }
    }
    CHECK(lightTypes.count("PointLight") >= 1);
    CHECK(lightTypes.count("SpotLight") >= 1);
    CHECK(lightTypes.count("DirectionalLight") >= 1);

    // Render >= 500x500 do cenário principal
    cg::Renderer renderer;
    cg::RenderConfig cfg;
    cfg.width          = 500;
    cfg.height         = 500;
    cfg.samplesPerAxis = 1;
    cfg.enableShadows  = true;
    const cg::ImageBuffer img = renderer.render(street, streetCam, cfg);
    CHECK(img.width() == 500 && img.height() == 500);

    // Exportação nativa em PNG da imagem da câmera
    const std::string pngOut = "output/test_camera_capture.png";
    CHECK(cg::ImageWriter::savePNG(pngOut, img));
    CHECK(std::filesystem::exists(pngOut));
    {
        std::ifstream in(pngOut, std::ios::binary);
        uint8_t sig[8] = {0};
        in.read(reinterpret_cast<char*>(sig), 8);
        CHECK(in.good());
        CHECK(sig[0] == 0x89u && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G' &&
              sig[4] == 0x0Du && sig[5] == 0x0Au && sig[6] == 0x1Au && sig[7] == 0x0Au);
    }
}

} // namespace

int main() {
    testMat4QuaternionAndAllTransforms();
    testAllFourPrimitivesAndObjMesh();
    testSahurSceneChecklistAndOctant();

    if (g_failures == 0) {
        std::cout << "[PASS] Todos os testes completos do projeto (Transform, Quaternions, 4 Primitivas, .obj e Cenario do Sahur no 1o Octante) passaram!\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failures << " falha(s) encontrada(s).\n";
    return 1;
}
