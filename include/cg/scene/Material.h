#pragma once

#include <memory>
#include <string>
#include "cg/math/Vec3.h"
#include "cg/scene/Texture.h"

namespace cg {

struct Material {
    std::string                    name{"default"};
    Color                          ka{0.1, 0.1, 0.1}; // Reflexão ambiente
    Color                          kd{0.7, 0.7, 0.7}; // Reflexão difusa
    Color                          ks{0.2, 0.2, 0.2}; // Reflexão especular
    double                         shininess{16.0};   // Expoente m de Phong
    std::shared_ptr<const Texture> diffuseTexture;    // Opcional (1.3.3)

    Color evaluateKd(double u, double v, const Point3& p) const {
        return diffuseTexture ? diffuseTexture->sample(u, v, p) : kd;
    }
};

} // namespace cg
