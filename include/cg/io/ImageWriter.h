#pragma once

#include <string>
#include "cg/render/ImageBuffer.h"

namespace cg {

class ImageWriter {
public:
    static bool savePPM(const std::string& filepath,
                        const ImageBuffer& buffer,
                        bool binaryP6 = true);

    static bool savePNG(const std::string& filepath,
                        const ImageBuffer& buffer);
};

} // namespace cg
