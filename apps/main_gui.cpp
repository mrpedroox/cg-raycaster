#include <string>
#include "cg/ui/GuiApp.h"

int main(int argc, char** argv) {
    int         smokeFrames = 0;
    std::string smokeOut;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--smoke-test") {
            smokeFrames = 4;
            smokeOut    = (i + 1 < argc) ? argv[++i] : "output/gui_smoke_render.ppm";
        }
    }
    cg::GuiApp app;
    return app.run(smokeFrames, smokeOut);
}
