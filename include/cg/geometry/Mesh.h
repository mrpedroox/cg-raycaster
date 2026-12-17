#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "cg/geometry/Object3D.h"
#include "cg/math/Vec3.h"

namespace cg {

class Mesh : public Object3D {
public:
    using UV = std::array<double, 2>;

    struct TriangleIndices {
        std::size_t v0{0}, v1{0}, v2{0};
        std::size_t uv0{0}, uv1{0}, uv2{0};
        std::size_t n0{0}, n1{0}, n2{0};
        bool hasUV{false};
        bool hasNormals{false};
    };

    Mesh(uint32_t id,
         std::string name,
         std::shared_ptr<const Material> material,
         std::vector<Point3> vertices,
         std::vector<TriangleIndices> triangles,
         std::vector<Vec3> normals = {},
         std::vector<UV> uvs = {},
         Transform transform = Transform::identity());

    // Carrega malha a partir de arquivo Wavefront .obj
    static Mesh loadOBJ(uint32_t id,
                        std::string name,
                        std::shared_ptr<const Material> material,
                        const std::string& filePath,
                        bool smoothNormals = true,
                        Transform transform = Transform::identity());

    // Primitivas prontas construídas como malha de triângulos (centradas na origem local)
    static Mesh createBox(uint32_t id,
                          std::string name,
                          std::shared_ptr<const Material> material,
                          double width,
                          double height,
                          double depth,
                          Transform transform = Transform::identity());

    static Mesh createPyramid(uint32_t id,
                              std::string name,
                              std::shared_ptr<const Material> material,
                              double baseWidth,
                              double height,
                              double baseDepth,
                              Transform transform = Transform::identity());

    bool intersectLocal(const Ray& localRay,
                        double tMin,
                        double tMax,
                        HitRecord& localRec) const override;
    bool occludedLocal(const Ray& localRay,
                       double tMin,
                       double maxDist) const override;

    AABB        localBounds() const override { return m_localBounds; }
    const char* typeName() const override { return "Mesh"; }

    std::size_t vertexCount() const { return m_vertices.size(); }
    std::size_t triangleCount() const { return m_triangles.size(); }

    // Helpers úteis na arguição para consultar coordenadas exatas no mundo
    Point3 localVertex(std::size_t index) const { return m_vertices.at(index); }
    Point3 worldVertex(std::size_t index) const { return m_transform.transformPoint(m_vertices.at(index)); }
    Point3 worldHighestPoint() const;

private:
    void computeLocalBounds();
    void generateFallbackUVs();
    void generateSmoothVertexNormals();

    std::vector<Point3>          m_vertices;
    std::vector<Vec3>            m_normals;
    std::vector<UV>              m_uvs;
    std::vector<TriangleIndices> m_triangles;
    AABB                         m_localBounds;
};

} // namespace cg
