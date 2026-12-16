#include "cg/geometry/MeshBuilder.h"

#include <cmath>
#include <stdexcept>
#include <utility>
#include "cg/math/MathUtils.h"

namespace cg {

void MeshBuilder::clear() {
    m_vertices.clear();
    m_normals.clear();
    m_uvs.clear();
    m_triangles.clear();
}

MeshBuilder& MeshBuilder::addTriangle(const Point3& p0,
                                      const Point3& p1,
                                      const Point3& p2,
                                      UV uv0,
                                      UV uv1,
                                      UV uv2,
                                      const Transform& localTransform) {
    const Point3 tp0 = localTransform.transformPoint(p0);
    const Point3 tp1 = localTransform.transformPoint(p1);
    const Point3 tp2 = localTransform.transformPoint(p2);

    const Vec3 normal = cross(tp1 - tp0, tp2 - tp0).normalized();
    if (normal.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("MeshBuilder::addTriangle: triangulo degenerado ou colinear");
    }

    const std::size_t vBase  = m_vertices.size();
    const std::size_t uvBase = m_uvs.size();
    const std::size_t nIdx   = m_normals.size();

    m_vertices.push_back(tp0);
    m_vertices.push_back(tp1);
    m_vertices.push_back(tp2);

    m_uvs.push_back(uv0);
    m_uvs.push_back(uv1);
    m_uvs.push_back(uv2);

    m_normals.push_back(normal);

    Mesh::TriangleIndices tri;
    tri.v0         = vBase;
    tri.v1         = vBase + 1;
    tri.v2         = vBase + 2;
    tri.uv0        = uvBase;
    tri.uv1        = uvBase + 1;
    tri.uv2        = uvBase + 2;
    tri.n0         = nIdx;
    tri.n1         = nIdx;
    tri.n2         = nIdx;
    tri.hasUV      = true;
    tri.hasNormals = true;

    m_triangles.push_back(tri);
    return *this;
}

MeshBuilder& MeshBuilder::addQuad(const Point3& p0,
                                  const Point3& p1,
                                  const Point3& p2,
                                  const Point3& p3,
                                  const Transform& localTransform) {
    addTriangle(p0, p1, p2, {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, localTransform);
    addTriangle(p0, p2, p3, {0.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}, localTransform);
    return *this;
}

MeshBuilder& MeshBuilder::addBox(double width,
                                 double height,
                                 double depth,
                                 const Transform& localTransform) {
    if (width <= 0.0 || height <= 0.0 || depth <= 0.0) {
        throw std::invalid_argument("MeshBuilder::addBox: dimensoes devem ser positivas");
    }

    const double hx = 0.5 * width;
    const double hy = 0.5 * height;
    const double hz = 0.5 * depth;

    // Frente (+Z), Trás (-Z), Esquerda (-X), Direita (+X), Topo (+Y), Base (-Y)
    addQuad({-hx, -hy,  hz}, { hx, -hy,  hz}, { hx,  hy,  hz}, {-hx,  hy,  hz}, localTransform);
    addQuad({ hx, -hy, -hz}, {-hx, -hy, -hz}, {-hx,  hy, -hz}, { hx,  hy, -hz}, localTransform);
    addQuad({-hx, -hy, -hz}, {-hx, -hy,  hz}, {-hx,  hy,  hz}, {-hx,  hy, -hz}, localTransform);
    addQuad({ hx, -hy,  hz}, { hx, -hy, -hz}, { hx,  hy, -hz}, { hx,  hy,  hz}, localTransform);
    addQuad({-hx,  hy,  hz}, { hx,  hy,  hz}, { hx,  hy, -hz}, {-hx,  hy, -hz}, localTransform);
    addQuad({-hx, -hy, -hz}, { hx, -hy, -hz}, { hx, -hy,  hz}, {-hx, -hy,  hz}, localTransform);
    return *this;
}

MeshBuilder& MeshBuilder::addPyramid(double baseWidth,
                                     double height,
                                     double baseDepth,
                                     const Transform& localTransform) {
    if (baseWidth <= 0.0 || height <= 0.0 || baseDepth <= 0.0) {
        throw std::invalid_argument("MeshBuilder::addPyramid: dimensoes devem ser positivas");
    }

    const double hx = 0.5 * baseWidth;
    const double hy = 0.5 * height;
    const double hz = 0.5 * baseDepth;

    const Point3 b0(-hx, -hy,  hz);
    const Point3 b1( hx, -hy,  hz);
    const Point3 b2( hx, -hy, -hz);
    const Point3 b3(-hx, -hy, -hz);
    const Point3 apex(0.0, hy, 0.0);

    addTriangle(b0, b1, apex, {0.0, 0.0}, {1.0, 0.0}, {0.5, 1.0}, localTransform);
    addTriangle(b1, b2, apex, {0.0, 0.0}, {1.0, 0.0}, {0.5, 1.0}, localTransform);
    addTriangle(b2, b3, apex, {0.0, 0.0}, {1.0, 0.0}, {0.5, 1.0}, localTransform);
    addTriangle(b3, b0, apex, {0.0, 0.0}, {1.0, 0.0}, {0.5, 1.0}, localTransform);
    addQuad(b3, b2, b1, b0, localTransform);
    return *this;
}

MeshBuilder& MeshBuilder::addWedge(double width,
                                   double height,
                                   double depth,
                                   const Transform& localTransform) {
    if (width <= 0.0 || height <= 0.0 || depth <= 0.0) {
        throw std::invalid_argument("MeshBuilder::addWedge: dimensoes devem ser positivas");
    }

    const double hx = 0.5 * width;
    const double hy = 0.5 * height;
    const double hz = 0.5 * depth;

    const Point3 b0(-hx, -hy,  hz);
    const Point3 b1( hx, -hy,  hz);
    const Point3 b2( hx, -hy, -hz);
    const Point3 b3(-hx, -hy, -hz);
    const Point3 t2( hx,  hy, -hz);
    const Point3 t3(-hx,  hy, -hz);

    addQuad(b0, b1, t2, t3, localTransform); // Rampa inclinada
    addQuad(b2, b3, t3, t2, localTransform); // Face traseira (-Z)
    addQuad(b3, b2, b1, b0, localTransform); // Base (-Y)
    addTriangle(b3, b0, t3, {0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}, localTransform); // Lateral -X
    addTriangle(b1, b2, t2, {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, localTransform); // Lateral +X
    return *this;
}

MeshBuilder& MeshBuilder::addPrism(std::size_t sides,
                                   double radius,
                                   double height,
                                   const Transform& localTransform) {
    if (sides < 3) {
        throw std::invalid_argument("MeshBuilder::addPrism: sides deve ser >= 3");
    }
    if (radius <= 0.0 || height <= 0.0) {
        throw std::invalid_argument("MeshBuilder::addPrism: radius e height devem ser positivos");
    }

    const double hy = 0.5 * height;
    std::vector<Point3> bottomRing(sides);
    std::vector<Point3> topRing(sides);

    for (std::size_t i = 0; i < sides; ++i) {
        const double theta = (2.0 * PI * static_cast<double>(i)) / static_cast<double>(sides);
        const double x     = radius * std::cos(theta);
        const double z     = -radius * std::sin(theta);
        bottomRing[i]      = Point3(x, -hy, z);
        topRing[i]         = Point3(x,  hy, z);
    }

    for (std::size_t i = 0; i < sides; ++i) {
        const std::size_t next = (i + 1) % sides;
        addQuad(bottomRing[i], bottomRing[next], topRing[next], topRing[i], localTransform);
    }

    for (std::size_t i = 1; i + 1 < sides; ++i) {
        addTriangle(topRing[0], topRing[i], topRing[i + 1],
                    {0.5, 0.5}, {1.0, 0.5}, {0.5, 1.0}, localTransform);
        addTriangle(bottomRing[0], bottomRing[i + 1], bottomRing[i],
                    {0.5, 0.5}, {1.0, 0.5}, {0.5, 1.0}, localTransform);
    }

    return *this;
}

Mesh MeshBuilder::build(uint32_t id,
                        std::string name,
                        std::shared_ptr<const Material> material,
                        Transform worldTransform,
                        bool smoothNormals) const {
    if (m_triangles.empty()) {
        throw std::logic_error("MeshBuilder::build: nenhum triangulo adicionado ao builder");
    }

    Mesh mesh(id,
              std::move(name),
              std::move(material),
              m_vertices,
              m_triangles,
              m_normals,
              m_uvs,
              worldTransform);

    if (smoothNormals) {
        mesh.computeSmoothNormals();
    }

    return mesh;
}

std::shared_ptr<Mesh> MeshBuilder::buildShared(uint32_t id,
                                               std::string name,
                                               std::shared_ptr<const Material> material,
                                               Transform worldTransform,
                                               bool smoothNormals) const {
    return std::make_shared<Mesh>(
        build(id, std::move(name), std::move(material), worldTransform, smoothNormals)
    );
}

Mesh MeshBuilder::createBox(uint32_t id,
                            std::string name,
                            std::shared_ptr<const Material> material,
                            double width,
                            double height,
                            double depth,
                            Transform transform) {
    return MeshBuilder().addBox(width, height, depth).build(id, std::move(name), std::move(material), transform, false);
}

Mesh MeshBuilder::createPyramid(uint32_t id,
                                std::string name,
                                std::shared_ptr<const Material> material,
                                double baseWidth,
                                double height,
                                double baseDepth,
                                Transform transform) {
    return MeshBuilder().addPyramid(baseWidth, height, baseDepth).build(id, std::move(name), std::move(material), transform, false);
}

Mesh MeshBuilder::createWedge(uint32_t id,
                              std::string name,
                              std::shared_ptr<const Material> material,
                              double width,
                              double height,
                              double depth,
                              Transform transform) {
    return MeshBuilder().addWedge(width, height, depth).build(id, std::move(name), std::move(material), transform, false);
}

Mesh MeshBuilder::createPrism(uint32_t id,
                              std::string name,
                              std::shared_ptr<const Material> material,
                              std::size_t sides,
                              double radius,
                              double height,
                              Transform transform) {
    return MeshBuilder().addPrism(sides, radius, height).build(id, std::move(name), std::move(material), transform, false);
}

} // namespace cg
