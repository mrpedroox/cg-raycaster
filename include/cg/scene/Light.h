#pragma once

#include <string>
#include <utility>
#include "cg/math/Vec3.h"

namespace cg {

struct LightSample {
    Vec3   directionToLight; // Vetor unitário L apontando do hitPoint para a luz
    Color  radiance;         // Intensidade já com atenuação / cutoff do Spot
    double distance{0.0};    // Finita para Point/Spot; +INF para Directional
};

class Light {
public:
    virtual ~Light() = default;
    virtual LightSample sampleLi(const Point3& hitPoint) const = 0;
    virtual const char* typeName() const = 0;

    // Suporte a edição interativa ao vivo na GUI (Dear ImGui) durante a arguição
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }

    const std::string& name() const { return m_name; }
    void setName(std::string name) { m_name = std::move(name); }

protected:
    std::string m_name{"Light"};
    bool        m_enabled{true};
};

} // namespace cg
