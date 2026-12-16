#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include "cg/geometry/Mesh.h"
#include "cg/transform/Transform.h"

namespace cg {

struct Material;

struct ObjLoadOptions {
    bool smoothNormals{true};   // Gera normais suaves se o .obj não trouxer 'vn'
    bool normalizeScale{false}; // Redimensiona maior dimensão local para 1.0
    bool centerOnBase{false};   // Centraliza X/Z na origem e apoia a base em y = 0
    bool flipWinding{false};    // Inverte orientação das faces (v1 <-> v2) se o .obj vier invertido
};

class ObjLoader {
public:
    static Mesh load(uint32_t id,
                     std::string name,
                     std::shared_ptr<const Material> material,
                     const std::string& filePath,
                     Transform transform = Transform::identity(),
                     const ObjLoadOptions& options = {});

    static std::shared_ptr<Mesh> loadShared(uint32_t id,
                                            std::string name,
                                            std::shared_ptr<const Material> material,
                                            const std::string& filePath,
                                            Transform transform = Transform::identity(),
                                            const ObjLoadOptions& options = {});
};

} // namespace cg
