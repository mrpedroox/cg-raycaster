#pragma once

#include <cstdint>
#include <vector>
#include "cg/math/Vec3.h"

namespace cg {

class ImageBuffer {
public:
    ImageBuffer(int width, int height);

    int width() const { return m_width; }
    int height() const { return m_height; }

    void  setPixel(int x, int y, const Color& color);
    Color getPixel(int x, int y) const;

    std::vector<uint8_t> toRGB8() const;
    std::vector<uint8_t> toRGBA8() const;
    void                 writeRGBA8(std::vector<uint8_t>& out) const;

private:
    int                m_width;
    int                m_height;
    std::vector<Color> m_pixels;
};

} // namespace cg
