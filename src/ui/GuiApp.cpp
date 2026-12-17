#include "cg/ui/GuiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <sstream>
#include <type_traits>
#include <vector>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#include "cg/geometry/BoundedPlane.h"
#include "cg/geometry/CompositeObject.h"
#include "cg/geometry/Cone.h"
#include "cg/geometry/Cylinder.h"
#include "cg/geometry/Mesh.h"
#include "cg/geometry/Sphere.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/MathUtils.h"
#include "cg/scene/DirectionalLight.h"
#include "cg/scene/PointLight.h"
#include "cg/scene/SpotLight.h"
#include "cg/scene/TestScenes.h"

namespace cg {

namespace {

template <typename TexId = ImTextureID>
inline TexId toImTextureId(GLuint tex) {
    if constexpr (std::is_pointer_v<TexId>) {
        return reinterpret_cast<TexId>(static_cast<std::uintptr_t>(tex));
    } else {
        return static_cast<TexId>(tex);
    }
}

void glfwErrorCallback(int error, const char* description) {
    std::cerr << "[GLFW Erro " << error << "] " << description << "\n";
}

Point3 aabbCenter(const AABB& b) {
    if (!b.isValid()) {
        return Point3(0.0, 0.0, 0.0);
    }
    return Point3(
        0.5 * (b.min.x + b.max.x),
        0.5 * (b.min.y + b.max.y),
        0.5 * (b.min.z + b.max.z)
    );
}

const char* translatePrimitiveTag(const char* rawType) {
    if (rawType == nullptr) {
        return "Objeto";
    }
    const std::string s(rawType);
    if (s == "Sphere")          return "Esfera";
    if (s == "Cylinder")        return "Cilindro";
    if (s == "Cone")            return "Cone";
    if (s == "Mesh")            return "Malha";
    if (s == "BoundedPlane")    return "Plano";
    if (s == "CompositeObject") return "Grupo";
    return rawType;
}

// Botão tipo pílula segmentada com realce terracota/âmbar quando ativo
bool drawPillButton(const char* label, bool active, bool lightTheme, const ImVec2& size = ImVec2(0.0f, 0.0f)) {
    if (active) {
        const ImVec4 bg = lightTheme
            ? ImVec4(0.18f, 0.45f, 0.38f, 1.00f)  // Terracota queimado
            : ImVec4(0.47f, 0.70f, 0.56f, 1.00f); // Âmbar quente
        const ImVec4 hv = lightTheme
            ? ImVec4(0.22f, 0.52f, 0.44f, 1.00f)
            : ImVec4(0.54f, 0.77f, 0.63f, 1.00f);
        const ImVec4 txt = lightTheme
            ? ImVec4(1.00f, 0.99f, 0.97f, 1.00f)
            : ImVec4(0.10f, 0.09f, 0.08f, 1.00f);
        ImGui::PushStyleColor(ImGuiCol_Button, bg);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hv);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, bg);
        ImGui::PushStyleColor(ImGuiCol_Text, txt);
    }
    const bool clicked = ImGui::Button(label, size);
    if (active) {
        ImGui::PopStyleColor(4);
    }
    return clicked;
}

// Botão de ação principal (CTA) com destaque quente
bool drawPrimaryActionButton(const char* label, bool lightTheme, const ImVec2& size = ImVec2(-1.0f, 0.0f)) {
    const ImVec4 bg = lightTheme
        ? ImVec4(0.18f, 0.45f, 0.38f, 1.00f)
        : ImVec4(0.47f, 0.70f, 0.56f, 1.00f);
    const ImVec4 hv = lightTheme
        ? ImVec4(0.22f, 0.52f, 0.44f, 1.00f)
        : ImVec4(0.54f, 0.77f, 0.63f, 1.00f);
    const ImVec4 ac = lightTheme
        ? ImVec4(0.14f, 0.38f, 0.32f, 1.00f)
        : ImVec4(0.38f, 0.60f, 0.47f, 1.00f);
    const ImVec4 txt = lightTheme
        ? ImVec4(1.00f, 0.99f, 0.97f, 1.00f)
        : ImVec4(0.10f, 0.09f, 0.08f, 1.00f);

    ImGui::PushStyleColor(ImGuiCol_Button, bg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hv);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ac);
    ImGui::PushStyleColor(ImGuiCol_Text, txt);
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return clicked;
}

void drawSectionHeading(const char* title, ImFont* boldFont, bool lightTheme) {
    ImGui::Spacing();
    if (boldFont != nullptr) {
        ImGui::PushFont(boldFont);
    }
    const ImVec4 col = lightTheme
        ? ImVec4(0.16f, 0.36f, 0.31f, 1.0f)
        : ImVec4(0.62f, 0.80f, 0.68f, 1.0f);
    ImGui::TextColored(col, "%s", title);
    if (boldFont != nullptr) {
        ImGui::PopFont();
    }
    ImDrawList*  dl   = ImGui::GetWindowDrawList();
    const ImVec2 pMin = ImGui::GetCursorScreenPos();
    const float  w    = ImGui::GetContentRegionAvail().x;
    const ImU32  line = lightTheme ? IM_COL32(212, 204, 190, 255) : IM_COL32(62, 58, 52, 255);
    dl->AddLine(ImVec2(pMin.x, pMin.y), ImVec2(pMin.x + w, pMin.y), line, 1.0f);
    ImGui::Dummy(ImVec2(0.0f, 3.0f));
}

// Projeta um ponto 3D do mundo para coordenadas 2D de tela do widget ImGui::Image
bool projectWorldToScreen(const Camera& cam,
                          const Point3& worldPt,
                          const ImVec2& imgMin,
                          float imgW,
                          float imgH,
                          ImVec2& outScreen) {
    const Vec3   v  = worldPt - cam.eye();
    const double xe = dot(v, cam.right());
    const double ye = dot(v, cam.up());
    const double ze = dot(v, cam.back());

    double xc = xe;
    double yc = ye;

    if (cam.projection() == ProjectionType::Perspective) {
        if (ze >= -0.05) {
            return false;
        }
        xc = (xe * cam.focalDistance()) / (-ze);
        yc = (ye * cam.focalDistance()) / (-ze);
    } else if (cam.projection() == ProjectionType::Oblique) {
        const double depth = -ze;
        const double sx    = cam.obliqueScaleL() * std::cos(cam.obliqueAngleRad());
        const double sy    = cam.obliqueScaleL() * std::sin(cam.obliqueAngleRad());
        xc = xe - depth * sx;
        yc = ye - depth * sy;
    }

    const double u = (xc - cam.xmin()) / std::max(1e-9, cam.xmax() - cam.xmin());
    const double w = (cam.ymax() - yc) / std::max(1e-9, cam.ymax() - cam.ymin());

    outScreen = ImVec2(
        imgMin.x + static_cast<float>(u) * imgW,
        imgMin.y + static_cast<float>(w) * imgH
    );
    return true;
}

void drawArrow2D(ImDrawList* dl, const ImVec2& p0, const ImVec2& p1, ImU32 color, float thickness = 2.0f) {
    dl->AddLine(p0, p1, color, thickness);
    const float dx  = p1.x - p0.x;
    const float dy  = p1.y - p0.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 6.0f) {
        return;
    }
    const float ux = dx / len;
    const float uy = dy / len;
    const float px = -uy;
    const float py = ux;
    const float headLen = 8.0f;
    const float headWid = 4.2f;
    const ImVec2 h1(p1.x - ux * headLen + px * headWid, p1.y - uy * headLen + py * headWid);
    const ImVec2 h2(p1.x - ux * headLen - px * headWid, p1.y - uy * headLen - py * headWid);
    dl->AddTriangleFilled(p1, h1, h2, color);
}

Object3D* findMutableNodeRecursive(Object3D* current, const Object3D* targetPtr, Transform* outParentChain = nullptr) {
    if (current == nullptr) {
        return nullptr;
    }
    if (current == targetPtr) {
        return current;
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(current)) {
        for (const auto& child : comp->children()) {
            Transform subChain = Transform::identity();
            if (Object3D* found = findMutableNodeRecursive(child.get(), targetPtr, &subChain)) {
                if (outParentChain != nullptr) {
                    *outParentChain = current->transform() * subChain;
                }
                return found;
            }
        }
    }
    return nullptr;
}

const Material* findFirstAvailableMaterial(const Object3D* obj) {
    if (obj == nullptr) {
        return nullptr;
    }
    if (obj->material() != nullptr) {
        return obj->material().get();
    }
    if (const auto* comp = dynamic_cast<const CompositeObject*>(obj)) {
        for (const auto& child : comp->children()) {
            if (const Material* m = findFirstAvailableMaterial(child.get())) {
                return m;
            }
        }
    }
    return nullptr;
}

} // namespace

GuiApp::~GuiApp() {
    shutdown();
}

int GuiApp::run(int smokeTestFrames,
                const std::string& smokeOutPath,
                const std::string& uiScreenshotPath) {
    if (!initWindowAndImGui()) {
        return 1;
    }

    loadScene(SceneId::StreetNightV2);
    updateRenderIfNeeded();

    int  frameCounter  = 0;
    auto prevFrameTime = std::chrono::steady_clock::now();

    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();

        const auto   now = std::chrono::steady_clock::now();
        const double dt  = std::chrono::duration<double>(now - prevFrameTime).count();
        prevFrameTime    = now;

        handleKeyboardNavigation(dt);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        drawMainUi();
        updateRenderIfNeeded();

        ImGui::Render();
        int fbWidth  = 0;
        int fbHeight = 0;
        glfwGetFramebufferSize(m_window, &fbWidth, &fbHeight);
        glViewport(0, 0, fbWidth, fbHeight);
        if (m_lightPaperTheme) {
            glClearColor(0.93f, 0.91f, 0.88f, 1.0f);
        } else {
            glClearColor(0.105f, 0.11f, 0.115f, 1.0f);
        }
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (smokeTestFrames > 0 && (frameCounter + 1) >= smokeTestFrames && !uiScreenshotPath.empty()) {
            captureWindowFramebufferPPM(uiScreenshotPath);
        }

        glfwSwapBuffers(m_window);

        ++frameCounter;
        if (smokeTestFrames > 0 && frameCounter >= smokeTestFrames) {
            if (!smokeOutPath.empty()) {
                ImageWriter::savePPM(smokeOutPath, m_lastBuffer, true);
            }
            break;
        }
    }

    shutdown();
    return 0;
}

void GuiApp::captureWindowFramebufferPPM(const std::string& outPath) const {
    if (m_window == nullptr || outPath.empty()) {
        return;
    }
    int fbW = 0;
    int fbH = 0;
    glfwGetFramebufferSize(m_window, &fbW, &fbH);
    if (fbW <= 0 || fbH <= 0) {
        return;
    }

    std::vector<uint8_t> pixels(static_cast<std::size_t>(fbW) * static_cast<std::size_t>(fbH) * 3u, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, fbW, fbH, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    ImageBuffer uiBuf(fbW, fbH);
    for (int y = 0; y < fbH; ++y) {
        const int srcRow = fbH - 1 - y; // OpenGL tem origem no canto inferior esquerdo
        for (int x = 0; x < fbW; ++x) {
            const std::size_t idx = (static_cast<std::size_t>(srcRow) * static_cast<std::size_t>(fbW) +
                                     static_cast<std::size_t>(x)) * 3u;
            uiBuf.setPixel(x, y, Color(
                static_cast<double>(pixels[idx + 0]) / 255.0,
                static_cast<double>(pixels[idx + 1]) / 255.0,
                static_cast<double>(pixels[idx + 2]) / 255.0
            ));
        }
    }
    ImageWriter::savePPM(outPath, uiBuf, true); // Binário P6 rápido
}

void GuiApp::loadTypography() {
    ImGuiIO& io = ImGui::GetIO();

    static const ImWchar kPtBrGlyphRanges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin-1 completo (acentos PT-BR, º, °, ×, ±)
        0x2010, 0x2027, // Travessão e marcadores (—, •)
        0
    };

    const char* regularCandidates[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/calibri.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
    };

    const char* boldCandidates[] = {
        "C:/Windows/Fonts/segoeuib.ttf",
        "C:/Windows/Fonts/calibrib.ttf",
        "C:/Windows/Fonts/arialbd.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"
    };

    ImFontConfig cfg;
    cfg.OversampleH = 3;
    cfg.OversampleV = 2;

    for (const char* path : regularCandidates) {
        if (std::filesystem::exists(path)) {
            m_fontRegular = io.Fonts->AddFontFromFileTTF(path, 15.5f, &cfg, kPtBrGlyphRanges);
            if (m_fontRegular != nullptr) {
                break;
            }
        }
    }

    for (const char* path : boldCandidates) {
        if (std::filesystem::exists(path)) {
            m_fontBold = io.Fonts->AddFontFromFileTTF(path, 16.0f, &cfg, kPtBrGlyphRanges);
            if (m_fontBold != nullptr) {
                break;
            }
        }
    }

    if (m_fontRegular == nullptr) {
        m_fontRegular = io.Fonts->AddFontDefault();
    }
    if (m_fontBold == nullptr) {
        m_fontBold = m_fontRegular;
    }
}

void GuiApp::applyTheme(bool lightPaperTheme) {
    m_lightPaperTheme = lightPaperTheme;
    ImGuiStyle& s     = ImGui::GetStyle();

    s.WindowRounding    = 0.0f;
    s.ChildRounding     = 6.0f;
    s.FrameRounding     = 4.0f;
    s.PopupRounding     = 6.0f;
    s.ScrollbarRounding = 6.0f;
    s.GrabRounding      = 4.0f;
    s.TabRounding       = 5.0f;

    s.WindowBorderSize = 0.0f;
    s.ChildBorderSize  = 1.0f;
    s.FrameBorderSize  = 1.0f;
    s.PopupBorderSize  = 1.0f;

    s.WindowPadding    = ImVec2(10.0f, 8.0f);
    s.FramePadding     = ImVec2(8.0f, 4.5f);
    s.ItemSpacing      = ImVec2(7.0f, 6.0f);
    s.ItemInnerSpacing = ImVec2(5.0f, 4.0f);
    s.ScrollbarSize    = 11.0f;
    s.GrabMinSize      = 9.0f;

    ImVec4* c = s.Colors;

    if (lightPaperTheme) {
        // Paleta "Papel Técnico & Terracota" — Ateliê / CAD Arquitetônico Claro
        ImGui::StyleColorsLight();
        c[ImGuiCol_Text]                 = ImVec4(0.13f, 0.15f, 0.18f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.45f, 0.47f, 0.50f, 1.00f);
        c[ImGuiCol_WindowBg]             = ImVec4(0.93f, 0.91f, 0.88f, 1.00f); // Papel alabastro quente
        c[ImGuiCol_ChildBg]              = ImVec4(0.98f, 0.97f, 0.95f, 1.00f); // Cartão marfim limpo
        c[ImGuiCol_PopupBg]              = ImVec4(0.99f, 0.98f, 0.96f, 0.99f);
        c[ImGuiCol_Border]               = ImVec4(0.80f, 0.77f, 0.71f, 1.00f);
        c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.94f, 0.92f, 0.89f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.90f, 0.87f, 0.82f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.87f, 0.83f, 0.77f, 1.00f);
        c[ImGuiCol_TitleBg]              = ImVec4(0.89f, 0.86f, 0.81f, 1.00f);
        c[ImGuiCol_TitleBgActive]        = ImVec4(0.86f, 0.82f, 0.76f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.93f, 0.91f, 0.88f, 0.60f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.74f, 0.70f, 0.64f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.64f, 0.59f, 0.52f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.18f, 0.45f, 0.38f, 1.00f);
        c[ImGuiCol_CheckMark]            = ImVec4(0.18f, 0.45f, 0.38f, 1.00f);
        c[ImGuiCol_SliderGrab]           = ImVec4(0.18f, 0.45f, 0.38f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = ImVec4(0.14f, 0.38f, 0.32f, 1.00f);
        c[ImGuiCol_Button]               = ImVec4(0.90f, 0.88f, 0.83f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.85f, 0.81f, 0.75f, 1.00f);
        c[ImGuiCol_ButtonActive]         = ImVec4(0.79f, 0.74f, 0.67f, 1.00f);
        c[ImGuiCol_Header]               = ImVec4(0.90f, 0.84f, 0.79f, 1.00f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.87f, 0.78f, 0.71f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(0.83f, 0.71f, 0.62f, 1.00f);
        c[ImGuiCol_Separator]            = ImVec4(0.81f, 0.78f, 0.72f, 1.00f);
    } else {
        // Paleta "Grafite Quente & Âmbar" — Escuro editorial (zero azul/ciano padrão de IA!)
        ImGui::StyleColorsDark();
        c[ImGuiCol_Text]                 = ImVec4(0.90f, 0.91f, 0.90f, 1.00f);
        c[ImGuiCol_TextDisabled]         = ImVec4(0.55f, 0.57f, 0.58f, 1.00f);
        c[ImGuiCol_WindowBg]             = ImVec4(0.105f, 0.11f, 0.115f, 1.00f);
        c[ImGuiCol_ChildBg]              = ImVec4(0.145f, 0.152f, 0.16f, 1.00f);
        c[ImGuiCol_PopupBg]              = ImVec4(0.15f, 0.16f, 0.17f, 0.98f);
        c[ImGuiCol_Border]               = ImVec4(0.25f, 0.27f, 0.28f, 1.00f);
        c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
        c[ImGuiCol_FrameBg]              = ImVec4(0.19f, 0.20f, 0.21f, 1.00f);
        c[ImGuiCol_FrameBgHovered]       = ImVec4(0.23f, 0.25f, 0.26f, 1.00f);
        c[ImGuiCol_FrameBgActive]        = ImVec4(0.27f, 0.30f, 0.30f, 1.00f);
        c[ImGuiCol_ScrollbarBg]          = ImVec4(0.12f, 0.11f, 0.10f, 0.80f);
        c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.32f, 0.30f, 0.27f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.40f, 0.37f, 0.33f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.47f, 0.70f, 0.56f, 1.00f);
        c[ImGuiCol_CheckMark]            = ImVec4(0.52f, 0.76f, 0.62f, 1.00f);
        c[ImGuiCol_SliderGrab]           = ImVec4(0.47f, 0.70f, 0.56f, 1.00f);
        c[ImGuiCol_SliderGrabActive]     = ImVec4(0.58f, 0.80f, 0.66f, 1.00f);
        c[ImGuiCol_Button]               = ImVec4(0.20f, 0.215f, 0.225f, 1.00f);
        c[ImGuiCol_ButtonHovered]        = ImVec4(0.26f, 0.28f, 0.29f, 1.00f);
        c[ImGuiCol_ButtonActive]         = ImVec4(0.30f, 0.34f, 0.33f, 1.00f);
        c[ImGuiCol_Header]               = ImVec4(0.19f, 0.27f, 0.24f, 1.00f);
        c[ImGuiCol_HeaderHovered]        = ImVec4(0.23f, 0.33f, 0.29f, 1.00f);
        c[ImGuiCol_HeaderActive]         = ImVec4(0.27f, 0.40f, 0.34f, 1.00f);
        c[ImGuiCol_Separator]            = ImVec4(0.25f, 0.27f, 0.28f, 1.00f);
    }
}

bool GuiApp::initWindowAndImGui() {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "Falha ao inicializar GLFW.\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    m_window = glfwCreateWindow(1460, 880, "Bancada Raycaster 3D — Computacao Grafica UFC", nullptr, nullptr);
    if (m_window == nullptr) {
        std::cerr << "Falha ao criar janela GLFW.\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    loadTypography();
    applyTheme(false);

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    glGenTextures(1, &m_glTexture);
    glBindTexture(GL_TEXTURE_2D, m_glTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
}

void GuiApp::shutdown() {
    if (m_glTexture != 0) {
        glDeleteTextures(1, &m_glTexture);
        m_glTexture = 0;
    }
    if (m_window != nullptr) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(m_window);
        glfwTerminate();
        m_window = nullptr;
    }
}

void GuiApp::saveOriginalStateRecursive(const std::shared_ptr<Object3D>& obj) {
    if (!obj) {
        return;
    }
    m_baseTransforms[obj->id()] = obj->transform();
    if (obj->material()) {
        m_baseMaterials[obj->id()] = obj->material();
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(obj.get())) {
        for (const auto& child : comp->children()) {
            saveOriginalStateRecursive(child);
        }
    }
}

void GuiApp::refreshAllCompositeBounds() {
    for (const auto& obj : m_scene.objects()) {
        if (auto* comp = dynamic_cast<CompositeObject*>(obj.get())) {
            comp->refreshBounds();
        }
    }
}

void GuiApp::applyMaterialRecursive(Object3D* target, const std::shared_ptr<const Material>& mat) {
    if (target == nullptr) {
        return;
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(target)) {
        for (const auto& child : comp->children()) {
            applyMaterialRecursive(child.get(), mat);
        }
    } else {
        target->setMaterial(mat);
    }
}

void GuiApp::restoreMaterialsRecursive(Object3D* target) {
    if (target == nullptr) {
        return;
    }
    const auto it = m_baseMaterials.find(target->id());
    if (it != m_baseMaterials.end()) {
        target->setMaterial(it->second);
    }
    if (auto* comp = dynamic_cast<CompositeObject*>(target)) {
        for (const auto& child : comp->children()) {
            restoreMaterialsRecursive(child.get());
        }
    }
}

void GuiApp::loadScene(SceneId id) {
    m_sceneId = id;
    m_baseTransforms.clear();
    m_baseMaterials.clear();
    m_spotTargets.clear();
    m_createdLightCount     = 0;
    m_createdObjectCount    = 0;
    m_nextDynamicObjectId   = 10000;
    m_openCreateObjectPopup = false;
    m_newObjName[0]         = '\0';
    m_forceOpenFocusedLight = false;
    m_lastPreviewRenderMs   = 0;

    m_scene              = FinalScene::build(id, &m_camera);
    m_sceneDefaultCamera = m_camera;

    for (const auto& obj : m_scene.objects()) {
        saveOriginalStateRecursive(obj);
    }

    const auto& lights = m_scene.lights();
    for (std::size_t i = 0; i < lights.size(); ++i) {
        if (const auto* sp = dynamic_cast<const SpotLight*>(lights[i].get())) {
            m_spotTargets[i] = sp->position() + sp->direction() * 4.5;
        }
    }

    m_lastPick            = PickResult{};
    m_lastPickPx          = -1;
    m_lastPickPy          = -1;
    m_selectedObjectIndex = m_scene.objects().empty() ? -1 : 0;
    // Evita selecionar o piso/asfalto/calçada no carregamento inicial: foca no Tung Tung Sahur
    for (std::size_t i = 0; i < m_scene.objects().size(); ++i) {
        const std::string& nm = m_scene.objects()[i]->name();
        if (nm.find("Tung_Tung") != std::string::npos) {
            m_selectedObjectIndex = static_cast<int>(i);
            break;
        }
    }
    m_selectedSubObject   = nullptr;
    m_editWholeGroup      = true;
    m_pivotPreset         = PivotPreset::Center;
    m_focusedLightIndex   = 0;
    m_statusMessage.clear();
    m_statusIsError = false;

    syncCameraInputsFromCamera();
    syncObjectInputsFromSelection();
    revalidateFirstOctant();
    markSceneDirty(false);
}

void GuiApp::syncCameraInputsFromCamera() {
    const Point3& e = m_camera.eye();
    const Point3& a = m_camera.at();
    const Point3& u = m_camera.upPoint();

    m_eyeInput[0] = static_cast<float>(e.x);
    m_eyeInput[1] = static_cast<float>(e.y);
    m_eyeInput[2] = static_cast<float>(e.z);

    m_atInput[0] = static_cast<float>(a.x);
    m_atInput[1] = static_cast<float>(a.y);
    m_atInput[2] = static_cast<float>(a.z);

    m_upInput[0] = static_cast<float>(u.x);
    m_upInput[1] = static_cast<float>(u.y);
    m_upInput[2] = static_cast<float>(u.z);

    m_focalInput     = static_cast<float>(m_camera.focalDistance());
    m_windowInput[0] = static_cast<float>(m_camera.xmin());
    m_windowInput[1] = static_cast<float>(m_camera.xmax());
    m_windowInput[2] = static_cast<float>(m_camera.ymin());
    m_windowInput[3] = static_cast<float>(m_camera.ymax());

    switch (m_camera.projection()) {
        case ProjectionType::Perspective:  m_projectionIdx = 0; break;
        case ProjectionType::Orthographic: m_projectionIdx = 1; break;
        case ProjectionType::Oblique:      m_projectionIdx = 2; break;
    }
    m_obliqueScaleL   = static_cast<float>(m_camera.obliqueScaleL());
    m_obliqueAngleDeg = static_cast<float>(radToDeg(m_camera.obliqueAngleRad()));
}

Object3D* GuiApp::findSelectedRootObject() {
    const auto& objs = m_scene.objects();
    if (m_selectedObjectIndex < 0 || m_selectedObjectIndex >= static_cast<int>(objs.size())) {
        return nullptr;
    }
    return objs[static_cast<std::size_t>(m_selectedObjectIndex)].get();
}

Object3D* GuiApp::findActiveTransformTarget() {
    Object3D* rootObj = findSelectedRootObject();
    if (rootObj == nullptr) {
        return nullptr;
    }
    if (m_editWholeGroup) {
        return rootObj;
    }
    if (m_selectedSubObject != nullptr) {
        if (Object3D* leaf = findMutableNodeRecursive(rootObj, m_selectedSubObject)) {
            return leaf;
        }
    }
    if (m_lastPick.hit && m_lastPick.record.rootObject == rootObj && m_lastPick.record.object != nullptr) {
        if (Object3D* leaf = findMutableNodeRecursive(rootObj, m_lastPick.record.object)) {
            return leaf;
        }
    }
    return rootObj;
}

AABB GuiApp::computeTrueWorldBounds(const Object3D* target) const {
    if (target == nullptr) {
        return AABB::empty();
    }
    const auto& objs = m_scene.objects();
    if (m_selectedObjectIndex < 0 || m_selectedObjectIndex >= static_cast<int>(objs.size())) {
        return target->worldBounds();
    }
    Object3D* rootObj = objs[static_cast<std::size_t>(m_selectedObjectIndex)].get();
    if (rootObj == nullptr || rootObj == target) {
        return target->worldBounds();
    }

    Transform parentChain = Transform::identity();
    if (findMutableNodeRecursive(rootObj, target, &parentChain) == nullptr) {
        return target->worldBounds();
    }

    const AABB localB = target->worldBounds();
    if (!localB.isValid()) {
        return AABB::empty();
    }
    AABB out = AABB::empty();
    for (int ix = 0; ix < 2; ++ix) {
        for (int iy = 0; iy < 2; ++iy) {
            for (int iz = 0; iz < 2; ++iz) {
                const Point3 corner(
                    ix == 0 ? localB.min.x : localB.max.x,
                    iy == 0 ? localB.min.y : localB.max.y,
                    iz == 0 ? localB.min.z : localB.max.z
                );
                out.expand(parentChain.transformPoint(corner));
            }
        }
    }
    return out;
}

void GuiApp::updatePivotFromPreset() {
    const Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }
    const AABB   b = computeTrueWorldBounds(target);
    const Point3 c = aabbCenter(b);

    Point3 p = c;
    switch (m_pivotPreset) {
        case PivotPreset::Center:
            p = c;
            break;
        case PivotPreset::BaseMinY:
            p = Point3(c.x, b.min.y, c.z);
            break;
        case PivotPreset::TopMaxY:
            p = Point3(c.x, b.max.y, c.z);
            break;
        case PivotPreset::LeftMinX:
            p = Point3(b.min.x, c.y, c.z);
            break;
        case PivotPreset::RightMaxX:
            p = Point3(b.max.x, c.y, c.z);
            break;
        case PivotPreset::EdgeMinXMinY:
            p = Point3(b.min.x, b.min.y, c.z);
            break;
        case PivotPreset::EdgeMaxXY:
            p = Point3(b.max.x, b.min.y, c.z);
            break;
        case PivotPreset::TopLeft:
            p = Point3(b.min.x, b.max.y, c.z);
            break;
        case PivotPreset::TopRight:
            p = Point3(b.max.x, b.max.y, c.z);
            break;
        case PivotPreset::LastPick:
            p = m_lastPick.hit ? m_lastPick.record.point : c;
            break;
        case PivotPreset::Origin000:
            p = Point3(0.0, 0.0, 0.0);
            break;
        case PivotPreset::Custom:
            return;
    }

    m_pivotPoint[0] = static_cast<float>(p.x);
    m_pivotPoint[1] = static_cast<float>(p.y);
    m_pivotPoint[2] = static_cast<float>(p.z);
}

void GuiApp::syncObjectInputsFromSelection() {
    const Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }

    const AABB   bounds = computeTrueWorldBounds(target);
    const Point3 center = aabbCenter(bounds);
    m_targetPos[0]      = static_cast<float>(center.x);
    m_targetPos[1]      = static_cast<float>(center.y);
    m_targetPos[2]      = static_cast<float>(center.z);

    if (m_autoSyncPivot) {
        updatePivotFromPreset();
    }

    const Material* mat = findFirstAvailableMaterial(target);
    if (!m_editWholeGroup && m_selectedSubObject == nullptr &&
        m_lastPick.hit && m_lastPick.record.material != nullptr) {
        mat = m_lastPick.record.material;
    }

    if (mat != nullptr) {
        m_matKa[0]      = static_cast<float>(mat->ka.r);
        m_matKa[1]      = static_cast<float>(mat->ka.g);
        m_matKa[2]      = static_cast<float>(mat->ka.b);
        m_matKd[0]      = static_cast<float>(mat->kd.r);
        m_matKd[1]      = static_cast<float>(mat->kd.g);
        m_matKd[2]      = static_cast<float>(mat->kd.b);
        m_matKs[0]      = static_cast<float>(mat->ks.r);
        m_matKs[1]      = static_cast<float>(mat->ks.g);
        m_matKs[2]      = static_cast<float>(mat->ks.b);
        m_matShininess  = static_cast<float>(mat->shininess);
        m_matUseTexture = (mat->diffuseTexture != nullptr);
    }
}

void GuiApp::applyCameraLookAtFromInputs() {
    try {
        m_camera.setLookAt(
            Point3(m_eyeInput[0], m_eyeInput[1], m_eyeInput[2]),
            Point3(m_atInput[0], m_atInput[1], m_atInput[2]),
            Point3(m_upInput[0], m_upInput[1], m_upInput[2])
        );
        m_statusMessage.clear();
        m_statusIsError = false;
        markSceneDirty(false);
    } catch (const std::exception& e) {
        m_statusMessage = e.what();
        m_statusIsError = true;
    }
}

void GuiApp::applyCameraWindowFromInputs() {
    try {
        m_camera.setWindow(
            m_focalInput,
            m_windowInput[0],
            m_windowInput[1],
            m_windowInput[2],
            m_windowInput[3]
        );
        m_statusMessage.clear();
        m_statusIsError = false;
        markSceneDirty(false);
    } catch (const std::exception& e) {
        m_statusMessage = e.what();
        m_statusIsError = true;
    }
}

void GuiApp::applyPreset(CameraPresetId id) {
    m_camera = CameraPresets::make(id);
    syncCameraInputsFromCamera();
    markSceneDirty(false);
}

void GuiApp::applyClampedZoom(double factor) {
    if (factor <= 0.0) {
        return;
    }
    const double curHalfH = 0.5 * (m_camera.ymax() - m_camera.ymin());
    if (curHalfH <= 1e-9) {
        return;
    }

    double minHalfH = 0.35;
    double maxHalfH = 14.0;
    if (m_camera.projection() == ProjectionType::Perspective) {
        const double d = std::max(1e-3, m_camera.focalDistance());
        minHalfH       = 0.12 * d;
        maxHalfH       = 1.15 * d;
    }

    const double clampedHalfH    = clamp(curHalfH / factor, minHalfH, maxHalfH);
    const double effectiveFactor = curHalfH / clampedHalfH;
    if (std::abs(effectiveFactor - 1.0) > 1e-6) {
        m_camera.zoom(effectiveFactor);
    }
}

void GuiApp::markSceneDirty(bool interactiveMove) {
    m_dirty = true;
    if (interactiveMove) {
        m_isPreviewDirty      = true;
        m_lastInteractionTime = std::chrono::steady_clock::now();
    } else {
        m_isPreviewDirty = false;
    }
}

void GuiApp::updateRenderIfNeeded() {
    const auto now = std::chrono::steady_clock::now();

    const bool holdingInput = m_isDraggingObject || m_isDraggingCamera || m_isNavigatingKeyboard ||
                              (ImGui::GetCurrentContext() != nullptr && ImGui::IsAnyItemActive());

    bool shouldRenderPreview = false;
    bool shouldRenderFull    = false;

    if (m_dirty) {
        if (m_isPreviewDirty) {
            shouldRenderPreview = true;
        } else {
            shouldRenderFull = true;
        }
    } else if (m_isPreviewFrame) {
        if (holdingInput) {
            m_lastInteractionTime = now;
        } else {
            const auto idleMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastInteractionTime).count();
            if (idleMs >= 140) {
                shouldRenderFull = true;
            }
        }
    }

    if (!shouldRenderPreview && !shouldRenderFull) {
        return;
    }

    RenderConfig cfg;
    if (shouldRenderPreview) {
        const double aspect   = static_cast<double>(m_targetHeight) / static_cast<double>(std::max(1, m_targetWidth));
        const int    previewW = (m_lastPreviewRenderMs > 16) ? 220 : 280;
        cfg.width             = previewW;
        cfg.height            = std::max(120, static_cast<int>(std::lround(static_cast<double>(previewW) * aspect)));
        cfg.samplesPerAxis    = 1;
        cfg.enableShadows     = m_enableShadows;
        m_isPreviewFrame      = true;
    } else {
        cfg.width          = m_targetWidth;
        cfg.height         = m_targetHeight;
        cfg.samplesPerAxis = m_targetSpp;
        cfg.enableShadows  = m_enableShadows;
        m_isPreviewFrame   = false;
    }

    const auto t0  = std::chrono::steady_clock::now();
    m_lastBuffer   = m_renderer.render(m_scene, m_camera, cfg);
    const auto t1  = std::chrono::steady_clock::now();
    m_lastRenderMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    if (shouldRenderPreview) {
        m_lastPreviewRenderMs = m_lastRenderMs;
    }

    uploadBufferToTexture(m_lastBuffer);
    m_dirty          = false;
    m_isPreviewDirty = false;
}

void GuiApp::uploadBufferToTexture(const ImageBuffer& buffer) {
    buffer.writeRGBA8(m_rgbaScratch);
    glBindTexture(GL_TEXTURE_2D, m_glTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (buffer.width() != m_texWidth || buffer.height() != m_texHeight) {
        m_texWidth  = buffer.width();
        m_texHeight = buffer.height();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_texWidth, m_texHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_rgbaScratch.data());
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texWidth, m_texHeight, GL_RGBA, GL_UNSIGNED_BYTE, m_rgbaScratch.data());
    }

    glBindTexture(GL_TEXTURE_2D, 0);
}

void GuiApp::handleKeyboardNavigation(double dtSeconds) {
    if (ImGui::GetIO().WantTextInput) {
        m_isNavigatingKeyboard = false;
        return;
    }

    const double stepMove = m_navMoveSpeed * clamp(dtSeconds, 0.001, 0.1);
    const double stepRot  = degToRad(m_navRotSpeedDeg) * clamp(dtSeconds, 0.001, 0.1);
    bool moved            = false;

    if (ImGui::IsKeyDown(ImGuiKey_W)) { m_camera.moveLocal(0.0, 0.0, stepMove); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_S)) { m_camera.moveLocal(0.0, 0.0, -stepMove); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_D)) { m_camera.moveLocal(stepMove, 0.0, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_A)) { m_camera.moveLocal(-stepMove, 0.0, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_E)) { m_camera.moveLocal(0.0, stepMove, 0.0); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_Q)) { m_camera.moveLocal(0.0, -stepMove, 0.0); moved = true; }

    if (ImGui::IsKeyDown(ImGuiKey_LeftArrow))  { m_camera.yaw(stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) { m_camera.yaw(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_UpArrow))    { m_camera.pitch(stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_DownArrow))  { m_camera.pitch(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_Z))          { m_camera.roll(-stepRot); moved = true; }
    if (ImGui::IsKeyDown(ImGuiKey_X))          { m_camera.roll(stepRot); moved = true; }

    m_isNavigatingKeyboard = moved;
    if (moved) {
        syncCameraInputsFromCamera();
        markSceneDirty(true);
    }
}

void GuiApp::revalidateFirstOctant() {
    m_octantReport.clear();
    m_firstOctantValid = m_scene.validateFirstOctant(&m_octantReport);
}

// ==============================================================================
// LAYOUT PRINCIPAL DA BANCADA (Palco 3D à Esquerda + Outliner & Inspetor à Direita)
// ==============================================================================
void GuiApp::drawMainUi() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    const ImGuiWindowFlags hostFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::Begin("BancadaHostWindow", nullptr, hostFlags);

    drawTopHeaderBar();

    const float totalW = ImGui::GetContentRegionAvail().x;
    const float gap    = ImGui::GetStyle().ItemSpacing.x;
    const float rightW = std::clamp(totalW * 0.335f, 400.0f, 490.0f);
    const float leftW  = std::max(320.0f, totalW - rightW - gap);

    drawWorkspaceLeftStage(leftW);
    ImGui::SameLine();
    drawWorkspaceRightDock();

    if (m_openCreateObjectPopup) {
        ImGui::OpenPopup("Criar Novo Objeto 3D");
        m_openCreateObjectPopup = false;
    }
    drawCreateObjectModal();

    ImGui::End();
}

void GuiApp::drawTopHeaderBar() {
    ImGui::BeginChild("HeaderBar", ImVec2(0.0f, 44.0f), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    ImGui::AlignTextToFramePadding();
    if (m_fontBold != nullptr) {
        ImGui::PushFont(m_fontBold);
    }
    const ImVec4 brandCol = m_lightPaperTheme
        ? ImVec4(0.16f, 0.40f, 0.34f, 1.0f)
        : ImVec4(0.62f, 0.82f, 0.68f, 1.0f);
    ImGui::TextColored(brandCol, "BANCADA 3D");
    if (m_fontBold != nullptr) {
        ImGui::PopFont();
    }

    ImGui::SameLine(0.0f, 10.0f);
    ImGui::TextDisabled("| Cenário:");
    ImGui::SameLine(0.0f, 5.0f);

    const auto& sceneDesc = FinalScene::catalog().front();
    ImGui::Text("Pos Ronda • Tung Tung Sahur");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s\n%s", sceneDesc.title, sceneDesc.description);
    }

    ImGui::SameLine(0.0f, 8.0f);
    ImGui::TextDisabled("|");
    ImGui::SameLine(0.0f, 8.0f);

    struct ResPreset {
        const char* label;
        int         w;
        int         h;
    };
    const ResPreset resList[] = {
        {"500×500", 500, 500},
        {"800×600", 800, 600},
        {"1000×750", 1000, 750}
    };
    for (const auto& r : resList) {
        const bool active = (m_targetWidth == r.w && m_targetHeight == r.h);
        if (drawPillButton(r.label, active, m_lightPaperTheme)) {
            m_targetWidth  = r.w;
            m_targetHeight = r.h;
            markSceneDirty(false);
        }
        ImGui::SameLine(0.0f, 3.0f);
    }

    bool aa2x = (m_targetSpp >= 2);
    if (ImGui::Checkbox("AA 2×2", &aa2x)) {
        m_targetSpp = aa2x ? 2 : 1;
        markSceneDirty(false);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Checkbox("Sombras", &m_enableShadows)) {
        m_lastPreviewRenderMs = 0;
        markSceneDirty(false);
    }

    ImGui::SameLine(0.0f, 8.0f);
    if (ImGui::Button("Exportar PPM")) {
        const std::string outFile = "output/gui_export.ppm";
        if (ImageWriter::savePPM(outFile, m_lastBuffer, true)) {
            m_statusMessage = "Salvo em " + outFile;
            m_statusIsError = false;
        } else {
            m_statusMessage = "Erro ao salvar " + outFile;
            m_statusIsError = true;
        }
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button("Restaurar")) {
        loadScene(m_sceneId);
        m_statusMessage = "Cenário restaurado.";
        m_statusIsError = false;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button(m_lightPaperTheme ? "Tema: Claro" : "Tema: Escuro")) {
        applyTheme(!m_lightPaperTheme);
    }

    // Indicador de 1º Octante + tempo de render alinhado à direita
    char rightInfo[96];
    std::snprintf(rightInfo, sizeof(rightInfo), "%s  •  %lld ms",
                  m_firstOctantValid ? "1º Octante: OK" : "Fora do 1º Octante!",
                  m_lastRenderMs);
    const float textW = ImGui::CalcTextSize(rightInfo).x + 14.0f;
    const float avail = ImGui::GetContentRegionAvail().x;
    if (avail > textW) {
        ImGui::SameLine(ImGui::GetCursorPosX() + avail - textW);
    } else {
        ImGui::SameLine();
    }

    const ImVec4 badgeCol = m_firstOctantValid
        ? (m_lightPaperTheme ? ImVec4(0.11f, 0.46f, 0.28f, 1.0f) : ImVec4(0.32f, 0.85f, 0.52f, 1.0f))
        : ImVec4(0.82f, 0.18f, 0.18f, 1.0f);
    ImGui::TextColored(badgeCol, "%s", rightInfo);
    if (!m_firstOctantValid && ImGui::IsItemHovered() && !m_octantReport.empty()) {
        ImGui::SetTooltip("%s", m_octantReport.c_str());
    }

    ImGui::EndChild();
}

void GuiApp::drawWorkspaceLeftStage(float width) {
    ImGui::BeginChild("LeftStage", ImVec2(width, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);

    const float totalH       = ImGui::GetContentRegionAvail().y;
    const float ribbonH      = 42.0f;
    const float telemetryH   = 56.0f;
    const float spacing      = ImGui::GetStyle().ItemSpacing.y * 2.0f;
    const float canvasHeight = std::max(240.0f, totalH - ribbonH - telemetryH - spacing);

    drawViewportCanvas(canvasHeight);
    drawQuickProjectionRibbon();
    drawPickTelemetryStrip();

    ImGui::EndChild();
}

void GuiApp::drawViewportCanvas(float height) {
    // Fundo do palco levemente contrastado para destacar o render 3D
    const ImVec4 stageBg = m_lightPaperTheme
        ? ImVec4(0.86f, 0.84f, 0.80f, 1.0f)
        : ImVec4(0.08f, 0.08f, 0.07f, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, stageBg);
    ImGui::BeginChild("ViewportCanvas", ImVec2(0.0f, height), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    // Barra fina superior de guias 3D sobre o palco
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Guias 3D:");
    ImGui::SameLine(0.0f, 6.0f);
    ImGui::Checkbox("Origem (0,0,0) e Eixos", &m_showOriginAndAxes);
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::Checkbox("Vetores de Luz", &m_showLightGizmos);
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::Checkbox("Caixa AABB e Pivô", &m_showSelectionBoundsAndPivot);

    if (!m_statusMessage.empty()) {
        ImGui::SameLine(0.0f, 14.0f);
        const ImVec4 msgCol = m_statusIsError
            ? ImVec4(0.80f, 0.18f, 0.16f, 1.0f)
            : (m_lightPaperTheme ? ImVec4(0.16f, 0.40f, 0.34f, 1.0f) : ImVec4(0.62f, 0.82f, 0.68f, 1.0f));
        ImGui::TextColored(msgCol, "• %s", m_statusMessage.c_str());
    }

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (m_texWidth > 0 && m_texHeight > 0 && avail.x > 8.0f && avail.y > 8.0f) {
        const float imgAspect   = static_cast<float>(m_targetWidth) / static_cast<float>(std::max(1, m_targetHeight));
        const float availAspect = avail.x / avail.y;

        ImVec2 drawSize = avail;
        if (availAspect > imgAspect) {
            drawSize.x = avail.y * imgAspect;
        } else {
            drawSize.y = avail.x / imgAspect;
        }

        const ImVec2 cursorStart = ImGui::GetCursorPos();
        ImGui::SetCursorPos(ImVec2(
            cursorStart.x + 0.5f * (avail.x - drawSize.x),
            cursorStart.y + 0.5f * (avail.y - drawSize.y)
        ));

        ImGui::Image(toImTextureId(m_glTexture), drawSize);

        const ImVec2 imgMin = ImGui::GetItemRectMin();
        const ImVec2 imgMax = ImGui::GetItemRectMax();
        const float  imgW   = std::max(1.0f, imgMax.x - imgMin.x);
        const float  imgH   = std::max(1.0f, imgMax.y - imgMin.y);

        const ImGuiIO& io        = ImGui::GetIO();
        const bool     hovered   = ImGui::IsItemHovered();
        const bool     shiftDown = io.KeyShift;
        const bool     ctrlDown  = io.KeyCtrl;
        const bool     altDown   = io.KeyAlt;

        // Scroll no canvas: Dolly suave em Perspectiva (Ctrl+Scroll ou Orto/Obliqua aplica Zoom optico limitado)
        if (hovered && std::abs(io.MouseWheel) > 0.0f) {
            const double wheel = clamp(static_cast<double>(io.MouseWheel), -4.0, 4.0);
            if (m_camera.projection() == ProjectionType::Perspective && !ctrlDown) {
                const Point3 sceneCenter(6.5, 2.0, 9.0);
                const double distToCenter = (m_camera.eye() - sceneCenter).length();
                const double dollyStep    = wheel * clamp(0.18 * distToCenter, 0.45, 2.20);
                const Point3 nextEye      = m_camera.eye() + (-m_camera.back()) * dollyStep;
                if (dollyStep > 0.0 || (nextEye - sceneCenter).length() <= 35.0) {
                    m_camera.moveLocal(0.0, 0.0, dollyStep);
                }
            } else {
                applyClampedZoom(std::pow(1.12, wheel));
            }
            syncCameraInputsFromCamera();
            markSceneDirty(true);
        }

        // Clique esquerdo: Pick exato no pixel clicado
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImVec2 mouse = ImGui::GetMousePos();
            const double normX = clamp((mouse.x - imgMin.x) / imgW, 0.0, 0.999999);
            const double normY = clamp((mouse.y - imgMin.y) / imgH, 0.0, 0.999999);

            const int px = static_cast<int>(normX * static_cast<double>(m_targetWidth));
            const int py = static_cast<int>(normY * static_cast<double>(m_targetHeight));

            m_lastPick     = Picker::pick(px, py, m_targetWidth, m_targetHeight, m_camera, m_scene);
            m_lastPickPx   = px;
            m_lastPickPy   = py;
            m_lastPickRefW = m_targetWidth;
            m_lastPickRefH = m_targetHeight;

            if (m_lastPick.hit && m_lastPick.record.rootObject != nullptr) {
                const auto& objs = m_scene.objects();
                for (int i = 0; i < static_cast<int>(objs.size()); ++i) {
                    if (objs[static_cast<std::size_t>(i)].get() == m_lastPick.record.rootObject) {
                        m_selectedObjectIndex = i;
                        break;
                    }
                }
                m_selectedSubObject = m_lastPick.record.object;
                if (altDown) {
                    m_editWholeGroup = false;
                }
                syncObjectInputsFromSelection();
                if (shiftDown) {
                    m_isDraggingObject = true;
                }
            }
        }

        if (hovered && shiftDown && ImGui::IsMouseDown(ImGuiMouseButton_Left) && findActiveTransformTarget() != nullptr) {
            m_isDraggingObject = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            m_isDraggingObject = false;
        }

        // Shift + Arrastar Esquerdo move o objeto selecionado ao vivo (+ Ctrl move em profundidade)
        if (m_isDraggingObject) {
            const ImVec2 delta = io.MouseDelta;
            if (std::abs(delta.x) > 0.0f || std::abs(delta.y) > 0.0f) {
                Object3D* target  = findActiveTransformTarget();
                Object3D* rootObj = findSelectedRootObject();
                if (target != nullptr && rootObj != nullptr) {
                    const AABB   b    = computeTrueWorldBounds(target);
                    const Point3 c    = aabbCenter(b);
                    const double dist = std::max(1.0, -dot(c - m_camera.eye(), m_camera.back()));
                    const double winH = m_camera.ymax() - m_camera.ymin();
                    const double unitsPerPx = (m_camera.projection() == ProjectionType::Perspective)
                        ? (winH * dist) / (m_camera.focalDistance() * std::max(1.0f, imgH))
                        : winH / std::max(1.0f, imgH);

                    Vec3 worldMove(0.0, 0.0, 0.0);
                    if (ctrlDown) {
                        worldMove = (-m_camera.back()) * (-static_cast<double>(delta.y) * unitsPerPx * 1.5);
                    } else {
                        worldMove = m_camera.right() * (static_cast<double>(delta.x) * unitsPerPx) +
                                    m_camera.up() * (-static_cast<double>(delta.y) * unitsPerPx);
                    }

                    Transform parentWorld = Transform::identity();
                    if (target != rootObj) {
                        findMutableNodeRecursive(rootObj, target, &parentWorld);
                    }
                    const Vec3 localMove = Transform(parentWorld.inverse()).transformVector(worldMove);
                    target->setTransform(Transform::translate(localMove.x, localMove.y, localMove.z) * target->transform());
                    if (target != rootObj) {
                        if (auto* comp = dynamic_cast<CompositeObject*>(rootObj)) {
                            comp->refreshBounds();
                        }
                    }
                    syncObjectInputsFromSelection();
                    revalidateFirstOctant();
                    markSceneDirty(true);
                }
            }
        }

        // Botão direito gira a câmera (yaw / pitch)
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = true;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            m_isDraggingCamera = false;
        }
        if (m_isDraggingCamera) {
            const ImVec2 delta = io.MouseDelta;
            if (std::abs(delta.x) > 0.0f || std::abs(delta.y) > 0.0f) {
                m_camera.yaw(-static_cast<double>(delta.x) * 0.005);
                m_camera.pitch(-static_cast<double>(delta.y) * 0.005);
                syncCameraInputsFromCamera();
                markSceneDirty(true);
            }
        }

        // Moldura fina sobre a imagem e Overlays 2D projetados
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRect(imgMin, imgMax, m_lightPaperTheme ? IM_COL32(120, 112, 100, 180) : IM_COL32(75, 70, 62, 200), 0.0f, 0, 1.2f);
        dl->PushClipRect(imgMin, imgMax, true);

        // 1. Origem (0,0,0) e Eixos do Mundo (+X, +Y, +Z) + Bússola no canto
        if (m_showOriginAndAxes) {
            ImVec2 o2d, x2d, y2d, z2d;
            if (projectWorldToScreen(m_camera, Point3(0.0, 0.0, 0.0), imgMin, imgW, imgH, o2d)) {
                if (projectWorldToScreen(m_camera, Point3(2.5, 0.0, 0.0), imgMin, imgW, imgH, x2d)) {
                    drawArrow2D(dl, o2d, x2d, IM_COL32(255, 92, 82, 240), 2.2f);
                    dl->AddText(ImVec2(x2d.x + 4, x2d.y - 6), IM_COL32(255, 115, 105, 255), "+X");
                }
                if (projectWorldToScreen(m_camera, Point3(0.0, 2.5, 0.0), imgMin, imgW, imgH, y2d)) {
                    drawArrow2D(dl, o2d, y2d, IM_COL32(85, 235, 120, 240), 2.2f);
                    dl->AddText(ImVec2(y2d.x + 4, y2d.y - 6), IM_COL32(115, 250, 145, 255), "+Y");
                }
                if (projectWorldToScreen(m_camera, Point3(0.0, 0.0, 2.5), imgMin, imgW, imgH, z2d)) {
                    drawArrow2D(dl, o2d, z2d, IM_COL32(95, 170, 255, 240), 2.2f);
                    dl->AddText(ImVec2(z2d.x + 4, z2d.y - 6), IM_COL32(130, 190, 255, 255), "+Z");
                }
                dl->AddCircleFilled(o2d, 4.5f, IM_COL32(255, 255, 255, 255));
                dl->AddText(ImVec2(o2d.x + 6, o2d.y + 3), IM_COL32(255, 255, 255, 245), "Origem (0,0,0)");
            }

            const ImVec2 compassCenter(imgMin.x + 44.0f, imgMax.y - 44.0f);
            dl->AddCircleFilled(compassCenter, 34.0f, IM_COL32(20, 19, 17, 185), 24);
            dl->AddCircle(compassCenter, 34.0f, IM_COL32(215, 185, 140, 110), 24, 1.0f);
            const Vec3   axes[3]  = {Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1)};
            const ImU32  cols[3]  = {IM_COL32(255, 95, 85, 255), IM_COL32(95, 235, 125, 255), IM_COL32(105, 180, 255, 255)};
            const char*  names[3] = {"+X", "+Y", "+Z"};
            for (int a = 0; a < 3; ++a) {
                const float  sx = static_cast<float>(dot(axes[a], m_camera.right())) * 24.0f;
                const float  sy = -static_cast<float>(dot(axes[a], m_camera.up())) * 24.0f;
                const ImVec2 tip(compassCenter.x + sx, compassCenter.y + sy);
                drawArrow2D(dl, compassCenter, tip, cols[a], 2.0f);
                dl->AddText(ImVec2(tip.x + 2, tip.y - 6), cols[a], names[a]);
            }
        }

        // 2. Posição e Seta de Direção das Luzes
        if (m_showLightGizmos) {
            for (const auto& l : m_scene.lights()) {
                if (!l || !l->enabled()) {
                    continue;
                }
                if (const auto* sp = dynamic_cast<const SpotLight*>(l.get())) {
                    ImVec2 p0, p1;
                    if (projectWorldToScreen(m_camera, sp->position(), imgMin, imgW, imgH, p0)) {
                        dl->AddCircleFilled(p0, 5.5f, IM_COL32(255, 215, 85, 245));
                        dl->AddText(ImVec2(p0.x + 7, p0.y - 8), IM_COL32(255, 232, 135, 245), sp->name().c_str());
                        if (projectWorldToScreen(m_camera, sp->position() + sp->direction() * 2.6, imgMin, imgW, imgH, p1)) {
                            drawArrow2D(dl, p0, p1, IM_COL32(255, 195, 60, 235), 2.2f);
                        }
                    }
                } else if (const auto* pt = dynamic_cast<const PointLight*>(l.get())) {
                    ImVec2 p0;
                    if (projectWorldToScreen(m_camera, pt->position(), imgMin, imgW, imgH, p0)) {
                        dl->AddCircleFilled(p0, 4.8f, IM_COL32(255, 240, 195, 245));
                        dl->AddCircle(p0, 8.5f, IM_COL32(255, 200, 120, 190), 14, 1.5f);
                        dl->AddText(ImVec2(p0.x + 9, p0.y - 7), IM_COL32(255, 235, 190, 245), pt->name().c_str());
                    }
                } else if (const auto* dirL = dynamic_cast<const DirectionalLight*>(l.get())) {
                    const ImVec2 sunCenter(imgMax.x - 62.0f, imgMin.y + 46.0f);
                    dl->AddCircleFilled(sunCenter, 32.0f, IM_COL32(20, 19, 17, 185), 24);
                    dl->AddCircle(sunCenter, 32.0f, IM_COL32(215, 185, 140, 110), 24, 1.0f);
                    const float dx = static_cast<float>(dot(dirL->direction(), m_camera.right())) * 22.0f;
                    const float dy = -static_cast<float>(dot(dirL->direction(), m_camera.up())) * 22.0f;
                    drawArrow2D(dl, ImVec2(sunCenter.x - dx * 0.5f, sunCenter.y - dy * 0.5f),
                                ImVec2(sunCenter.x + dx * 0.5f, sunCenter.y + dy * 0.5f),
                                IM_COL32(255, 220, 140, 245), 2.2f);
                    dl->AddText(ImVec2(sunCenter.x - 24.0f, sunCenter.y + 15.0f),
                                IM_COL32(245, 225, 185, 240), "Raios");
                }
            }
        }

        // 3. Wireframe da AABB + Marcador Losango do PIVÔ
        if (m_showSelectionBoundsAndPivot) {
            if (const Object3D* target = findActiveTransformTarget()) {
                const AABB b = computeTrueWorldBounds(target);
                if (b.isValid()) {
                    ImVec2 corners[8];
                    bool   vis[8];
                    for (int i = 0; i < 8; ++i) {
                        const Point3 c(
                            (i & 1) ? b.max.x : b.min.x,
                            (i & 2) ? b.max.y : b.min.y,
                            (i & 4) ? b.max.z : b.min.z
                        );
                        vis[i] = projectWorldToScreen(m_camera, c, imgMin, imgW, imgH, corners[i]);
                    }
                    const int edges[12][2] = {
                        {0,1},{0,2},{0,4},{1,3},{1,5},{2,3},
                        {2,6},{3,7},{4,5},{4,6},{5,7},{6,7}
                    };
                    for (const auto& e : edges) {
                        if (vis[e[0]] && vis[e[1]]) {
                            dl->AddLine(corners[e[0]], corners[e[1]], IM_COL32(150, 220, 180, 220), 1.7f);
                        }
                    }
                }

                ImVec2 piv2d;
                const Point3 pivPt(m_pivotPoint[0], m_pivotPoint[1], m_pivotPoint[2]);
                if (projectWorldToScreen(m_camera, pivPt, imgMin, imgW, imgH, piv2d)) {
                    const float r = 6.5f;
                    const ImVec2 dPts[4] = {
                        ImVec2(piv2d.x, piv2d.y - r),
                        ImVec2(piv2d.x + r, piv2d.y),
                        ImVec2(piv2d.x, piv2d.y + r),
                        ImVec2(piv2d.x - r, piv2d.y)
                    };
                    dl->AddQuadFilled(dPts[0], dPts[1], dPts[2], dPts[3], IM_COL32(232, 96, 140, 245));
                    dl->AddQuad(dPts[0], dPts[1], dPts[2], dPts[3], IM_COL32(255, 250, 240, 245), 1.4f);
                    dl->AddText(ImVec2(piv2d.x + 8, piv2d.y - 7), IM_COL32(255, 238, 210, 255), "PIVÔ");
                }
            }
        }

        // 4. Mira do último Pick
        if (m_lastPick.hit && m_lastPickRefW > 0 && m_lastPickRefH > 0) {
            const float cx = imgMin.x + ((static_cast<float>(m_lastPickPx) + 0.5f) / static_cast<float>(m_lastPickRefW)) * imgW;
            const float cy = imgMin.y + ((static_cast<float>(m_lastPickPy) + 0.5f) / static_cast<float>(m_lastPickRefH)) * imgH;
            const ImU32 markerCol = IM_COL32(255, 220, 75, 245);
            dl->AddCircle(ImVec2(cx, cy), 7.5f, markerCol, 16, 2.0f);
            dl->AddLine(ImVec2(cx - 11.0f, cy), ImVec2(cx + 11.0f, cy), markerCol, 1.5f);
            dl->AddLine(ImVec2(cx, cy - 11.0f), ImVec2(cx, cy + 11.0f), markerCol, 1.5f);
        }

        dl->PopClipRect();
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void GuiApp::drawQuickProjectionRibbon() {
    ImGui::BeginChild("ProjectionRibbon", ImVec2(0.0f, 42.0f), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Vistas & Projeções:");
    ImGui::SameLine(0.0f, 6.0f);

    if (ImGui::Button("Vista da Cena")) {
        m_camera = m_sceneDefaultCamera;
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button("1 Fuga")) { applyPreset(CameraPresetId::OnePointPerspective); }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button("2 Fugas")) { applyPreset(CameraPresetId::TwoPointPerspective); }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button("3 Fugas")) { applyPreset(CameraPresetId::ThreePointPerspective); }

    ImGui::SameLine(0.0f, 8.0f);
    ImGui::TextDisabled("|");
    ImGui::SameLine(0.0f, 8.0f);

    if (drawPillButton("Perspectiva", m_camera.projection() == ProjectionType::Perspective, m_lightPaperTheme)) {
        if (m_camera.projection() != ProjectionType::Perspective) {
            applyPreset(CameraPresetId::DefaultPerspective);
        }
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Ortográfica", m_camera.projection() == ProjectionType::Orthographic, m_lightPaperTheme)) {
        applyPreset(CameraPresetId::Orthographic);
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Cabinet", m_camera.projection() == ProjectionType::Oblique && std::abs(m_obliqueScaleL - 0.5f) < 0.05f, m_lightPaperTheme)) {
        applyPreset(CameraPresetId::ObliqueCabinet);
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Cavalier", m_camera.projection() == ProjectionType::Oblique && std::abs(m_obliqueScaleL - 1.0f) < 0.05f, m_lightPaperTheme)) {
        applyPreset(CameraPresetId::ObliqueCavalier);
    }

    ImGui::SameLine(0.0f, 8.0f);
    ImGui::TextDisabled("|");
    ImGui::SameLine(0.0f, 8.0f);

    if (ImGui::Button("Zoom +")) {
        applyClampedZoom(1.25);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (ImGui::Button("Zoom -")) {
        applyClampedZoom(0.80);
        syncCameraInputsFromCamera();
        markSceneDirty(false);
    }

    ImGui::EndChild();
}

void GuiApp::drawPickTelemetryStrip() {
    ImGui::BeginChild("PickStrip", ImVec2(0.0f, 56.0f), ImGuiChildFlags_Border, ImGuiWindowFlags_NoScrollbar);

    if (m_lastPick.hit) {
        const HitRecord& rec  = m_lastPick.record;
        const char*      root = rec.rootObject ? rec.rootObject->name().c_str() : "—";
        const char*      leaf = rec.object ? rec.object->name().c_str() : "—";
        const char*      tipo = rec.object ? translatePrimitiveTag(rec.object->typeName()) : "—";
        const char*      mat  = rec.material ? rec.material->name.c_str() : "—";

        ImGui::Text("Pick (%d, %d)  •  Grupo: %s  •  Peça: %s [%s]  •  Material: %s",
                    m_lastPickPx, m_lastPickPy, root, leaf, tipo, mat);

        const ImVec4 coordCol = m_lightPaperTheme
            ? ImVec4(0.16f, 0.40f, 0.34f, 1.0f)
            : ImVec4(0.66f, 0.86f, 0.72f, 1.0f);
        ImGui::TextColored(coordCol, "Ponto 3D no Mundo: (%.3f, %.3f, %.3f)",
                           rec.point.x, rec.point.y, rec.point.z);
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::TextDisabled("Normal: (%.2f, %.2f, %.2f)   UV: (%.2f, %.2f)",
                            rec.normal.x, rec.normal.y, rec.normal.z, rec.u, rec.v);
    } else {
        ImGui::TextDisabled("Clique em qualquer ponto da imagem para inspecionar coordenadas 3D (Pick) e selecionar o objeto.");
        ImGui::TextDisabled("Atalhos: WASD/QE voar  •  Botão Direito girar câmera  •  Scroll zoom  •  Shift + Arrastar mover objeto");
    }

    ImGui::EndChild();
}

// ==============================================================================
// COLUNA DIREITA: ÁRVORE DA CENA (OUTLINER) + INSPETOR SEGMENTADO
// ==============================================================================
void GuiApp::drawWorkspaceRightDock() {
    ImGui::BeginChild("RightDock", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);

    const float totalH    = ImGui::GetContentRegionAvail().y;
    const float outlinerH = std::clamp(totalH * 0.31f, 185.0f, 255.0f);

    drawSceneOutlinerCard(outlinerH);
    drawInspectorCard();

    ImGui::EndChild();
}

void GuiApp::drawSceneOutlinerCard(float height) {
    ImGui::BeginChild("OutlinerCard", ImVec2(0.0f, height), ImGuiChildFlags_Border);

    const auto& objs   = m_scene.objects();
    const auto& lights = m_scene.lights();

    char objTabLbl[48];
    char lgtTabLbl[48];
    std::snprintf(objTabLbl, sizeof(objTabLbl), "Objetos (%zu)", objs.size());
    std::snprintf(lgtTabLbl, sizeof(lgtTabLbl), "Luzes (%zu)", lights.size());

    const float availW  = ImGui::GetContentRegionAvail().x;
    const float gap     = 5.0f;
    const float createW = 126.0f;
    const float tabW    = std::max(90.0f, (availW - createW - 2.0f * gap) * 0.5f);

    if (drawPillButton(objTabLbl, m_outlinerFilter == OutlinerFilter::Objects, m_lightPaperTheme, ImVec2(tabW, 0.0f))) {
        m_outlinerFilter = OutlinerFilter::Objects;
    }
    ImGui::SameLine(0.0f, gap);
    if (drawPillButton(lgtTabLbl, m_outlinerFilter == OutlinerFilter::Lights, m_lightPaperTheme, ImVec2(tabW, 0.0f))) {
        m_outlinerFilter   = OutlinerFilter::Lights;
        m_inspectorSection = InspectorSection::Lighting;
    }
    ImGui::SameLine(0.0f, gap);
    if (drawPrimaryActionButton("+ Criar Objeto", m_lightPaperTheme, ImVec2(createW, 0.0f))) {
        m_openCreateObjectPopup = true;
    }

    ImGui::Separator();

    ImGui::BeginChild("OutlinerListScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    if (m_outlinerFilter == OutlinerFilter::Objects) {
        for (int i = 0; i < static_cast<int>(objs.size()); ++i) {
            Object3D* obj = objs[static_cast<std::size_t>(i)].get();
            if (obj == nullptr) {
                continue;
            }
            ImGui::PushID(i);

            // Amostra quadrada da cor difusa real (avalia textura UV quando presente!)
            const Material* mat = findFirstAvailableMaterial(obj);
            const Color      swC = mat ? mat->evaluateKd(0.25, 0.25, Point3(0.0, 0.0, 0.0)) : Color(0.6, 0.6, 0.6);
            const ImVec2    p   = ImGui::GetCursorScreenPos();
            const ImU32     sw  = IM_COL32(
                static_cast<int>(clamp(swC.r, 0.0, 1.0) * 255.0),
                static_cast<int>(clamp(swC.g, 0.0, 1.0) * 255.0),
                static_cast<int>(clamp(swC.b, 0.0, 1.0) * 255.0), 255);
            dl->AddRectFilled(ImVec2(p.x + 2.0f, p.y + 3.0f), ImVec2(p.x + 14.0f, p.y + 15.0f), sw, 2.5f);
            dl->AddRect(ImVec2(p.x + 2.0f, p.y + 3.0f), ImVec2(p.x + 14.0f, p.y + 15.0f), IM_COL32(70, 65, 60, 140), 2.5f);
            ImGui::Dummy(ImVec2(16.0f, 16.0f));
            ImGui::SameLine();

            const auto* comp       = dynamic_cast<const CompositeObject*>(obj);
            const bool  isRootSel  = (m_selectedObjectIndex == i && m_editWholeGroup);
            std::string rowText    = obj->name() + "  [" + translatePrimitiveTag(obj->typeName()) + "]";

            if (comp != nullptr && !comp->children().empty()) {
                ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
                if (isRootSel) {
                    flags |= ImGuiTreeNodeFlags_Selected;
                }
                const bool open = ImGui::TreeNodeEx("##grp", flags, "%s", rowText.c_str());
                if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
                    m_selectedObjectIndex = i;
                    m_selectedSubObject   = nullptr;
                    m_editWholeGroup      = true;
                    syncObjectInputsFromSelection();
                }
                if (open) {
                    for (std::size_t cIdx = 0; cIdx < comp->children().size(); ++cIdx) {
                        const Object3D* child = comp->children()[cIdx].get();
                        if (child == nullptr) {
                            continue;
                        }
                        ImGui::PushID(static_cast<int>(cIdx));
                        const bool isChildSel = (m_selectedObjectIndex == i && !m_editWholeGroup && m_selectedSubObject == child);
                        const std::string cLabel = "↳ " + child->name() + " [" + translatePrimitiveTag(child->typeName()) + "]";
                        if (ImGui::Selectable(cLabel.c_str(), isChildSel)) {
                            m_selectedObjectIndex = i;
                            m_selectedSubObject   = child;
                            m_editWholeGroup      = false;
                            syncObjectInputsFromSelection();
                        }
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
            } else {
                if (ImGui::Selectable(rowText.c_str(), m_selectedObjectIndex == i)) {
                    m_selectedObjectIndex = i;
                    m_selectedSubObject   = nullptr;
                    m_editWholeGroup      = true;
                    syncObjectInputsFromSelection();
                }
            }

            ImGui::PopID();
        }
    } else {
        for (int i = 0; i < static_cast<int>(lights.size()); ++i) {
            Light* l = lights[static_cast<std::size_t>(i)].get();
            if (l == nullptr) {
                continue;
            }
            ImGui::PushID(i);
            bool on = l->enabled();
            if (ImGui::Checkbox("##on", &on)) {
                l->setEnabled(on);
                markSceneDirty(false);
            }
            ImGui::SameLine();
            const std::string lbl = l->name() + "  [" + l->typeName() + "]";
            if (ImGui::Selectable(lbl.c_str(), m_focusedLightIndex == i)) {
                m_focusedLightIndex     = i;
                m_forceOpenFocusedLight = true;
                m_inspectorSection      = InspectorSection::Lighting;
            }
            ImGui::PopID();
        }
    }

    ImGui::EndChild();
    ImGui::EndChild();
}

void GuiApp::drawInspectorCard() {
    ImGui::BeginChild("InspectorCard", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Border);

    const float availW = ImGui::GetContentRegionAvail().x;
    const float btnW   = (availW - 3.0f * 5.0f) * 0.25f;

    if (drawPillButton("Geometria", m_inspectorSection == InspectorSection::Geometry, m_lightPaperTheme, ImVec2(btnW, 28.0f))) {
        m_inspectorSection = InspectorSection::Geometry;
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (drawPillButton("Aparência", m_inspectorSection == InspectorSection::Appearance, m_lightPaperTheme, ImVec2(btnW, 28.0f))) {
        m_inspectorSection = InspectorSection::Appearance;
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (drawPillButton("Luzes", m_inspectorSection == InspectorSection::Lighting, m_lightPaperTheme, ImVec2(btnW, 28.0f))) {
        m_inspectorSection = InspectorSection::Lighting;
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (drawPillButton("Câmera", m_inspectorSection == InspectorSection::Camera, m_lightPaperTheme, ImVec2(btnW, 28.0f))) {
        m_inspectorSection = InspectorSection::Camera;
    }

    ImGui::Separator();

    ImGui::BeginChild("InspectorBodyScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    switch (m_inspectorSection) {
        case InspectorSection::Geometry:   drawGeometryInspector();   break;
        case InspectorSection::Appearance: drawAppearanceInspector(); break;
        case InspectorSection::Lighting:   drawLightingInspector();   break;
        case InspectorSection::Camera:     drawCameraInspector();     break;
    }
    ImGui::EndChild();

    ImGui::EndChild();
}

// ==============================================================================
// WIDGET VISUAL 3x3 DE PONTO DE REFERÊNCIA / PIVÔ (Estilo Photoshop / CAD!)
// ==============================================================================
void GuiApp::drawPivotAnchorWidget(const AABB& bounds) {
    drawSectionHeading("Ponto de Referência (Pivô da Transformação)", m_fontBold, m_lightPaperTheme);

    const ImVec2 gridOrigin = ImGui::GetCursorScreenPos();
    const float  boxSize    = 74.0f;
    ImDrawList*  dl         = ImGui::GetWindowDrawList();

    const ImU32 boxBg     = m_lightPaperTheme ? IM_COL32(236, 231, 222, 255) : IM_COL32(34, 32, 29, 255);
    const ImU32 boxBorder = m_lightPaperTheme ? IM_COL32(175, 165, 150, 255) : IM_COL32(92, 85, 75, 255);
    const ImU32 guideLine = m_lightPaperTheme ? IM_COL32(205, 197, 184, 255) : IM_COL32(58, 54, 48, 255);

    dl->AddRectFilled(gridOrigin, ImVec2(gridOrigin.x + boxSize, gridOrigin.y + boxSize), boxBg, 5.0f);
    dl->AddRect(gridOrigin, ImVec2(gridOrigin.x + boxSize, gridOrigin.y + boxSize), boxBorder, 5.0f, 0, 1.2f);

    const float pad  = 13.0f;
    const float step = (boxSize - 2.0f * pad) * 0.5f;

    // Linhas internas da grade 3x3
    for (int k = 0; k < 3; ++k) {
        const float pos = pad + static_cast<float>(k) * step;
        dl->AddLine(ImVec2(gridOrigin.x + pad, gridOrigin.y + pos),
                    ImVec2(gridOrigin.x + boxSize - pad, gridOrigin.y + pos), guideLine, 1.0f);
        dl->AddLine(ImVec2(gridOrigin.x + pos, gridOrigin.y + pad),
                    ImVec2(gridOrigin.x + pos, gridOrigin.y + boxSize - pad), guideLine, 1.0f);
    }

    // Mapeamento dos 9 pontos da caixa XY (Topo / Centro / Base Chão x Esquerda / Centro / Direita)
    const PivotPreset gridPresets[3][3] = {
        {PivotPreset::TopLeft,      PivotPreset::TopMaxY,  PivotPreset::TopRight},
        {PivotPreset::LeftMinX,     PivotPreset::Center,   PivotPreset::RightMaxX},
        {PivotPreset::EdgeMinXMinY, PivotPreset::BaseMinY, PivotPreset::EdgeMaxXY}
    };
    const char* gridTips[3][3] = {
        {"Quina Topo-Esquerda (minX, maxY)", "Topo Superior (maxY)",       "Quina Topo-Direita (maxX, maxY)"},
        {"Face Esquerda (minX — estica +X)", "Centro do Objeto (Padrão)",  "Face Direita (maxX — estica -X)"},
        {"Quina Base-Esquerda (minX, minY)", "Base no Chão (minY — poste)","Quina Base-Direita (maxX, minY — tombar)"}
    };

    const ImVec2 mousePos = ImGui::GetMousePos();
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const ImVec2 pt(gridOrigin.x + pad + static_cast<float>(col) * step,
                            gridOrigin.y + pad + static_cast<float>(row) * step);
            const float  dx      = mousePos.x - pt.x;
            const float  dy      = mousePos.y - pt.y;
            const bool   hovered = (dx * dx + dy * dy) <= 64.0f;
            const bool   active  = (m_pivotPreset == gridPresets[row][col]);

            if (hovered) {
                ImGui::SetTooltip("%s", gridTips[row][col]);
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    m_pivotPreset = gridPresets[row][col];
                    updatePivotFromPreset();
                }
            }

            if (active) {
                const ImU32 actCol = m_lightPaperTheme ? IM_COL32(46, 115, 97, 255) : IM_COL32(120, 180, 145, 255);
                dl->AddCircleFilled(pt, 6.2f, actCol, 16);
                dl->AddCircle(pt, 6.2f, IM_COL32(255, 255, 255, 235), 16, 1.5f);
            } else {
                const ImU32 dotCol = hovered
                    ? (m_lightPaperTheme ? IM_COL32(50, 110, 95, 230) : IM_COL32(130, 190, 155, 230))
                    : (m_lightPaperTheme ? IM_COL32(125, 116, 104, 220) : IM_COL32(130, 122, 110, 220));
                dl->AddCircleFilled(pt, hovered ? 5.0f : 3.8f, dotCol, 12);
            }
        }
    }

    // Reserva espaço da caixa 3x3 e desenha atalhos + coordenadas ao lado direito
    ImGui::Dummy(ImVec2(boxSize, boxSize));
    ImGui::SameLine(0.0f, 10.0f);

    ImGui::BeginGroup();
    if (drawPillButton("Centro", m_pivotPreset == PivotPreset::Center, m_lightPaperTheme)) {
        m_pivotPreset = PivotPreset::Center;
        updatePivotFromPreset();
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Base Chão", m_pivotPreset == PivotPreset::BaseMinY, m_lightPaperTheme)) {
        m_pivotPreset = PivotPreset::BaseMinY;
        updatePivotFromPreset();
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Quina", m_pivotPreset == PivotPreset::EdgeMaxXY, m_lightPaperTheme)) {
        m_pivotPreset = PivotPreset::EdgeMaxXY;
        updatePivotFromPreset();
    }

    if (drawPillButton("Ponto do Pick", m_pivotPreset == PivotPreset::LastPick, m_lightPaperTheme)) {
        m_pivotPreset = PivotPreset::LastPick;
        updatePivotFromPreset();
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Origem (0,0,0)", m_pivotPreset == PivotPreset::Origin000, m_lightPaperTheme)) {
        m_pivotPreset = PivotPreset::Origin000;
        updatePivotFromPreset();
    }

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    if (ImGui::InputFloat3("##PivoXYZ", m_pivotPoint, "%.2f")) {
        m_pivotPreset = PivotPreset::Custom;
    }
    ImGui::EndGroup();

    ImGui::Checkbox("Acompanhar objeto ao mover", &m_autoSyncPivot);
    ImGui::SameLine(0.0f, 10.0f);
    ImGui::TextDisabled("Limites Y: [%.2f, %.2f]", bounds.min.y, bounds.max.y);
}

void GuiApp::drawGeometryInspector() {
    Object3D* rootObj = findSelectedRootObject();
    if (rootObj == nullptr) {
        ImGui::TextDisabled("Selecione um objeto no palco 3D ou na lista acima.");
        return;
    }

    // Cabeçalho compacto do alvo ativo + chave Grupo vs Sub-peça
    if (dynamic_cast<CompositeObject*>(rootObj) != nullptr) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Escopo:");
        ImGui::SameLine(0.0f, 6.0f);
        if (drawPillButton("Grupo Inteiro", m_editWholeGroup, m_lightPaperTheme)) {
            m_editWholeGroup = true;
            syncObjectInputsFromSelection();
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (drawPillButton("Sub-peça Selecionada", !m_editWholeGroup, m_lightPaperTheme)) {
            m_editWholeGroup = false;
            syncObjectInputsFromSelection();
        }
    }

    Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        return;
    }

    const AABB   bounds = computeTrueWorldBounds(target);
    const Point3 center = aabbCenter(bounds);

    ImGui::Text("Alvo: %s [%s]", target->name().c_str(), translatePrimitiveTag(target->typeName()));
    ImGui::TextDisabled("AABB: (%.2f, %.2f, %.2f) até (%.2f, %.2f, %.2f)",
                        bounds.min.x, bounds.min.y, bounds.min.z,
                        bounds.max.x, bounds.max.y, bounds.max.z);

    drawPivotAnchorWidget(bounds);

    const Point3 activePivot(m_pivotPoint[0], m_pivotPoint[1], m_pivotPoint[2]);

    Transform parentWorld = Transform::identity();
    if (target != rootObj) {
        findMutableNodeRecursive(rootObj, target, &parentWorld);
    }
    const Transform parentInv(parentWorld.inverse());
    const Point3    localPivot  = parentInv.transformPoint(activePivot);
    const Point3    localCenter = parentInv.transformPoint(center);

    auto applyTransformOp = [&](const std::function<Transform()>& buildNext, bool interactive = false) {
        try {
            target->setTransform(buildNext());
            refreshAllCompositeBounds();
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            m_statusMessage.clear();
            m_statusIsError = false;
            markSceneDirty(interactive);
        } catch (const std::exception& e) {
            m_statusMessage = std::string("Erro: ") + e.what();
            m_statusIsError = true;
        }
    };

    // Seletor horizontal das 5 famílias de transformação (zero rolagem infinita!)
    drawSectionHeading("Operação Geométrica", m_fontBold, m_lightPaperTheme);
    const float availW = ImGui::GetContentRegionAvail().x;
    const float tBtnW  = (availW - 4.0f * 4.0f) / 5.0f;

    if (drawPillButton("Mover", m_transformTool == TransformTool::Move, m_lightPaperTheme, ImVec2(tBtnW, 0.0f))) {
        m_transformTool = TransformTool::Move;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Girar", m_transformTool == TransformTool::Rotate, m_lightPaperTheme, ImVec2(tBtnW, 0.0f))) {
        m_transformTool = TransformTool::Rotate;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Escalar", m_transformTool == TransformTool::Scale, m_lightPaperTheme, ImVec2(tBtnW, 0.0f))) {
        m_transformTool = TransformTool::Scale;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Cisalhar", m_transformTool == TransformTool::Shear, m_lightPaperTheme, ImVec2(tBtnW, 0.0f))) {
        m_transformTool = TransformTool::Shear;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Espelhar", m_transformTool == TransformTool::Mirror, m_lightPaperTheme, ImVec2(tBtnW, 0.0f))) {
        m_transformTool = TransformTool::Mirror;
    }

    ImGui::Spacing();

    if (m_transformTool == TransformTool::Move) {
        ImGui::TextDisabled("Posicionar centro em coordenada exata do mundo:");
        ImGui::InputFloat3("Centro (X,Y,Z)", m_targetPos, "%.2f");
        if (drawPrimaryActionButton("Posicionar na Coordenada Exata", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                const Point3 desiredLocal = parentInv.transformPoint(
                    Point3(m_targetPos[0], m_targetPos[1], m_targetPos[2]));
                const Vec3 d = desiredLocal - localCenter;
                return Transform::translate(d.x, d.y, d.z) * target->transform();
            });
        }

        ImGui::Spacing();
        ImGui::TextDisabled("Deslocamento relativo (dX, dY, dZ):");
        ImGui::InputFloat3("Delta (dX,dY,dZ)", m_deltaTranslate, "%.2f");
        if (ImGui::Button("Somar Deslocamento Delta", ImVec2(-1.0f, 0.0f))) {
            applyTransformOp([&]() {
                const Vec3 dl = parentInv.transformVector(
                    Vec3(m_deltaTranslate[0], m_deltaTranslate[1], m_deltaTranslate[2]));
                return Transform::translate(dl.x, dl.y, dl.z) * target->transform();
            });
        }

        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Passos:");
        ImGui::SameLine();
        auto nudgeBtn = [&](const char* lbl, const Vec3& worldDelta) {
            if (ImGui::Button(lbl)) {
                applyTransformOp([&]() {
                    const Vec3 dl = parentInv.transformVector(worldDelta);
                    return Transform::translate(dl.x, dl.y, dl.z) * target->transform();
                });
            }
        };
        nudgeBtn("-X", Vec3(-0.4, 0, 0)); ImGui::SameLine(0.0f, 3.0f);
        nudgeBtn("+X", Vec3( 0.4, 0, 0)); ImGui::SameLine(0.0f, 6.0f);
        nudgeBtn("-Y", Vec3(0, -0.4, 0)); ImGui::SameLine(0.0f, 3.0f);
        nudgeBtn("+Y", Vec3(0,  0.4, 0)); ImGui::SameLine(0.0f, 6.0f);
        nudgeBtn("-Z", Vec3(0, 0, -0.4)); ImGui::SameLine(0.0f, 3.0f);
        nudgeBtn("+Z", Vec3(0, 0,  0.4));

    } else if (m_transformTool == TransformTool::Rotate) {
        ImGui::TextDisabled("1. Rotação nos Eixos X, Y ou Z (em torno do Pivô ativo):");
        ImGui::InputFloat3("Ângulos X/Y/Z (°)", m_rotDegrees, "%.1f");
        if (drawPrimaryActionButton("Girar nos Eixos X / Y / Z", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                const Transform r =
                    Transform::rotateZ(degToRad(m_rotDegrees[2])) *
                    Transform::rotateY(degToRad(m_rotDegrees[1])) *
                    Transform::rotateX(degToRad(m_rotDegrees[0]));
                return Transform::translate(localPivot.x, localPivot.y, localPivot.z) *
                       r *
                       Transform::translate(-localPivot.x, -localPivot.y, -localPivot.z) *
                       target->transform();
            });
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextDisabled("2. Rotação em Eixo Arbitrário (Quatérnio q·v·q*):");
        ImGui::InputFloat3("Ponto Eixo P0", m_arbOrigin, "%.2f");
        ImGui::SameLine();
        if (ImGui::SmallButton("Usar Pivô##arb")) {
            m_arbOrigin[0] = m_pivotPoint[0];
            m_arbOrigin[1] = m_pivotPoint[1];
            m_arbOrigin[2] = m_pivotPoint[2];
        }
        ImGui::InputFloat3("Vetor Eixo (u)", m_arbDir, "%.2f");
        ImGui::InputFloat("Ângulo (°)", &m_arbAngleDeg, 5.0f, 15.0f, "%.1f");
        if (drawPrimaryActionButton("Girar em Eixo Arbitrário (Quatérnio)", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                const Point3 p0Local  = parentInv.transformPoint(Point3(m_arbOrigin[0], m_arbOrigin[1], m_arbOrigin[2]));
                const Vec3   dirLocal = parentInv.transformVector(Vec3(m_arbDir[0], m_arbDir[1], m_arbDir[2]));
                return Transform::rotateArbitraryAxis(p0Local, dirLocal, degToRad(m_arbAngleDeg)) *
                       target->transform();
            });
        }

    } else if (m_transformTool == TransformTool::Scale) {
        ImGui::TextDisabled("Escala não-uniforme ou uniforme fixando o Pivô ativo:");
        ImGui::InputFloat3("Fatores (Sx,Sy,Sz)", m_scaleVec, "%.2f");
        if (ImGui::SmallButton("1.0, 1.8, 1.0 (Crescer Y)")) {
            m_scaleVec[0] = 1.0f; m_scaleVec[1] = 1.8f; m_scaleVec[2] = 1.0f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("1.8, 1.0, 1.0 (Esticar X)")) {
            m_scaleVec[0] = 1.8f; m_scaleVec[1] = 1.0f; m_scaleVec[2] = 1.0f;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("1, 1, 1")) {
            m_scaleVec[0] = 1.0f; m_scaleVec[1] = 1.0f; m_scaleVec[2] = 1.0f;
        }
        if (drawPrimaryActionButton("Aplicar Escala em torno do Pivô", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                return Transform::scaleAround(localPivot, m_scaleVec[0], m_scaleVec[1], m_scaleVec[2]) *
                       target->transform();
            });
        }

    } else if (m_transformTool == TransformTool::Shear) {
        ImGui::TextDisabled("Cisalhamento 3D mantendo o Pivô imóvel (use Base Chão!):");
        ImGui::InputFloat2("x' += shXY·y, shXZ·z", &m_shearParams[0], "%.2f");
        ImGui::InputFloat2("y' += shYX·x, shYZ·z", &m_shearParams[2], "%.2f");
        ImGui::InputFloat2("z' += shZX·x, shZY·y", &m_shearParams[4], "%.2f");
        if (ImGui::SmallButton("Zerar fatores")) {
            for (float& v : m_shearParams) { v = 0.0f; }
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Inclinar Topo +X (shXY = 0.40)")) {
            for (float& v : m_shearParams) { v = 0.0f; }
            m_shearParams[0] = 0.40f;
        }
        if (drawPrimaryActionButton("Aplicar Cisalhamento no Pivô", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                return Transform::shear(
                    m_shearParams[0], m_shearParams[1],
                    m_shearParams[2], m_shearParams[3],
                    m_shearParams[4], m_shearParams[5],
                    localPivot
                ) * target->transform();
            });
        }

    } else if (m_transformTool == TransformTool::Mirror) {
        ImGui::TextDisabled("Reflexão de Householder em plano arbitrário (P0, n):");
        ImGui::InputFloat3("Ponto Plano P0", m_mirrorPoint, "%.2f");
        ImGui::SameLine();
        if (ImGui::SmallButton("Usar Pivô##mir")) {
            m_mirrorPoint[0] = m_pivotPoint[0];
            m_mirrorPoint[1] = m_pivotPoint[1];
            m_mirrorPoint[2] = m_pivotPoint[2];
        }
        ImGui::InputFloat3("Normal (nx,ny,nz)", m_mirrorNormal, "%.2f");
        if (drawPrimaryActionButton("Espelhar Objeto no Plano Arbitrário", m_lightPaperTheme)) {
            applyTransformOp([&]() {
                const Point3 p0Local = parentInv.transformPoint(Point3(m_mirrorPoint[0], m_mirrorPoint[1], m_mirrorPoint[2]));
                const Vec3   nLocal  = parentInv.transformVector(Vec3(m_mirrorNormal[0], m_mirrorNormal[1], m_mirrorNormal[2]));
                return Transform::mirror(p0Local, nLocal) * target->transform();
            });
        }
        ImGui::TextDisabled("Dica: após espelhar, troque para [Mover] para levá-lo a qualquer lugar.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    if (ImGui::Button("Restaurar Transformação Original Deste Objeto", ImVec2(-1.0f, 0.0f))) {
        const auto it = m_baseTransforms.find(target->id());
        if (it != m_baseTransforms.end()) {
            target->setTransform(it->second);
            refreshAllCompositeBounds();
            syncObjectInputsFromSelection();
            revalidateFirstOctant();
            markSceneDirty(false);
        }
    }

    const bool  removingSubPiece = (!m_editWholeGroup && target != nullptr && target != rootObj);
    const char* removeBtnLabel   = removingSubPiece
        ? "Remover Sub-peça Selecionada"
        : "Remover Objeto Selecionado da Cena";

    if (ImGui::Button(removeBtnLabel, ImVec2(-1.0f, 0.0f))) {
        if (m_selectedObjectIndex >= 0 &&
            m_selectedObjectIndex < static_cast<int>(m_scene.objects().size())) {
            const std::size_t idx = static_cast<std::size_t>(m_selectedObjectIndex);
            if (removingSubPiece) {
                if (auto* rootComp = dynamic_cast<CompositeObject*>(rootObj)) {
                    const Object3D*   removedPtr  = target;
                    const std::string removedName = target->name();
                    if (rootComp->removeChild(removedPtr)) {
                        if (m_lastPick.hit && m_lastPick.record.object == removedPtr) {
                            m_lastPick   = PickResult{};
                            m_lastPickPx = -1;
                            m_lastPickPy = -1;
                        }
                        m_selectedSubObject = nullptr;
                        m_editWholeGroup    = true;
                        if (rootComp->children().empty()) {
                            if (m_lastPick.hit && m_lastPick.record.rootObject == rootObj) {
                                m_lastPick   = PickResult{};
                                m_lastPickPx = -1;
                                m_lastPickPy = -1;
                            }
                            m_scene.removeObject(idx);
                            const int remaining = static_cast<int>(m_scene.objects().size());
                            if (remaining <= 0) {
                                m_selectedObjectIndex = -1;
                            } else if (m_selectedObjectIndex >= remaining) {
                                m_selectedObjectIndex = remaining - 1;
                            }
                        } else {
                            m_scene.clearBoundsCache();
                        }
                        syncObjectInputsFromSelection();
                        revalidateFirstOctant();
                        m_statusMessage = "Sub-peça removida: " + removedName;
                        m_statusIsError = false;
                        markSceneDirty(false);
                    }
                }
            } else {
                const Object3D*   removedPtr  = m_scene.objects()[idx].get();
                const std::string removedName = removedPtr ? removedPtr->name() : "Objeto";
                if (m_scene.removeObject(idx)) {
                    if (m_lastPick.hit && m_lastPick.record.rootObject == removedPtr) {
                        m_lastPick   = PickResult{};
                        m_lastPickPx = -1;
                        m_lastPickPy = -1;
                    }
                    m_selectedSubObject = nullptr;
                    m_editWholeGroup    = true;
                    const int remaining = static_cast<int>(m_scene.objects().size());
                    if (remaining <= 0) {
                        m_selectedObjectIndex = -1;
                    } else if (m_selectedObjectIndex >= remaining) {
                        m_selectedObjectIndex = remaining - 1;
                    }
                    syncObjectInputsFromSelection();
                    revalidateFirstOctant();
                    m_statusMessage = "Objeto removido: " + removedName;
                    m_statusIsError = false;
                    markSceneDirty(false);
                }
            }
        }
    }
}

void GuiApp::drawAppearanceInspector() {
    Object3D* target = findActiveTransformTarget();
    if (target == nullptr) {
        ImGui::TextDisabled("Selecione um objeto para editar sua cor e acabamento.");
        return;
    }

    Object3D* rootObj = findSelectedRootObject();
    if (rootObj != nullptr && dynamic_cast<CompositeObject*>(rootObj) != nullptr) {
        if (drawPillButton("Pintar Grupo Inteiro", m_editWholeGroup, m_lightPaperTheme)) {
            m_editWholeGroup = true;
            syncObjectInputsFromSelection();
        }
        ImGui::SameLine(0.0f, 5.0f);
        if (drawPillButton("Só Sub-peça Selecionada", !m_editWholeGroup, m_lightPaperTheme)) {
            m_editWholeGroup = false;
            syncObjectInputsFromSelection();
        }
    }

    const Material* refMat = findFirstAvailableMaterial(target);
    if (refMat == nullptr) {
        return;
    }

    drawSectionHeading(" Parâmetros de Phong & Textura UV", m_fontBold, m_lightPaperTheme);
    ImGui::Text("Editando: %s   •   Material: %s", target->name().c_str(), refMat->name.c_str());

    bool matChanged = false;
    matChanged |= ImGui::ColorEdit3("Difusa (Kd)", m_matKd);
    matChanged |= ImGui::ColorEdit3("Especular (Ks)", m_matKs);
    matChanged |= ImGui::ColorEdit3("Ambiente (Ka)", m_matKa);
    matChanged |= ImGui::SliderFloat("Expoente Brilho (m)", &m_matShininess, 1.0f, 220.0f, "%.1f");

    std::shared_ptr<const Texture> origTex = refMat->diffuseTexture;
    const auto baseIt = m_baseMaterials.find(target->id());
    if (baseIt != m_baseMaterials.end() && baseIt->second->diffuseTexture != nullptr) {
        origTex = baseIt->second->diffuseTexture;
    }
    if (origTex != nullptr) {
        matChanged |= ImGui::Checkbox("Aplicar Textura UV Difusa", &m_matUseTexture);
    }

    ImGui::Spacing();
    ImGui::TextDisabled("Acabamentos rápidos:");
    if (ImGui::SmallButton("Fosco")) {
        m_matKs[0] = m_matKs[1] = m_matKs[2] = 0.02f;
        m_matShininess = 6.0f;
        matChanged = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Plástico")) {
        m_matKs[0] = m_matKs[1] = m_matKs[2] = 0.92f;
        m_matShininess = 64.0f;
        matChanged = true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Ouro Polido")) {
        m_matKa[0] = 0.24f; m_matKa[1] = 0.19f; m_matKa[2] = 0.06f;
        m_matKd[0] = 0.78f; m_matKd[1] = 0.62f; m_matKd[2] = 0.22f;
        m_matKs[0] = 0.90f; m_matKs[1] = 0.76f; m_matKs[2] = 0.42f;
        m_matShininess = 120.0f;
        matChanged = true;
    }

    if (matChanged) {
        auto edited       = std::make_shared<Material>(*refMat);
        edited->name      = target->name() + "_Custom";
        edited->ka        = Color(m_matKa[0], m_matKa[1], m_matKa[2]);
        edited->kd        = Color(m_matKd[0], m_matKd[1], m_matKd[2]);
        edited->ks        = Color(m_matKs[0], m_matKs[1], m_matKs[2]);
        edited->shininess = static_cast<double>(m_matShininess);
        if (origTex != nullptr) {
            edited->diffuseTexture = m_matUseTexture ? origTex : nullptr;
        }
        applyMaterialRecursive(target, edited);
        markSceneDirty(true);
    }

    ImGui::Spacing();
    if (ImGui::Button("Restaurar Material Original", ImVec2(-1.0f, 0.0f))) {
        restoreMaterialsRecursive(target);
        syncObjectInputsFromSelection();
        markSceneDirty(false);
    }
}

void GuiApp::drawLightingInspector() {
    drawSectionHeading("Ambiente Global & Fundo", m_fontBold, m_lightPaperTheme);

    float amb[3] = {
        static_cast<float>(m_scene.ambientLight().r),
        static_cast<float>(m_scene.ambientLight().g),
        static_cast<float>(m_scene.ambientLight().b)
    };
    if (ImGui::ColorEdit3("Luz Ambiente (Ia)", amb)) {
        m_scene.setAmbientLight(Color(amb[0], amb[1], amb[2]));
        markSceneDirty(true);
    }

    float bg[3] = {
        static_cast<float>(m_scene.backgroundColor().r),
        static_cast<float>(m_scene.backgroundColor().g),
        static_cast<float>(m_scene.backgroundColor().b)
    };
    if (ImGui::ColorEdit3("Cor do Céu", bg)) {
        m_scene.setBackgroundColor(Color(bg[0], bg[1], bg[2]));
        markSceneDirty(true);
    }

    const float halfW = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (ImGui::Button("Acender Todas", ImVec2(halfW, 0.0f))) {
        for (const auto& l : m_scene.lights()) { if (l) l->setEnabled(true); }
        markSceneDirty(false);
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Button("Apagar Todas (Só Ia)", ImVec2(halfW, 0.0f))) {
        for (const auto& l : m_scene.lights()) { if (l) l->setEnabled(false); }
        markSceneDirty(false);
    }

    // --------------------------------------------------------------------------
    // Criação dinâmica de novos pontos de luz (Pontual, Spot ou Direcional)
    // --------------------------------------------------------------------------
    drawSectionHeading("Criar Nova Fonte de Luz", m_fontBold, m_lightPaperTheme);

    const float typeBtnW = (ImGui::GetContentRegionAvail().x - 8.0f) / 3.0f;
    if (drawPillButton("Ponto de Luz", m_newLightType == 0, m_lightPaperTheme, ImVec2(typeBtnW, 0.0f))) {
        m_newLightType = 0;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Holofote (Spot)", m_newLightType == 1, m_lightPaperTheme, ImVec2(typeBtnW, 0.0f))) {
        m_newLightType = 1;
    }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Direcional", m_newLightType == 2, m_lightPaperTheme, ImVec2(typeBtnW, 0.0f))) {
        m_newLightType = 2;
    }

    ImGui::ColorEdit3("Cor / Intensidade##newL", m_newLightColor, ImGuiColorEditFlags_Float);

    if (m_newLightType == 0 || m_newLightType == 1) {
        ImGui::DragFloat3("Posição (X,Y,Z)##newL", m_newLightPos, 0.1f, 0.1f, 40.0f, "%.2f");
        if (m_lastPick.hit) {
            if (ImGui::SmallButton("Acima do Último Pick (+1.2m)")) {
                m_newLightPos[0] = static_cast<float>(m_lastPick.record.point.x);
                m_newLightPos[1] = static_cast<float>(m_lastPick.record.point.y + 1.2);
                m_newLightPos[2] = static_cast<float>(m_lastPick.record.point.z);
            }
            ImGui::SameLine(0.0f, 6.0f);
        }
        if (ImGui::SmallButton("Usar Posição da Câmera (Eye)")) {
            m_newLightPos[0] = static_cast<float>(m_camera.eye().x);
            m_newLightPos[1] = static_cast<float>(m_camera.eye().y);
            m_newLightPos[2] = static_cast<float>(m_camera.eye().z);
        }
    }

    if (m_newLightType == 1) {
        ImGui::DragFloat3("Alvo (X,Y,Z)##newSpot", m_newSpotTarget, 0.1f, 0.1f, 40.0f, "%.2f");
        if (m_lastPick.hit && ImGui::SmallButton("Mirar no Último Pick##newSpot")) {
            m_newSpotTarget[0] = static_cast<float>(m_lastPick.record.point.x);
            m_newSpotTarget[1] = static_cast<float>(m_lastPick.record.point.y);
            m_newSpotTarget[2] = static_cast<float>(m_lastPick.record.point.z);
        }
        ImGui::SliderFloat("Foco Interno (°)##newSpot", &m_newSpotInnerDeg, 1.0f, 85.0f, "%.1f");
        ImGui::SliderFloat("Abertura (°)##newSpot", &m_newSpotOuterDeg, 1.0f, 89.0f, "%.1f");
        if (m_newSpotOuterDeg < m_newSpotInnerDeg) {
            m_newSpotOuterDeg = m_newSpotInnerDeg;
        }
    } else if (m_newLightType == 2) {
        ImGui::DragFloat3("Direção Raios##newDir", m_newDirVec, 0.03f, -1.0f, 1.0f, "%.2f");
    }

    if (drawPrimaryActionButton("+ Criar Fonte de Luz na Cena", m_lightPaperTheme)) {
        ++m_createdLightCount;
        const Color  col(m_newLightColor[0], m_newLightColor[1], m_newLightColor[2]);
        const Point3 posPt(m_newLightPos[0], m_newLightPos[1], m_newLightPos[2]);
        std::shared_ptr<Light> newLight;

        if (m_newLightType == 0) {
            newLight = std::make_shared<PointLight>(
                posPt, col, 1.0, 0.03, 0.005,
                "Ponto_Luz_Extra_" + std::to_string(m_createdLightCount));
        } else if (m_newLightType == 1) {
            const Point3 tgtPt(m_newSpotTarget[0], m_newSpotTarget[1], m_newSpotTarget[2]);
            Vec3 aim = tgtPt - posPt;
            if (aim.lengthSquared() <= 1e-9) {
                aim = Vec3(0.0, -1.0, 0.0);
            }
            const std::size_t newIdx = m_scene.lights().size();
            newLight = std::make_shared<SpotLight>(SpotLight::fromDegrees(
                posPt, aim, col, m_newSpotOuterDeg, m_newSpotInnerDeg,
                1.0, 0.015, 0.0015,
                "Spot_Extra_" + std::to_string(m_createdLightCount)));
            m_spotTargets[newIdx] = tgtPt;
        } else {
            Vec3 dir(m_newDirVec[0], m_newDirVec[1], m_newDirVec[2]);
            if (dir.lengthSquared() <= 1e-9) {
                dir = Vec3(0.0, -1.0, 0.0);
            }
            newLight = std::make_shared<DirectionalLight>(
                dir, col, "Direcional_Extra_" + std::to_string(m_createdLightCount));
        }

        m_scene.addLight(newLight);
        m_focusedLightIndex     = static_cast<int>(m_scene.lights().size()) - 1;
        m_forceOpenFocusedLight = true;
        m_statusMessage         = "Nova luz criada: " + newLight->name();
        m_statusIsError         = false;
        markSceneDirty(false);
    }

    drawSectionHeading("Fontes Diretas (Pontual • Spot • Direcional)", m_fontBold, m_lightPaperTheme);

    const auto& lights        = m_scene.lights();
    int         lightToRemove = -1;

    for (std::size_t i = 0; i < lights.size(); ++i) {
        Light* light = lights[i].get();
        if (light == nullptr) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        const std::string header = light->name() + "  [" + light->typeName() + "]";
        const ImGuiTreeNodeFlags flags = (static_cast<int>(i) == m_focusedLightIndex)
            ? ImGuiTreeNodeFlags_DefaultOpen
            : ImGuiTreeNodeFlags_None;

        if (m_forceOpenFocusedLight && static_cast<int>(i) == m_focusedLightIndex) {
            ImGui::SetNextItemOpen(true);
            m_forceOpenFocusedLight = false;
        }

        if (ImGui::CollapsingHeader(header.c_str(), flags)) {
            bool enabled = light->enabled();
            if (ImGui::Checkbox("Fonte Acesa", &enabled)) {
                light->setEnabled(enabled);
                markSceneDirty(false);
            }

            if (auto* pt = dynamic_cast<PointLight*>(light)) {
                float col[3] = {
                    static_cast<float>(pt->intensity().r),
                    static_cast<float>(pt->intensity().g),
                    static_cast<float>(pt->intensity().b)
                };
                if (ImGui::ColorEdit3("Intensidade", col, ImGuiColorEditFlags_Float)) {
                    pt->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(pt->position().x),
                    static_cast<float>(pt->position().y),
                    static_cast<float>(pt->position().z)
                };
                if (ImGui::DragFloat3("Posição (X,Y,Z)", pos, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    pt->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }
                if (m_lastPick.hit && ImGui::SmallButton("Mover para Acima do Último Pick (+1.2m)")) {
                    pt->setPosition(m_lastPick.record.point + Vec3(0.0, 1.2, 0.0));
                    markSceneDirty(false);
                }
                float att[3] = {
                    static_cast<float>(pt->c0()),
                    static_cast<float>(pt->c1()),
                    static_cast<float>(pt->c2())
                };
                if (ImGui::DragFloat3("Atenuação (c0,c1,c2)", att, 0.005f, 0.0f, 5.0f, "%.3f")) {
                    pt->setAttenuation(std::max(0.01, static_cast<double>(att[0])),
                                       std::max(0.0, static_cast<double>(att[1])),
                                       std::max(0.0, static_cast<double>(att[2])));
                    markSceneDirty(true);
                }

            } else if (auto* sp = dynamic_cast<SpotLight*>(light)) {
                float col[3] = {
                    static_cast<float>(sp->intensity().r),
                    static_cast<float>(sp->intensity().g),
                    static_cast<float>(sp->intensity().b)
                };
                if (ImGui::ColorEdit3("Intensidade", col, ImGuiColorEditFlags_Float)) {
                    sp->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float pos[3] = {
                    static_cast<float>(sp->position().x),
                    static_cast<float>(sp->position().y),
                    static_cast<float>(sp->position().z)
                };
                if (ImGui::DragFloat3("Posição (X,Y,Z)", pos, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    sp->setPosition(Point3(pos[0], pos[1], pos[2]));
                    markSceneDirty(true);
                }

                Point3& tgt = m_spotTargets[i];
                float tgtArr[3] = {static_cast<float>(tgt.x), static_cast<float>(tgt.y), static_cast<float>(tgt.z)};
                if (ImGui::DragFloat3("Ponto Alvo (X,Y,Z)", tgtArr, 0.1f, -20.0f, 40.0f, "%.2f")) {
                    tgt = Point3(tgtArr[0], tgtArr[1], tgtArr[2]);
                    sp->setTarget(tgt);
                    markSceneDirty(true);
                }
                if (m_lastPick.hit && drawPrimaryActionButton("Mirar Holofote no Último Ponto Clicado (Pick)", m_lightPaperTheme)) {
                    tgt = m_lastPick.record.point;
                    sp->setTarget(tgt);
                    markSceneDirty(false);
                }

                float dir[3] = {
                    static_cast<float>(sp->direction().x),
                    static_cast<float>(sp->direction().y),
                    static_cast<float>(sp->direction().z)
                };
                if (ImGui::DragFloat3("Vetor Direção", dir, 0.03f, -1.0f, 1.0f, "%.3f")) {
                    sp->setDirection(Vec3(dir[0], dir[1], dir[2]));
                    m_spotTargets[i] = sp->position() + sp->direction() * 4.5;
                    markSceneDirty(true);
                }

                float outerDeg = static_cast<float>(radToDeg(sp->outerCutoffRadians()));
                float innerDeg = static_cast<float>(radToDeg(sp->innerCutoffRadians()));
                bool angleChanged = false;
                angleChanged |= ImGui::SliderFloat("Foco Interno (°)", &innerDeg, 1.0f, 85.0f, "%.1f");
                angleChanged |= ImGui::SliderFloat("Abertura Cone (°)", &outerDeg, 1.0f, 89.0f, "%.1f");
                if (angleChanged) {
                    if (outerDeg < innerDeg) {
                        outerDeg = innerDeg;
                    }
                    sp->setCutoffAnglesDegrees(outerDeg, innerDeg);
                    markSceneDirty(true);
                }

                // Diagrama vetorial 2D ao vivo da abertura do cone da SpotLight!
                const ImVec2 diagMin = ImGui::GetCursorScreenPos();
                const float  diagW   = ImGui::GetContentRegionAvail().x;
                const float  diagH   = 44.0f;
                ImDrawList*  dl      = ImGui::GetWindowDrawList();
                dl->AddRectFilled(diagMin, ImVec2(diagMin.x + diagW, diagMin.y + diagH),
                                  m_lightPaperTheme ? IM_COL32(236, 231, 222, 255) : IM_COL32(28, 26, 23, 255), 4.0f);
                const ImVec2 apex(diagMin.x + 18.0f, diagMin.y + diagH * 0.5f);
                const float  coneLen  = std::min(130.0f, diagW - 40.0f);
                const float  outHalfY = std::min(diagH * 0.46f, std::tan(static_cast<float>(degToRad(outerDeg))) * coneLen * 0.42f);
                const float  inHalfY  = std::min(outHalfY, std::tan(static_cast<float>(degToRad(innerDeg))) * coneLen * 0.42f);
                dl->AddTriangleFilled(apex,
                                      ImVec2(apex.x + coneLen, apex.y - outHalfY),
                                      ImVec2(apex.x + coneLen, apex.y + outHalfY),
                                      IM_COL32(235, 165, 55, 70));
                dl->AddTriangleFilled(apex,
                                      ImVec2(apex.x + coneLen, apex.y - inHalfY),
                                      ImVec2(apex.x + coneLen, apex.y + inHalfY),
                                      IM_COL32(235, 145, 35, 145));
                dl->AddCircleFilled(apex, 3.5f, IM_COL32(220, 95, 35, 255));
                dl->AddText(ImVec2(apex.x + coneLen + 8.0f, apex.y - 7.0f),
                            m_lightPaperTheme ? IM_COL32(95, 85, 75, 255) : IM_COL32(200, 190, 175, 255),
                            "Foco / Penumbra");
                ImGui::Dummy(ImVec2(diagW, diagH));

            } else if (auto* dlLight = dynamic_cast<DirectionalLight*>(light)) {
                float col[3] = {
                    static_cast<float>(dlLight->intensity().r),
                    static_cast<float>(dlLight->intensity().g),
                    static_cast<float>(dlLight->intensity().b)
                };
                if (ImGui::ColorEdit3("Intensidade", col, ImGuiColorEditFlags_Float)) {
                    dlLight->setIntensity(Color(col[0], col[1], col[2]));
                    markSceneDirty(true);
                }
                float dir[3] = {
                    static_cast<float>(dlLight->direction().x),
                    static_cast<float>(dlLight->direction().y),
                    static_cast<float>(dlLight->direction().z)
                };
                if (ImGui::DragFloat3("Direção dos Raios", dir, 0.03f, -1.0f, 1.0f, "%.3f")) {
                    const Vec3 newDir(dir[0], dir[1], dir[2]);
                    if (newDir.lengthSquared() > 1e-9) {
                        dlLight->setDirection(newDir);
                        markSceneDirty(true);
                    }
                }
            }

            ImGui::Spacing();
            if (ImGui::Button("Remover Esta Fonte de Luz", ImVec2(-1.0f, 0.0f))) {
                lightToRemove = static_cast<int>(i);
            }
        }
        ImGui::PopID();
    }

    if (lightToRemove >= 0) {
        const std::size_t idx         = static_cast<std::size_t>(lightToRemove);
        const std::string removedName = m_scene.lights()[idx] ? m_scene.lights()[idx]->name() : "Luz";
        if (m_scene.removeLight(idx)) {
            std::unordered_map<std::size_t, Point3> shiftedTargets;
            for (const auto& kv : m_spotTargets) {
                if (kv.first < idx) {
                    shiftedTargets[kv.first] = kv.second;
                } else if (kv.first > idx) {
                    shiftedTargets[kv.first - 1] = kv.second;
                }
            }
            m_spotTargets = std::move(shiftedTargets);

            const int remaining = static_cast<int>(m_scene.lights().size());
            if (remaining <= 0) {
                m_focusedLightIndex = 0;
            } else if (m_focusedLightIndex >= remaining) {
                m_focusedLightIndex = remaining - 1;
            }
            m_statusMessage = "Luz removida: " + removedName;
            m_statusIsError = false;
            markSceneDirty(false);
        }
    }
}

void GuiApp::drawCameraInspector() {
    drawSectionHeading("Posição e Orientação (Eye • At • Up Point)", m_fontBold, m_lightPaperTheme);

    ImGui::InputFloat3("Eye (Olho)", m_eyeInput, "%.3f");
    ImGui::InputFloat3("At (Visada)", m_atInput, "%.3f");
    ImGui::InputFloat3("Up Point (Ponto!)", m_upInput, "%.3f");

    const float halfW = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (drawPrimaryActionButton("Aplicar LookAt", m_lightPaperTheme, ImVec2(halfW, 0.0f))) {
        applyCameraLookAtFromInputs();
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Button("Nivelar Up = Eye+(0,1,0)", ImVec2(halfW, 0.0f))) {
        m_upInput[0] = m_eyeInput[0];
        m_upInput[1] = m_eyeInput[1] + 1.0f;
        m_upInput[2] = m_eyeInput[2];
        applyCameraLookAtFromInputs();
    }

    drawSectionHeading("Distância Focal, Janela & Campo de Visão", m_fontBold, m_lightPaperTheme);
    if (ImGui::InputFloat("Distância Focal (d)", &m_focalInput, 0.1f, 0.5f, "%.3f")) {
        if (m_focalInput > 0.05f) {
            applyCameraWindowFromInputs();
        }
    }
    ImGui::InputFloat2("xmin / xmax", &m_windowInput[0], "%.3f");
    ImGui::InputFloat2("ymin / ymax", &m_windowInput[2], "%.3f");
    if (ImGui::Button("Aplicar Janela", ImVec2(-1.0f, 0.0f))) {
        applyCameraWindowFromInputs();
    }

    drawSectionHeading("Projeção & Parâmetros Oblíquos", m_fontBold, m_lightPaperTheme);
    const char* projNames[] = {"Perspectiva", "Ortográfica", "Oblíqua (Cavalier / Cabinet)"};
    if (ImGui::Combo("Projeção", &m_projectionIdx, projNames, 3)) {
        switch (m_projectionIdx) {
            case 0: applyPreset(CameraPresetId::DefaultPerspective); break;
            case 1: applyPreset(CameraPresetId::Orthographic);       break;
            case 2: applyPreset(CameraPresetId::ObliqueCabinet);     break;
        }
    }

    if (m_projectionIdx == 2) {
        bool changedOblique = false;
        changedOblique |= ImGui::SliderFloat("Fator Recuo (L)", &m_obliqueScaleL, 0.0f, 1.5f, "%.2f");
        changedOblique |= ImGui::SliderFloat("Ângulo α (°)", &m_obliqueAngleDeg, 0.0f, 360.0f, "%.1f");
        if (ImGui::Button("Cavalier (L = 1.0)", ImVec2(halfW, 0.0f))) {
            m_obliqueScaleL = 1.0f;
            changedOblique  = true;
        }
        ImGui::SameLine(0.0f, 6.0f);
        if (ImGui::Button("Cabinet (L = 0.5)", ImVec2(halfW, 0.0f))) {
            m_obliqueScaleL = 0.5f;
            changedOblique  = true;
        }
        if (changedOblique) {
            const double angleRad = degToRad(m_obliqueAngleDeg);
            const double dist     = (m_camera.eye() - m_camera.at()).length();
            const double halfWWin = 0.5 * (m_camera.xmax() - m_camera.xmin());
            const double halfHWin = 0.5 * (m_camera.ymax() - m_camera.ymin());
            const double cx       = dist * m_obliqueScaleL * std::cos(angleRad);
            const double cy       = dist * m_obliqueScaleL * std::sin(angleRad);
            m_camera.setObliqueParams(m_obliqueScaleL, angleRad);
            m_camera.setWindow(m_camera.focalDistance(), cx - halfWWin, cx + halfWWin, cy - halfHWin, cy + halfHWin);
            syncCameraInputsFromCamera();
            markSceneDirty(false);
        }
    }

    drawSectionHeading("Velocidade de Voo (WASD / QE / Setas / Z-X)", m_fontBold, m_lightPaperTheme);
    ImGui::SliderFloat("Translação", &m_navMoveSpeed, 0.5f, 18.0f, "%.1f");
    ImGui::SliderFloat("Rotação (°/s)", &m_navRotSpeedDeg, 10.0f, 120.0f, "%.0f");
}

void GuiApp::drawCreateObjectModal() {
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(430.0f, 0.0f), ImGuiCond_Appearing);

    if (!ImGui::BeginPopupModal("Criar Novo Objeto 3D", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    drawSectionHeading("Tipo de Primitiva", m_fontBold, m_lightPaperTheme);
    const float availW = ImGui::GetContentRegionAvail().x;
    const float btnW   = (availW - 8.0f) / 3.0f;

    if (drawPillButton("Esfera", m_newObjType == 0, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 0; }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Caixa", m_newObjType == 1, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 1; }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Cilindro", m_newObjType == 2, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 2; }

    if (drawPillButton("Cone", m_newObjType == 3, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 3; }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Pirâmide", m_newObjType == 4, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 4; }
    ImGui::SameLine(0.0f, 4.0f);
    if (drawPillButton("Plano", m_newObjType == 5, m_lightPaperTheme, ImVec2(btnW, 0.0f))) { m_newObjType = 5; }

    ImGui::Spacing();
    ImGui::InputTextWithHint("Nome##newObj", "Automático...", m_newObjName, sizeof(m_newObjName));

    drawSectionHeading("Dimensões & Posição (1º Octante)", m_fontBold, m_lightPaperTheme);
    if (m_newObjType == 0) {
        ImGui::DragFloat("Raio##newObj", &m_newObjRadius, 0.05f, 0.05f, 5.0f, "%.2f");
    } else if (m_newObjType == 1 || m_newObjType == 4) {
        ImGui::DragFloat3("Dimensões (X,Y,Z)##newObj", m_newObjSize, 0.05f, 0.05f, 10.0f, "%.2f");
    } else if (m_newObjType == 2 || m_newObjType == 3) {
        ImGui::DragFloat("Raio##newObj", &m_newObjRadius, 0.05f, 0.05f, 5.0f, "%.2f");
        ImGui::DragFloat("Altura##newObj", &m_newObjHeight, 0.05f, 0.05f, 10.0f, "%.2f");
    } else {
        ImGui::DragFloat("Largura (X)##newObj", &m_newObjSize[0], 0.05f, 0.05f, 12.0f, "%.2f");
        ImGui::DragFloat("Profundidade (Z)##newObj", &m_newObjSize[2], 0.05f, 0.05f, 12.0f, "%.2f");
    }

    ImGui::DragFloat3("Posição (X,Y,Z)##newObj", m_newObjPos, 0.1f, 0.1f, 40.0f, "%.2f");
    if (m_lastPick.hit) {
        if (ImGui::SmallButton("Apoiar no Último Pick##newObj")) {
            double halfY = 0.02;
            if (m_newObjType == 0) {
                halfY = std::max(0.05, static_cast<double>(m_newObjRadius));
            } else if (m_newObjType == 1 || m_newObjType == 4) {
                halfY = 0.5 * std::max(0.05, static_cast<double>(m_newObjSize[1]));
            } else if (m_newObjType == 2 || m_newObjType == 3) {
                halfY = 0.5 * std::max(0.05, static_cast<double>(m_newObjHeight));
            }
            m_newObjPos[0] = static_cast<float>(std::max(0.5, m_lastPick.record.point.x));
            m_newObjPos[1] = static_cast<float>(std::max(0.5, m_lastPick.record.point.y + halfY));
            m_newObjPos[2] = static_cast<float>(std::max(0.5, m_lastPick.record.point.z));
        }
        ImGui::SameLine(0.0f, 6.0f);
    }
    if (ImGui::SmallButton("Na Frente da Câmera##newObj")) {
        const Point3 frontPt = m_camera.eye() + (-m_camera.back()) * 3.5;
        m_newObjPos[0]       = static_cast<float>(std::max(1.0, frontPt.x));
        m_newObjPos[1]       = static_cast<float>(std::max(1.0, frontPt.y));
        m_newObjPos[2]       = static_cast<float>(std::max(1.0, frontPt.z));
    }

    drawSectionHeading("Material & Cor", m_fontBold, m_lightPaperTheme);
    const char* matPresets[] = {
        "Cor Personalizada",
        "Terracota Fosca",
        "Plástico Vermelho",
        "Ouro Polido",
        "Cerâmica Esmeralda"
    };
    ImGui::Combo("Acabamento##newObj", &m_newObjMatPreset, matPresets, 5);
    if (m_newObjMatPreset == 0) {
        ImGui::ColorEdit3("Cor (Kd)##newObj", m_newObjColor);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const float halfW = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    if (drawPrimaryActionButton("+ Criar Objeto na Cena", m_lightPaperTheme, ImVec2(halfW, 0.0f))) {
        ++m_createdObjectCount;

        static const char* kTypePrefixes[] = {
            "Esfera_Extra_",
            "Caixa_Extra_",
            "Cilindro_Extra_",
            "Cone_Extra_",
            "Piramide_Extra_",
            "Plano_Extra_"
        };
        const int   safeType = std::clamp(m_newObjType, 0, 5);
        std::string objName  = (m_newObjName[0] != '\0')
            ? std::string(m_newObjName)
            : (std::string(kTypePrefixes[safeType]) + std::to_string(m_createdObjectCount));

        std::shared_ptr<Material> mat;
        switch (m_newObjMatPreset) {
            case 1:  mat = MaterialLibrary::makeMatteTerracotta(objName + "_Mat");  break;
            case 2:  mat = MaterialLibrary::makeGlossyRedPlastic(objName + "_Mat"); break;
            case 3:  mat = MaterialLibrary::makePolishedGold(objName + "_Mat");     break;
            case 4:  mat = MaterialLibrary::makeEmeraldCeramic(objName + "_Mat");   break;
            default: {
                mat            = std::make_shared<Material>();
                mat->name      = objName + "_Mat";
                mat->kd        = Color(m_newObjColor[0], m_newObjColor[1], m_newObjColor[2]);
                mat->ka        = Color(m_newObjColor[0] * 0.25, m_newObjColor[1] * 0.25, m_newObjColor[2] * 0.25);
                mat->ks        = Color(0.35, 0.35, 0.35);
                mat->shininess = 32.0;
                break;
            }
        }

        const Transform tf = Transform::translate(
            static_cast<double>(m_newObjPos[0]),
            static_cast<double>(m_newObjPos[1]),
            static_cast<double>(m_newObjPos[2])
        );
        const double radius = std::max(0.05, static_cast<double>(m_newObjRadius));
        const double height = std::max(0.05, static_cast<double>(m_newObjHeight));
        const double sx     = std::max(0.05, static_cast<double>(m_newObjSize[0]));
        const double sy     = std::max(0.05, static_cast<double>(m_newObjSize[1]));
        const double sz     = std::max(0.05, static_cast<double>(m_newObjSize[2]));

        std::shared_ptr<Object3D> newObj;
        const uint32_t            newId = m_nextDynamicObjectId++;
        switch (safeType) {
            case 0:
                newObj = std::make_shared<Sphere>(newId, objName, mat, tf, radius);
                break;
            case 1:
                newObj = std::make_shared<Mesh>(Mesh::createBox(newId, objName, mat, sx, sy, sz, tf));
                break;
            case 2:
                newObj = std::make_shared<Cylinder>(Cylinder::solid(newId, objName, mat, tf, radius, height));
                break;
            case 3:
                newObj = std::make_shared<Cone>(Cone::complete(newId, objName, mat, tf, radius, height, true));
                break;
            case 4:
                newObj = std::make_shared<Mesh>(Mesh::createPyramid(newId, objName, mat, sx, sy, sz, tf));
                break;
            default:
                newObj = std::make_shared<BoundedPlane>(BoundedPlane::rectangle(newId, objName, mat, sx, sz, tf));
                break;
        }

        m_scene.addObject(newObj);
        saveOriginalStateRecursive(newObj);

        m_selectedObjectIndex = static_cast<int>(m_scene.objects().size()) - 1;
        m_selectedSubObject   = nullptr;
        m_editWholeGroup      = true;
        m_outlinerFilter      = OutlinerFilter::Objects;
        m_inspectorSection    = InspectorSection::Geometry;
        syncObjectInputsFromSelection();
        revalidateFirstOctant();

        m_statusMessage = "Objeto criado: " + newObj->name();
        m_statusIsError = false;
        m_newObjName[0] = '\0';
        markSceneDirty(false);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Button("Cancelar", ImVec2(halfW, 0.0f))) {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

} // namespace cg
