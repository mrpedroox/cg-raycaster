#include "cg/io/ImageWriter.h"

#include <filesystem>
#include <fstream>
#include <iostream>

#if defined(__has_include)
#if __has_include("stb_image_write.h")
#define CG_HAS_STB_IMAGE_WRITE 1
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif
#endif

namespace cg {

bool ImageWriter::savePPM(const std::string& filepath, const ImageBuffer& buffer, bool binaryP6) {
    const std::filesystem::path path(filepath);
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            std::cerr << "[ImageWriter] Falha ao criar diretorio: " << path.parent_path() << "\n";
            return false;
        }
    }

    const auto rgb = buffer.toRGB8();
    const std::ios::openmode mode = binaryP6 ? (std::ios::out | std::ios::binary) : std::ios::out;
    std::ofstream out(filepath, mode);
    if (!out.is_open()) {
        std::cerr << "[ImageWriter] Falha ao abrir arquivo para escrita: " << filepath << "\n";
        return false;
    }

    if (binaryP6) {
        out << "P6\n" << buffer.width() << " " << buffer.height() << "\n255\n";
        out.write(reinterpret_cast<const char*>(rgb.data()),
                  static_cast<std::streamsize>(rgb.size()));
    } else {
        out << "P3\n" << buffer.width() << " " << buffer.height() << "\n255\n";
        for (std::size_t i = 0; i < rgb.size(); i += 3) {
            out << static_cast<int>(rgb[i]) << ' '
                << static_cast<int>(rgb[i + 1]) << ' '
                << static_cast<int>(rgb[i + 2]) << '\n';
        }
    }

    return out.good();
}

bool ImageWriter::savePNG(const std::string& filepath, const ImageBuffer& buffer) {
#if defined(CG_HAS_STB_IMAGE_WRITE)
    const std::filesystem::path path(filepath);
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            std::cerr << "[ImageWriter] Falha ao criar diretorio: " << path.parent_path() << "\n";
            return false;
        }
    }
    const auto rgb = buffer.toRGB8();
    const int stride = buffer.width() * 3;
    return stbi_write_png(filepath.c_str(), buffer.width(), buffer.height(), 3, rgb.data(), stride) != 0;
#else
    (void)filepath;
    (void)buffer;
    std::cerr << "[ImageWriter] PNG indisponivel: adicione external/stb/stb_image_write.h ou use savePPM().\n";
    return false;
#endif
}

} // namespace cg
