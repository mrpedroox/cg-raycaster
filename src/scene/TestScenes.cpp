#include "cg/scene/TestScenes.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>
#include "cg/geometry/Cone.h"
#include "cg/geometry/Cylinder.h"
#include "cg/geometry/Mesh.h"
#include "cg/geometry/Sphere.h"
#include "cg/io/ImageTexture.h"
#include "cg/io/ImageWriter.h"
#include "cg/math/MathUtils.h"
#include "cg/scene/DirectionalLight.h"
#include "cg/scene/PointLight.h"
#include "cg/scene/SpotLight.h"
#include "cg/transform/Transform.h"

namespace cg {

namespace {

// ==============================================================================
// Primitivas técnicas autocontidas no 1º octante para calibração do motor
// (permitem renderizar e testar 100% da iluminação, sombras, materiais, texturas
// e validação do 1º octante em paralelo com o desenvolvimento do Membro A).
// ==============================================================================

// Esfera posicionada diretamente em coordenadas positivas com mapeamento UV esférico
class CalibrationSphere final : public Object3D {
public:
    CalibrationSphere(uint32_t id,
                      std::string name,
                      const Point3& center,
                      double radius,
                      std::shared_ptr<const Material> material)
        : Object3D(id, std::move(name), std::move(material)),
          m_center(center),
          m_radius(radius) {}

    bool intersectLocal(const Ray& localRay,
                        double tMin,
                        double tMax,
                        HitRecord& localRec) const override {
        const Vec3   oc           = localRay.origin - m_center;
        const double a            = dot(localRay.direction, localRay.direction);
        const double halfB        = dot(oc, localRay.direction);
        const double c            = dot(oc, oc) - m_radius * m_radius;
        const double discriminant = halfB * halfB - a * c;
        if (discriminant < 0.0 || std::abs(a) <= 1e-15) {
            return false;
        }

        const double sqrtD = std::sqrt(discriminant);
        double       root  = (-halfB - sqrtD) / a;
        if (root < tMin || root > tMax) {
            root = (-halfB + sqrtD) / a;
            if (root < tMin || root > tMax) {
                return false;
            }
        }

        const Point3 hitPt   = localRay.at(root);
        const Vec3   outward = (hitPt - m_center) / m_radius;

        // Mapeamento UV esférico padrão sem costura (Armadilha #5 do PLANO.md)
        const double phi   = std::atan2(-outward.z, outward.x) + PI; // [0, 2*PI]
        const double theta = std::acos(clamp(-outward.y, -1.0, 1.0)); // [0, PI]

        localRec.t      = root;
        localRec.point  = hitPt;
        localRec.normal = outward;
        localRec.u      = phi / (2.0 * PI);
        localRec.v      = theta / PI;
        return true;
    }

    AABB localBounds() const override {
        const Vec3 rVec(m_radius, m_radius, m_radius);
        return AABB(m_center - rVec, m_center + rVec);
    }

    const char* typeName() const override { return "Sphere"; }

private:
    Point3 m_center;
    double m_radius{1.0};
};

// Caixa finita alinhada aos eixos (usada como piso finito e paredes da caixa de calibração no 1º octante)
class CalibrationBox final : public Object3D {
public:
    CalibrationBox(uint32_t id,
                   std::string name,
                   const Point3& minCorner,
                   const Point3& maxCorner,
                   std::shared_ptr<const Material> material,
                   double uvRepeat = 1.0)
        : Object3D(id, std::move(name), std::move(material)),
          m_bounds(minCorner, maxCorner),
          m_uvRepeat(uvRepeat) {}

    bool intersectLocal(const Ray& localRay,
                        double tMin,
                        double tMax,
                        HitRecord& localRec) const override {
        double t0       = tMin;
        double t1       = tMax;
        int    hitAxis  = -1;
        double hitSign  = 0.0;

        for (int axis = 0; axis < 3; ++axis) {
            const double orig = localRay.origin[static_cast<std::size_t>(axis)];
            const double dir  = localRay.direction[static_cast<std::size_t>(axis)];
            const double bMin = m_bounds.min[static_cast<std::size_t>(axis)];
            const double bMax = m_bounds.max[static_cast<std::size_t>(axis)];

            if (std::abs(dir) < 1e-12) {
                if (orig < bMin || orig > bMax) {
                    return false;
                }
                continue;
            }

            const double invD   = 1.0 / dir;
            double       tNear  = (bMin - orig) * invD;
            double       tFar   = (bMax - orig) * invD;
            double       nSign  = -1.0;
            if (invD < 0.0) {
                std::swap(tNear, tFar);
                nSign = 1.0;
            }

            if (tNear > t0) {
                t0      = tNear;
                hitAxis = axis;
                hitSign = nSign;
            }
            if (tFar < t1) {
                t1 = tFar;
            }
            if (t1 < t0) {
                return false;
            }
        }

        if (hitAxis < 0 || t0 < tMin || t0 > tMax) {
            return false;
        }

        const Point3 p = localRay.at(t0);
        Vec3         n(0.0, 0.0, 0.0);
        n[static_cast<std::size_t>(hitAxis)] = hitSign;

        const double dx = std::max(EPSILON, m_bounds.max.x - m_bounds.min.x);
        const double dy = std::max(EPSILON, m_bounds.max.y - m_bounds.min.y);
        const double dz = std::max(EPSILON, m_bounds.max.z - m_bounds.min.z);

        double u = 0.0;
        double v = 0.0;
        if (hitAxis == 1) { // Topo / base (XZ)
            u = ((p.x - m_bounds.min.x) / dx) * m_uvRepeat;
            v = ((m_bounds.max.z - p.z) / dz) * m_uvRepeat;
        } else if (hitAxis == 2) { // Frente / fundo (XY)
            u = ((p.x - m_bounds.min.x) / dx) * m_uvRepeat;
            v = ((p.y - m_bounds.min.y) / dy) * m_uvRepeat;
        } else { // Laterais (ZY)
            u = ((m_bounds.max.z - p.z) / dz) * m_uvRepeat;
            v = ((p.y - m_bounds.min.y) / dy) * m_uvRepeat;
        }

        localRec.t      = t0;
        localRec.point  = p;
        localRec.normal = n;
        localRec.u      = u;
        localRec.v      = v;
        return true;
    }

    AABB localBounds() const override { return m_bounds; }

    const char* typeName() const override { return "BoundedBox"; }

private:
    AABB   m_bounds;
    double m_uvRepeat{1.0};
};

// Garante que o arquivo de textura UV de calibração exista em assets/textures/test_grid.ppm
std::string ensureCalibrationTextureAsset() {
    const std::string relPath = "textures/test_grid.ppm";
    const std::string resolved = ImageTexture::resolveAssetPath(relPath);
    if (std::filesystem::exists(resolved)) {
        return resolved;
    }

#ifdef CG_ASSETS_DIR
    const std::filesystem::path target = std::filesystem::path(CG_ASSETS_DIR) / relPath;
#else
    const std::filesystem::path target = std::filesystem::path("assets") / relPath;
#endif
    const ImageBuffer grid = ImageTexture::generateUVCalibrationGrid(256, 256, 8);
    ImageWriter::savePPM(target.string(), grid, true);
    return target.string();
}

} // namespace

// ==============================================================================
// MaterialLibrary — 5 Materiais Distintos (Requisito 1.3.2 >= 4 materiais)
// ==============================================================================

std::shared_ptr<Material> MaterialLibrary::makeMatteTerracotta(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.18, 0.08, 0.05);
    mat->kd        = Color(0.82, 0.36, 0.22);
    mat->ks        = Color(0.00, 0.00, 0.00); // Puramente difuso (sem brilho especular)
    mat->shininess = 1.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeGlossyRedPlastic(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.15, 0.02, 0.02);
    mat->kd        = Color(0.80, 0.10, 0.10);
    mat->ks        = Color(1.00, 1.00, 1.00); // Dielétrico/plástico: reflexo especular branco!
    mat->shininess = 64.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makePolishedGold(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.25, 0.20, 0.07);
    mat->kd        = Color(0.75, 0.61, 0.23);
    mat->ks        = Color(0.85, 0.72, 0.40); // Condutor/metal: reflexo especular colorido (dourado)!
    mat->shininess = 110.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeEmeraldCeramic(std::string name) {
    auto mat       = std::make_shared<Material>();
    mat->name      = std::move(name);
    mat->ka        = Color(0.03, 0.14, 0.06);
    mat->kd        = Color(0.12, 0.68, 0.30);
    mat->ks        = Color(0.75, 0.80, 0.75);
    mat->shininess = 32.0;
    return mat;
}

std::shared_ptr<Material> MaterialLibrary::makeTexturedMaterial(std::shared_ptr<const Texture> texture,
                                                                std::string name,
                                                                const Color& ks,
                                                                double shininess) {
    auto mat            = std::make_shared<Material>();
    mat->name           = std::move(name);
    mat->ka             = Color(0.25, 0.25, 0.25); // Escala física consistente (~25%) modulada por kd da textura
    mat->kd             = Color(1.00, 1.00, 1.00);
    mat->ks             = ks;
    mat->shininess      = shininess;
    mat->diffuseTexture = std::move(texture);
    return mat;
}

// ==============================================================================
// TestScenes — Cenas Técnicas de Calibração no 1º Octante (x, y, z > 0)
// ==============================================================================

Scene TestScenes::buildPrimitivesAndTexture(Camera* outDefaultCamera) {
    Scene scene;
    scene.setAmbientLight(Color(0.14, 0.14, 0.16));
    scene.setBackgroundColor(Color(0.04, 0.06, 0.11));

    // Garante asset de textura UV no disco e carrega via ImageTexture (item 1.3.3)
    const std::string texPath = ensureCalibrationTextureAsset();
    const auto uvImageTex     = std::make_shared<ImageTexture>(texPath, true);
    const auto floorChecker   = std::make_shared<CheckerTexture>(
        Color(0.86, 0.86, 0.88),
        Color(0.24, 0.27, 0.34),
        10.0,
        10.0,
        false
    );

    // 5+ materiais distintos (superando o mínimo obrigatório de 4 materiais do item 1.3.2)
    const auto floorMat   = MaterialLibrary::makeTexturedMaterial(floorChecker, "Floor_Checker", Color(0.15, 0.15, 0.15), 16.0);
    const auto plasticMat = MaterialLibrary::makeGlossyRedPlastic();
    const auto goldMat    = MaterialLibrary::makePolishedGold();
    const auto emeraldMat = MaterialLibrary::makeEmeraldCeramic();
    const auto matteMat   = MaterialLibrary::makeMatteTerracotta();
    const auto globeMat   = MaterialLibrary::makeTexturedMaterial(uvImageTex, "Globe_UV_Grid", Color(0.45, 0.45, 0.45), 48.0);

    // Todos os 4 tipos obrigatórios (Esfera, Cilindro, Cone e Malha .obj) estritamente em [1.0, 11.0]^3 (1º octante)
    scene.addObject(std::make_shared<CalibrationBox>(
        1, "Floor_Slab", Point3(1.0, 0.8, 1.0), Point3(11.0, 1.0, 11.0), floorMat, 1.0));

    scene.addObject(std::make_shared<Cylinder>(Cylinder::solid(
        2, "Cylinder_Red_Plastic", plasticMat, Transform::translate(3.2, 2.05, 5.6), 0.82, 2.10)));

    scene.addObject(std::make_shared<Sphere>(
        3, "Sphere_Gold_Metal", goldMat, Transform::translate(6.0, 2.25, 4.8), 1.25));

    scene.addObject(std::make_shared<Sphere>(
        4, "Sphere_UV_Textured", globeMat, Transform::translate(8.7, 2.0, 5.8), 1.0));

    scene.addObject(std::make_shared<Cone>(Cone::complete(
        5, "Cone_Emerald_Ceramic", emeraldMat, Transform::translate(4.4, 1.95, 7.8), 0.80, 1.90, true)));

    scene.addObject(std::make_shared<Mesh>(Mesh::loadOBJ(
        6, "Mesh_OBJ_Terracotta", matteMat, "models/test_mesh.obj", false,
        Transform::translate(7.4, 1.95, 7.8) * Transform::scale(0.85, 0.90, 0.85))));

    // Fontes luminosas obrigatórias: Ambiente (acima) + Pontual principal e luz de preenchimento suave
    scene.addLight(std::make_shared<PointLight>(
        Point3(9.5, 9.0, 10.0), Color(0.95, 0.93, 0.88), 1.0, 0.015, 0.001, "Main_Key_PointLight"));
    scene.addLight(std::make_shared<PointLight>(
        Point3(2.2, 6.5, 9.0), Color(0.28, 0.34, 0.48), 1.0, 0.02, 0.002, "Cool_Fill_PointLight"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(6.0, 4.4, 13.2), // Eye (1º octante)
            Point3(6.0, 2.0, 5.5),  // At
            Point3(6.0, 5.4, 13.2)  // Up point
        );
        outDefaultCamera->setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }

    return scene;
}

Scene TestScenes::buildCalibrationBox(Camera* outDefaultCamera) {
    Scene scene;
    scene.setAmbientLight(Color(0.08, 0.08, 0.10));
    scene.setBackgroundColor(Color(0.02, 0.03, 0.05));

    const auto wallChecker = std::make_shared<CheckerTexture>(
        Color(0.78, 0.79, 0.82),
        Color(0.32, 0.34, 0.38),
        12.0,
        12.0,
        false
    );
    const auto roomMat    = MaterialLibrary::makeTexturedMaterial(wallChecker, "Calibration_Grid_Wall", Color(0.1, 0.1, 0.1), 12.0);
    const auto goldMat    = MaterialLibrary::makePolishedGold();
    const auto emeraldMat = MaterialLibrary::makeEmeraldCeramic();
    const auto plasticMat = MaterialLibrary::makeGlossyRedPlastic();

    // Piso e duas paredes ortogonais no 1º octante formando um canto de estúdio [1, 11]
    scene.addObject(std::make_shared<CalibrationBox>(
        10, "Studio_Floor", Point3(1.0, 0.8, 1.0), Point3(11.0, 1.0, 11.0), roomMat));
    scene.addObject(std::make_shared<CalibrationBox>(
        11, "Studio_BackWall", Point3(1.0, 1.0, 1.0), Point3(11.0, 8.0, 1.2), roomMat));
    scene.addObject(std::make_shared<CalibrationBox>(
        12, "Studio_LeftWall", Point3(1.0, 1.0, 1.2), Point3(1.2, 8.0, 11.0), roomMat));

    // Objetos de teste recebendo SpotLight, DirectionalLight e PointLight simultaneamente
    scene.addObject(std::make_shared<CalibrationSphere>(
        13, "Center_Gold_Sphere", Point3(6.0, 2.2, 5.5), 1.2, goldMat));
    scene.addObject(std::make_shared<CalibrationBox>(
        14, "Left_Emerald_Block", Point3(2.8, 1.0, 4.2), Point3(4.2, 3.2, 5.6), emeraldMat));
    scene.addObject(std::make_shared<CalibrationSphere>(
        15, "Right_Red_Sphere", Point3(8.4, 1.9, 6.2), 0.9, plasticMat));

    // 1.5.2 Bônus (+1.0): SpotLight focada na esfera dourada central (facho cônico nítido no piso!)
    auto spot = std::make_shared<SpotLight>(
        SpotLight::fromDegrees(
            Point3(6.0, 7.8, 6.5),
            Point3(6.0, 1.5, 5.5) - Point3(6.0, 7.8, 6.5),
            Color(1.00, 0.92, 0.72),
            26.0, // outer angle (graus)
            17.0, // inner angle (penumbra suave entre 17° e 26°)
            1.0,
            0.01,
            0.001,
            "Overhead_Warm_SpotLight"
        )
    );
    scene.addLight(spot);

    // 1.5.3 Bônus (+0.5): DirectionalLight simulando luz solar oblíqua suave
    scene.addLight(std::make_shared<DirectionalLight>(
        Vec3(-1.0, -1.6, -0.9), Color(0.32, 0.36, 0.45), "Sky_DirectionalLight"));

    // 1.5.1 Obrigatório: PointLight lateral
    scene.addLight(std::make_shared<PointLight>(
        Point3(9.8, 5.2, 9.2), Color(0.40, 0.40, 0.45), 1.0, 0.03, 0.003, "Side_PointLight"));

    if (outDefaultCamera != nullptr) {
        outDefaultCamera->setLookAt(
            Point3(11.8, 5.8, 13.0),
            Point3(5.2, 2.4, 4.8),
            Point3(11.8, 6.8, 13.0)
        );
        outDefaultCamera->setWindow(1.2, -1.2, 1.2, -0.9, 0.9);
        outDefaultCamera->setProjection(ProjectionType::Perspective);
    }

    return scene;
}

} // namespace cg
