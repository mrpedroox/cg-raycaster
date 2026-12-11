#include <cmath>
#include <iostream>
#include <type_traits>
#include "cg/camera/Camera.h"
#include "cg/geometry/Ray.h"
#include "cg/math/AABB.h"
#include "cg/math/Vec3.h"

namespace {

int g_failures = 0;

bool approx(double a, double b, double tol = 1e-9) {
    return std::abs(a - b) <= tol;
}

#define CHECK(cond)                                                                         \
    do {                                                                                    \
        if (!(cond)) {                                                                      \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " #cond << "\n"; \
            ++g_failures;                                                                   \
        }                                                                                   \
    } while (0)

// Detection idiom para comprovar em tempo de compilação que Point3 + Point3 é proibido
template <typename A, typename B, typename = void>
struct CanAdd : std::false_type {};

template <typename A, typename B>
struct CanAdd<A, B, std::void_t<decltype(std::declval<A>() + std::declval<B>())>> : std::true_type {};

static_assert(!CanAdd<cg::Point3, cg::Point3>::value,
              "Point3 + Point3 must NOT compile (algebraic safety)");
static_assert(CanAdd<cg::Point3, cg::Vec3>::value,
              "Point3 + Vec3 must compile");
static_assert(std::is_same_v<decltype(std::declval<cg::Point3>() + std::declval<cg::Vec3>()), cg::Point3>,
              "Point3 + Vec3 must yield Point3");
static_assert(std::is_same_v<decltype(std::declval<cg::Point3>() - std::declval<cg::Point3>()), cg::Vec3>,
              "Point3 - Point3 must yield Vec3");

void testVec3AndPoint3() {
    const cg::Vec3 a(1.0, 2.0, 3.0);
    const cg::Vec3 b(4.0, -5.0, 6.0);

    const cg::Vec3 sum = a + b;
    CHECK(approx(sum.x, 5.0) && approx(sum.y, -3.0) && approx(sum.z, 9.0));

    CHECK(approx(cg::dot(a, b), 1.0 * 4.0 + 2.0 * (-5.0) + 3.0 * 6.0));

    const cg::Vec3 xAxis(1.0, 0.0, 0.0);
    const cg::Vec3 yAxis(0.0, 1.0, 0.0);
    const cg::Vec3 zAxis = cg::cross(xAxis, yAxis);
    CHECK(approx(zAxis.x, 0.0) && approx(zAxis.y, 0.0) && approx(zAxis.z, 1.0));

    const cg::Vec3 zeroNorm = cg::Vec3(0.0, 0.0, 0.0).normalized();
    CHECK(approx(zeroNorm.x, 0.0) && approx(zeroNorm.y, 0.0) && approx(zeroNorm.z, 0.0));

    const cg::Vec3 r = cg::reflect(cg::Vec3(1.0, -1.0, 0.0), cg::Vec3(0.0, 1.0, 0.0));
    CHECK(approx(r.x, 1.0) && approx(r.y, 1.0) && approx(r.z, 0.0));

    const cg::Point3 p1(1.0, 2.0, 3.0);
    const cg::Point3 p2 = p1 + cg::Vec3(2.0, 3.0, 4.0);
    const cg::Vec3   diff = p2 - p1;
    CHECK(approx(diff.x, 2.0) && approx(diff.y, 3.0) && approx(diff.z, 4.0));
}

void testColorAndRay() {
    const cg::Color c = cg::hadamard(cg::Color(0.5, 0.25, 2.0), cg::Color(0.4, 0.8, 1.0));
    CHECK(approx(c.r, 0.2) && approx(c.g, 0.2) && approx(c.b, 2.0));

    const cg::Color clamped = cg::clampColor(cg::Color(-0.5, 0.5, 1.7));
    CHECK(approx(clamped.r, 0.0) && approx(clamped.g, 0.5) && approx(clamped.b, 1.0));

    const cg::Ray    ray(cg::Point3(1.0, 2.0, 3.0), cg::Vec3(0.0, 2.0, 0.0));
    const cg::Point3 pt = ray.at(2.5);
    CHECK(approx(pt.x, 1.0) && approx(pt.y, 7.0) && approx(pt.z, 3.0));
}

void testAABBFirstOctant() {
    cg::AABB valid = cg::AABB::empty();
    valid.expand(cg::Point3(1.0, 2.0, 3.0));
    valid.expand(cg::Point3(4.0, 5.0, 6.0));
    CHECK(valid.isValid());
    CHECK(valid.isStrictlyInFirstOctant());

    cg::AABB touchingZero = valid;
    touchingZero.expand(cg::Point3(1.0, 0.0, 1.0));
    CHECK(!touchingZero.isStrictlyInFirstOctant());

    cg::AABB negative = valid;
    negative.expand(cg::Point3(-0.1, 2.0, 3.0));
    CHECK(!negative.isStrictlyInFirstOctant());
}

void testCameraPerspective() {
    cg::Camera cam;
    const cg::Point3 eye(6.0, 4.0, 12.0);
    const cg::Point3 at(6.0, 4.0, 5.0);
    const cg::Point3 upPoint(6.0, 5.0, 12.0);
    cam.setLookAt(eye, at, upPoint);
    cam.setWindow(1.0, -1.0, 1.0, -1.0, 1.0);

    const cg::Ray centerRay = cam.generateRay(250.0, 250.0, 500, 500);
    const cg::Vec3 expectedForward = (at - eye).normalized();
    CHECK(approx(centerRay.direction.x, expectedForward.x, 1e-6));
    CHECK(approx(centerRay.direction.y, expectedForward.y, 1e-6));
    CHECK(approx(centerRay.direction.z, expectedForward.z, 1e-6));

    const cg::Ray rightRay = cam.generateRay(400.0, 250.0, 500, 500);
    CHECK(cg::dot(rightRay.direction, cam.right()) > 0.0);

    const cg::Ray topRay = cam.generateRay(250.0, 100.0, 500, 500);
    CHECK(cg::dot(topRay.direction, cam.up()) > 0.0);
}

} // namespace

int main() {
    testVec3AndPoint3();
    testColorAndRay();
    testAABBFirstOctant();
    testCameraPerspective();

    if (g_failures == 0) {
        std::cout << "[PASS] Todos os testes unitarios de M0 passaram!\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failures << " falha(s) encontrada(s).\n";
    return 1;
}
