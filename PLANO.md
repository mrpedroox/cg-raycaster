# Plano de Arquitetura — Ray Caster em C++17 (Trabalho Final de Computação Gráfica)

> **Resumo do Stack & Decisões Arquiteturais**
> - **Linguagem & Build:** C++17, CMake 3.16+ (compilação limpa com `-Wall -Wextra`), paralelização CPU via **OpenMP** (`OpenMP::OpenMP_CXX`) e caminhos de assets independentes do diretório de execução (`CG_ASSETS_DIR`).
> - **Precisão Numérica & Rigor Algébrico:** `double` (64 bits) em toda a geometria; tipos distintos em tempo de compilação para `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB).
> - **Desacoplamento de Frontends:** Biblioteca central **`cg_core`** (zero dependência de janelas/GPU) consumida por dois executáveis independentes:
>   - `raycaster_cli` (obrigatório, *headless*, gera todos os renders do checklist e executa `pick` via terminal).
>   - `raycaster_gui` (bônus opcional via `-DCG_BUILD_GUI=ON`, usando **GLFW + OpenGL3 + Dear ImGui** via `FetchContent`, exibindo o framebuffer em `ImGui::Image` para `Pick` exato sob redimensionamento).
> - **Entrada/Saída de Imagens e Malhas:** Escrita nativa **PPM** (zero dependências) + **PNG** via `stb_image_write.h` (*single-header*); leitura de texturas via `stb_image.h` (ou PPM nativo); parser enxuto próprio para Wavefront **`.obj`**.
> - **Saída Mínima:** $\ge 500 \times 500$ px (padrão `800x600` nos renders de validação e `1000x800` com SSAA $2\times 2$ na entrega final).

---

## 1. Cenário Temático (Em Aberto / TBD) e Validação Técnica no 1º Octante

> **Status do Cenário:** **Em aberto / TBD (ainda não definido pela equipe).**  
> **Decisão Arquitetural (*Engine-First*):** o motor `cg_core` é **100% agnóstico de cenário** — nenhuma classe de geometria, transformação, iluminação, câmera, renderização ou *picking* depende do tema final. Todo o ray caster será desenvolvido e validado sobre **cenas técnicas genéricas de calibração (`TestScenes`)**, deixando a escolha e montagem do cenário temático (`FinalScene`) plugável na etapa final (`M5`).

### 1.1. O que o Motor Garante Independentemente do Tema (Item 1.2 — 1º Octante)
O checklist exige que **todos os vértices e pontos de superfície de todos os objetos** no espaço do mundo satisfaçam estritamente:

$$x > 0, \qquad y > 0, \qquad z > 0$$

Para evitar coordenadas $0.0$ ou negativas por erro de ponto flutuante ($-10^{-16}$), qualquer cena montada no motor (seja técnica ou a cena final) deve adotar margem positiva segura (ex.: todos os objetos em $[1.0,\; \infty)^3$), verificada automaticamente em runtime por **`Scene::validateFirstOctant()`**.

### 1.2. Cenas Técnicas de Calibração do Ray Caster (`scene/TestScenes.h/.cpp`)
Para desenvolver e provar 100% dos requisitos do motor antes de bater o martelo no tema, a equipe usará 3 cenas técnicas padronizadas no 1º octante:

| Cena Técnica (`TestScenes`) | Composição Genérica no 1º Octante | Itens do Checklist Validados |
| :--- | :--- | :--- |
| **`buildPrimitivesAndTexture()`** | Piso plano em $y = 1.0$ + 1 `Sphere`, 1 `Cylinder` (com tampas), 1 `Cone` (com tampa) e 1 `Mesh` (`test_mesh.obj`), com 4 materiais distintos (fosco, plástico, metal, texturizado `test_grid.png`). | `1.2`, `1.3.1`, `1.3.2`, `1.3.3`, `4` (Sombra), `5.1` (Pick), `6` ($\ge 500\times 500$). |
| **`buildTransformsLab()`** | Objetos de referência exercitando `translate`, `rotateX/Y/Z`, `rotateArbitraryAxis` (`Quaternion`), `scale` não-uniforme, `shear` e `mirror` em plano arbitrário dentro de $[1, 12]^3$. | `1.4.1`, `1.4.2`, `1.4.3`, `1.4.4` (+0.5), `1.4.5` (+0.5). |
| **`buildCalibrationBox()`** | Caixa/grade ortogonal alinhada aos eixos $(X_w, Y_w, Z_w)$ equipada com `AmbientLight`, `PointLight`, `SpotLight` e `DirectionalLight`. | `1.5.1`–`1.5.4`, `2.1`–`2.2`, `3.1`–`3.3` (Zoom, 1/2/3+ pontos de fuga, Ortográfica, Oblíqua). |

### 1.3. Opções de Tema em Dúvida (Referência Futura para `M5`)
Apenas como banco de ideias para quando o grupo decidir o tema na reta final (implementado em `scene/FinalScene.h/.cpp`, ou substituído por qualquer outro tema escolhido pela equipe):

| Opção (TBD) | Ideia de Tema | Como encaixa as 4 primitivas | Pontos fortes para o checklist |
| :--- | :--- | :--- | :--- |
| **Opção A** | **Estúdio / Mesa de Trabalho** | Sala/mesa/livros + `.obj` (Malha), pés/caneca/haste (Cilindro), cúpula de luminária/lápis (Cone), globo texturizado/peso de papel (Esfera). | Arestas ortogonais nítidas para 1/2/3 pontos de fuga; luminária justifica `SpotLight`. |
| **Opção B** | **Tabuleiro de Xadrez em Mesa de Canto** | Mesa/tabuleiro + Cavalo `.obj` (Malha), bases (Cilindro), corpos (Cone), topos (Esfera). | `mirror` duplica peças simetricamente; grade do tabuleiro evidencia pontos de fuga. |
| **Opção C** | **Diorama Costeiro (Farol ao Entardecer)** | Píer/casa/barco `.obj` (Malha), torre listrada (Cilindro), telhado (Cone), cúpula/boias (Esfera). | Forte apelo visual para criatividade (+1.0) e feixe `SpotLight`. |

---

## 2. Arquitetura de Módulos e Estrutura de Pastas

### 2.1. Princípios Arquiteturais
- **Grafo Acíclico de Dependências (Camadas):**

```mermaid
flowchart BT
    MATH["math (Vec2, Vec3, Mat4, Quaternion, AABB)"]
    TRANS["transform (Transform)"]
    GEOM["geometry (Ray, HitRecord, Object3D, Primitivas)"]
    SCENE["scene (Material, Texture, Lights, Scene, TestScenes)"]
    CAM["camera (Camera, CameraPresets)"]
    RENDER["render (ImageBuffer, PhongShader, Renderer)"]
    PICK["picking (Picker)"]
    IO["io (ObjLoader, ImageTexture, ImageWriter)"]
    UI["ui (GuiApp - opcional)"]
    APPS["apps (main_cli, main_gui)"]

    MATH --> TRANS
    TRANS --> GEOM
    GEOM --> SCENE
    MATH --> CAM
    SCENE --> RENDER
    CAM --> RENDER
    SCENE --> PICK
    CAM --> PICK
    GEOM --> IO
    SCENE --> IO
    RENDER --> IO
    RENDER --> UI
    PICK --> UI
    RENDER --> APPS
    PICK --> APPS
    IO --> APPS
    UI --> APPS
```

- **Sem dependências circulares:** `geometry/HitRecord.h` e `geometry/Object3D.h` usam *forward declaration* de `struct Material;` — portanto `geometry` não depende da implementação de `scene`.
- **Primitivas Canônicas + Transformação Inversa do Raio:** Esfera (centro na origem, raio $R$), Cilindro e Cone (base no plano $y = 0$, eixo $+Y$, raio $R$, altura $H$) são definidos no espaço local e posicionados por `Transform` ($M$, $M^{-1}$, $(M^{-1})^T$), além de construtores auxiliares convenientes para coordenadas diretas. Assim, **todas** as primitivas ganham automaticamente escala não-uniforme, cisalhamento e espelhamento.

### 2.2. Árvore de Diretórios do Repositório

```text
cg-raycaster/
├── CMakeLists.txt
├── PLANO.md
├── external/
│   └── stb/
│       ├── stb_image.h
│       └── stb_image_write.h
├── assets/
│   ├── models/
│   │   └── test_mesh.obj   (malha de calibração; modelos do cenário final entram em M5)
│   └── textures/
│       └── test_grid.png   (textura de calibração UV; texturas finais entram em M5)
├── include/cg/
│   ├── math/       (MathUtils.h, Vec2.h, Vec3.h, Mat4.h, Quaternion.h, AABB.h)
│   ├── transform/  (Transform.h)
│   ├── geometry/   (Ray.h, HitRecord.h, Object3D.h, CompositeObject.h, Sphere.h, Cylinder.h, Cone.h, BoundedPlane.h, Triangle.h, Mesh.h, MeshBuilder.h)
│   ├── scene/      (Texture.h, Material.h, Light.h, PointLight.h, SpotLight.h, DirectionalLight.h, Scene.h, TestScenes.h, FinalScene.h)
│   ├── camera/     (Camera.h, CameraPresets.h)
│   ├── render/     (ImageBuffer.h, PhongShader.h, Renderer.h)
│   ├── picking/    (Picker.h)
│   ├── io/         (ObjLoader.h, ImageTexture.h, ImageWriter.h)
│   └── ui/         (GuiApp.h)
├── src/
│   ├── math/       (Mat4.cpp, Quaternion.cpp)
│   ├── transform/  (Transform.cpp)
│   ├── geometry/   (Object3D.cpp, CompositeObject.cpp, Sphere.cpp, Cylinder.cpp, Cone.cpp, BoundedPlane.cpp, Triangle.cpp, Mesh.cpp, MeshBuilder.cpp)
│   ├── scene/      (Texture.cpp, PointLight.cpp, SpotLight.cpp, DirectionalLight.cpp, Scene.cpp, TestScenes.cpp, FinalScene.cpp)
│   ├── camera/     (Camera.cpp, CameraPresets.cpp)
│   ├── render/     (ImageBuffer.cpp, PhongShader.cpp, Renderer.cpp)
│   ├── picking/    (Picker.cpp)
│   ├── io/         (ObjLoader.cpp, ImageTexture.cpp, ImageWriter.cpp)
│   └── ui/         (GuiApp.cpp)
├── apps/
│   ├── main_cli.cpp
│   └── main_gui.cpp
├── tests/
│   ├── test_math_transform.cpp
│   ├── test_intersections.cpp
│   └── test_octant_validation.cpp
└── output/         (ignorado no .gitignore; recebe os PNG/PPM gerados)
```

### 2.3. Catálogo de Módulos, Arquivos e Responsabilidades

| Módulo | Arquivos (`.h` / `.cpp`) | Classes / Structs | Responsabilidade Principal |
| :--- | :--- | :--- | :--- |
| **`math`** | `MathUtils.h`, `Vec2.h`, `Vec3.h`, `Mat4.h/.cpp`, `Quaternion.h/.cpp`, `AABB.h` | `Vec2`, `Vec3`, `Point3`, `Color`, `Mat4`, `Quaternion`, `AABB` | Tipos separados (`Point3` $w=1$, `Vec3` $w=0$, `Color` RGB), álgebra 3D/4D, inversa analítica $4\times 4$, quatérnios unitários para rotação em eixo arbitrário e `AABB`. |
| **`transform`** | `Transform.h/.cpp` | `Transform` | Fábrica e composição de matrizes $M$, $M^{-1}$ e $(M^{-1})^T$: translação, rotação X/Y/Z, eixo arbitrário (`Quaternion`), escala, cisalhamento e espelho em plano arbitrário. |
| **`geometry`** | `Ray.h`, `HitRecord.h`, `Object3D.*`, `CompositeObject.*`, `Sphere.*`, `Cylinder.*`, `Cone.*`, `BoundedPlane.*`, `Triangle.*`, `Mesh.*`, `MeshBuilder.*` | `Ray`, `HitRecord`, `Object3D`, `CompositeObject`, `Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder` | Contrato de interseção, padrão Composite (`CompositeObject` com `AABB`), primitivas canônicas com recortes úteis (`Sphere` completa/semiesfera — elipsoide via `Transform::scale`; `Cylinder` maciço/oco com tampas/anéis; `Cone` completo/tronco com tampas; `BoundedPlane` retangular/disco finito), Möller–Trumbore e UV. |
| **`scene`** | `Texture.*`, `Material.h`, `Light.h`, `PointLight.*`, `SpotLight.*`, `DirectionalLight.*`, `Scene.*`, `TestScenes.*`, `FinalScene.*` | `Texture`, `SolidColorTexture`, `CheckerTexture`, `Material`, `Light`, `PointLight`, `SpotLight`, `DirectionalLight`, `Scene`, `TestScenes`, `FinalScene` | Materiais de Phong, interface polimórfica de luzes (`sampleLi`), interseção/oclusão (`occluded`), validação do 1º octante, cenas técnicas de teste (`TestScenes`) e *slot* plugável (`FinalScene`, TBD) para o cenário final. |
| **`camera`** | `Camera.*`, `CameraPresets.*` | `Camera`, `ProjectionType`, `CameraPresets` | Base ortonormal $(\mathbf{i}_c, \mathbf{j}_c, \mathbf{k}_c)$ via `Eye`, `At`, `Up point`, distância focal $d$, janela `xmin..ymax`, zoom, navegação 6-DOF (`moveLocal`, `pitch/yaw/roll`), projeções Perspectiva / Ortográfica / Oblíqua e presets de 1, 2 e 3+ pontos de fuga. |
| **`render`** | `ImageBuffer.*`, `PhongShader.*`, `Renderer.*` | `ImageBuffer`, `PhongShader`, `Renderer`, `RenderConfig` | Loop de ray casting ($\ge 500\times 500$) paralelizado com **OpenMP**, modelo de Phong com shadow rays e bias, e SSAA $2\times 2$. |
| **`picking`** | `Picker.*` | `Picker`, `PickResult` | Lança raio pelo pixel `(px, py)` usando `Camera::generateRay`, identifica `rootObject` (grupo `CompositeObject`) e `object` (primitiva folha), material, normal e ponto $(x, y, z)$ no mundo. |
| **`io`** | `ObjLoader.*`, `ImageTexture.*`, `ImageWriter.*` | `ObjLoader`, `ImageTexture`, `ImageWriter` | Carregamento de `.obj` (vértices, UV, normais, triangulação *fan*), texturas de imagem (PNG/JPG/PPM via `CG_ASSETS_DIR`) e exportação de framebuffer para PPM e PNG. |
| **`ui`** | `GuiApp.*` | `GuiApp` | Janela interativa opcional (**GLFW + OpenGL3 + Dear ImGui**): viewport `ImGui::Image`, clique acionando `Picker` com painel inspetor, navegação 6-DOF (`WASD/QE` + setas), controles de câmera, projeções, luzes e transformações. |
| **`apps`** | `main_cli.cpp`, `main_gui.cpp` | — | Executável CLI (gera todos os renders oficiais + pick no console) e executável GUI. |

---

## 3. Interfaces entre Módulos — O "Contrato" (Esqueletos `.h`)

Estes headers são **congelados no Dia 1 (Marco M0)** para que os 3 integrantes trabalhem em paralelo sem conflitos de assinatura. Apenas esqueletos `.h` são definidos nesta etapa.

### 3.1. `include/cg/math/Vec3.h` (Separação Algébrica: `Vec3`, `Point3` e `Color`)

```cpp
#pragma once

#include <cmath>
#include <cstddef>

namespace cg {

// Vetor 3D (coordenada homogênea implícita w = 0)
struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    double operator[](std::size_t idx) const;
    double& operator[](std::size_t idx);

    Vec3 operator-() const;
    Vec3 operator+(const Vec3& rhs) const;
    Vec3 operator-(const Vec3& rhs) const;
    Vec3 operator*(double scalar) const;
    Vec3 operator/(double scalar) const;

    Vec3& operator+=(const Vec3& rhs);
    Vec3& operator-=(const Vec3& rhs);
    Vec3& operator*=(double scalar);

    double lengthSquared() const;
    double length() const;
    Vec3 normalized() const; // Protegido contra norma zero
};

// Ponto 3D (coordenada homogênea implícita w = 1)
// Decisão anti-bug: Point3 + Point3 é proibido em tempo de compilação!
struct Point3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Point3() = default;
    constexpr Point3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    double operator[](std::size_t idx) const;
    double& operator[](std::size_t idx);

    Point3 operator+(const Vec3& displacement) const;   // Ponto + Vetor = Ponto
    Point3 operator-(const Vec3& displacement) const;   // Ponto - Vetor = Ponto
    Vec3   operator-(const Point3& other) const;        // Ponto - Ponto = Vetor
};

// Cor RGB linear
struct Color {
    double r{0.0};
    double g{0.0};
    double b{0.0};

    constexpr Color() = default;
    constexpr Color(double r_, double g_, double b_) : r(r_), g(g_), b(b_) {}

    Color operator+(const Color& rhs) const;
    Color operator*(double scalar) const;
    Color& operator+=(const Color& rhs);
};

Vec3   operator*(double scalar, const Vec3& v);
Color  operator*(double scalar, const Color& c);

// Funções nomeadas explícitas (sem sobrecarga ambígua de Vec3 * Vec3)
double dot(const Vec3& a, const Vec3& b);
Vec3   cross(const Vec3& a, const Vec3& b);
Vec3   reflect(const Vec3& incident, const Vec3& unitNormal);
Color  hadamard(const Color& a, const Color& b); // Multiplicação canal-a-canal (Kd * I_L)
Color  clampColor(const Color& c);               // Clamp em [0.0, 1.0]

} // namespace cg
```

### 3.2. `include/cg/geometry/Ray.h`

```cpp
#pragma once

#include "cg/math/Vec3.h"

namespace cg {

struct Ray {
    Point3 origin;
    Vec3   direction; // Pode ser NÃO-unitária no espaço local do objeto!

    Ray() = default;
    Ray(const Point3& o, const Vec3& d) : origin(o), direction(d) {}

    Point3 at(double t) const { return origin + direction * t; }
};

} // namespace cg
```

### 3.3. `include/cg/transform/Transform.h`

```cpp
#pragma once

#include "cg/geometry/Ray.h"
#include "cg/math/Mat4.h"
#include "cg/math/Vec3.h"

namespace cg {

class Transform {
public:
    Transform(); // Identidade
    explicit Transform(const Mat4& matrix);
    Transform(const Mat4& matrix, const Mat4& inverse);

    // Obrigatórias (1.4.1 - 1.4.3)
    static Transform identity();
    static Transform translate(double dx, double dy, double dz);
    static Transform rotateX(double radians);
    static Transform rotateY(double radians);
    static Transform rotateZ(double radians);

    // 1.4.2 Rotação em torno de eixo arbitrário (ponto P0 + direção) via Quaternion:
    // M = T(P0) * R_quat(axisDir, radians) * T(-P0)
    static Transform rotateArbitraryAxis(const Point3& axisOrigin,
                                         const Vec3& axisDir,
                                         double radians);

    static Transform scale(double sx, double sy, double sz);
    static Transform scaleAround(const Point3& pivot, double sx, double sy, double sz);

    // Bônus (1.4.4 e 1.4.5)
    static Transform shear(double shXY, double shXZ,
                           double shYX, double shYZ,
                           double shZX, double shZY,
                           const Point3& pivot = {0.0, 0.0, 0.0});

    // Reflexão de Householder afim em relação a plano arbitrário (planePoint, planeNormal)
    static Transform mirror(const Point3& planePoint, const Vec3& planeNormal);

    // Composição: (A * B) aplica B primeiro e depois A
    Transform operator*(const Transform& rhs) const;

    Point3 transformPoint(const Point3& p) const;          // M * (p, 1)
    Vec3   transformVector(const Vec3& v) const;           // M * (v, 0)
    Vec3   transformNormal(const Vec3& localNormal) const; // normalize((M^-1)^T * (n, 0))

    // ATENÇÃO: NÃO normaliza direction no espaço local, preservando t_local == t_world!
    Ray inverseTransformRay(const Ray& worldRay) const;

    const Mat4& matrix() const { return m_matrix; }
    const Mat4& inverse() const { return m_inverse; }
    bool flipsHandedness() const { return m_flipsHandedness; } // det(M) < 0 (espelho)

private:
    Mat4 m_matrix;
    Mat4 m_inverse;
    Mat4 m_invTranspose;
    bool m_flipsHandedness{false};
};

} // namespace cg
```

### 3.4. `include/cg/geometry/HitRecord.h`

```cpp
#pragma once

#include "cg/geometry/Ray.h"
#include "cg/math/Vec3.h"

namespace cg {

class Object3D;
struct Material;

struct HitRecord {
    double          t{0.0};
    Point3          point;               // Ponto de interseção em coordenadas do MUNDO
    Vec3            normal;              // Normal unitária no MUNDO voltada contra o raio
    Vec3            viewDir;             // Direção unitária V = -normalize(worldRay.direction)
    double          u{0.0};              // Coordenada de textura U em [0, 1]
    double          v{0.0};              // Coordenada de textura V em [0, 1]
    bool            frontFace{true};
    const Object3D* object{nullptr};     // Primitiva folha atingida (ex.: Cylinder)
    const Object3D* rootObject{nullptr}; // Objeto raiz semântico (ex.: CompositeObject "Bench_01")
    const Material* material{nullptr};

    // Garante normal contra o raio incidente e preenche viewDir (evita bug de especular zerado)
    void setFaceNormal(const Ray& worldRay, const Vec3& outwardWorldNormal) {
        viewDir   = (-worldRay.direction).normalized();
        frontFace = dot(worldRay.direction, outwardWorldNormal) < 0.0;
        normal    = frontFace ? outwardWorldNormal : -outwardWorldNormal;
    }
};

} // namespace cg
```

### 3.5. `include/cg/scene/Texture.h` e `include/cg/scene/Material.h`

```cpp
// include/cg/scene/Texture.h
#pragma once

#include "cg/math/Vec3.h"

namespace cg {

class Texture {
public:
    virtual ~Texture() = default;
    virtual Color sample(double u, double v, const Point3& worldPoint) const = 0;
};

} // namespace cg
```

```cpp
// include/cg/scene/Material.h
#pragma once

#include <memory>
#include <string>
#include "cg/math/Vec3.h"
#include "cg/scene/Texture.h"

namespace cg {

struct Material {
    std::string                    name{"default"};
    Color                          ka{0.1, 0.1, 0.1}; // Reflexão ambiente
    Color                          kd{0.7, 0.7, 0.7}; // Reflexão difusa
    Color                          ks{0.2, 0.2, 0.2}; // Reflexão especular
    double                         shininess{16.0};   // Expoente m de Phong
    std::shared_ptr<const Texture> diffuseTexture;    // Opcional (1.3.3)

    Color evaluateKd(double u, double v, const Point3& p) const {
        return diffuseTexture ? diffuseTexture->sample(u, v, p) : kd;
    }
};

} // namespace cg
```

### 3.6. `include/cg/geometry/Object3D.h` e `CompositeObject.h`

```cpp
// include/cg/geometry/Object3D.h
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include "cg/geometry/HitRecord.h"
#include "cg/geometry/Ray.h"
#include "cg/math/AABB.h"
#include "cg/transform/Transform.h"

namespace cg {

struct Material;

class Object3D {
public:
    Object3D(uint32_t id,
             std::string name,
             std::shared_ptr<const Material> material,
             Transform transform = Transform::identity());
    virtual ~Object3D() = default;

    // Template Method: transforma worldRay -> localRay (sem normalizar d),
    // chama intersectLocal e reconverte ponto (M) e normal ((M^-1)^T) para o mundo.
    bool intersect(const Ray& worldRay, double tMin, double tMax, HitRecord& rec) const;

    // Subclasses implementam apenas no espaço canônico local
    virtual bool intersectLocal(const Ray& localRay,
                                double tMin,
                                double tMax,
                                HitRecord& localRec) const = 0;

    virtual AABB        localBounds() const = 0;
    virtual const char* typeName() const = 0;

    AABB worldBounds() const; // Transforma os 8 cantos da AABB local por M

    uint32_t                        id() const { return m_id; }
    const std::string&              name() const { return m_name; }
    const Transform&                transform() const { return m_transform; }
    void                            setTransform(const Transform& t) { m_transform = t; }
    std::shared_ptr<const Material> material() const { return m_material; }

protected:
    uint32_t                        m_id;
    std::string                     m_name;
    std::shared_ptr<const Material> m_material;
    Transform                       m_transform;
};

} // namespace cg
```

```cpp
// include/cg/geometry/CompositeObject.h (Padrão Composite hierárquico)
#pragma once

#include <memory>
#include <vector>
#include "cg/geometry/Object3D.h"

namespace cg {

class CompositeObject : public Object3D {
public:
    CompositeObject(uint32_t id,
                    std::string name,
                    Transform transform = Transform::identity());

    void addChild(std::shared_ptr<Object3D> child);
    const std::vector<std::shared_ptr<Object3D>>& children() const { return m_children; }

    // Testa AABB do grupo; itera filhos atualizando closestT e grava rec.rootObject = this
    bool        intersectLocal(const Ray& localRay, double tMin, double tMax, HitRecord& localRec) const override;
    AABB        localBounds() const override;
    const char* typeName() const override { return "CompositeObject"; }

private:
    std::vector<std::shared_ptr<Object3D>> m_children;
    AABB                                   m_cachedLocalBounds;
};

} // namespace cg
```

### 3.7. Contratos de Fronteira dos Demais Subsistemas (`Light`, `Camera`, `Scene`, `Renderer`, `Picker`)

```cpp
// include/cg/scene/Light.h
#pragma once
#include "cg/math/Vec3.h"

namespace cg {

struct LightSample {
    Vec3   directionToLight; // Vetor unitário L apontando do hitPoint para a luz
    Color  radiance;         // Intensidade já com atenuação / cutoff do Spot
    double distance{0.0};    // Finita para Point/Spot; +INF para Directional
};

class Light {
public:
    virtual ~Light() = default;
    virtual LightSample sampleLi(const Point3& hitPoint) const = 0;
    virtual const char* typeName() const = 0;
};

} // namespace cg
```

```cpp
// include/cg/camera/Camera.h
#pragma once
#include "cg/geometry/Ray.h"
#include "cg/math/Vec3.h"

namespace cg {

enum class ProjectionType { Perspective, Orthographic, Oblique };

class Camera {
public:
    // ATENÇÃO (Item 2.1.3): upPoint é um PONTO no mundo (v_up = upPoint - eye).
    void setLookAt(const Point3& eye, const Point3& at, const Point3& upPoint);
    void setLookAtWithUpVector(const Point3& eye, const Point3& at, const Vec3& upVector);

    // Itens 2.2.1 e 2.2.2
    void setWindow(double focalDistance, double xmin, double xmax, double ymin, double ymax);
    void setProjection(ProjectionType type);
    void setObliqueParams(double scaleL, double angleRad); // Cavalier: L=1.0; Cabinet: L=0.5

    // Itens 3.1.1.1 (factor < 1 -> zoom out) e 3.1.1.2 (factor > 1 -> zoom in)
    void zoom(double factor);

    // Navegação interativa 6-DOF (útil na apresentação ao vivo e na GUI)
    void moveLocal(double dRight, double dUp, double dForward);
    void pitch(double radians); // Rotação em torno do eixo local right
    void yaw(double radians);   // Rotação em torno do eixo local up
    void roll(double radians);  // Rotação em torno do eixo de visada

    // pixelX em [0, width], pixelY em [0, height] (origem no canto superior esquerdo)
    Ray generateRay(double pixelX, double pixelY, int imageWidth, int imageHeight) const;
};

} // namespace cg
```

```cpp
// include/cg/scene/Scene.h, render/Renderer.h e picking/Picker.h (assinaturas-chave)
namespace cg {

class Scene {
public:
    bool intersect(const Ray& ray, double tMin, double tMax, HitRecord& rec) const;
    bool occluded(const Ray& shadowRay, double tMin, double maxDist) const; // Early-exit
    bool validateFirstOctant(std::string* errorReport = nullptr) const;
};

struct RenderConfig {
    int  width{800};
    int  height{600};
    int  samplesPerAxis{1}; // 1 = rápido; 2 = SSAA 2x2 para entrega final
    bool enableShadows{true};
};

class Renderer {
public:
    ImageBuffer render(const Scene& scene, const Camera& camera, const RenderConfig& cfg) const;
};

struct PickResult {
    bool      hit{false};
    HitRecord record;
};

class Picker {
public:
    static PickResult pick(int pixelX, int pixelY, int imageWidth, int imageHeight,
                           const Camera& camera, const Scene& scene);
};

} // namespace cg
```

---

## 4. Divisão de Responsabilidades entre os 3 Integrantes

### 4.1. Alocação Balanceada por Membro

| Integrante | Pastas Exclusivas | Módulos e Entregas | Itens do Checklist Cobertos |
| :--- | :--- | :--- | :--- |
| **Membro A** <br> *(Matemática, Transformações & Geometria 3D)* | `math/`, `transform/`, `geometry/`, `io/ObjLoader.*`, `tests/test_math_*`, `tests/test_intersections.*` | `Vec2/Vec3/Point3/Color`, `Mat4` (inversa $4\times 4$), `Quaternion`, `AABB`, `Transform` (todas as 6 transformações), `Object3D`, `CompositeObject`, `Sphere` (completa/semiesfera), `Cylinder` (maciço/oco com tampas), `Cone` (completo/tronco com tampas), `BoundedPlane` (retângulo/disco), `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader`. | **Obrigatórios:** `1.2` (bounds), `1.3.1` (Esfera, Cilindro, Cone, Malha), `1.4.1`, `1.4.2` (X/Y/Z e Eixo Arbitrário via Quatérnios), `1.4.3`. <br> **Bônus:** `1.4.4` (+0.5), `1.4.5` (+0.5). |
| **Membro B** <br> *(Iluminação, Sombras, Materiais, Texturas & Render)* | `scene/`, `render/`, `io/ImageTexture.*`, `io/ImageWriter.*`, `tests/test_octant_*` | `Material`, `Texture` (`Checker` + `ImageTexture` via `CG_ASSETS_DIR`), `Light` (`Ambient`, `Point`, `Spot`, `Directional`), `Scene` (`intersect`, `occluded`, `validateFirstOctant`), `PhongShader`, `Renderer` (sombras, **OpenMP**, SSAA), `ImageBuffer`, `ImageWriter` (PPM/PNG), `TestScenes`. *(A montagem do cenário temático `FinalScene` — itens `1.1`/`7` — fica em aberto para decisão conjunta na etapa `M5`.)* | **Obrigatórios:** `1.2` (validador), `1.3.2`, `1.3.3`, `1.5.1`, `1.5.4`, `4` (Sombra), `6` ($\ge 500\times 500$). <br> **Bônus:** `1.5.2` (+1.0), `1.5.3` (+0.5). |
| **Membro C** <br> *(Câmera, Projeções, Picking, CLI & GUI)* | `camera/`, `picking/`, `ui/`, `apps/`, `CMakeLists.txt` | Setup CMake (OpenMP + `CG_ASSETS_DIR` + `FetchContent`), `Camera` (`Eye`, `At`, `Up point`, $d$, `xmin..ymax`, Zoom In/Out, navegação 6-DOF, Perspectiva, Ortográfica, Oblíqua), `CameraPresets` (1, 2 e 3+ pontos de fuga), `Picker` (`rootObject` + `object`), `main_cli.cpp` (bateria de renders + pick CLI), `GuiApp` (**GLFW + OpenGL3 + Dear ImGui**). | **Obrigatórios:** `2.1.1–2.1.3`, `2.2.1–2.2.2`, `3.1`, `3.1.1.1`, `3.1.1.2`, `5.1` (Pick). <br> **Bônus:** `3.1.2.1–3.1.2.3` (+1.5), `3.2` (+0.5), `3.3` (+0.5), `5.2` (+0.5~1.0). |

### 4.2. Paralelismo desde o Dia 1 (Zero Bloqueio)
1. **Primeiras 2 horas do Dia 1 (Reunião de Contrato — Marco M0):** os 3 integrantes aprovam e congelam os headers da Seção 3 (`Vec3.h` inline, `Ray.h`, `HitRecord.h`, `Transform.h`, `Material.h`, `Object3D.h`, `Light.h`, `Camera.h`) e o `CMakeLists.txt` base.
2. **A partir da hora 3 do Dia 1, trabalho 100% paralelo usando *mocks* leves:**
   - **Membro A** implementa `Mat4`, `Quaternion`, `Transform` e as 4 primitivas validando com testes unitários analíticos (`test_math_transform`, `test_intersections`) — não depende de `Camera` nem de `Renderer`.
   - **Membro B** usa uma `MockSphere` local de 15 linhas e raios gerados por uma câmera *stub* fixa para construir e validar `PhongShader`, sombras, `ImageTexture`, `SpotLight`, `DirectionalLight` e `ImageWriter`.
   - **Membro C** testa `Camera` (Perspectiva, Ortográfica, Oblíqua, Zoom, Pontos de Fuga) pintando a direção do raio em RGB ou intersectando uma `MockSphere`, e já sobe o esqueleto de `Picker`, `main_cli` e `GuiApp`.

### 4.3. Grafo de Dependências e Ordem de Entrega

```mermaid
flowchart LR
    M0["M0: Contrato + CMake (A+B+C)"]
    A1["A: Mat4 + Sphere + Transform basico"]
    B1["B: ImageWriter + Phong + Shadow + Point/Ambient"]
    C1["C: Camera Perspectiva + Zoom + CLI"]
    M1["M1: Integracao 1 (Esfera + Sombra + Zoom)"]

    A2["A: Cylinder + Cone + Mesh + ObjLoader + Quat"]
    B2["B: Materiais + ImageTexture + TestScenes"]
    C2["C: Picker CLI + Validacao"]
    M2["M2: Motor 100% Obrigatorio em TestScenes"]

    A3["A: Shear + Mirror"]
    B3["B: Spot + Directional + OpenMP/SSAA"]
    C3["C: 1/2/3 PF + Orto + Obliqua + GUI"]
    M4["M3/M4: Bonus do Motor + GUI"]
    M5["M5: Definir e Montar FinalScene (TBD)"]

    M0 --> A1 & B1 & C1
    A1 & B1 & C1 --> M1
    M1 --> A2 & B2 & C2
    A2 & B2 & C2 --> M2
    M2 --> A3 & B3 & C3
    A3 & B3 & C3 --> M4
    M4 --> M5
```

---

## 5. Plano em Etapas / Marcos (Do Esqueleto ao Render Final)

> **Estratégia *Engine-First*:** **100% do motor obrigatório do Ray Caster** fica pronto e provado em **`M2`** usando cenas técnicas genéricas (`TestScenes`), e **todos os bônus do motor + GUI** ficam prontos em **`M3`–`M4`** sem depender de nenhum tema. A definição e montagem do cenário temático (`FinalScene`) fica isolada no marco final **`M5`**.

| Etapa / Marco | Entregas por Membro | Critério de "Pronto" (Definition of Done) | Render de Teste Obrigatório |
| :--- | :--- | :--- | :--- |
| **Etapa 0 (`M0` — Dia 1)** <br> *Setup & Contrato* | **A:** `Vec3.h`, `Ray.h`, `HitRecord.h`, `Object3D.h` <br> **B:** `ImageBuffer`, `ImageWriter` (PPM/PNG) <br> **C:** `CMakeLists.txt`, `Camera` básica, `main_cli` | Projeto compila em Linux/Windows sem warnings (`-Wall -Wextra`); testes de `Vec3` passam. | `m0_camera_rays.ppm` (`500x500`): cada pixel pinta `(dir + 1) * 0.5` em RGB validando os eixos da câmera. |
| **Etapa 1 (`M1`)** <br> *Ray Casting Básico* | **A:** `Mat4`, `Transform` (Translação/Escala), `Sphere` <br> **B:** `Scene`, `PointLight`, `AmbientLight`, `PhongShader` + shadow ray com bias <br> **C:** `Camera` completa (`Eye, At, Up point, d, xmin..ymax`) + `zoom()` | Esferas no 1º octante com iluminação de Phong e sombra nítida sem *shadow acne*; Zoom In e Zoom Out funcionando. | `m1_esfera_sombra.png`, `m1_zoom_in.png`, `m1_zoom_out.png` (`600x600`). |
| **Etapa 2 (`M2`)** <br> *Motor Obrigatório 100% Completo* | **A:** `Quaternion`, `rotateArbitraryAxis`, `CompositeObject`, `Cylinder` (maciço/oco + tampas), `Cone` (completo/tronco + tampas), `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader` <br> **B:** $\ge 4$ materiais + `ImageTexture` (UV) + `TestScenes` + `validateFirstOctant()` + **OpenMP** no `Renderer` <br> **C:** `Picker` (`rootObject` + `object`) via CLI + modo `--render-mandatory` | **100% dos requisitos técnicos obrigatórios do ray caster concluídos.** `validateFirstOctant()` passa; `pick` reporta grupo, primitiva, material e ponto $(x,y,z > 0)$. | `m2_testscene_obrigatorio.png` (`800x600`) com Esfera texturizada, Cilindro, Cone e `test_mesh.obj` + log do `pick` nos 4 objetos. |
| **Etapa 3 (`M3`)** <br> *Bônus do Motor (+4.5 pts)* | **A:** `Transform::shear` (+0.5) e `Transform::mirror` (+0.5) <br> **B:** `SpotLight` (+1.0) e `DirectionalLight` (+0.5) em `TestScenes::buildCalibrationBox()` <br> **C:** `CameraPresets` de 1, 2 e 3+ Pontos de Fuga (+1.5), Ortográfica (+0.5), Oblíqua Cavalier/Cabinet (+0.5) e navegação 6-DOF | `--render-all-demos` gera toda a bateria técnica sobre `TestScenes`; `validateFirstOctant()` segue passando após `shear` e `mirror`. | `m3_fuga_1p.png`, `m3_fuga_2p.png`, `m3_fuga_3p.png`, `m3_ortografica.png`, `m3_obliqua_cabinet.png`, `m3_spot_shear_mirror.png` (`800x600`). |
| **Etapa 4 (`M4`)** <br> *Interface Gráfica Interativa (+0.5~1.0 pt)* | **A:** refinamento de `AABB` em `Mesh` e `CompositeObject` <br> **B:** ajuste de performance OpenMP e preview rápido <br> **C:** `GuiApp` (**GLFW + OpenGL3 + Dear ImGui**) com `ImGui::Image`, clique `Pick` exibindo `rootObject` + `object`, navegação 6-DOF (`WASD/QE` + setas) e sliders ao vivo | GUI interativa estável em qualquer tamanho de janela; clique na tela destaca objeto e exibe dados do `Pick` (servindo como *sandbox* visual para montar o cenário final). | Captura da GUI interagindo em tempo real sobre `TestScenes` com `Pick` ativo. |
| **Etapa 5 (`M5`)** <br> *Cenário Temático Final [TBD] + SSAA* | **Equipe (A + B + C):** definição do tema em aberto, implementação de `FinalScene::build()` no 1º octante usando o ray caster já testado, ajuste de iluminação e SSAA $2\times 2$ para criatividade/beleza (+1.0) | Coerência temática (item `1.1`) atendida; `validateFirstOctant()` retorna `true`; todos os renders finais gerados em alta qualidade. | `m5_final_showcase.png` (`1000x800`, SSAA 2x2) + bateria final de projeções no cenário definitivo. |

> **Nota Geométrica para os Presets de Pontos de Fuga (`M3`, itens 3.1.2.1–3.1.2.3):** o número de pontos de fuga das arestas paralelas aos eixos do mundo $(X_w, Y_w, Z_w)$ é igual ao número de eixos do mundo com produto escalar não-nulo em relação ao vetor normal do plano de projeção $\mathbf{k}_c = \text{normalize}(E - A)$:
> - **1 Ponto de Fuga:** $\mathbf{k}_c$ paralelo a exatamente 1 eixo (ex.: $E = (6, 4.5, 14)$, $A = (6, 4.5, 5)$, $U_p = (6, 5.5, 14) \implies \mathbf{k}_c = (0, 0, 1)$).
> - **2 Pontos de Fuga:** $\mathbf{k}_c$ ortogonal a $Y_w$ ($E_y = A_y$) e oblíquo a $X_w, Z_w$ (ex.: $E = (13, 4.2, 13)$, $A = (5.5, 4.2, 5.5)$, $U_p = (13, 5.2, 13)$).
> - **3+ Pontos de Fuga:** $k_x, k_y, k_z \neq 0$ (ex.: $E = (13, 8.5, 13)$, $A = (5.5, 3.2, 5.5)$, $U_p = (13, 9.5, 13)$); objetos rotacionados em $Y$ na cena adicionam ainda mais pontos de fuga.

---

## 6. Matriz de Rastreabilidade e Priorização de Bônus

### 6.1. Matriz Completa de Rastreabilidade (Checklist Oficial)

| ID | Requisito do Roteiro | Categoria / Valor | Prioridade | Módulo / Arquivo(s) | Responsável | Marco | Status |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **1.1** | Coerência temática do cenário | Obrigatório | P1 (Final) | `scene/FinalScene.*` *(TBD)* | Equipe (TBD) | M5 | `[?]` Em planejamento (`M5`) |
| **1.2** | Coordenadas no 1º octante ($x,y,z > 0$) | Obrigatório | P0 | `math/AABB.h`, `scene/Scene.*`, `scene/TestScenes.*` | Membro A + B | M1/M2 | `[x]` Concluído |
| **1.3.1a** | Objeto: Esfera | Obrigatório | P1 | `geometry/Sphere.*` | Membro A | M1 | `[x]` Concluído |
| **1.3.1b** | Objeto: Cilindro (com tampas) | Obrigatório | P1 | `geometry/Cylinder.*` | Membro A | M2 | `[x]` Concluído |
| **1.3.1c** | Objeto: Cone (com tampa) | Obrigatório | P1 | `geometry/Cone.*` | Membro A | M2 | `[x]` Concluído |
| **1.3.1d** | Objeto: Malha (procedural + `.obj`) | Obrigatório | P1 | `geometry/Triangle.*`, `Mesh.*`, `MeshBuilder.*`, `io/ObjLoader.*` | Membro A | M2 | `[x]` Concluído (`.obj` final em `M5`) |
| **1.3.2** | Materiais ($\ge 4$ distintos) | Obrigatório | P1 | `scene/Material.h`, `scene/TestScenes.*` | Membro B | M2 | `[x]` Concluído |
| **1.3.3** | Textura ($\ge 1$ aplicada) | Obrigatório | P1 | `scene/Texture.*`, `io/ImageTexture.*` | Membro B | M2 | `[x]` Concluído |
| **1.4.1** | Transformação: Translação | Obrigatório | P1 | `transform/Transform.*` | Membro A | M1 | `[x]` Concluído |
| **1.4.2a** | Rotação em torno de $X$, $Y$ ou $Z$ | Obrigatório | P1 | `transform/Transform.*` | Membro A | M2 | `[x]` Concluído |
| **1.4.2b** | Rotação em eixo arbitrário (**Quatérnios**) | Obrigatório | P1 | `math/Quaternion.*`, `transform/Transform.*` | Membro A | M2 | `[x]` Concluído |
| **1.4.3** | Transformação: Escala | Obrigatório | P1 | `transform/Transform.*` | Membro A | M1 | `[x]` Concluído |
| **1.4.4** | Cisalhamento (*Shear*) | **Bônus (+0.5)** | P2 | `transform/Transform.*` | Membro A | M3 | `[x]` Concluído |
| **1.4.5** | Espelho em plano arbitrário | **Bônus (+0.5)** | P2 | `transform/Transform.*` | Membro A | M3 | `[x]` Concluído |
| **1.5.1** | Fonte luminosa Pontual | Obrigatório | P1 | `scene/PointLight.*` | Membro B | M1 | `[x]` Concluído |
| **1.5.2** | Fonte luminosa Spot | **Bônus (+1.0)** | P2 | `scene/SpotLight.*` | Membro B | M3 | `[x]` Concluído |
| **1.5.3** | Fonte luminosa Direcional | **Bônus (+0.5)** | P2 | `scene/DirectionalLight.*` | Membro B | M3 | `[x]` Concluído |
| **1.5.4** | Fonte luminosa Ambiente | Obrigatório | P1 | `scene/Scene.*`, `render/PhongShader.*` | Membro B | M1 | `[x]` Concluído |
| **2.1.1** | Câmera: Posição (`Eye`) | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **2.1.2** | Câmera: Direção de visada (`At point`) | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **2.1.3** | Câmera: Orientação (`Up point`) | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **2.2.1** | Câmera: Distância focal ($d$) | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **2.2.2** | Câmera: Janela (`xmin, xmax, ymin, ymax`) | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **3.1** | Projeção Perspectiva | Obrigatório | P1 | `camera/Camera.*` | Membro C | M1 | `[x]` Concluído |
| **3.1.1.1** | Aumentar campo de visão (*Zoom Out*) | Obrigatório | P1 | `camera/Camera.*`, `CameraPresets.*` | Membro C | M1 | `[x]` Concluído |
| **3.1.1.2** | Diminuir campo de visão (*Zoom In*) | Obrigatório | P1 | `camera/Camera.*`, `CameraPresets.*` | Membro C | M1 | `[x]` Concluído |
| **3.1.2.1** | Perspectiva com 1 ponto de fuga | **Bônus (+0.5)** | P2 | `camera/CameraPresets.*` | Membro C | M3 | `[x]` Concluído |
| **3.1.2.2** | Perspectiva com 2 pontos de fuga | **Bônus (+0.5)** | P2 | `camera/CameraPresets.*` | Membro C | M3 | `[x]` Concluído |
| **3.1.2.3** | Perspectiva com 3 ou mais pontos de fuga | **Bônus (+0.5)** | P2 | `camera/CameraPresets.*` | Membro C | M3 | `[x]` Concluído |
| **3.2** | Projeção Ortográfica | **Bônus (+0.5)** | P2 | `camera/Camera.*` | Membro C | M3 | `[x]` Concluído |
| **3.3** | Projeção Oblíqua (Cavalier / Cabinet) | **Bônus (+0.5)** | P2 | `camera/Camera.*` | Membro C | M3 | `[x]` Concluído |
| **4** | Sombra (*Shadow Rays*) | Obrigatório | P1 | `scene/Scene.*`, `render/PhongShader.*` | Membro B | M1 | `[x]` Concluído |
| **5.1** | Interatividade: Função de `Pick` | Obrigatório | P1 | `picking/Picker.*`, `apps/main_cli.cpp` | Membro C | M2 | `[x]` Concluído |
| **5.2** | Interface gráfica (Dear ImGui) | **Bônus (+0.5~1.0)** | P3 | `ui/GuiApp.*`, `apps/main_gui.cpp` | Membro C | M4 | `[x]` Concluído |
| **6** | Imagem $\ge 500 \times 500$ pixels | Obrigatório | P1 | `render/Renderer.*`, `io/ImageWriter.*` | Membro B | M0/M1 | `[x]` Concluído |
| **7** | Criatividade e beleza | **Bônus (até +1.0)** | P3 | `scene/FinalScene.*` *(TBD)*, `Renderer.*` (SSAA) | Equipe (TBD) | M5 | `[?]` Em planejamento (`M5`) |

### 6.2. Ordem de Ataque aos Bônus por ROI (Após Motor Obrigatório em `M2`)

| Ordem | Pacote de Bônus | Pontos | Esforço Estimado | Justificativa de ROI |
| :---: | :--- | :---: | :---: | :--- |
| **1º** | Presets de 1, 2 e 3+ Pontos de Fuga (`3.1.2.1–3`) | **+1.5** | Muito Baixo | Apenas configurações geométricas de `Camera` sobre `TestScenes::buildCalibrationBox()`. |
| **2º** | Luz `SpotLight` (+1.0) e `DirectionalLight` (+0.5) | **+1.5** | Baixo | Interface `Light::sampleLi` isola o `Renderer`; ~65 linhas no total. |
| **3º** | Projeções Ortográfica (+0.5) e Oblíqua (+0.5) | **+1.0** | Baixo | ~25 linhas adicionais em `Camera::generateRay`. |
| **4º** | Cisalhamento (+0.5) e Espelho em plano arbitrário (+0.5) | **+1.0** | Baixo | 2 métodos estáticos em `Transform`; todas as primitivas herdam automaticamente. |
| **5º** | Interface Gráfica (`5.2`, Dear ImGui) | **+0.5~1.0** | Médio-Alto | Desacoplada em `ui/`; além do bônus, facilita compor e ajustar o cenário final depois. |
| **6º** | Criatividade e Beleza (`7`, com `FinalScene` TBD) | **até +1.0** | Médio | Definido apenas em `M5` quando o tema for escolhido + SSAA $2\times 2$. |

---

## 7. Fluxo de Git e Prevenção de Conflitos

### 7.1. Estrutura de Branches
- **`main`**: sempre compilável e estável; recebe merges apenas ao concluir cada marco, com tags `v0.1-m0`, `v0.2-m1`, ..., `v1.0-final`.
- **`develop`**: branch de integração contínua da equipe.
- **Branches de tarefa curtas** (1–2 dias de vida): `<tipo>/<escopo>-<descricao>`, ex.:
  - `feat/geom-cylinder-cone`
  - `feat/render-phong-shadows`
  - `feat/cam-vanishing-points`
  - `fix/cone-apex-normal`

### 7.2. Convenção de Commits (Conventional Commits)
Formato: `<tipo>(<escopo>): <descrição imperativa curta>`
- Tipos permitidos: `feat`, `fix`, `refactor`, `test`, `docs`, `build`.
- Exemplos:
  - `feat(transform): implementa rotacao em eixo arbitrario via quaternion`
  - `fix(render): adiciona shadow bias na normal para eliminar shadow acne`
  - `feat(camera): adiciona projecoes ortografica e obliqua cabinet`

### 7.3. 5 Regras Anti-Conflito de Merge
1. **Contrato Congelado (`M0`):** qualquer alteração nos headers da Seção 3 exige aviso rápido e aprovação dos 3 integrantes antes do merge em `develop`.
2. **Isolamento físico por diretórios:** Membro A, B e C possuem pastas exclusivas — ninguém edita o `.cpp` de outro membro sem combinar.
3. **`CMakeLists.txt` com listas verticais ordenadas:** 1 arquivo fonte por linha em ordem alfabética, reduzindo drasticamente conflitos no merge.
4. **PRs pequenos + validação obrigatória:** todo PR deve passar em `cmake --build build && ctest --test-dir build --output-on-failure` antes de entrar em `develop`.
5. **Rebase/sync diário:** antes de iniciar o trabalho do dia, atualizar a branch com `git pull --rebase origin develop`.

---

## 8. Riscos Técnicos e Armadilhas Clássicas de Ray Casting

| # | Armadilha / Risco | Causa Matemática / Técnica | Solução Exata na Arquitetura |
| :-: | :--- | :--- | :--- |
| **1** | **Shadow Acne vs. Peter Panning** | Erro de ponto flutuante coloca $P_{\text{hit}}$ levemente abaixo da superfície; o *shadow ray* auto-intersecta o próprio objeto em $t \approx 10^{-15}$ (manchas pretas). Bias grande demais desloca a sombra (*Peter Panning*). | Usar `double` em toda a geometria; originar o *shadow ray* em $\mathbf{o}_s = P_{\text{hit}} + \varepsilon\,\mathbf{n}$ com $\varepsilon = 10^{-4}$; testar oclusão no intervalo $[\varepsilon,\; d_{\text{light}} - \varepsilon]$ ($+\infty$ para `DirectionalLight`). |
| **2** | **Normais erradas sob Escala Não-Uniforme, Cisalhamento e Espelho** | Multiplicar a normal local por $M$ quebra a ortogonalidade $\mathbf{n}\cdot\mathbf{t} = 0$ quando há escala não-uniforme ou cisalhamento; no espelho ($\det(M) < 0$), a orientação é invertida. | Sempre transformar normais por $\mathbf{n}_w = \text{normalize}((M^{-1})^T \mathbf{n}_l)$ usando $w = 0$ (ignora translação), seguido de `HitRecord::setFaceNormal(worldRay, n_w)`. Manter triângulos de `Mesh` *double-sided* para não sumirem sob espelhamento. |
| **3** | **Normalizar $\mathbf{d}_{\text{local}}$ destrói a ordenação de profundidade ($t$)** | Ao transformar o raio para o espaço local ($\mathbf{d}_l = M^{-1}\mathbf{d}_w$), normalizar $\mathbf{d}_l$ altera a escala de $t_{\text{local}}$ em objetos com `scale` ou `shear`, quebrando o *z-buffer* de interseções e o `maxDist` das sombras. | **Nunca normalizar** `localRay.direction` dentro de `Transform::inverseTransformRay`. Resolver quadráticas com $a = \mathbf{d}_l \cdot \mathbf{d}_l$ (sem assumir $a = 1$). Assim $t_{\text{local}} \equiv t_{\text{world}}$ exatamente! |
| **4** | **Cilindro e Cone finitos: 2ª raiz, cone duplo, raio paralelo à geratriz e tampas** | (a) Descartar o objeto se $t_1$ cair fora de $y \in [0, H]$ ignora o caso em que $t_2$ acerta a face interna/oposta; (b) a equação do cone $(x^2+z^2) = \frac{R^2}{H^2}(H-y)^2$ gera um cone espelhado em $y > H$; (c) raio paralelo à geratriz zera o coeficiente $a$; (d) no ápice $(0, H, 0)$ o gradiente é nulo. | Testar **ambas** as raízes $t_1 \le t_2$ contra $0 \le y \le H$; se $\|a\| < 10^{-12}$ no cone, resolver equação linear $bt + c = 0$; no ápice usar fallback de normal $(0, 1, 0)$; testar planos das tampas ($y = 0$, $y = H$, verificando $x^2 + z^2 \le R^2$) e manter o **menor** $t \in [t_{\min}, t_{\max}]$. |
| **5** | **Mapeamento UV de Textura (Costuras e Eixo $V$ Invertido)** | `atan2(z, x)` retorna $[-\pi, \pi]$ (costura visível se mal mapeado); bibliotecas de imagem (`stb_image`) indexam linha `0` no **topo**, enquanto $v = 0$ matemático fica na **base**. | Normalizar $u = \frac{\text{atan2}(-z, x) + \pi}{2\pi}$, aplicar *wrap* $u \leftarrow u - \lfloor u \rfloor$; usar mapeamento planar nas tampas de cilindro/cone; inverter verticalmente na amostragem: $j = \text{clamp}((1.0 - v)\cdot(H_{\text{img}} - 1))$. |
| **6** | **`Pick` desalinhado em objetos transformados ou ao redimensionar a GUI** | Usar convenção de eixo $Y$ diferente do `Renderer` ou passar coordenadas brutas `(x, y)` da janela do SO (sem descontar offset/zoom do viewport) faz o clique acertar o objeto errado. | `Picker::pick(px, py, W, H, cam, scene)` chama **exatamente** `cam.generateRay(px + 0.5, py + 0.5, W, H)`. Na GUI, calcular `(px, py)` relativos ao retângulo do widget `ImGui::Image` escalado para `(W, H)`, reportando `rootObject` + `object`. |
| **7** | **Violação silenciosa do 1º Octante ($x,y,z > 0$)** | Malhas `.obj` costumam vir centradas em $(0,0,0)$; planos infinitos cruzam eixos negativos; `mirror`, `shear` ou rotações na base podem empurrar vértices para $\le 0$. | Usar apenas `BoundedPlane` finito (nunca plano infinito) e chamar `Scene::validateFirstOctant()` no startup do CLI e da GUI, verificando `worldBounds().min > (0,0,0)` de todas as primitivas e todos os vértices $M\mathbf{v}_i$ das malhas. |
| **8** | **Confusão entre `Up point` e `Up vector` (Item 2.1.3)** | O checklist pede explicitamente **Up point** ($U_p$). Passar $(0, 1, 0)$ como *ponto* com `Eye = (13, 8, 13)` produz $\mathbf{v}_{\text{up}} = U_p - E = (-13, -7, -13)$, inclinando ou invertendo a imagem. | `Camera::setLookAt(eye, at, upPoint)` calcula $\mathbf{v}_{\text{up}} = U_p - E$ conforme o roteiro, e oferece o auxiliar explícito `setLookAtWithUpVector(eye, at, upVec)` (que define $U_p = E + \mathbf{v}_{\text{up}}$), validando que $\|(U_p - E) \times \mathbf{k}_c\| > 10^{-8}$. |
| **9** | **Auto-sombreamento bloqueado em `CompositeObject` e caminhos frágeis de `assets/`** | Pular o `rootObject` inteiro no *shadow ray* impede que partes do mesmo objeto composto façam sombra umas nas outras (ex.: copa da árvore no próprio tronco); caminhos relativos fixos como `"../Assets/..."` falham se o binário for executado de outro diretório. | No *shadow ray*, **não** pular o `CompositeObject` inteiro — o deslocamento $P_{\text{hit}} + \varepsilon\,\mathbf{n}$ já evita auto-interseção sem perder auto-sombra interna. Resolver texturas/modelos via macro CMake `CG_ASSETS_DIR` (com override opcional por flag CLI). |
