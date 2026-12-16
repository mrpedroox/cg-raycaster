#include "cg/camera/CameraPresets.h"

#include <cmath>
#include "cg/math/MathUtils.h"

namespace cg {

Camera CameraPresets::make(CameraPresetId id) {
    Camera cam;

    switch (id) {
        case CameraPresetId::DefaultPerspective:
            cam.setLookAt(Point3(11.8, 5.8, 13.0), Point3(5.2, 2.4, 4.8), Point3(11.8, 6.8, 13.0));
            cam.setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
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
            // k_c = (0, 0, 1): paralelo exclusivamente ao eixo Z -> 1 ponto de fuga
            cam.setLookAt(Point3(6.0, 3.8, 15.0), Point3(6.0, 3.8, 5.5), Point3(6.0, 4.8, 15.0));
            cam.setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::TwoPointPerspective:
            // E_y == A_y => k_c.y == 0, k_c.x != 0, k_c.z != 0 -> 2 pontos de fuga
            cam.setLookAt(Point3(14.0, 3.8, 14.0), Point3(5.5, 3.8, 5.5), Point3(14.0, 4.8, 14.0));
            cam.setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::ThreePointPerspective:
            // k_x, k_y, k_z != 0 -> 3+ pontos de fuga
            cam.setLookAt(Point3(13.8, 9.2, 13.8), Point3(5.5, 2.5, 5.5), Point3(13.8, 10.2, 13.8));
            cam.setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::Orthographic:
            cam.setLookAt(Point3(13.0, 7.5, 13.0), Point3(5.5, 2.8, 5.5), Point3(13.0, 8.5, 13.0));
            cam.setWindow(1.0, -7.2, 7.2, -5.4, 5.4);
            cam.setProjection(ProjectionType::Orthographic);
            break;

        case CameraPresetId::ObliqueCavalier: {
            const double L     = 1.0;
            const double angle = degToRad(45.0);
            const double cx    = 6.5 * L * std::cos(angle);
            const double cy    = 6.5 * L * std::sin(angle);
            cam.setLookAt(Point3(6.0, 3.8, 12.0), Point3(6.0, 3.8, 5.5), Point3(6.0, 4.8, 12.0));
            cam.setWindow(1.0, cx - 8.0, cx + 8.0, cy - 6.0, cy + 6.0);
            cam.setObliqueParams(L, angle);
            cam.setProjection(ProjectionType::Oblique);
            break;
        }

        case CameraPresetId::ObliqueCabinet: {
            const double L     = 0.5;
            const double angle = degToRad(45.0);
            const double cx    = 6.5 * L * std::cos(angle);
            const double cy    = 6.5 * L * std::sin(angle);
            cam.setLookAt(Point3(6.0, 3.8, 12.0), Point3(6.0, 3.8, 5.5), Point3(6.0, 4.8, 12.0));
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
