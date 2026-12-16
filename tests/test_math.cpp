//valida Mat4 Quarternion Transform AABB e Pivo de Object3D
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "cg/geometry/MeshBuilder.h"
#include "cg/math/AABB.h"
#include "cg/math/Mat4.h"
#include "cg/math/MathUtils.h"
#include "cg/math/Quaternion.h"
#include "cg/math/Vec3.h"
#include "cg/scene/Material.h"
#include "cg/transform/Transform.h"

namespace {

int g_failures = 0;

constexpr double kTol = 1e-4;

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

#define EXPECT_THROWS(expr)                                                                    \
    do {                                                                                       \
        bool _caught = false;                                                                  \
        try {                                                                                  \
            (void)(expr);                                                                      \
        } catch (const std::exception&) {                                                      \
            _caught = true;                                                                    \
        }                                                                                      \
        if (!_caught) {                                                                        \
            std::cerr << "[FALHA] " << __FILE__ << ":" << __LINE__                             \
                      << " -> excecao esperada em: " << #expr << "\n";                         \
            ++g_failures;                                                                      \
        }                                                                                      \
    } while (false)

void testMat4DeterminantAndInverse() {
    cg::Mat4 m;
    m.m[0][0] = 2.0; m.m[0][1] = 1.0; m.m[0][2] = 0.0; m.m[0][3] = 4.0;
    m.m[1][0] = 0.0; m.m[1][1] = 3.0; m.m[1][2] = -1.0; m.m[1][3] = 2.0;
    m.m[2][0] = 1.0; m.m[2][1] = 0.0; m.m[2][2] = 2.0; m.m[2][3] = -3.0;
    m.m[3][0] = 0.0; m.m[3][1] = 0.0; m.m[3][2] = 0.0; m.m[3][3] = 1.0;

    // det da submatriz 3x3 superior esquerda: 2*(6 - 0) - 1*(0 - (-1)) = 11
    EXPECT_NEAR(m.determinant(), 11.0, kTol);

    const cg::Mat4 inv  = m.inverse();
    const cg::Mat4 prod = m * inv;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            EXPECT_NEAR(prod.m[r][c], (r == c) ? 1.0 : 0.0, kTol);
        }
    }

    // Matriz singular (linha 1 = 2 * linha 0) deve lançar exceção
    cg::Mat4 singular = cg::Mat4::identity();
    singular.m[1][1] = 0.0;
    EXPECT_NEAR(singular.determinant(), 0.0, kTol);
    EXPECT_THROWS(singular.inverse());
}

void testQuaternionOperations() {
    // Rotação de 90 graus em torno de +Z leva (1, 0, 0) para (0, 1, 0)
    const cg::Quaternion qz = cg::Quaternion::fromAxisAngle(cg::Vec3(0.0, 0.0, 2.0), cg::PI * 0.5);
    EXPECT_NEAR(qz.norm(), 1.0, kTol);
    EXPECT_VEC_NEAR(qz.rotate(cg::Vec3(1.0, 0.0, 0.0)), cg::Vec3(0.0, 1.0, 0.0), kTol);

    // Equivalência entre Quaternion::rotate e Quaternion::toMat4() em eixo oblíquo
    const cg::Vec3       axis(1.0, 2.0, -3.0);
    const double         angle = cg::degToRad(53.0);
    const cg::Quaternion q     = cg::Quaternion::fromAxisAngle(axis, angle);
    const cg::Vec3       v(4.0, -1.5, 2.25);

    const cg::Vec3 viaQuat = q.rotate(v);
    const cg::Vec3 viaMat  = q.toMat4().transformVector(v);
    EXPECT_VEC_NEAR(viaQuat, viaMat, kTol);

    // Inverso desfaz a rotação
    EXPECT_VEC_NEAR(q.inverse().rotate(viaQuat), v, kTol);

    // Rotação de ponto em torno de pivô fora da origem
    const cg::Point3 p(3.0, 2.0, 5.0);
    const cg::Point3 pivot(1.0, 2.0, 5.0);
    const cg::Point3 rotatedP = qz.rotatePoint(p, pivot);
    EXPECT_POINT_NEAR(rotatedP, cg::Point3(1.0, 4.0, 5.0), kTol);

    // SLERP entre 0 e 90 graus em Y deve passar por 45 graus em t = 0.5
    const cg::Quaternion q0   = cg::Quaternion::identity();
    const cg::Quaternion q90  = cg::Quaternion::fromAxisAngle(cg::Vec3(0.0, 1.0, 0.0), cg::PI * 0.5);
    const cg::Quaternion qMid = cg::slerp(q0, q90, 0.5);
    const double         s45  = std::sqrt(0.5);
    EXPECT_VEC_NEAR(qMid.rotate(cg::Vec3(1.0, 0.0, 0.0)), cg::Vec3(s45, 0.0, -s45), kTol);

    EXPECT_THROWS(cg::Quaternion::fromAxisAngle(cg::Vec3(0.0, 0.0, 0.0), 1.0));
}

void testTransformsAndNormals() {
    // 1. Translação e composição (A * B aplica B primeiro e depois A)
    const cg::Transform t = cg::Transform::translate(3.0, 4.0, 5.0);
    const cg::Transform r = cg::Transform::rotateY(cg::PI * 0.5);
    const cg::Transform comp = t * r; // Primeiro gira (1,0,0) -> (0,0,-1), depois translada +(3,4,5)
    EXPECT_POINT_NEAR(comp.transformPoint(cg::Point3(1.0, 0.0, 0.0)), cg::Point3(3.0, 4.0, 4.0), kTol);

    // 2. Rotação em torno de eixo arbitrário fora da origem
    const cg::Transform arb = cg::Transform::rotateArbitraryAxis(
        cg::Point3(2.0, 0.0, 0.0),
        cg::Vec3(0.0, 1.0, 0.0),
        cg::PI
    );
    EXPECT_POINT_NEAR(arb.transformPoint(cg::Point3(5.0, 3.0, 1.0)), cg::Point3(-1.0, 3.0, -1.0), kTol);

    // 3. Escala não-uniforme: normal deve transformar por (M^-1)^T
    // Superfície inclinada a 45 graus com normal (1, 1, 0)/sqrt(2); esticando X por 2,
    // a tangente vira (2, -1, 0) e a normal unitária deve ser (1, 2, 0)/sqrt(5).
    const cg::Transform nonUniform = cg::Transform::scale(2.0, 1.0, 1.0);
    const cg::Vec3      localN     = cg::Vec3(1.0, 1.0, 0.0).normalized();
    const cg::Vec3      worldN     = nonUniform.transformNormal(localN);
    EXPECT_VEC_NEAR(worldN, cg::Vec3(1.0, 2.0, 0.0).normalized(), kTol);

    // 4. Preservação de t_local == t_world em inverseTransformRay
    const cg::Ray worldRay(cg::Point3(10.0, 4.0, 0.0), cg::Vec3(-1.0, 0.0, 0.0));
    const cg::Transform scaledTranslated =
        cg::Transform::translate(2.0, 4.0, 0.0) * cg::Transform::scale(3.0, 2.0, 2.0);
    const cg::Ray localRay = scaledTranslated.inverseTransformRay(worldRay);
    const double tTest = 5.0;
    EXPECT_POINT_NEAR(
        scaledTranslated.transformPoint(localRay.at(tTest)),
        worldRay.at(tTest),
        kTol
    );

    // 5. Cisalhamento (shear) em torno de pivô
    const cg::Transform sh = cg::Transform::shear(
        0.5, 0.0, 0.0, 0.0, 0.0, 0.0, cg::Point3(0.0, 1.0, 0.0)
    );
    EXPECT_POINT_NEAR(sh.transformPoint(cg::Point3(2.0, 1.0, 0.0)), cg::Point3(2.0, 1.0, 0.0), kTol);
    EXPECT_POINT_NEAR(sh.transformPoint(cg::Point3(2.0, 3.0, 0.0)), cg::Point3(3.0, 3.0, 0.0), kTol);

    // 6. Reflexão de Householder (mirror): involução H(H(p)) == p e flipsHandedness == true
    const cg::Transform refl = cg::Transform::mirror(
        cg::Point3(4.0, 0.0, 0.0),
        cg::Vec3(1.0, 0.0, 0.0)
    );
    EXPECT_TRUE(refl.flipsHandedness());
    EXPECT_TRUE(!(refl * refl).flipsHandedness());
    const cg::Point3 orig(6.5, 2.0, -1.0);
    const cg::Point3 mirrored = refl.transformPoint(orig);
    EXPECT_POINT_NEAR(mirrored, cg::Point3(1.5, 2.0, -1.0), kTol);
    EXPECT_POINT_NEAR(refl.transformPoint(mirrored), orig, kTol);
}

void testAABBAndPivots() {
    cg::AABB box(cg::Point3(1.0, 2.0, 3.0), cg::Point3(4.0, 5.0, 6.0));
    EXPECT_TRUE(box.isValid());
    EXPECT_TRUE(box.isStrictlyInFirstOctant());

    const cg::Ray hitRay(cg::Point3(2.5, 3.5, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(box.hit(hitRay, 0.001, 100.0));

    const cg::Ray missRay(cg::Point3(8.0, 3.5, 10.0), cg::Vec3(0.0, 0.0, -1.0));
    EXPECT_TRUE(!box.hit(missRay, 0.001, 100.0));

    // Pivô Bottom: escalar em Y por 2x deve manter a base fixa em y = 1.0
    auto mat = std::make_shared<cg::Material>();
    cg::Mesh cube = cg::MeshBuilder::createBox(
        1, "cubo_pivo", mat, 2.0, 2.0, 2.0, cg::Transform::translate(3.0, 2.0, 3.0)
    );
    cube.setPivotAnchor(cg::PivotAnchor::Bottom);
    EXPECT_POINT_NEAR(cube.activePivot(), cg::Point3(3.0, 1.0, 3.0), kTol);

    cube.applyWorldTransformAroundActivePivot(cg::Transform::scale(1.0, 2.0, 1.0));
    const cg::AABB scaledBounds = cube.worldBounds();
    EXPECT_NEAR(scaledBounds.min.y, 1.0, 1e-4);
    EXPECT_NEAR(scaledBounds.max.y, 5.0, 1e-4);
}

} // namespace

int main() {
    testMat4DeterminantAndInverse();
    testQuaternionOperations();
    testTransformsAndNormals();
    testAABBAndPivots();

    if (g_failures > 0) {
        std::cerr << "[test_math] Total de falhas: " << g_failures << "\n";
        return 1;
    }
    std::cout << "[test_math] Todos os testes de matematica e transformacoes passaram!\n";
    return 0;
}
