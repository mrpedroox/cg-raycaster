#include "cg/render/ImageBuffer.h"

#include <cmath>
#include <stdexcept>

namespace cg {

namespace {

inline uint8_t toByte(double channel) {
    const double clamped = clamp(channel, 0.0, 1.0);
    return static_cast<uint8_t>(clamped * 255.0 + 0.5);
}

} // namespace

ImageBuffer::ImageBuffer(int width, int height)
    : m_width(width),
      m_height(height),
      m_pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), Color(0.0, 0.0, 0.0)) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("ImageBuffer dimensions must be positive");
    }
}

void ImageBuffer::setPixel(int x, int y, const Color& color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) {
        return;
    }
    m_pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(x)] = color;
}

Color ImageBuffer::getPixel(int x, int y) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) {
        return Color(0.0, 0.0, 0.0);
    }
    return m_pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(x)];
}

std::vector<uint8_t> ImageBuffer::toRGB8() const {
    std::vector<uint8_t> bytes;
    bytes.reserve(m_pixels.size() * 3);
    for (const Color& c : m_pixels) {
        bytes.push_back(toByte(c.r));
        bytes.push_back(toByte(c.g));
        bytes.push_back(toByte(c.b));
    }
    return bytes;
}

void ImageBuffer::writeRGBA8(std::vector<uint8_t>& out) const {
    const std::size_t n = m_pixels.size();
    out.resize(n * 4u);
    uint8_t* dst = out.data();
    for (std::size_t i = 0; i < n; ++i) {
        const Color& c = m_pixels[i];
        dst[i * 4u + 0u] = toByte(c.r);
        dst[i * 4u + 1u] = toByte(c.g);
        dst[i * 4u + 2u] = toByte(c.b);
        dst[i * 4u + 3u] = 255u;
    }
}

std::vector<uint8_t> ImageBuffer::toRGBA8() const {
    std::vector<uint8_t> bytes;
    writeRGBA8(bytes);
    return bytes;
}

} // namespace cg
