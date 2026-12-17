#include "cg/geometry/Mesh.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include "cg/io/ImageTexture.h"

namespace cg {

namespace {

constexpr double kMeshEps       = 1e-9;
constexpr double kBoundsPadding = 1e-5;

struct ObjFaceCorner {
    int vIdx{-1};
    int vtIdx{-1};
    int vnIdx{-1};
};

int resolveObjIndex(int rawIdx, std::size_t count) {
    if (rawIdx > 0) {
        return rawIdx - 1;
    }
    if (rawIdx < 0) {
        return static_cast<int>(count) + rawIdx;
    }
    return -1;
}

ObjFaceCorner parseFaceToken(const std::string& token,
                             std::size_t vCount,
                             std::size_t vtCount,
                             std::size_t vnCount) {
    ObjFaceCorner out;
    const std::size_t s1 = token.find('/');
    if (s1 == std::string::npos) {
        out.vIdx = resolveObjIndex(std::stoi(token), vCount);
        return out;
    }

    out.vIdx = resolveObjIndex(std::stoi(token.substr(0, s1)), vCount);
    const std::size_t s2 = token.find('/', s1 + 1);
    if (s2 == std::string::npos) {
        const std::string vtPart = token.substr(s1 + 1);
        if (!vtPart.empty()) {
            out.vtIdx = resolveObjIndex(std::stoi(vtPart), vtCount);
        }
        return out;
    }

    const std::string vtPart = token.substr(s1 + 1, s2 - s1 - 1);
    const std::string vnPart = token.substr(s2 + 1);
    if (!vtPart.empty()) {
        out.vtIdx = resolveObjIndex(std::stoi(vtPart), vtCount);
    }
    if (!vnPart.empty()) {
        out.vnIdx = resolveObjIndex(std::stoi(vnPart), vnCount);
    }
    return out;
}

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
    if (m_vertices.size() < 3 || m_triangles.empty()) {
        throw std::invalid_argument("Mesh: malha precisa de pelo menos 3 vertices e 1 triangulo");
    }

    for (const auto& tri : m_triangles) {
        if (tri.v0 >= m_vertices.size() || tri.v1 >= m_vertices.size() || tri.v2 >= m_vertices.size()) {
            throw std::out_of_range("Mesh: indice de vertice fora dos limites");
        }
        if (tri.hasUV &&
            (tri.uv0 >= m_uvs.size() || tri.uv1 >= m_uvs.size() || tri.uv2 >= m_uvs.size())) {
            throw std::out_of_range("Mesh: indice de UV fora dos limites");
        }
        if (tri.hasNormals &&
            (tri.n0 >= m_normals.size() || tri.n1 >= m_normals.size() || tri.n2 >= m_normals.size())) {
            throw std::out_of_range("Mesh: indice de normal fora dos limites");
        }
    }

    computeLocalBounds();
    if (m_uvs.empty()) {
        generateFallbackUVs();
    }
}

void Mesh::computeLocalBounds() {
    m_localBounds = AABB::empty();
    for (const Point3& v : m_vertices) {
        m_localBounds.expand(v);
    }
    if (m_localBounds.isValid()) {
        m_localBounds.min = m_localBounds.min - Vec3(kBoundsPadding, kBoundsPadding, kBoundsPadding);
        m_localBounds.max = m_localBounds.max + Vec3(kBoundsPadding, kBoundsPadding, kBoundsPadding);
    }
}

void Mesh::generateFallbackUVs() {
    if (!m_localBounds.isValid()) {
        return;
    }
    const double dx = std::max(1e-6, m_localBounds.max.x - m_localBounds.min.x);
    const double dy = std::max(1e-6, m_localBounds.max.y - m_localBounds.min.y);

    m_uvs.resize(m_vertices.size());
    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        const double u = (m_vertices[i].x - m_localBounds.min.x) / dx;
        const double v = (m_vertices[i].y - m_localBounds.min.y) / dy;
        m_uvs[i]       = {u, v};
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

void Mesh::generateSmoothVertexNormals() {
    std::vector<Vec3> accum(m_vertices.size(), Vec3(0.0, 0.0, 0.0));
    for (const auto& tri : m_triangles) {
        const Vec3 e1 = m_vertices[tri.v1] - m_vertices[tri.v0];
        const Vec3 e2 = m_vertices[tri.v2] - m_vertices[tri.v0];
        const Vec3 fn = cross(e1, e2); // Ponderada pela área do triângulo
        accum[tri.v0] += fn;
        accum[tri.v1] += fn;
        accum[tri.v2] += fn;
    }

    m_normals.resize(m_vertices.size());
    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        const Vec3 n = accum[i].normalized();
        m_normals[i] = (n.lengthSquared() > 1e-12) ? n : Vec3(0.0, 1.0, 0.0);
    }

    for (auto& tri : m_triangles) {
        tri.n0         = tri.v0;
        tri.n1         = tri.v1;
        tri.n2         = tri.v2;
        tri.hasNormals = true;
    }
}

Mesh Mesh::loadOBJ(uint32_t id,
                   std::string name,
                   std::shared_ptr<const Material> material,
                   const std::string& filePath,
                   bool smoothNormals,
                   Transform transform) {
    const std::string resolved = ImageTexture::resolveAssetPath(filePath);
    std::ifstream in(resolved);
    if (!in.is_open()) {
        throw std::runtime_error("Mesh::loadOBJ: falha ao abrir arquivo .obj: " + resolved);
    }

    std::vector<Point3>          vertices;
    std::vector<UV>              uvs;
    std::vector<Vec3>            normals;
    std::vector<TriangleIndices> triangles;
    bool                         fileHadAnyNormals = false;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::istringstream iss(line);
        std::string prefix;
        if (!(iss >> prefix)) {
            continue;
        }

        if (prefix == "v") {
            double x = 0.0, y = 0.0, z = 0.0;
            if (iss >> x >> y >> z) {
                vertices.emplace_back(x, y, z);
            }
        } else if (prefix == "vt") {
            double u = 0.0, v = 0.0;
            if (iss >> u >> v) {
                uvs.push_back({u, v});
            }
        } else if (prefix == "vn") {
            double nx = 0.0, ny = 0.0, nz = 0.0;
            if (iss >> nx >> ny >> nz) {
                normals.push_back(Vec3(nx, ny, nz).normalized());
            }
        } else if (prefix == "f") {
            std::vector<ObjFaceCorner> face;
            std::string tok;
            while (iss >> tok) {
                face.push_back(parseFaceToken(tok, vertices.size(), uvs.size(), normals.size()));
            }
            if (face.size() < 3) {
                continue;
            }
            // Triangulação em leque (triangle fan) para faces de 3, 4 ou N vértices
            for (std::size_t i = 1; i + 1 < face.size(); ++i) {
                const ObjFaceCorner& c0 = face[0];
                const ObjFaceCorner& c1 = face[i];
                const ObjFaceCorner& c2 = face[i + 1];

                if (c0.vIdx < 0 || c1.vIdx < 0 || c2.vIdx < 0) {
                    throw std::runtime_error("Mesh::loadOBJ: indice de vertice invalido em " + resolved);
                }

                TriangleIndices tri;
                tri.v0 = static_cast<std::size_t>(c0.vIdx);
                tri.v1 = static_cast<std::size_t>(c1.vIdx);
                tri.v2 = static_cast<std::size_t>(c2.vIdx);

                if (c0.vtIdx >= 0 && c1.vtIdx >= 0 && c2.vtIdx >= 0) {
                    tri.uv0   = static_cast<std::size_t>(c0.vtIdx);
                    tri.uv1   = static_cast<std::size_t>(c1.vtIdx);
                    tri.uv2   = static_cast<std::size_t>(c2.vtIdx);
                    tri.hasUV = true;
                }

                if (c0.vnIdx >= 0 && c1.vnIdx >= 0 && c2.vnIdx >= 0) {
                    tri.n0          = static_cast<std::size_t>(c0.vnIdx);
                    tri.n1          = static_cast<std::size_t>(c1.vnIdx);
                    tri.n2          = static_cast<std::size_t>(c2.vnIdx);
                    tri.hasNormals  = true;
                    fileHadAnyNormals = true;
                }

                triangles.push_back(tri);
            }
        }
    }

    Mesh mesh(id, std::move(name), std::move(material),
              std::move(vertices), std::move(triangles),
              std::move(normals), std::move(uvs), transform);

    if (smoothNormals && !fileHadAnyNormals) {
        mesh.generateSmoothVertexNormals();
    }
    return mesh;
}

Mesh Mesh::createBox(uint32_t id,
                     std::string name,
                     std::shared_ptr<const Material> material,
                     double width,
                     double height,
                     double depth,
                     Transform transform) {
    if (width <= 0.0 || height <= 0.0 || depth <= 0.0) {
        throw std::invalid_argument("Mesh::createBox: dimensoes devem ser positivas");
    }
    const double hx = 0.5 * width;
    const double hy = 0.5 * height;
    const double hz = 0.5 * depth;

    std::vector<Point3> verts = {
        Point3(-hx, -hy,  hz), // 0: frente-esq-baixo
        Point3( hx, -hy,  hz), // 1: frente-dir-baixo
        Point3( hx,  hy,  hz), // 2: frente-dir-cima
        Point3(-hx,  hy,  hz), // 3: frente-esq-cima
        Point3(-hx, -hy, -hz), // 4: tras-esq-baixo
        Point3( hx, -hy, -hz), // 5: tras-dir-baixo
        Point3( hx,  hy, -hz), // 6: tras-dir-cima
        Point3(-hx,  hy, -hz)  // 7: tras-esq-cima
    };

    std::vector<UV> uvs = {
        {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}
    };

    std::vector<TriangleIndices> tris;
    auto addQuad = [&](std::size_t a, std::size_t b, std::size_t c, std::size_t d) {
        TriangleIndices t1;
        t1.v0 = a; t1.v1 = b; t1.v2 = c;
        t1.uv0 = 0; t1.uv1 = 1; t1.uv2 = 2; t1.hasUV = true;
        TriangleIndices t2;
        t2.v0 = a; t2.v1 = c; t2.v2 = d;
        t2.uv0 = 0; t2.uv1 = 2; t2.uv2 = 3; t2.hasUV = true;
        tris.push_back(t1);
        tris.push_back(t2);
    };

    addQuad(0, 1, 2, 3); // Frente (+Z)
    addQuad(5, 4, 7, 6); // Trás (-Z)
    addQuad(4, 0, 3, 7); // Esquerda (-X)
    addQuad(1, 5, 6, 2); // Direita (+X)
    addQuad(3, 2, 6, 7); // Topo (+Y)
    addQuad(4, 5, 1, 0); // Base (-Y)

    return Mesh(id, std::move(name), std::move(material),
                std::move(verts), std::move(tris), {}, std::move(uvs), transform);
}

Mesh Mesh::createPyramid(uint32_t id,
                         std::string name,
                         std::shared_ptr<const Material> material,
                         double baseWidth,
                         double height,
                         double baseDepth,
                         Transform transform) {
    if (baseWidth <= 0.0 || height <= 0.0 || baseDepth <= 0.0) {
        throw std::invalid_argument("Mesh::createPyramid: dimensoes devem ser positivas");
    }
    const double hx = 0.5 * baseWidth;
    const double hy = 0.5 * height;
    const double hz = 0.5 * baseDepth;

    std::vector<Point3> verts = {
        Point3(-hx, -hy,  hz), // 0: base frente-esq
        Point3( hx, -hy,  hz), // 1: base frente-dir
        Point3( hx, -hy, -hz), // 2: base tras-dir
        Point3(-hx, -hy, -hz), // 3: base tras-esq
        Point3(0.0,  hy, 0.0)  // 4: ápice superior
    };

    std::vector<UV> uvs = {
        {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}, {0.5, 1.0}
    };

    std::vector<TriangleIndices> tris;
    auto addSide = [&](std::size_t a, std::size_t b, std::size_t apex) {
        TriangleIndices t;
        t.v0 = a; t.v1 = b; t.v2 = apex;
        t.uv0 = 0; t.uv1 = 1; t.uv2 = 4; t.hasUV = true;
        tris.push_back(t);
    };

    addSide(0, 1, 4); // Frente
    addSide(1, 2, 4); // Direita
    addSide(2, 3, 4); // Trás
    addSide(3, 0, 4); // Esquerda

    // Base inferior (-Y)
    TriangleIndices b1;
    b1.v0 = 3; b1.v1 = 2; b1.v2 = 1;
    b1.uv0 = 0; b1.uv1 = 1; b1.uv2 = 2; b1.hasUV = true;
    TriangleIndices b2;
    b2.v0 = 3; b2.v1 = 1; b2.v2 = 0;
    b2.uv0 = 0; b2.uv1 = 2; b2.uv2 = 3; b2.hasUV = true;
    tris.push_back(b1);
    tris.push_back(b2);

    return Mesh(id, std::move(name), std::move(material),
                std::move(verts), std::move(tris), {}, std::move(uvs), transform);
}

bool Mesh::intersectLocal(const Ray& localRay,
                          double tMin,
                          double tMax,
                          HitRecord& localRec) const {
    if (!m_localBounds.hit(localRay, tMin, tMax)) {
        return false;
    }

    const TriangleIndices* bestTri  = nullptr;
    double                 closestT = tMax;
    double                 bestU    = 0.0;
    double                 bestV    = 0.0;

    for (const auto& tri : m_triangles) {
        const Point3& p0 = m_vertices[tri.v0];
        const Point3& p1 = m_vertices[tri.v1];
        const Point3& p2 = m_vertices[tri.v2];

        const Vec3   e1  = p1 - p0;
        const Vec3   e2  = p2 - p0;
        const Vec3   h   = cross(localRay.direction, e2);
        const double det = dot(e1, h);

        // Double-sided Möller-Trumbore (necessário para não sumir sob espelhamento det(M) < 0)
        if (std::abs(det) < kMeshEps) {
            continue;
        }

        const double invDet = 1.0 / det;
        const Vec3   s      = localRay.origin - p0;
        const double baryU  = invDet * dot(s, h);
        if (baryU < 0.0 || baryU > 1.0) {
            continue;
        }

        const Vec3   q     = cross(s, e1);
        const double baryV = invDet * dot(localRay.direction, q);
        if (baryV < 0.0 || (baryU + baryV) > 1.0) {
            continue;
        }

        const double t = invDet * dot(e2, q);
        if (t < tMin || t > closestT) {
            continue;
        }

        closestT = t;
        bestTri  = &tri;
        bestU    = baryU;
        bestV    = baryV;
    }

    if (bestTri == nullptr) {
        return false;
    }

    const TriangleIndices& tri   = *bestTri;
    const double           baryW = 1.0 - bestU - bestV;
    localRec.t                   = closestT;
    localRec.point               = localRay.at(closestT);

    if (tri.hasUV) {
        const UV& uv0 = m_uvs[tri.uv0];
        const UV& uv1 = m_uvs[tri.uv1];
        const UV& uv2 = m_uvs[tri.uv2];
        localRec.u = baryW * uv0[0] + bestU * uv1[0] + bestV * uv2[0];
        localRec.v = baryW * uv0[1] + bestU * uv1[1] + bestV * uv2[1];
    } else {
        localRec.u = bestU;
        localRec.v = bestV;
    }

    const Vec3 e1         = m_vertices[tri.v1] - m_vertices[tri.v0];
    const Vec3 e2         = m_vertices[tri.v2] - m_vertices[tri.v0];
    const Vec3 geomNormal = cross(e1, e2).normalized();
    if (tri.hasNormals) {
        Vec3 interp = (m_normals[tri.n0] * baryW +
                       m_normals[tri.n1] * bestU +
                       m_normals[tri.n2] * bestV).normalized();
        if (interp.lengthSquared() <= 1e-12) {
            interp = geomNormal;
        } else if (dot(interp, geomNormal) < 0.0) {
            interp = -interp;
        }
        localRec.normal = interp;
    } else {
        localRec.normal = geomNormal;
    }

    return true;
}

bool Mesh::occludedLocal(const Ray& localRay,
                         double tMin,
                         double maxDist) const {
    if (!m_localBounds.hit(localRay, tMin, maxDist)) {
        return false;
    }

    for (const auto& tri : m_triangles) {
        const Point3& p0 = m_vertices[tri.v0];
        const Point3& p1 = m_vertices[tri.v1];
        const Point3& p2 = m_vertices[tri.v2];

        const Vec3   e1  = p1 - p0;
        const Vec3   e2  = p2 - p0;
        const Vec3   h   = cross(localRay.direction, e2);
        const double det = dot(e1, h);

        if (std::abs(det) < kMeshEps) {
            continue;
        }

        const double invDet = 1.0 / det;
        const Vec3   s      = localRay.origin - p0;
        const double baryU  = invDet * dot(s, h);
        if (baryU < 0.0 || baryU > 1.0) {
            continue;
        }

        const Vec3   q     = cross(s, e1);
        const double baryV = invDet * dot(localRay.direction, q);
        if (baryV < 0.0 || (baryU + baryV) > 1.0) {
            continue;
        }

        const double t = invDet * dot(e2, q);
        if (t >= tMin && t <= maxDist) {
            return true;
        }
    }

    return false;
}

Point3 Mesh::worldHighestPoint() const {
    Point3 highest = m_transform.transformPoint(m_vertices.front());
    for (std::size_t i = 1; i < m_vertices.size(); ++i) {
        const Point3 wp = m_transform.transformPoint(m_vertices[i]);
        if (wp.y > highest.y) {
            highest = wp;
        }
    }
    return highest;
}

} // namespace cg
