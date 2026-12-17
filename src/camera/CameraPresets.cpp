#include "cg/camera/CameraPresets.h"

#include <cmath>
#include "cg/math/MathUtils.h"

namespace cg {

Camera CameraPresets::make(CameraPresetId id) {
    Camera cam;

    switch (id) {
        case CameraPresetId::DefaultPerspective:
            cam.setLookAt(Point3(5.60, 1.78, 13.90), Point3(6.14, 1.90, 11.40), Point3(5.60, 2.78, 13.90));
            cam.setWindow(1.38, -1.28, 1.28, -0.96, 0.96);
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
            // k_c = (0, 0, 1): centralizado no eixo do Pos Ronda / Sahur -> 1 ponto de fuga ao fundo
            cam.setLookAt(Point3(6.10, 1.90, 14.30), Point3(6.10, 1.90, 6.00), Point3(6.10, 2.90, 14.30));
            cam.setWindow(1.35, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::TwoPointPerspective:
            // E_y == A_y => k_c.y == 0, k_c.x != 0, k_c.z != 0 -> 2 pontos de fuga (Pos Ronda + Sahur + poste)
            cam.setLookAt(Point3(3.40, 2.00, 14.50), Point3(7.40, 2.00, 10.20), Point3(3.40, 3.00, 14.50));
            cam.setWindow(1.30, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::ThreePointPerspective:
            // k_x, k_y, k_z != 0 -> 3+ pontos de fuga (contra-plongee sob o beiral mostrando Sahur, placa e poste)
            cam.setLookAt(Point3(3.15, 1.05, 14.55), Point3(7.10, 2.35, 10.60), Point3(3.15, 2.05, 14.55));
            cam.setWindow(1.30, -1.28, 1.28, -0.96, 0.96);
            cam.setProjection(ProjectionType::Perspective);
            break;

        case CameraPresetId::Orthographic:
            cam.setLookAt(Point3(2.80, 2.55, 16.00), Point3(6.60, 1.90, 10.60), Point3(2.80, 3.55, 16.00));
            cam.setWindow(1.0, -4.4, 4.4, -3.3, 3.3);
            cam.setProjection(ProjectionType::Orthographic);
            break;

        case CameraPresetId::ObliqueCavalier: {
            const double L     = 1.0;
            const double angle = degToRad(158.0);
            const double dist  = 4.5;
            const double cx    = dist * L * std::cos(angle);
            const double cy    = dist * L * std::sin(angle);
            cam.setLookAt(Point3(6.20, 2.00, 16.00), Point3(6.20, 2.00, 10.00), Point3(6.20, 3.00, 16.00));
            cam.setWindow(1.0, cx - 5.2, cx + 5.2, cy - 3.9, cy + 3.9);
            cam.setObliqueParams(L, angle);
            cam.setProjection(ProjectionType::Oblique);
            break;
        }

        case CameraPresetId::ObliqueCabinet: {
            const double L     = 0.5;
            const double angle = degToRad(45.0);
            const double dist  = 5.0;
            const double cx    = dist * L * std::cos(angle);
            const double cy    = dist * L * std::sin(angle);
            cam.setLookAt(Point3(5.70, 2.00, 16.00), Point3(5.70, 2.00, 10.00), Point3(5.70, 3.00, 16.00));
            cam.setWindow(1.0, cx - 5.0, cx + 5.0, cy - 3.75, cy + 3.75);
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
