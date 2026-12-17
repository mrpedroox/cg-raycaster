#include "cg/io/ImageWriter.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

#if defined(__has_include)
#if __has_include("stb_image_write.h")
#define CG_HAS_STB_IMAGE_WRITE 1
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif
#endif

namespace cg {

namespace {

#if !defined(CG_HAS_STB_IMAGE_WRITE)
void appendBE32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xFFu));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>(value & 0xFFu));
}

uint32_t computeCrc32(const uint8_t* data, std::size_t length) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

uint32_t computeAdler32(const std::vector<uint8_t>& data) {
    uint32_t s1 = 1u;
    uint32_t s2 = 0u;
    for (uint8_t b : data) {
        s1 = (s1 + b) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    return (s2 << 16) | s1;
}

void appendPngChunk(std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& payload) {
    appendBE32(out, static_cast<uint32_t>(payload.size()));
    const std::size_t typePos = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), payload.begin(), payload.end());
    const uint32_t crc = computeCrc32(out.data() + typePos, 4u + payload.size());
    appendBE32(out, crc);
}
#endif

} // namespace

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
#if defined(CG_HAS_STB_IMAGE_WRITE)
    const int stride = buffer.width() * 3;
    return stbi_write_png(filepath.c_str(), buffer.width(), buffer.height(), 3, rgb.data(), stride) != 0;
#else
    const int         width    = buffer.width();
    const int         height   = buffer.height();
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 3u;

    // Scanlines PNG com filtro 0 (None) no início de cada linha
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(height) * (1u + rowBytes));
    for (int y = 0; y < height; ++y) {
        raw.push_back(0x00u);
        const auto rowBegin = rgb.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * rowBytes);
        raw.insert(raw.end(), rowBegin, rowBegin + static_cast<std::ptrdiff_t>(rowBytes));
    }

    // Stream zlib válido (RFC 1950 + RFC 1951 blocos stored BTYPE=00) + Adler-32
    const uint32_t       adler = computeAdler32(raw);
    std::vector<uint8_t> zlibStream;
    const std::size_t    numBlocks = (raw.size() + 65534u) / 65535u;
    zlibStream.reserve(2u + raw.size() + numBlocks * 5u + 4u);
    zlibStream.push_back(0x78u); // CMF: Deflate, janela 32K
    zlibStream.push_back(0x01u); // FLG: FCHECK=1 (0x7801 % 31 == 0)

    std::size_t offset = 0;
    while (offset < raw.size()) {
        const std::size_t remaining = raw.size() - offset;
        const uint16_t    blockLen  = static_cast<uint16_t>(std::min<std::size_t>(remaining, 65535u));
        const bool        isFinal   = (offset + blockLen >= raw.size());
        const uint16_t    nlen      = static_cast<uint16_t>(~blockLen);

        zlibStream.push_back(isFinal ? 0x01u : 0x00u);
        zlibStream.push_back(static_cast<uint8_t>(blockLen & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>((blockLen >> 8) & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>(nlen & 0xFFu));
        zlibStream.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFFu));
        zlibStream.insert(zlibStream.end(),
                          raw.begin() + static_cast<std::ptrdiff_t>(offset),
                          raw.begin() + static_cast<std::ptrdiff_t>(offset + blockLen));
        offset += blockLen;
    }
    appendBE32(zlibStream, adler);

    // Monta arquivo PNG completo: assinatura + IHDR + IDAT + IEND
    std::vector<uint8_t> png;
    png.reserve(8u + 25u + 12u + zlibStream.size() + 12u);
    const uint8_t signature[8] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au};
    png.insert(png.end(), signature, signature + 8);

    std::vector<uint8_t> ihdr;
    ihdr.reserve(13u);
    appendBE32(ihdr, static_cast<uint32_t>(width));
    appendBE32(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8u); // Bit depth = 8
    ihdr.push_back(2u); // Color type = 2 (Truecolor RGB)
    ihdr.push_back(0u); // Compression = deflate
    ihdr.push_back(0u); // Filter = adaptive
    ihdr.push_back(0u); // Interlace = none
    appendPngChunk(png, "IHDR", ihdr);
    appendPngChunk(png, "IDAT", zlibStream);
    appendPngChunk(png, "IEND", {});

    std::ofstream out(filepath, std::ios::out | std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "[ImageWriter] Falha ao abrir arquivo PNG para escrita: " << filepath << "\n";
        return false;
    }
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return out.good();
#endif
}

} // namespace cg
