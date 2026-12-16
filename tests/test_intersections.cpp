/*
Valida o pipeline completo de Object3D::intersect (incluindo HitRecord::viewDir, frontFace, object, rootObject e material), 
todas as primitivas analíticas (Sphere, Cylinder, Cone, BoundedPlane, Triangle), 
malhas geradas via MeshBuilder, CompositeObject e 
carregamento de arquivo .obj via ObjLoader (com arquivo temporário criado e removido automaticamente).
*/
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include "cg/geometry/BoundedPlane.h"
#include "cg/geometry/CompositeObject.h"
#include "cg/geometry/Cone.h"
#include "cg/geometry/Cylinder.h"
#include "cg/geometry/HitRecord.h"
#include "cg/geometry/Mesh.h"
#include "cg/geometry/MeshBuilder.h"
#include "cg/geometry/Ray.h"
#include "cg/geometry/Sphere.h"
#include "cg/geometry/Triangle.h"
#include "cg/io/ObjLoader.h"
#include "cg/math/MathUtils.h"
#include "cg/math/Vec3.h"
#include "cg/scene/Material.h"
#include "cg/transform/Transform.h"

namespace {

int g_failures = 0;

constexpr double kTol = 1e-5;

bool approxEqual(double a, double b, double eps = kTol) {
    return std::abs(a - b) <= eps;
}

bool vecApproxEqual(const cg::Vec3& a, const cg::Vec3& b, double eps = kTol) {
    return approxEqual(a.x, b.x, eps) &&
           approxEqual(a.y, b.y, eps) &&
           approxEqual(a.z, b.z, eps);
}

bool pointApproxEqual(const cg::Point3& a, const cg::Point3& b, double eps = kTol) {
    return approxEqual(a.x, b.x, eps) &&
           approxEqual(a.y, b.y, eps) &&
           approxEqual(a.z, b.z, eps);
}

#define EXPECT_TRUE(cond)                                                                      \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::cerr << "[FALHA] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n"; \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_NEAR(actual, expected, eps)                                                     \
    do {                                                                                       \
        const double _a = (actual);                                                            \
        const double _e = (expected);                                                          \
        if (!approxEqual(_a, _e, (eps))) {                                                     \
            std::cerr << "[FALHA] " << __FILE__ << ":" << __LINE__ << " -> " << #actual        \
                      << " = " << _a << " (esperado " << _e << ")\n";                          \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_VEC_NEAR(actual, expected, eps)                                                 \
    do {                                                                                       \
        const cg::Vec3 _a = (actual);                                                          \
        const cg::Vec3 _e = (expected);                                                        \
        if (!vecApproxEqual(_a, _e, (eps))) {                                                  \
            std::cerr << "[FALHA] " << __FILE__ << ":" << __LINE__ << " -> " << #actual        \
                      << " = (" << _a.x << ", " << _a.y << ", " << _a.z << ")"                 \
                      << " (esperado (" << _e.x << ", " << _e.y << ", " << _e.z << "))\n";     \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (false)

#define EXPECT_POINT_NEAR(actual, expected, eps)                                               \
    do {                                                                                       \
        const cg::Point3 _a = (actual);                                                        \
        const cg::Point3 _e = (expected);                                                      \
        if (!pointApproxEqual(_a, _e, (eps))) {                                                \
            std::cerr << "[FALHA] " << __FILE__ << ":" << __LINE__ << " -> " << #actual        \
                      << " = (" << _a.x << ", " << _a.y << ", " << _a.z << ")"                 \
                      << " (esperado (" << _e.x << ", " << _e.y << ", " << _e.z << "))\n";     \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (false)

std::shared_ptr<cg::Material> makeTestMaterial(const std::string& name) {
    auto m       = std::make_shared<cg::Material>();
    m->name      = name;
    m->kd        = cg::Color(0.8, 0.2, 0.2);
    m->ks        = cg::Color(0.5, 0.5, 0.5);
    m->shininess = 32.0;
    return m;
}

void testSphereAndHemisphere() {
    auto mat = makeTestMaterial("esfera_mat");
    cg::Sphere sphere(1, "esfera", mat, cg::Transform::translate(5.0, 4.0, 3.0), 2.0);

    // Hit frontal externo
    const cg::Ray ray(cg::Point3(5.0, 4.0, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    cg::HitRecord rec;
    EXPECT_TRUE(sphere.intersect(ray, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 5.0, kTol);
    EXPECT_POINT_NEAR(rec.point, cg::Point3(5.0, 4.0, 5.0), kTol);
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 0.0, 1.0), kTol);
    EXPECT_VEC_NEAR(rec.viewDir, cg::Vec3(0.0, 0.0, 1.0), kTol);
    EXPECT_TRUE(rec.frontFace);
    EXPECT_TRUE(rec.object == &sphere);
    EXPECT_TRUE(rec.rootObject == &sphere);
    EXPECT_TRUE(rec.material == mat.get());

    // Raio originando DENTRO da esfera (frontFace == false, normal apontando para dentro)
    const cg::Ray insideRay(cg::Point3(5.0, 4.0, 3.0), cg::Vec3(1.0, 0.0, 0.0));
    cg::HitRecord insideRec;
    EXPECT_TRUE(sphere.intersect(insideRay, 0.001, 100.0, insideRec));
    EXPECT_NEAR(insideRec.t, 2.0, kTol);
    EXPECT_TRUE(!insideRec.frontFace);
    EXPECT_VEC_NEAR(insideRec.normal, cg::Vec3(-1.0, 0.0, 0.0), kTol);

    // Semiesfera superior (y in [0, R]): raio na metade inferior deve atravessar sem acertar
    cg::Sphere hemi = cg::Sphere::hemisphere(
        2, "cupula", mat, cg::Transform::translate(5.0, 4.0, 3.0), 2.0
    );
    const cg::Ray lowerRay(cg::Point3(5.0, 3.0, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(!hemi.intersect(lowerRay, 0.001, 100.0, rec));

    const cg::Ray upperRay(cg::Point3(5.0, 5.0, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(hemi.intersect(upperRay, 0.001, 100.0, rec));
}

void testCylinders() {
    auto mat = makeTestMaterial("cilindro_mat");

    // 1. Cilindro maciço: raio vertical de cima para baixo deve atingir a tampa superior (+Y)
    cg::Cylinder solid = cg::Cylinder::solid(
        10, "cil_macico", mat, cg::Transform::translate(4.0, 3.0, 4.0), 1.5, 4.0
    );
    cg::HitRecord rec;
    const cg::Ray topRay(cg::Point3(4.0, 10.0, 4.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(solid.intersect(topRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 5.0, kTol); // Topo em y = 3 + 2 = 5
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 1.0, 0.0), kTol);

    // 2. Cilindro aberto (sem tampas): mesmo raio pelo eixo Y passa direto sem acertar
    cg::Cylinder openCyl = cg::Cylinder::open(
        11, "cil_aberto", mat, cg::Transform::translate(4.0, 3.0, 4.0), 1.5, 4.0
    );
    EXPECT_TRUE(!openCyl.intersect(topRay, 0.001, 100.0, rec));

    // 3. Cilindro oco com parede (outer=2.0, inner=1.0): raio horizontal cruza parede externa e interna
    cg::Cylinder hollow = cg::Cylinder::hollow(
        12, "cil_oco", mat, cg::Transform::translate(5.0, 3.0, 5.0), 2.0, 1.0, 4.0
    );
    const cg::Ray sideRay(cg::Point3(5.0, 3.0, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(hollow.intersect(sideRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 3.0, kTol); // Parede externa em z = 5 + 2 = 7
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 0.0, 1.0), kTol);

    // Raio pelo furo central (x = 5.0, z = 5.0) em Y passa livre
    const cg::Ray holeRay(cg::Point3(5.0, 10.0, 5.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(!hollow.intersect(holeRay, 0.001, 100.0, rec));
}

void testCones() {
    auto mat = makeTestMaterial("cone_mat");

    // 1. Cone completo: base em y = 1.0 (raio 2.0), ápice em y = 5.0
    cg::Cone cone = cg::Cone::complete(
        20, "cone", mat, cg::Transform::translate(4.0, 3.0, 4.0), 2.0, 4.0, true
    );
    cg::HitRecord rec;

    // Raio horizontal na metade da altura (y = 3.0): raio local esperado r = 1.0 -> z = 4 + 1 = 5.0
    const cg::Ray midRay(cg::Point3(4.0, 3.0, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(cone.intersect(midRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 5.0, kTol);
    EXPECT_POINT_NEAR(rec.point, cg::Point3(4.0, 3.0, 5.0), kTol);

    // Normal inclinada: slope = -2/4 = -0.5 -> vetor (0, 0.5, 1) normalizado
    const cg::Vec3 expectedNormal = cg::Vec3(0.0, 0.5, 1.0).normalized();
    EXPECT_VEC_NEAR(rec.normal, expectedNormal, kTol);

    // 2. Tronco de cone (frustum): tampa superior em y = 5.0 (raio 1.0)
    cg::Cone frustum = cg::Cone::frustum(
        21, "tronco_cone", mat, cg::Transform::translate(4.0, 3.0, 4.0), 2.0, 1.0, 4.0, true, true
    );
    const cg::Ray topRay(cg::Point3(4.5, 10.0, 4.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(frustum.intersect(topRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 5.0, kTol);
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 1.0, 0.0), kTol);
}

void testBoundedPlaneAndTriangle() {
    auto mat = makeTestMaterial("plano_mat");

    // Retângulo 4x6 no plano y = 2.0
    cg::BoundedPlane rect = cg::BoundedPlane::rectangle(
        30, "chao", mat, 4.0, 6.0, cg::Transform::translate(5.0, 2.0, 5.0)
    );
    cg::HitRecord rec;
    const cg::Ray hitRect(cg::Point3(6.0, 6.0, 7.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(rect.intersect(hitRect, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 4.0, kTol);
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 1.0, 0.0), kTol);

    // Fora dos limites em X (5.0 + 3.0 = 8.0 > 5.0 + 2.0)
    const cg::Ray missRect(cg::Point3(8.0, 6.0, 5.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(!rect.intersect(missRect, 0.001, 100.0, rec));

    // Disco anelar (outer=3.0, inner=1.0)
    cg::BoundedPlane ring = cg::BoundedPlane::disk(
        31, "anel", mat, 3.0, cg::Transform::translate(5.0, 2.0, 5.0), 1.0
    );
    const cg::Ray holeRay(cg::Point3(5.2, 6.0, 5.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(!ring.intersect(holeRay, 0.001, 100.0, rec));
    const cg::Ray ringRay(cg::Point3(7.0, 6.0, 5.0), cg::Vec3(0.0, -1.0, 0.0));
    EXPECT_TRUE(ring.intersect(ringRay, 0.001, 100.0, rec));

    // Triângulo individual
    cg::Triangle tri(
        32, "tri", mat,
        cg::Point3(1.0, 1.0, 2.0),
        cg::Point3(5.0, 1.0, 2.0),
        cg::Point3(3.0, 4.0, 2.0)
    );
    const cg::Ray triRay(cg::Point3(3.0, 2.0, 6.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(tri.intersect(triRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 4.0, kTol);
    EXPECT_VEC_NEAR(rec.normal, cg::Vec3(0.0, 0.0, 1.0), kTol);
}

void testMeshBuilderCompositeAndObjLoader() {
    auto matBox = makeTestMaterial("mat_box");
    auto matPyr = makeTestMaterial("mat_pyr");

    // 1. MeshBuilder fluente: caixa + pirâmide no topo
    cg::MeshBuilder builder;
    builder.addBox(2.0, 2.0, 2.0)
           .addPyramid(2.0, 1.5, 2.0, cg::Transform::translate(0.0, 1.75, 0.0));

    cg::Mesh house = builder.build(
        40, "casa_mesh", matBox, cg::Transform::translate(4.0, 2.0, 4.0), false
    );
    EXPECT_TRUE(house.triangleCount() == 18u);
    EXPECT_POINT_NEAR(house.worldHighestPoint(), cg::Point3(4.0, 4.5, 4.0), kTol);

    cg::HitRecord rec;
    const cg::Ray roofRay(cg::Point3(4.0, 3.8, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(house.intersect(roofRay, 0.001, 100.0, rec));
    EXPECT_TRUE(rec.object == &house);

    // 2. CompositeObject: valida hierarquia de transformações e distinção object vs rootObject
    auto group = std::make_shared<cg::CompositeObject>(
        50, "grupo_poste", cg::Transform::translate(6.0, 1.0, 6.0)
    );
    auto baseCyl = std::make_shared<cg::Cylinder>(
        cg::Cylinder::solid(51, "haste", matBox, cg::Transform::translate(0.0, 1.5, 0.0), 0.2, 3.0)
    );
    auto topBulb = std::make_shared<cg::Sphere>(
        52, "globo", matPyr, cg::Transform::translate(0.0, 3.5, 0.0), 0.6
    );
    group->addChild(baseCyl);
    group->addChild(topBulb);

    const cg::Ray bulbRay(cg::Point3(6.0, 4.5, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(group->intersect(bulbRay, 0.001, 100.0, rec));
    EXPECT_TRUE(rec.object == topBulb.get());
    EXPECT_TRUE(rec.rootObject == group.get());
    EXPECT_TRUE(rec.material == matPyr.get());
    EXPECT_POINT_NEAR(rec.point, cg::Point3(6.0, 4.5, 6.6), kTol);

    // 3. ObjLoader: cria arquivo .obj temporário com quad, índices negativos e normalização
    const std::filesystem::path tmpObj =
        std::filesystem::temp_directory_path() / "cg_raycaster_unit_test.obj";
    {
        std::ofstream out(tmpObj);
        out << "# Tetraedro / quad simples de teste\n"
            << "v 0.0 0.0 0.0\n"
            << "v 4.0 0.0 0.0\n"
            << "v 4.0 4.0 0.0\n"
            << "v 0.0 4.0 0.0\n"
            << "f -4 -3 -2 -1\n"; // Quad usando índices negativos
    }

    cg::ObjLoadOptions opts;
    opts.normalizeScale = true; // Maior dimensão (4.0) vira 1.0
    opts.centerOnBase   = true; // X em [-0.5, 0.5], Y em [0.0, 1.0], Z = 0

    cg::Mesh loaded = cg::ObjLoader::load(
        60, "obj_quad", matBox, tmpObj.string(), cg::Transform::translate(3.0, 2.0, 3.0), opts
    );
    std::filesystem::remove(tmpObj);

    EXPECT_TRUE(loaded.triangleCount() == 2);
    const cg::Ray objRay(cg::Point3(3.0, 2.5, 8.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(loaded.intersect(objRay, 0.001, 100.0, rec));
    EXPECT_NEAR(rec.t, 5.0, kTol);
    EXPECT_POINT_NEAR(rec.point, cg::Point3(3.0, 2.5, 3.0), kTol);
}

} // namespace

int main() {
    testSphereAndHemisphere();
    testCylinders();
    testCones();
    testBoundedPlaneAndTriangle();
    testMeshBuilderCompositeAndObjLoader();

    if (g_failures > 0) {
        std::cerr << "[test_intersections] Total de falhas: " << g_failures << "\n";
        return 1;
    }
    std::cout << "[test_intersections] Todos os testes de intersecao e malhas passaram!\n";
    return 0;
}
