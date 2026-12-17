#include "cg/camera/CameraPresets.h"

#include <cmath>
#include "cg/math/MathUtils.h"

namespace cg {

Camera CameraPresets::make(CameraPresetId id) {
    Camera cam;

    switch (id) {
        case CameraPresetId::DefaultPerspective:
            cam.setLookAt(Point3(6.30, 3.85, 16.40), Point3(7.20, 2.05, 8.20), Point3(6.30, 4.85, 16.40));
            cam.setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::ZoomIn:
            cam = make(CameraPresetId::DefaultPerspective);
            cam.zoom(1.8);
            break;

        case CameraPresetId::ZoomOut:
            cam = make(CameraPresetId::DefaultPerspective);
            cam.zoom(0.55);
            break;

        case CameraPresetId::OnePointPerspective:
            // k_c = (0, 0, 1): centralizado no eixo da rua (x=6.80) -> 1 ponto de fuga ao fundo
            cam.setLookAt(Point3(6.80, 2.65, 16.40), Point3(6.80, 2.65, 6.00), Point3(6.80, 3.65, 16.40));
            cam.setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::TwoPointPerspective:
            // E_y == A_y => k_c.y == 0, k_c.x != 0, k_c.z != 0 -> 2 pontos de fuga (quina da Casa 1 + rua + Sahur)
            cam.setLookAt(Point3(3.10, 2.75, 16.30), Point3(10.20, 2.75, 7.80), Point3(3.10, 3.75, 16.30));
            cam.setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::ThreePointPerspective:
            // k_x, k_y, k_z != 0 -> 3+ pontos de fuga (vista aerea diagonal sobre a rua e postes)
            cam.setLookAt(Point3(2.40, 9.20, 16.20), Point3(8.80, 1.80, 7.60), Point3(2.40, 10.20, 16.20));
            cam.setWindow(1.2, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::Orthographic:
            cam.setLookAt(Point3(2.80, 8.60, 16.40), Point3(8.20, 2.00, 7.80), Point3(2.80, 9.60, 16.40));
            cam.setWindow(1.0, -7.6, 7.6, -5.7, 5.7);
            cam.setProjection(ProjectionType::Orthographic);
            break;

        case CameraPresetId::ObliqueCavalier: {
            const double L     = 1.0;
            const double angle = degToRad(45.0);
            const double dist  = 8.0;
            const double cx    = dist * L * std::cos(angle);
            const double cy    = dist * L * std::sin(angle);
            cam.setLookAt(Point3(7.60, 2.60, 17.00), Point3(7.60, 2.60, 9.00), Point3(7.60, 3.60, 17.00));
            cam.setWindow(1.0, cx - 7.6, cx + 7.6, cy - 5.7, cy + 5.7);
            cam.setObliqueParams(L, angle);
            cam.setProjection(ProjectionType::Oblique);
            break;
        }

        case CameraPresetId::ObliqueCabinet: {
            const double L     = 0.5;
            const double angle = degToRad(45.0);
            const double dist  = 8.0;
            const double cx    = dist * L * std::cos(angle);
            const double cy    = dist * L * std::sin(angle);
            cam.setLookAt(Point3(7.60, 2.60, 17.00), Point3(7.60, 2.60, 9.00), Point3(7.60, 3.60, 17.00));
            cam.setWindow(1.0, cx - 7.2, cx + 7.2, cy - 5.4, cy + 5.4);
            cam.setObliqueParams(L, angle);
            cam.setProjection(ProjectionType::Oblique);
            break;
        }
    }

    return cam;
}

const char* CameraPresets::presetName(CameraPresetId id) {
    switch (id) {
        case CameraPresetId::DefaultPerspective:    return "Perspectiva Padrao";
        case CameraPresetId::ZoomIn:                return "Zoom In";
        case CameraPresetId::ZoomOut:               return "Zoom Out";
        case CameraPresetId::OnePointPerspective:   return "1 Ponto de Fuga";
        case CameraPresetId::TwoPointPerspective:   return "2 Pontos de Fuga";
        case CameraPresetId::ThreePointPerspective: return "3+ Pontos de Fuga";
        case CameraPresetId::Orthographic:          return "Ortografica";
        case CameraPresetId::ObliqueCavalier:       return "Obliqua Cavalier (L=1.0)";
        case CameraPresetId::ObliqueCabinet:        return "Obliqua Cabinet (L=0.5)";
    }
    return "Desconhecido";
}

const char* CameraPresets::presetSlug(CameraPresetId id) {
    switch (id) {
        case CameraPresetId::DefaultPerspective:    return "default";
        case CameraPresetId::ZoomIn:                return "zoom-in";
        case CameraPresetId::ZoomOut:               return "zoom-out";
        case CameraPresetId::OnePointPerspective:   return "1pf";
        case CameraPresetId::TwoPointPerspective:   return "2pf";
        case CameraPresetId::ThreePointPerspective: return "3pf";
        case CameraPresetId::Orthographic:          return "ortho";
        case CameraPresetId::ObliqueCavalier:       return "cavalier";
        case CameraPresetId::ObliqueCabinet:        return "cabinet";
    }
    return "default";
}

bool CameraPresets::parseSlug(const std::string& slug, CameraPresetId& outId) {
    if (slug == "default") {
        outId = CameraPresetId::DefaultPerspective;
        return true;
    }
    if (slug == "zoom-in") {
        outId = CameraPresetId::ZoomIn;
        return true;
    }
    if (slug == "zoom-out") {
        outId = CameraPresetId::ZoomOut;
        return true;
    }
    if (slug == "1pf") {
        outId = CameraPresetId::OnePointPerspective;
        return true;
    }
    if (slug == "2pf") {
        outId = CameraPresetId::TwoPointPerspective;
        return true;
    }
    if (slug == "3pf") {
        outId = CameraPresetId::ThreePointPerspective;
        return true;
    }
    if (slug == "ortho") {
        outId = CameraPresetId::Orthographic;
        return true;
    }
    if (slug == "cavalier") {
        outId = CameraPresetId::ObliqueCavalier;
        return true;
    }
    if (slug == "cabinet") {
        outId = CameraPresetId::ObliqueCabinet;
        return true;
    }
    return false;
}

} // namespace cg
