#pragma once

#include <string>
#include <vector>
#include "cg/math/Vec3.h"
#include "cg/render/ImageBuffer.h"
#include "cg/scene/Texture.h"

namespace cg {

// Requisito 1.3.3 (Obrigatório): Textura 2D baseada em imagem mapeada por coordenadas UV
class ImageTexture : public Texture {
public:
    // Constrói textura a partir de um arquivo no disco (.ppm P3/P6 nativamente,
    // ou .png/.jpg/.bmp automaticamente se stb_image.h estiver presente em external/stb/).
    // Resolve caminhos relativos usando CG_ASSETS_DIR caso o caminho direto não exista.
    explicit ImageTexture(const std::string& filepath, bool bilinearFilter = true);

    // Constrói textura em memória diretamente de um ImageBuffer (ex.: grade UV de calibração)
    explicit ImageTexture(const ImageBuffer& buffer, bool bilinearFilter = true);

    ImageTexture(int width, int height, std::vector<Color> pixels, bool bilinearFilter = true);

    Color sample(double u, double v, const Point3& worldPoint) const override;

    bool isValid() const { return m_width > 0 && m_height > 0 && !m_pixels.empty(); }
    int  width() const { return m_width; }
    int  height() const { return m_height; }

    // Resolve caminho de asset usando o diretório atual ou a macro CMake CG_ASSETS_DIR
    static std::string resolveAssetPath(const std::string& relativeOrAbsPath);

    // Gera uma textura de grade UV colorida de calibração (útil para provar mapeamento UV e salvar em assets/)
    static ImageBuffer generateUVCalibrationGrid(int width = 256, int height = 256, int cells = 8);

private:
    bool  loadFromFile(const std::string& resolvedPath);
    bool  loadPPM(const std::string& resolvedPath);
    Color texelAt(int x, int y) const;

    int                m_width{0};
    int                m_height{0};
    std::vector<Color> m_pixels;
    bool               m_bilinear{true};
};

} // namespace cg
