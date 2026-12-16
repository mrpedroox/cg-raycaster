#include "cg/io/ImageTexture.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>
#include "cg/math/MathUtils.h"

#if defined(__has_include)
#if __has_include("stb_image.h")
#define CG_HAS_STB_IMAGE 1
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif
#endif

namespace cg {

namespace {

// Consome espaços e linhas de comentário '#' do cabeçalho PPM (P3 e P6)
std::string nextPPMToken(std::istream& in) {
    std::string token;
    while (in >> token) {
        if (!token.empty() && token[0] == '#') {
            std::string dummy;
            std::getline(in, dummy);
            continue;
        }
        return token;
    }
    return {};
}

} // namespace

ImageTexture::ImageTexture(const std::string& filepath, bool bilinearFilter)
    : m_bilinear(bilinearFilter) {
    const std::string resolved = resolveAssetPath(filepath);
    if (!loadFromFile(resolved)) {
        std::cerr << "[ImageTexture] Aviso: falha ao carregar '" << filepath
                  << "' (resolvido: '" << resolved << "'). Usando grade UV de fallback.\n";
        const ImageBuffer fallback = generateUVCalibrationGrid(128, 128, 8);
        m_width  = fallback.width();
        m_height = fallback.height();
        m_pixels.resize(static_cast<std::size_t>(m_width * m_height));
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                m_pixels[static_cast<std::size_t>(y * m_width + x)] = fallback.getPixel(x, y);
            }
        }
    }
}

ImageTexture::ImageTexture(const ImageBuffer& buffer, bool bilinearFilter)
    : m_width(buffer.width()),
      m_height(buffer.height()),
      m_bilinear(bilinearFilter) {
    if (m_width > 0 && m_height > 0) {
        m_pixels.resize(static_cast<std::size_t>(m_width * m_height));
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                m_pixels[static_cast<std::size_t>(y * m_width + x)] = buffer.getPixel(x, y);
            }
        }
    }
}

ImageTexture::ImageTexture(int width, int height, std::vector<Color> pixels, bool bilinearFilter)
    : m_width(width),
      m_height(height),
      m_pixels(std::move(pixels)),
      m_bilinear(bilinearFilter) {}

std::string ImageTexture::resolveAssetPath(const std::string& relativeOrAbsPath) {
    namespace fs = std::filesystem;
    const fs::path direct(relativeOrAbsPath);
    if (fs::exists(direct)) {
        return direct.string();
    }

#ifdef CG_ASSETS_DIR
    const fs::path fromAssets = fs::path(CG_ASSETS_DIR) / direct;
    if (fs::exists(fromAssets)) {
        return fromAssets.string();
    }
#endif

    return relativeOrAbsPath;
}

bool ImageTexture::loadFromFile(const std::string& resolvedPath) {
    namespace fs = std::filesystem;
    if (!fs::exists(resolvedPath)) {
        return false;
    }

    const std::string ext = fs::path(resolvedPath).extension().string();
    if (ext == ".ppm" || ext == ".PPM") {
        return loadPPM(resolvedPath);
    }

#if defined(CG_HAS_STB_IMAGE)
    int      w        = 0;
    int      h        = 0;
    int      channels = 0;
    uint8_t* data     = stbi_load(resolvedPath.c_str(), &w, &h, &channels, 3);
    if (data != nullptr && w > 0 && h > 0) {
        m_width  = w;
        m_height = h;
        m_pixels.resize(static_cast<std::size_t>(w * h));
        constexpr double inv255 = 1.0 / 255.0;
        for (int i = 0; i < w * h; ++i) {
            m_pixels[static_cast<std::size_t>(i)] = Color(
                data[i * 3 + 0] * inv255,
                data[i * 3 + 1] * inv255,
                data[i * 3 + 2] * inv255
            );
        }
        stbi_image_free(data);
        return true;
    }
    if (data != nullptr) {
        stbi_image_free(data);
    }
#endif

    // Tenta PPM como última alternativa mesmo sem extensão .ppm
    return loadPPM(resolvedPath);
}

bool ImageTexture::loadPPM(const std::string& resolvedPath) {
    std::ifstream in(resolvedPath, std::ios::in | std::ios::binary);
    if (!in.is_open()) {
        return false;
    }

    const std::string magic      = nextPPMToken(in);
    const std::string widthTok   = nextPPMToken(in);
    const std::string heightTok  = nextPPMToken(in);
    const std::string maxValTok  = nextPPMToken(in);

    if ((magic != "P6" && magic != "P3") || widthTok.empty() || heightTok.empty() || maxValTok.empty()) {
        return false;
    }

    const int w      = std::stoi(widthTok);
    const int h      = std::stoi(heightTok);
    const int maxVal = std::stoi(maxValTok);
    if (w <= 0 || h <= 0 || maxVal <= 0) {
        return false;
    }

    m_width  = w;
    m_height = h;
    m_pixels.resize(static_cast<std::size_t>(w * h));
    const double invMax = 1.0 / static_cast<double>(maxVal);

    if (magic == "P6") {
        // Consome exatamente 1 caractere de whitespace após maxVal antes do payload binário
        in.get();
        std::vector<uint8_t> raw(static_cast<std::size_t>(w * h * 3));
        in.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
        if (in.gcount() != static_cast<std::streamsize>(raw.size())) {
            m_width = m_height = 0;
            m_pixels.clear();
            return false;
        }
        for (int i = 0; i < w * h; ++i) {
            m_pixels[static_cast<std::size_t>(i)] = Color(
                raw[static_cast<std::size_t>(i * 3 + 0)] * invMax,
                raw[static_cast<std::size_t>(i * 3 + 1)] * invMax,
                raw[static_cast<std::size_t>(i * 3 + 2)] * invMax
            );
        }
        return true;
    }

    // Formato ASCII P3
    for (int i = 0; i < w * h; ++i) {
        const std::string rTok = nextPPMToken(in);
        const std::string gTok = nextPPMToken(in);
        const std::string bTok = nextPPMToken(in);
        if (rTok.empty() || gTok.empty() || bTok.empty()) {
            m_width = m_height = 0;
            m_pixels.clear();
            return false;
        }
        m_pixels[static_cast<std::size_t>(i)] = Color(
            std::stoi(rTok) * invMax,
            std::stoi(gTok) * invMax,
            std::stoi(bTok) * invMax
        );
    }
    return true;
}

Color ImageTexture::texelAt(int x, int y) const {
    const int cx = std::max(0, std::min(x, m_width - 1));
    const int cy = std::max(0, std::min(y, m_height - 1));
    return m_pixels[static_cast<std::size_t>(cy * m_width + cx)];
}

Color ImageTexture::sample(double u, double v, const Point3& /*worldPoint*/) const {
    if (!isValid()) {
        return Color(1.0, 0.0, 1.0); // Magenta diagnóstico caso vazia
    }

    // Wrap cíclico em [0, 1) (repetição limpa de textura)
    double wu = u - std::floor(u);
    double wv = v - std::floor(v);
    wu        = clamp(wu, 0.0, 1.0);
    // Inversão vertical (Armadilha #5 do PLANO.md): v=0 matemático é a base, mas linha 0 da imagem é o topo!
    wv        = 1.0 - clamp(wv, 0.0, 1.0);

    if (!m_bilinear || m_width == 1 || m_height == 1) {
        const int ix = static_cast<int>(std::lround(wu * (m_width - 1)));
        const int iy = static_cast<int>(std::lround(wv * (m_height - 1)));
        return texelAt(ix, iy);
    }

    // Filtragem bilinear suave entre os 4 texels vizinhos
    const double fx = wu * (m_width - 1);
    const double fy = wv * (m_height - 1);
    const int    x0 = static_cast<int>(std::floor(fx));
    const int    y0 = static_cast<int>(std::floor(fy));
    const int    x1 = std::min(x0 + 1, m_width - 1);
    const int    y1 = std::min(y0 + 1, m_height - 1);
    const double tx = fx - x0;
    const double ty = fy - y0;

    const Color c00 = texelAt(x0, y0);
    const Color c10 = texelAt(x1, y0);
    const Color c01 = texelAt(x0, y1);
    const Color c11 = texelAt(x1, y1);

    const Color top    = c00 * (1.0 - tx) + c10 * tx;
    const Color bottom = c01 * (1.0 - tx) + c11 * tx;
    return top * (1.0 - ty) + bottom * ty;
}

ImageBuffer ImageTexture::generateUVCalibrationGrid(int width, int height, int cells) {
    ImageBuffer buf(width, height);
    const int   safeCells = std::max(2, cells);

    for (int y = 0; y < height; ++y) {
        // Linha y=0 fica no topo -> corresponde a v = 1.0
        const double v = 1.0 - (static_cast<double>(y) + 0.5) / static_cast<double>(height);
        for (int x = 0; x < width; ++x) {
            const double u = (static_cast<double>(x) + 0.5) / static_cast<double>(width);

            const double cu     = u * safeCells;
            const double cv     = v * safeCells;
            const int    iu     = static_cast<int>(std::floor(cu));
            const int    iv     = static_cast<int>(std::floor(cv));
            const double localU = cu - iu;
            const double localV = cv - iv;

            // Linhas de borda escuras para evidenciar a malha UV nas esferas/cilindros/cones
            const bool isBorder = (localU < 0.06 || localU > 0.94 || localV < 0.06 || localV > 0.94);
            if (isBorder) {
                buf.setPixel(x, y, Color(0.08, 0.09, 0.12));
                continue;
            }

            // Gradiente UV vibrante alternando quadrados claros e levemente escurecidos
            const bool   evenTile = ((iu + iv) & 1) == 0;
            const double shade    = evenTile ? 1.0 : 0.72;
            const Color  base(
                (0.20 + 0.75 * u) * shade,
                (0.25 + 0.65 * v) * shade,
                (0.85 - 0.55 * u * v) * shade
            );
            buf.setPixel(x, y, clampColor(base));
        }
    }
    return buf;
}

} // namespace cg
