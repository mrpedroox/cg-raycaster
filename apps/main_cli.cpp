#include <iostream>
#include <string>
#include "cg/camera/Camera.h"
#include "cg/io/ImageWriter.h"
#include "cg/render/ImageBuffer.h"

int main(int argc, char** argv) {
    const int         width      = 500;
    const int         height     = 500;
    const std::string outputPath = (argc > 1) ? argv[1] : "output/m0_camera_rays.ppm";

    cg::Camera camera;
    camera.setLookAt(
        cg::Point3(6.0, 5.0, 12.0), // Eye (1º octante)
        cg::Point3(6.0, 3.0, 5.0),  // At
        cg::Point3(6.0, 6.0, 12.0)  // Up point (v_up = (0, 1, 0))
    );
    camera.setWindow(1.0, -1.0, 1.0, -1.0, 1.0);
    camera.setProjection(cg::ProjectionType::Perspective);

    cg::ImageBuffer buffer(width, height);

#ifdef _OPENMP
#pragma omp parallel for schedule(dynamic)
#endif
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const cg::Ray  ray = camera.generateRay(x + 0.5, y + 0.5, width, height);
            const cg::Vec3 d   = ray.direction.normalized();
            const cg::Color rgb(
                (d.x + 1.0) * 0.5,
                (d.y + 1.0) * 0.5,
                (d.z + 1.0) * 0.5
            );
            buffer.setPixel(x, y, rgb);
        }
    }

    if (!cg::ImageWriter::savePPM(outputPath, buffer, true)) {
        std::cerr << "[M0] Erro ao salvar imagem de teste em: " << outputPath << "\n";
        return 1;
    }

    std::cout << "[M0] Render de teste gerado com sucesso: " << outputPath
              << " (" << width << "x" << height << " px)\n";
    return 0;
}
