#pragma once

#include <string>
#include "cg/camera/Camera.h"

namespace cg {

enum class CameraPresetId {
    DefaultPerspective,
    ZoomIn,
    ZoomOut,
    OnePointPerspective,
    TwoPointPerspective,
    ThreePointPerspective,
    Orthographic,
    ObliqueCavalier,
    ObliqueCabinet
};

class CameraPresets {
public:
    static Camera      make(CameraPresetId id);
    static const char* presetName(CameraPresetId id);
    static const char* presetSlug(CameraPresetId id);
    static bool        parseSlug(const std::string& slug, CameraPresetId& outId);
};

} // namespace cg
