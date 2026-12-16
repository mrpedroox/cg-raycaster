#include "cg/geometry/Mesh.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cg {

namespace {
constexpr double kEpsilon       = 1e-9;
constexpr double kBoundsPadding = 1e-5;
} // namespace

Mesh::Mesh(uint32_t id,
           std::string name,
           std::shared_ptr<const Material> material,
           std::vector<Point3> vertices,
           std::vector<TriangleIndices> triangles,
           std::vector<Vec3> normals,
           std::vector<UV> uvs,
           Transform transform)
    : Object3D(id, std::move(name), std::move(material), transform),
      m_vertices(std::move(vertices)),
      m_normals(std::move(normals)),
      m_uvs(std::move(uvs)),
      m_triangles(std::move(triangles)) {
    if (m_vertices.empty() || m_triangles.empty()) {
        throw std::invalid_argument("Mesh: malha vazia sem vertices ou triangulos");
    }

    for (const auto& tri : m_triangles) {
        if (tri.v0 >= m_vertices.size() || tri.v1 >= m_vertices.size() || tri.v2 >= m_vertices.size()) {
            throw std::out_of_range("Mesh: indice de vertice fora dos limites");
        }
        if (tri.hasNormals &&
            (tri.n0 >= m_normals.size() || tri.n1 >= m_normals.size() || tri.n2 >= m_normals.size())) {
            throw std::out_of_range("Mesh: indice de normal fora dos limites");
        }
        if (tri.hasUV &&
            (tri.uv0 >= m_uvs.size() || tri.uv1 >= m_uvs.size() || tri.uv2 >= m_uvs.size())) {
            throw std::out_of_range("Mesh: indice de UV fora dos limites");
        }
    }

    computeLocalBounds();

    if (m_uvs.empty()) {
        generateFallbackUVs();
    }
}

void Mesh::computeLocalBounds() {
    AABB bounds = AABB::empty();
    for (const Point3& v : m_vertices) {
        bounds.expand(v);
    }
    m_localBounds = AABB(
        Point3(bounds.min.x - kBoundsPadding, bounds.min.y - kBoundsPadding, bounds.min.z - kBoundsPadding),
        Point3(bounds.max.x + kBoundsPadding, bounds.max.y + kBoundsPadding, bounds.max.z + kBoundsPadding)
    );
}

void Mesh::generateFallbackUVs() {
    const double spanX = std::max(1e-6, m_localBounds.max.x - m_localBounds.min.x);
    const double spanY = std::max(1e-6, m_localBounds.max.y - m_localBounds.min.y);

    m_uvs.resize(m_vertices.size());
    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        m_uvs[i] = {
            (m_vertices[i].x - m_localBounds.min.x) / spanX,
            (m_vertices[i].y - m_localBounds.min.y) / spanY
        };
    }

    for (auto& tri : m_triangles) {
        if (!tri.hasUV) {
            tri.uv0   = tri.v0;
            tri.uv1   = tri.v1;
            tri.uv2   = tri.v2;
            tri.hasUV = true;
        }
    }
}

void Mesh::computeSmoothNormals() {
    m_normals.assign(m_vertices.size(), Vec3(0.0, 0.0, 0.0));

    for (const auto& tri : m_triangles) {
        const Vec3 e1 = m_vertices[tri.v1] - m_vertices[tri.v0];
        const Vec3 e2 = m_vertices[tri.v2] - m_vertices[tri.v0];
        const Vec3 weightedNormal = cross(e1, e2);

        m_normals[tri.v0] += weightedNormal;
        m_normals[tri.v1] += weightedNormal;
        m_normals[tri.v2] += weightedNormal;
    }

    for (Vec3& n : m_normals) {
        if (n.lengthSquared() > 1e-12) {
            n = n.normalized();
        } else {
            n = Vec3(0.0, 1.0, 0.0);
        }
    }

    for (auto& tri : m_triangles) {
        tri.n0         = tri.v0;
        tri.n1         = tri.v1;
        tri.n2         = tri.v2;
        tri.hasNormals = true;
    }
}

bool Mesh::intersectLocal(const Ray& localRay,
                          double tMin,
                          double tMax,
                          HitRecord& localRec) const {
    if (!m_localBounds.hit(localRay, tMin, tMax)) {
        return false;
    }

    bool   hitAnything = false;
    double closestT    = tMax;

    for (const auto& tri : m_triangles) {
        const Point3& v0 = m_vertices[tri.v0];
        const Point3& v1 = m_vertices[tri.v1];
        const Point3& v2 = m_vertices[tri.v2];

        const Vec3   e1  = v1 - v0;
        const Vec3   e2  = v2 - v0;
        const Vec3   h   = cross(localRay.direction, e2);
        const double det = dot(e1, h);

        if (std::abs(det) < kEpsilon) {
            continue;
        }

        const double invDet = 1.0 / det;
        const Vec3   s      = localRay.origin - v0;
        const double u      = invDet * dot(s, h);
        if (u < 0.0 || u > 1.0) {
            continue;
        }

        const Vec3   q = cross(s, e1);
        const double v = invDet * dot(localRay.direction, q);
        if (v < 0.0 || (u + v) > 1.0) {
            continue;
        }

        const double t = invDet * dot(e2, q);
        if (t < tMin || t > closestT) {
            continue;
        }

        const double w = 1.0 - u - v;
        closestT       = t;
        hitAnything    = true;

        localRec.t     = t;
        localRec.point = localRay.at(t);

        if (tri.hasUV) {
            const UV& uv0 = m_uvs[tri.uv0];
            const UV& uv1 = m_uvs[tri.uv1];
            const UV& uv2 = m_uvs[tri.uv2];
            localRec.u    = w * uv0[0] + u * uv1[0] + v * uv2[0];
            localRec.v    = w * uv0[1] + u * uv1[1] + v * uv2[1];
        } else {
            localRec.u = u;
            localRec.v = v;
        }

        const Vec3 geomNormal = cross(e1, e2).normalized();
        if (tri.hasNormals) {
            Vec3 interp = (m_normals[tri.n0] * w + m_normals[tri.n1] * u + m_normals[tri.n2] * v).normalized();
            if (interp.lengthSquared() <= 1e-12) {
                interp = geomNormal;
            } else if (dot(interp, geomNormal) < 0.0) {
                interp = -interp;
            }
            localRec.normal = interp;
        } else {
            localRec.normal = geomNormal;
        }
    }

    return hitAnything;
}

Point3 Mesh::worldHighestPoint() const {
    Point3 highest = worldVertex(0);
    for (std::size_t i = 1; i < m_vertices.size(); ++i) {
        const Point3 candidate = worldVertex(i);
        if (candidate.y > highest.y) {
            highest = candidate;
        }
    }
    return highest;
}

} // namespace cg
