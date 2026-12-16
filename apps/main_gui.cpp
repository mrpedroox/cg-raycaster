#include <string>
#include "cg/ui/GuiApp.h"

int main(int argc, char** argv) {
    int         smokeFrames = 0;
    std::string smokeOut;
    std::string uiCaptureOut;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--smoke-test") {
            smokeFrames = 4;
            if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) {
                smokeOut = argv[++i];
            } else {
                smokeOut = "output/gui_smoke_render.ppm";
            }
        } else if (arg == "--ui-capture" && i + 1 < argc) {
            uiCaptureOut = argv[++i];
            if (smokeFrames == 0) {
                smokeFrames = 5;
            }
        }
    }
    cg::GuiApp app;
    return app.run(smokeFrames, smokeOut, uiCaptureOut);
}
