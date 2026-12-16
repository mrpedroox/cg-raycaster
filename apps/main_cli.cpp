#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "cg/camera/Camera.h"
#include "cg/camera/CameraPresets.h"
#include "cg/io/ImageWriter.h"
#include "cg/picking/Picker.h"
#include "cg/render/ImageBuffer.h"
#include "cg/render/Renderer.h"
#include "cg/scene/Scene.h"
#include "cg/scene/TestScenes.h"

namespace {

enum class SceneChoice {
    PrimitivesAndTexture,
    CalibrationBox
};

void printUsage(const char* exeName) {
    std::cout
        << "Uso: " << exeName << " [opcoes]\n"
        << "Opcoes:\n"
        << "  --help                          Exibe esta ajuda\n"
        << "  --scene <primitives|box>        Seleciona cena de calibracao (padrao: primitives)\n"
        << "  --preset <slug>                 Preset de camera: default, zoom-in, zoom-out,\n"
        << "                                  1pf, 2pf, 3pf, ortho, cavalier, cabinet\n"
        << "  --width <W>                     Largura da imagem (padrao: 800)\n"
        << "  --height <H>                    Altura da imagem (padrao: 600)\n"
        << "  --spp <1|2>                     Amostras SSAA por eixo (padrao: 1)\n"
        << "  --no-shadows                    Desativa shadow rays\n"
        << "  --out <caminho.ppm>             Caminho do arquivo PPM de saida (padrao: output/render_default.ppm)\n"
        << "  --pick <px> <py>                Executa Pick no pixel (px, py) apos carregar cena/camera\n"
        << "  --render-mandatory              Gera renders obrigatorios (>=500x500, zoom in/out) + log de Pick\n"
        << "  --render-all-demos              Executa --render-mandatory + bateria completa de bonus M3\n";
}

cg::Scene buildSelectedScene(SceneChoice choice, cg::Camera* outDefaultCamera) {
    if (choice == SceneChoice::CalibrationBox) {
        return cg::TestScenes::buildCalibrationBox(outDefaultCamera);
    }
    return cg::TestScenes::buildPrimitivesAndTexture(outDefaultCamera);
}

bool validateOctantOrReport(const cg::Scene& scene, const std::string& label) {
    std::string report;
    if (!scene.validateFirstOctant(&report)) {
        std::cerr << "[ERRO][1o Octante] Violacao na cena '" << label << "':\n" << report << "\n";
        return false;
    }
    std::cout << "[OK][1o Octante] Cena '" << label << "' validada estritamente em x,y,z > 0.\n";
    return true;
}

void printPickReport(const cg::PickResult& res, int px, int py) {
    std::cout << "[Pick] Pixel (" << px << ", " << py << ") -> ";
    if (!res.hit) {
        std::cout << "HIT: nao (fundo da cena)\n";
        return;
    }

    const cg::HitRecord& rec = res.record;
    const std::string rootName = rec.rootObject ? rec.rootObject->name() : "<null>";
    const uint32_t    rootId   = rec.rootObject ? rec.rootObject->id() : 0;
    const std::string objName  = rec.object ? rec.object->name() : "<null>";
    const char*       objType  = rec.object ? rec.object->typeName() : "<null>";
    const std::string matName  = rec.material ? rec.material->name : "<null>";

    std::cout << std::fixed << std::setprecision(4)
              << "HIT: sim | rootObject=\"" << rootName << "\" (id=" << rootId << ")"
              << " | object=\"" << objName << "\" (" << objType << ")"
              << " | material=\"" << matName << "\""
              << " | t=" << rec.t
              << " | point=(" << rec.point.x << ", " << rec.point.y << ", " << rec.point.z << ")"
              << " | normal=(" << rec.normal.x << ", " << rec.normal.y << ", " << rec.normal.z << ")"
              << " | uv=(" << rec.u << ", " << rec.v << ")";

    if (rec.rootObject != nullptr) {
        const cg::AABB b = rec.rootObject->worldBounds();
        std::cout << " | worldBounds=[("
                  << b.min.x << ", " << b.min.y << ", " << b.min.z << ") .. ("
                  << b.max.x << ", " << b.max.y << ", " << b.max.z << ")]";
    }
    std::cout << "\n";
}

bool renderAndSave(const cg::Renderer& renderer,
                   const cg::Scene& scene,
                   const cg::Camera& camera,
                   const cg::RenderConfig& cfg,
                   const std::string& outPath) {
    const auto t0  = std::chrono::steady_clock::now();
    const cg::ImageBuffer buffer = renderer.render(scene, camera, cfg);
    const auto t1  = std::chrono::steady_clock::now();
    const auto ms  = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    if (!cg::ImageWriter::savePPM(outPath, buffer, true)) {
        std::cerr << "[ERRO] Falha ao salvar PPM em: " << outPath << "\n";
        return false;
    }

    std::cout << "[Render] " << outPath << " (" << cfg.width << "x" << cfg.height
              << ", spp=" << cfg.samplesPerAxis << "x" << cfg.samplesPerAxis
              << ", shadows=" << (cfg.enableShadows ? "on" : "off")
              << ") concluido em " << ms << " ms.\n";
    return true;
}

int runMandatorySuite(const cg::RenderConfig& baseCfg) {
    cg::Renderer renderer;
    cg::Camera   defaultCam;
    const cg::Scene scene = cg::TestScenes::buildPrimitivesAndTexture(&defaultCam);

    if (!validateOctantOrReport(scene, "PrimitivesAndTexture")) {
        return 1;
    }

    cg::RenderConfig cfg = baseCfg;
    if (cfg.width < 500) {
        cfg.width = 500;
    }
    if (cfg.height < 500) {
        cfg.height = 500;
    }

    if (!renderAndSave(renderer, scene, defaultCam, cfg, "output/m2_primitives_default.ppm")) {
        return 1;
    }

    cg::Camera zoomInCam = defaultCam;
    zoomInCam.zoom(1.8);
    if (!renderAndSave(renderer, scene, zoomInCam, cfg, "output/m2_zoom_in.ppm")) {
        return 1;
    }

    cg::Camera zoomOutCam = defaultCam;
    zoomOutCam.zoom(0.55);
    if (!renderAndSave(renderer, scene, zoomOutCam, cfg, "output/m2_zoom_out.ppm")) {
        return 1;
    }

    const std::vector<std::pair<int, int>> samplePixels = {
        {cfg.width / 2, cfg.height / 2},
        {cfg.width / 4, cfg.height / 2},
        {(3 * cfg.width) / 4, cfg.height / 2},
        {cfg.width / 2, (3 * cfg.height) / 4},
        {10, 10}
    };
    for (const auto& px : samplePixels) {
        const cg::PickResult res = cg::Picker::pick(px.first, px.second, cfg.width, cfg.height, defaultCam, scene);
        printPickReport(res, px.first, px.second);
    }

    return 0;
}

int runBonusDemosSuite(const cg::RenderConfig& baseCfg) {
    if (runMandatorySuite(baseCfg) != 0) {
        return 1;
    }

    cg::Renderer renderer;
    const cg::Scene boxScene = cg::TestScenes::buildCalibrationBox(nullptr);
    if (!validateOctantOrReport(boxScene, "CalibrationBox")) {
        return 1;
    }

    cg::RenderConfig cfg = baseCfg;
    if (cfg.width < 500) {
        cfg.width = 500;
    }
    if (cfg.height < 500) {
        cfg.height = 500;
    }

    const struct DemoEntry {
        cg::CameraPresetId preset;
        const char*        filename;
    } demos[] = {
        {cg::CameraPresetId::OnePointPerspective,   "output/m3_fuga_1p.ppm"},
        {cg::CameraPresetId::TwoPointPerspective,   "output/m3_fuga_2p.ppm"},
        {cg::CameraPresetId::ThreePointPerspective, "output/m3_fuga_3p.ppm"},
        {cg::CameraPresetId::Orthographic,          "output/m3_ortografica.ppm"},
        {cg::CameraPresetId::ObliqueCavalier,       "output/m3_obliqua_cavalier.ppm"},
        {cg::CameraPresetId::ObliqueCabinet,        "output/m3_obliqua_cabinet.ppm"}
    };

    for (const auto& demo : demos) {
        const cg::Camera cam = cg::CameraPresets::make(demo.preset);
        if (!renderAndSave(renderer, boxScene, cam, cfg, demo.filename)) {
            return 1;
        }
    }

    return 0;
}

} // namespace

int main(int argc, char** argv) {
    SceneChoice        sceneChoice     = SceneChoice::PrimitivesAndTexture;
    bool               hasPreset       = false;
    cg::CameraPresetId presetId        = cg::CameraPresetId::DefaultPerspective;
    cg::RenderConfig   cfg;
    cfg.width                          = 800;
    cfg.height                         = 600;
    cfg.samplesPerAxis                 = 1;
    cfg.enableShadows                  = true;
    std::string        outputPath      = "output/render_default.ppm";
    bool               hasPick         = false;
    int                pickX           = 0;
    int                pickY           = 0;
    bool               renderMandatory = false;
    bool               renderAllDemos  = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--scene" && i + 1 < argc) {
            const std::string val = argv[++i];
            if (val == "primitives") {
                sceneChoice = SceneChoice::PrimitivesAndTexture;
            } else if (val == "box") {
                sceneChoice = SceneChoice::CalibrationBox;
            } else {
                std::cerr << "Cena desconhecida: " << val << "\n";
                return 1;
            }
        } else if (arg == "--preset" && i + 1 < argc) {
            const std::string val = argv[++i];
            if (!cg::CameraPresets::parseSlug(val, presetId)) {
                std::cerr << "Preset desconhecido: " << val << "\n";
                return 1;
            }
            hasPreset = true;
        } else if (arg == "--width" && i + 1 < argc) {
            cfg.width = std::atoi(argv[++i]);
        } else if (arg == "--height" && i + 1 < argc) {
            cfg.height = std::atoi(argv[++i]);
        } else if (arg == "--spp" && i + 1 < argc) {
            cfg.samplesPerAxis = std::atoi(argv[++i]);
        } else if (arg == "--no-shadows") {
            cfg.enableShadows = false;
        } else if (arg == "--out" && i + 1 < argc) {
            outputPath = argv[++i];
        } else if (arg == "--pick" && i + 2 < argc) {
            pickX   = std::atoi(argv[++i]);
            pickY   = std::atoi(argv[++i]);
            hasPick = true;
        } else if (arg == "--render-mandatory") {
            renderMandatory = true;
        } else if (arg == "--render-all-demos") {
            renderAllDemos = true;
        } else {
            std::cerr << "Argumento invalido ou incompleto: " << arg << "\n";
            printUsage(argv[0]);
            return 1;
        }
    }

    if (renderAllDemos) {
        return runBonusDemosSuite(cfg);
    }
    if (renderMandatory) {
        return runMandatorySuite(cfg);
    }

    cg::Camera camera;
    const cg::Scene scene = buildSelectedScene(sceneChoice, &camera);
    if (hasPreset) {
        camera = cg::CameraPresets::make(presetId);
    }

    const std::string sceneLabel = (sceneChoice == SceneChoice::CalibrationBox)
        ? "CalibrationBox"
        : "PrimitivesAndTexture";
    if (!validateOctantOrReport(scene, sceneLabel)) {
        return 1;
    }

    if (hasPick) {
        const cg::PickResult res = cg::Picker::pick(pickX, pickY, cfg.width, cfg.height, camera, scene);
        printPickReport(res, pickX, pickY);
    }

    cg::Renderer renderer;
    if (!renderAndSave(renderer, scene, camera, cfg, outputPath)) {
        return 1;
    }

    if (argc == 1) {
        const int cx = cfg.width / 2;
        const int cy = cfg.height / 2;
        const cg::PickResult centerPick = cg::Picker::pick(cx, cy, cfg.width, cfg.height, camera, scene);
        printPickReport(centerPick, cx, cy);
    }

    return 0;
}
