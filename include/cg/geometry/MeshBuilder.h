#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "cg/geometry/Mesh.h"
#include "cg/math/Vec3.h"
#include "cg/transform/Transform.h"

namespace cg {

struct Material;

class MeshBuilder {
public:
    using UV = Mesh::UV;

    MeshBuilder() = default;

    void clear();
    bool empty() const { return m_triangles.empty(); }

    // Adiciona um triângulo plano (normal calculada automaticamente por mão direita)
    MeshBuilder& addTriangle(const Point3& p0,
                             const Point3& p1,
                             const Point3& p2,
                             UV uv0 = {0.0, 0.0},
                             UV uv1 = {1.0, 0.0},
                             UV uv2 = {0.0, 1.0},
                             const Transform& localTransform = Transform::identity());

    // Adiciona um quadrilátero convexo (p0, p1, p2, p3 em ordem anti-horária)
    MeshBuilder& addQuad(const Point3& p0,
                         const Point3& p1,
                         const Point3& p2,
                         const Point3& p3,
                         const Transform& localTransform = Transform::identity());

    // Adiciona sólidos poligonais centrados na origem local (antes de localTransform)
    MeshBuilder& addBox(double width,
                        double height,
                        double depth,
                        const Transform& localTransform = Transform::identity());

    MeshBuilder& addPyramid(double baseWidth,
                            double height,
                            double baseDepth,
                            const Transform& localTransform = Transform::identity());

    // Cunha / rampa (base retangular em -height/2, sobe até +height/2 na borda traseira -Z)
    MeshBuilder& addWedge(double width,
                          double height,
                          double depth,
                          const Transform& localTransform = Transform::identity());

    // Prisma regular de N lados (sides >= 3) alinhado ao eixo Y
    MeshBuilder& addPrism(std::size_t sides,
                          double radius,
                          double height,
                          const Transform& localTransform = Transform::identity());

    // Consolida os buffers acumulados em uma Mesh final
    Mesh build(uint32_t id,
               std::string name,
               std::shared_ptr<const Material> material,
               Transform worldTransform = Transform::identity(),
               bool smoothNormals = false) const;

    std::shared_ptr<Mesh> buildShared(uint32_t id,
                                      std::string name,
                                      std::shared_ptr<const Material> material,
                                      Transform worldTransform = Transform::identity(),
                                      bool smoothNormals = false) const;

    // Fábricas estáticas de conveniência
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

    static Mesh createWedge(uint32_t id,
                            std::string name,
                            std::shared_ptr<const Material> material,
                            double width,
                            double height,
                            double depth,
                            Transform transform = Transform::identity());

    static Mesh createPrism(uint32_t id,
                            std::string name,
                            std::shared_ptr<const Material> material,
                            std::size_t sides,
                            double radius,
                            double height,
                            Transform transform = Transform::identity());

private:
    std::vector<Point3>                m_vertices;
    std::vector<Vec3>                  m_normals;
    std::vector<UV>                    m_uvs;
    std::vector<Mesh::TriangleIndices> m_triangles;
};

} // namespace cg
