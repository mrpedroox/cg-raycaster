# Log de Desenvolvimento — `cg-raycaster`

> **Versão atual:** `v0.4.1-m4` (Frentes A, B e C integradas na `main`; apenas `FinalScene` / `M5` em planejamento)  
> **Data:** 2026-12-16  
> **Stack:** C++17 · CMake 3.16+ · OpenMP · Precisão `double` (64 bits) · Arquitetura *Engine-First* (cenário temático em aberto / TBD)

Este documento registra cronologicamente tudo o que foi planejado, implementado e validado no repositório, além de catalogar detalhadamente o papel de **cada arquivo** criado até o momento.

---

## 1. Histórico Cronológico das Atividades

### 1.1. Fase de Planejamento Arquitetural (`PLANO.md`)
1. **Arquitetura inicial e checklist oficial:** estruturamos a biblioteca central `cg_core` (100% desacoplada de GUI), os executáveis `raycaster_cli` e `raycaster_gui`, a divisão balanceada de pastas entre 3 integrantes (**Membro A**, **Membro B**, **Membro C**), o contrato de interfaces congelado no Dia 1, os marcos `M0–M5`, a matriz de rastreabilidade dos itens `1.1` a `7`, o fluxo de Git e as armadilhas clássicas de ray casting.
2. **Refatoração para estratégia *Engine-First* (Cenário em aberto / TBD):** como a equipe ainda não definiu o tema final do cenário e quer priorizar o motor do ray caster, removemos qualquer acoplamento a um tema fixo. O desenvolvimento do motor (`M0–M4`) passa a usar cenas técnicas genéricas de calibração (`TestScenes`), deixando o cenário temático (`FinalScene`) plugável apenas no marco final (`M5`).
3. **Alinhamento com a disciplina (Prof. Creto Vidal — CG1):** comparando o plano com um projeto anterior da mesma disciplina, mantivemos a nomenclatura em **inglês**, fixamos a GUI opcional em **GLFW + OpenGL3 + Dear ImGui** (via `FetchContent`, mirando o bônus cheio de +1.0) e incorporamos 5 reforços estruturais:
   - Separação em tempo de compilação de `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB);
   - `CompositeObject` (padrão Composite hierárquico com `AABB` própria e auto-sombreamento interno preservado);
   - `HitRecord::viewDir` e `HitRecord::rootObject` (blindando contra especular nulo e enriquecendo o `Pick`);
   - Paralelização em CPU com **OpenMP** e caminhos de assets via `CG_ASSETS_DIR`;
   - Navegação interativa 6-DOF na `Camera` e recortes úteis nas primitivas (`BoundedPlane` finito, semiesfera, cilindro oco, tronco de cone).

### 1.2. Execução do Marco `M0` (Setup, Contrato Congelado e Render de Teste)
- Criados o `.gitignore`, o `CMakeLists.txt` (com `cg_core`, `raycaster_cli`, `test_vec3` e suporte a OpenMP) e a estrutura `include/cg/`, `src/`, `apps/`, `tests/` e `external/stb/`.
- Congelados todos os **17 headers do contrato** (`math`, `transform`, `geometry`, `scene`, `camera`, `render`, `picking`, `io`) sem `using namespace std;` e sem dependências circulares.
- Implementados os **8 arquivos `.cpp` base** do `cg_core`, deixando stubs claramente marcados com `// TODO(Membro X - M1/M2/M3)` para que os 3 integrantes trabalhem em paralelo a partir de agora.
- Implementados `apps/main_cli.cpp` (render `500x500` de direções dos raios da câmera em PPM P6) e `tests/test_vec3.cpp` (validação algébrica em tempo de compilação + testes unitários de matemática, `AABB` e `Camera`).
- Compilação validada com **zero warnings** (`-Wall -Wextra -Wpedantic -Werror`), todos os testes passando e `output/m0_camera_rays.ppm` verificado byte a byte.

---

## 2. Catálogo Detalhado Arquivo por Arquivo (30 Arquivos)

### 2.1. Raiz, Build e Dependências Externas (4 arquivos)

| Arquivo | Dono | Papel e Detalhamento | Status no M0 |
| :--- | :---: | :--- | :--- |
| `PLANO.md` | Equipe | Documento mestre de arquitetura: estratégia *Engine-First*, estrutura de pastas, contratos `.h`, divisão A/B/C, marcos `M0–M5`, matriz de rastreabilidade do checklist (`1.1`–`7`), fluxo Git e 9 armadilhas técnicas de ray casting. | Concluído (documento vivo) |
| `.gitignore` | Membro C | Ignora diretórios de artefatos locais (`build/`, `output/`), objetos compilados (`*.o`, `*.a`, `*.exe`, etc.) e pastas de IDE (`.vscode/`, `.idea/`). | Concluído |
| `CMakeLists.txt` | Membro C | Configura C++17 estrito, `find_package(OpenMP)`, define a biblioteca estática `cg_core` (fontes listadas em ordem alfabética, 1 por linha, para evitar conflitos de merge), expõe `CG_ASSETS_DIR`, ativa warnings `-Wall -Wextra -Wpedantic` (`/W4` no MSVC), gera `raycaster_cli`, registra `test_vec3` no CTest e prepara a opção `CG_BUILD_GUI` (para M4). | Concluído (M0) |
| `external/stb/README.md` | Membro B | Instrui onde colocar `stb_image.h` e `stb_image_write.h` quando texturas PNG/JPG e exportação PNG forem habilitadas no M2. | Concluído |

---

### 2.2. Camada `math/` — Fundação Matemática (6 arquivos — Dono: Membro A)

- **`include/cg/math/MathUtils.h`** *(header-only — Concluído)*  
  Define as constantes globais `EPSILON = 1e-6`, `SHADOW_BIAS = 1e-4`, `PI` e `INF`, além dos auxiliares `degToRad`, `radToDeg` e `clamp`.
- **`include/cg/math/Vec2.h`** *(header-only — Concluído)*  
  Define `struct Vec2 { double u, v; }` para coordenadas de textura UV.
- **`include/cg/math/Vec3.h`** *(header-only inline — Concluído)*  
  Implementa **3 structs distintas em tempo de compilação** para rigor algébrico e prevenção de bugs:
  - `Vec3` ($w = 0$): operadores `+`, `-`, unário `-`, `* double`, `/ double`, `+=`, `-=`, `*=`, `operator[]` (com checagem de faixa), `lengthSquared()`, `length()` e `normalized()` (protegido contra norma $\le 10^{-12}$, evitando `NaN`).
  - `Point3` ($w = 1$): permite `Point3 + Vec3 -> Point3`, `Point3 - Vec3 -> Point3` e `Point3 - Point3 -> Vec3`, **proibindo `Point3 + Point3` em tempo de compilação**.
  - `Color` (`r, g, b`): soma de luzes (`+`, `+=`), escala (`* double`), `hadamard(a, b)` (multiplicação canal a canal $K_d \odot I_L$, sem sobrecarregar `Vec3 * Vec3`) e `clampColor(c)`.
  - Funções vetoriais livres explícitas: `dot(a, b)`, `cross(a, b)` e `reflect(incident, unitNormal)`.
- **`include/cg/math/Mat4.h` e `src/math/Mat4.cpp`** *(Parcial — Base M0 pronta; `TODO M1`)*  
  Representa matrizes $4 \times 4$ *row-major* usando convenção de vetor coluna ($M \cdot p$).
  - **Implementado no M0:** construtor identidade, `Mat4::identity()`, multiplicação `operator*`, `transpose()`, `transformPoint(Point3)` (com divisão homogênea por $w$ quando $w \neq 1$) e `transformVector(Vec3)` (apenas submatriz linear $3 \times 3$, $w=0$).
  - **Stubs (`TODO M1 — Membro A`):** `determinant()` e `inverse()` (lançam `std::logic_error` até serem implementados no M1).
- **`include/cg/math/AABB.h`** *(header-only — Concluído)*  
  Caixa envolvente alinhada aos eixos (`Point3 min, max`) com `empty()`, `isValid()`, `expand(Point3)`, `expand(AABB)`, teste de interseção *slab* `hit(Ray, tMin, tMax)` (com tratamento seguro para direções paralelas $|d| < 10^{-12}$) e **`isStrictlyInFirstOctant()`** (`min.x > 0 && min.y > 0 && min.z > 0`), base para a validação do item `1.2` do checklist.

---

### 2.3. Camada `transform/` — Transformações Afins (2 arquivos — Dono: Membro A)

- **`include/cg/transform/Transform.h` e `src/transform/Transform.cpp`** *(Parcial — Infraestrutura M0 pronta; fábricas `TODO M1–M3`)*  
  Armazena simultaneamente `m_matrix` ($M$), `m_inverse` ($M^{-1}$), `m_invTranspose` ($(M^{-1})^T$) e `m_flipsHandedness` ($\det(M) < 0$).
  - **Implementado no M0:** `Transform()` (identidade), `Transform(matrix, inverse, flipsHandedness)`, `identity()`, composição `operator*` (`(A * B)` aplica `B` depois `A`, invertendo a ordem na inversa `B⁻¹ * A⁻¹`), `transformPoint`, `transformVector`, `transformNormal` (usa $(M^{-1})^T$ e normaliza) e **`inverseTransformRay(worldRay)`** (decisão crítica: **NÃO normaliza `localRay.direction`**, garantindo $t_{\text{local}} \equiv t_{\text{world}}$ sob escala e cisalhamento).
  - **Stubs (`TODO M1–M3 — Membro A`):** `translate`, `scale`, `scaleAround` (M1); `rotateX`, `rotateY`, `rotateZ`, `rotateArbitraryAxis` via `Quaternion` (M2); `shear` e `mirror` via Householder afim (M3).

---

### 2.4. Camada `geometry/` — Raios, Interseções e Hierarquia de Objetos (6 arquivos — Dono: Membro A)

- **`include/cg/geometry/Ray.h`** *(header-only — Concluído)*  
  Define `struct Ray { Point3 origin; Vec3 direction; }` e `at(double t)` ($P(t) = O + t\vec{d}$). Documenta explicitamente que `direction` pode ser não-unitária no espaço local.
- **`include/cg/geometry/HitRecord.h`** *(header-only — Concluído)*  
  Registro de interseção em coordenadas do **mundo**: `t`, `point`, `normal`, `viewDir`, `(u, v)`, `frontFace`, `object` (primitiva folha), `rootObject` (grupo semântico raiz) e `material`. Usa *forward declaration* de `Object3D` e `Material` (evitando ciclos de include). O método `setFaceNormal(worldRay, outwardWorldNormal)` orienta `normal` contra o raio e preenche `viewDir = (-worldRay.direction).normalized()` automaticamente (prevenindo o bug de especular zerado).
- **`include/cg/geometry/Object3D.h` e `src/geometry/Object3D.cpp`** *(Concluído)*  
  Classe base abstrata de qualquer objeto renderizável.
  - Implementa o padrão **Template Method** em `Object3D::intersect(worldRay, tMin, tMax, rec)`: converte `worldRay` para o espaço local via `m_transform.inverseTransformRay`, delega à primitiva em `intersectLocal(...)`, reconverte `point` por $M$ e `normal` por $(M^{-1})^T$, chama `rec.setFaceNormal(...)` e preserva `rec.object`/`rec.material` quando já preenchidos por filhos de um `CompositeObject`.
  - Implementa `worldBounds()`, transformando os 8 cantos da `AABB` local por $M$.
- **`include/cg/geometry/CompositeObject.h` e `src/geometry/CompositeObject.cpp`** *(Concluído)*  
  Padrão **Composite** herdando de `Object3D` para agrupar múltiplas primitivas sob uma mesma transformação.
  - `addChild(...)` atualiza `m_cachedLocalBounds` com o `worldBounds()` do filho no espaço local do grupo.
  - `intersectLocal(...)` faz rejeição rápida via `m_cachedLocalBounds.hit(...)`, testa todos os filhos reduzindo `closestSoFar` e grava `localRec.rootObject = this` mantendo `localRec.object` na primitiva folha. Permite auto-sombreamento interno entre subcomponentes sem artefatos.

---

### 2.5. Camada `scene/` — Materiais, Texturas, Luzes e Cena (5 arquivos — Dono: Membro B)

- **`include/cg/scene/Texture.h`** *(header-only — Contrato congelado)*  
  Interface abstrata `Texture::sample(double u, double v, const Point3& worldPoint)`.
- **`include/cg/scene/Material.h`** *(header-only — Concluído)*  
  Struct `Material` com `name`, `ka`, `kd`, `ks`, `shininess` ($m$ de Phong), `diffuseTexture` opcional e `evaluateKd(u, v, p)` (amostra a textura se presente ou retorna `kd`).
- **`include/cg/scene/Light.h`** *(header-only — Contrato congelado)*  
  Define `LightSample { directionToLight, radiance, distance }` e interface polimórfica `Light::sampleLi(hitPoint)`. Permite adicionar `PointLight`, `SpotLight` e `DirectionalLight` sem alterar o `Renderer`.
- **`include/cg/scene/Scene.h` e `src/scene/Scene.cpp`** *(Concluído)*  
  Armazena objetos, luzes, `ambientLight` e `backgroundColor`.
  - `intersect(ray, tMin, tMax, rec)`: percorre todos os objetos raiz retornando o impacto mais próximo.
  - `occluded(shadowRay, tMin, maxDist)`: teste de oclusão para sombras com *early-exit* no primeiro obstáculo encontrado.
  - `validateFirstOctant(errorReport)`: valida `obj->worldBounds().isStrictlyInFirstOctant()` para cada objeto da cena e gera relatório detalhado em caso de violação do item `1.2`.

---

### 2.6. Camada `camera/` — Câmera Virtual e Projeções (2 arquivos — Dono: Membro C)

- **`include/cg/camera/Camera.h` e `src/camera/Camera.cpp`** *(Parcial — Perspectiva e Zoom prontos; Ortográfica/Oblíqua/6-DOF `TODO M3`)*  
  - **Implementado no M0:**
    - `setLookAt(eye, at, upPoint)`: segue rigorosamente o item `2.1.3` tratando `upPoint` como **ponto** ($\mathbf{v}_{\text{up}} = U_p - E$), constrói a base ortonormal destrógira $(\mathbf{i}_c, \mathbf{j}_c, \mathbf{k}_c)$ com $\mathbf{k}_c = \text{normalize}(E - A)$ e valida degenerescência (`eye == at` ou colinearidade).
    - `setLookAtWithUpVector(eye, at, upVector)`: atalho explícito que chama `setLookAt(eye, at, eye + upVector)`.
    - `setWindow(d, xmin, xmax, ymin, ymax)` e `zoom(factor)` (amplia/reduz a janela ao redor do centro).
    - `moveLocal(dRight, dUp, dForward)` (translação 6-DOF na base local da câmera).
    - `generateRay(pixelX, pixelY, W, H)` para **`ProjectionType::Perspective`**: mapeia pixel com origem no canto superior esquerdo `(0,0)` para `[xmin, xmax] × [ymin, ymax]` e retorna `Ray(m_eye, normalize(ic*xc + jc*yc - kc*d))`.
  - **Stubs (`TODO M3 — Membro C`):** projeções `Orthographic` (+0.5) e `Oblique` (+0.5) em `generateRay`, e rotações `pitch`, `yaw`, `roll` (aguardam `Quaternion` no M2).

---

### 2.7. Camada `render/`, `picking/` e `io/` (6 arquivos)

| Arquivo | Dono | Papel e Detalhamento | Status no M0 |
| :--- | :---: | :--- | :--- |
| `include/cg/render/ImageBuffer.h` e `src/render/ImageBuffer.cpp` | Membro B | Armazena framebuffer linear `width × height` de `Color` em `double`; oferece `setPixel`/`getPixel` com guarda de limites e conversão `toRGB8()` (para PPM/PNG) e `toRGBA8()` (para textura OpenGL/ImGui) com clamp `[0, 1]` e arredondamento `std::lround`. | Concluído |
| `include/cg/render/Renderer.h` | Membro B | Contrato congelado de `RenderConfig` (`width`, `height`, `samplesPerAxis`, `enableShadows`) e `Renderer::render(scene, camera, cfg)`. | Contrato pronto (`Renderer.cpp` entra em M1) |
| `include/cg/picking/Picker.h` | Membro C | Contrato congelado de `PickResult` (`hit`, `HitRecord`) e `Picker::pick(px, py, W, H, camera, scene)`. | Contrato pronto (`Picker.cpp` entra em M2) |
| `include/cg/io/ImageWriter.h` e `src/io/ImageWriter.cpp` | Membro B | `savePPM(path, buffer, binaryP6)` totalmente funcional (cria diretórios pai via `<filesystem>`, grava P6 binário ou P3 ASCII). `savePNG(path, buffer)` usa `#if __has_include("stb_image_write.h")` para ativar PNG automaticamente assim que `stb_image_write.h` for adicionado a `external/stb/`. | Concluído (PPM nativo + gancho PNG) |

---

### 2.8. Executável CLI e Testes Unitários (2 arquivos)

- **`apps/main_cli.cpp`** *(Dono: Membro C — Versão M0 concluída)*  
  Instancia uma `Camera` no 1º octante (`eye=(6,5,12)`, `at=(6,3,5)`, `upPoint=(6,6,12)`, `d=1`, janela `[-1,1]²`), percorre um `ImageBuffer(500, 500)` paralelizado com `#pragma omp parallel for schedule(dynamic)`, gera o raio central de cada pixel `(x + 0.5, y + 0.5)`, mapeia a direção unitária `d` para RGB via `(d + 1) * 0.5` e grava `output/m0_camera_rays.ppm`.
- **`tests/test_vec3.cpp`** *(Dono: Membro A / Equipe — Concluído)*  
  Suíte de testes sem dependências externas cobrindo:
  - **4 `static_assert`s em tempo de compilação (SFINAE):** comprovam que `Point3 + Point3` **não compila**, enquanto `Point3 + Vec3` retorna `Point3` e `Point3 - Point3` retorna `Vec3`.
  - Testes de `Vec3` (`+`, `dot`, `cross`, `normalized()` de vetor nulo, `reflect`), `Point3`, `Color` (`hadamard`, `clampColor`), `Ray::at(t)`, `AABB::isStrictlyInFirstOctant()` (positivo vs `0.0` vs negativo) e `Camera::generateRay` (centro, direita e topo da janela).

---

## 3. Fluxo de Execução Atual (`raycaster_cli` no M0)

```mermaid
flowchart LR
    CLI["apps/main_cli.cpp (500x500)"] --> CAM["Camera::generateRay (OpenMP)"]
    CAM --> MAP["Cor RGB = (dir + 1) * 0.5"]
    MAP --> BUF["ImageBuffer::setPixel"]
    BUF --> WR["ImageWriter::savePPM (P6)"]
    WR --> OUT["output/m0_camera_rays.ppm (750015 bytes)"]
```

---

## 4. Evidências de Compilação e Validação (M0)

- **Ambiente verificado:** `g++ 13.3.0` (Ubuntu 24.04) com suporte a **OpenMP (16 threads)** e `make`.  
  *(Observação: `cmake` ainda não está instalado nesta máquina; após `sudo apt install cmake`, o build oficial será `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`.)*
- **Compilação estrita (zero warnings, exit code `0`):**
  ```bash
  g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -fopenmp \
      -Iinclude -Iexternal/stb -DCG_ASSETS_DIR=\"assets\" \
      src/camera/Camera.cpp src/geometry/CompositeObject.cpp src/geometry/Object3D.cpp \
      src/io/ImageWriter.cpp src/math/Mat4.cpp src/render/ImageBuffer.cpp \
      src/scene/Scene.cpp src/transform/Transform.cpp \
      tests/test_vec3.cpp -o build/test_vec3
  ```
  *(Mesma linha trocando `tests/test_vec3.cpp` por `apps/main_cli.cpp` para `build/raycaster_cli`.)*
- **Resultados obtidos:**
  - `./build/test_vec3` $\rightarrow$ `[PASS] Todos os testes unitarios de M0 passaram!`
  - `./build/raycaster_cli` $\rightarrow$ `[M0] Render de teste gerado com sucesso: output/m0_camera_rays.ppm (500x500 px)`
  - Inspeção de `output/m0_camera_rays.ppm`: cabeçalho `P6\n500 500\n255\n` (`15` bytes) + `500 × 500 × 3` bytes RGB (`750000` bytes) = **`750015 bytes` exatos**.

---

## 5. Mapa de `TODO`s Abertos (Handoff para M1–M3)

| Responsável | Marco | Arquivos / Itens Pendentes |
| :---: | :---: | :--- |
| **Membro A** | **M1** | `Mat4::determinant()` e `Mat4::inverse()` (`src/math/Mat4.cpp`); `Transform::translate`, `scale`, `scaleAround` (`src/transform/Transform.cpp`); `geometry/Sphere.h/.cpp`. |
| **Membro B** | **M1** | `scene/PointLight.h/.cpp`; `render/PhongShader.h/.cpp`; `src/render/Renderer.cpp` (loop OpenMP + sombras com `SHADOW_BIAS` + `AmbientLight`). |
| **Membro C** | **M1** | Integrar render da cena M1 + presets de `zoom in` / `zoom out` em `apps/main_cli.cpp` (`m1_esfera_sombra.ppm`, `m1_zoom_in.ppm`, `m1_zoom_out.ppm`). |
| **Membro A** | **M2–M3** | `Quaternion`, `rotateX/Y/Z`, `rotateArbitraryAxis`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader` (M2); `shear` e `mirror` (M3). |
| **Membro B** | **M2–M3** | Materiais + `ImageTexture` + `TestScenes` (M2); `SpotLight` e `DirectionalLight` (M3). |
| **Membro C** | **M2–M4** | `Picker.cpp` (M2); `Orthographic`, `Oblique`, `CameraPresets` (1/2/3 PF) e `pitch/yaw/roll` (M3); `GuiApp` em GLFW + OpenGL3 + Dear ImGui (M4). |


---

## 6. Implementação Completa da Frente do Membro B — Misael (`M1`–`M3`)

### 6.1. Resumo das Entregas Implementadas na Branch `misael`
- **Fontes Luminosas (`1.5.1`–`1.5.4`) com Edição em Tempo Real (`setPosition`, `setIntensity`, `setDirection`, `setCutoffAngles`, `setEnabled`):**
  - `include/cg/scene/PointLight.h` e `src/scene/PointLight.cpp` (`1.5.1` — Obrigatório): posição `Point3`, intensidade `Color` e atenuação quadrática $1/(c_0 + c_1 d + c_2 d^2)$.
  - `include/cg/scene/DirectionalLight.h` e `src/scene/DirectionalLight.cpp` (`1.5.3` — Bônus +0.5): raios paralelos vindos do infinito (`sample.distance = INF`).
  - `include/cg/scene/SpotLight.h` e `src/scene/SpotLight.cpp` (`1.5.2` — Bônus +1.0): holofote cônico com ângulo interno e externo (`fromDegrees`, `setTarget`) e atenuação suave de penumbra (*Hermite smoothstep*).
- **Iluminação de Phong, Sombras Duras e Renderizador OpenMP + SSAA (`1.5.4`, `4`, `6`):**
  - `include/cg/render/PhongShader.h` e `src/render/PhongShader.cpp`: modelo completo de Phong (Ambiente + Difusa de Lambert + Especular com guarda `ndotl > 0`), suporte a texturas UV via `Material::evaluateKd` e *shadow rays* deslocados por `SHADOW_BIAS` ($10^{-4}$) ao longo da normal para eliminar *Shadow Acne*.
  - `src/render/Renderer.cpp`: loop de ray casting paralelizado em CPU com `#pragma omp parallel for schedule(dynamic)` e suporte a *Supersampling Anti-Aliasing* regular $N \times N$ (`samplesPerAxis = 1` ou `2`).
- **Texturas Procedurais, Textura de Imagem UV, Biblioteca de Materiais e Cenas de Calibração (`1.2`, `1.3.2`, `1.3.3`):**
  - `include/cg/scene/Texture.h` e `src/scene/Texture.cpp`: `SolidColorTexture` e `CheckerTexture` (UV 2D e espacial 3D).
  - `include/cg/io/ImageTexture.h` e `src/io/ImageTexture.cpp`: leitor nativo PPM (`P3`/`P6`) + suporte automático a `stb_image.h`, resolução via `CG_ASSETS_DIR`, inversão vertical `1.0 - v`, filtragem bilinear e gerador de grade UV `assets/textures/test_grid.ppm`.
  - `include/cg/scene/TestScenes.h` e `src/scene/TestScenes.cpp`: `MaterialLibrary` com 5 materiais distintos (Terracota Fosca, Plástico Vermelho Polido, Ouro Metálico, Cerâmica Esmeralda e Superfície Texturizada UV) e cenas técnicas `buildPrimitivesAndTexture()` e `buildCalibrationBox()` estritamente no 1º octante ($x, y, z > 0$).
  - `tests/test_octant_validation.cpp`: suíte automatizada no CTest validando 1º octante, as 4 fontes de luz + setters em tempo real, `PhongShader` + sombras, `CheckerTexture`/`ImageTexture` e renders $\ge 500 \times 500$ e $800 \times 600$ (SSAA $2\times 2$).

---

## 7. Implementação da Frente do Membro C (`M1`–`M4`)

### 7.1. Resumo das Entregas Implementadas
- **Câmera Completa, Projeções e Navegação 6-DOF (`2.1`, `2.2`, `3.1`–`3.3`):**
  - `include/cg/camera/Camera.h` e `src/camera/Camera.cpp`: getters aditivos (`at()`, `upPoint()`, `xmin/xmax/ymin/ymax`, `obliqueScaleL()`, `obliqueAngleRad()`), `moveLocal` sincronizado com `m_at`/`m_upPoint`, rotações 6-DOF `pitch`/`yaw`/`roll` via fórmula de Rodrigues com re-ortonormalização e implementação das projeções `Orthographic` (+0.5) e `Oblique` (+0.5, Cavalier `L=1.0` e Cabinet `L=0.5`) em `generateRay`.
  - `include/cg/camera/CameraPresets.h` e `src/camera/CameraPresets.cpp`: presets calibrados no 1º octante para `DefaultPerspective`, `ZoomIn`, `ZoomOut`, `1 Ponto de Fuga` (+0.5), `2 Pontos de Fuga` (+0.5), `3+ Pontos de Fuga` (+0.5), `Orthographic`, `ObliqueCavalier` e `ObliqueCabinet`.
- **Picking (`5.1`) e CLI Completo:**
  - `src/picking/Picker.cpp`: dispara o raio exato de centro de pixel (`px + 0.5, py + 0.5`) via `Camera::generateRay` e retorna `PickResult` com `rootObject`, `object`, `material`, ponto, normal e UV.
  - `apps/main_cli.cpp`: suporte a `--scene`, `--preset`, `--width`, `--height`, `--spp`, `--no-shadows`, `--out`, `--pick`, `--render-mandatory` e `--render-all-demos` com validação automática do 1º octante.
- **Testes Automatizados:**
  - `tests/test_camera_picker.cpp`: registrado no CTest cobrindo `zoom`, getters de janela, `Orthographic`, `Oblique`, navegação 6-DOF (`moveLocal`, `pitch`, `yaw`, `roll`), presets de 1/2/3+ pontos de fuga no 1º octante e `Picker::pick`.
- **Interface Gráfica Interativa (`5.2` — Bônus +0.5~1.0):**
  - `include/cg/geometry/Object3D.h`: adicionado `Object3D::setMaterial(...)` (adição retrocompatível de 1 linha para edição ao vivo de cor/material na GUI).
  - `include/cg/ui/GuiApp.h`, `src/ui/GuiApp.cpp` e `apps/main_gui.cpp`: aplicação GLFW + OpenGL3 + Dear ImGui habilitada via `-DCG_BUILD_GUI=ON` no `CMakeLists.txt` (`FetchContent`), com preview adaptativo rápido + refinamento automático, navegação 6-DOF fluida (`WASD/QE`, setas/mouse direito, `Z/X`), clique-para-`Pick` exato no viewport com marcador visual, edição ao vivo de câmera/projeções/presets, edição de todas as luzes (`Ambient`, `Point`, `Spot`, `Directional`), edição de cor/material e painel completo de transformações ao vivo (incluindo mover para coordenada exata e espelho em plano arbitrário).

---

## 8. Integração da Frente A (`M1`–`M3`), Correções de Build e Blindagem da GUI (`M4+`)

### 8.1. Resumo das Entregas Integradas da Frente A — Vinicius (PRs #3–#6)
- **Álgebra e Quatérnios (`math/`):**
  - `src/math/Mat4.cpp`: implementação de `determinant()` e `inverse()` 4×4 analítica com checagem de singularidade.
  - `include/cg/math/Quaternion.h`: implementação *header-only* de quatérnios de Hamilton (`fromAxisAngle`, produto de Hamilton, `conjugate`, `inverse`, `rotate`, `rotatePoint`, `toMat4` e `slerp`).
- **Transformações e Pivôs (`transform/`, `geometry/Object3D.*`):**
  - `src/transform/Transform.cpp`: implementação completa de `translate`, `rotateX`, `rotateY`, `rotateZ`, `rotateArbitraryAxis` (via `Quaternion`), `scale`, `scaleAround`, `shear` em torno de `pivot` (`T(pivot) * Shear * T(-pivot)`) e `mirror` em plano arbitrário via reflexão de Householder afim.
  - `include/cg/geometry/Object3D.h` e `src/geometry/Object3D.cpp`: suporte a `PivotAnchor` e métodos auxiliares de aplicação em torno de pivô (`applyWorldTransformAround`, `applyLocalScaleAround`).
- **Primitivas, Malhas e Loader `.obj` (`geometry/`, `io/`):**
  - `Sphere` (completa e semiesfera), `Cylinder` (maciço, aberto e oco com espessura + tampas), `Cone` (completo e tronco de cone + tampas), `BoundedPlane` (retângulo e disco/anel), `Triangle` (Möller–Trumbore), `Mesh`, `MeshBuilder` (`addBox`, `addPyramid`, `addWedge`, `addPrism`) e `ObjLoader` (triangulação *fan*, índices negativos, normalização e cálculo de normais suaves).
- **Testes Unitários da Frente A:**
  - `tests/test_math.cpp` e `tests/test_intersections.cpp` adicionados ao CTest.

### 8.2. Correções de Build, Projeção 3D→2D e Blindagem da GUI — Frente C (2026-12-16)
- **Build e higiene do repositório:**
  - `CMakeLists.txt`: adicionados `src/geometry/Sphere.cpp` e `src/geometry/Triangle.cpp` em `CG_CORE_SOURCES` (corrigindo erro `LNK2019` em `test_intersections`) e reordenado `src/geometry/BoundedPlane.cpp` em ordem alfabética.
  - `.gitignore`: adicionado `imgui.ini` para manter `git status` limpo após executar a GUI.
- **Projeção 3D $\rightarrow$ 2D na `Camera` (`Camera::projectPoint`):**
  - `include/cg/camera/Camera.h` e `src/camera/Camera.cpp`: implementação da projeção inversa exata de `generateRay` para os modos `Perspective`, `Orthographic` e `Oblique`, retornando `false` quando o ponto está atrás do plano da câmera ($z_{\text{front}} \le 10^{-4}$).
  - `tests/test_camera_picker.cpp`: adicionado `testProjectPointRoundTrip()` validando ida-e-volta nas 3 projeções e rejeição de pontos atrás da câmera.
- **Blindagem da Interface Gráfica (`include/cg/ui/GuiApp.h` e `src/ui/GuiApp.cpp`):**
  - **Seletor de Pivô Arbitrário (`Objeto / Pick`):** substituído o antigo checkbox binário por `InputFloat3("Pivo (x,y,z)")` + toggle `Seguir centro AABB automaticamente` + botões rápidos baseados em `worldBounds()` (`Centro`, `Base minY`, `Topo maxY`, `Esq minX`, `Dir maxX`, `Tras minZ`, `Frente maxZ`, `Ponto do Pick`, `Origem (0,0,0)`), além de atalhos `[Copiar Pivo -> Eixo P0]` e `[Copiar Pivo -> Plano P0]`. Aplicado em Rotação X/Y/Z, `scaleAround` e `shear`.
  - **Alvo Direto na `SpotLight` (`Luzes`):** adicionados `InputFloat3("Alvo (x,y,z)")` e botões `Apontar para Alvo` e `Apontar para Pick` chamando `SpotLight::setTarget(...)`, mantendo sincronia com `Direcao`.
  - **Guias Visuais no Viewport (`ImDrawList` + toggles na aba `Cena`):** renderização em overlay 2D (com clipping frontal contra o plano da câmera) para **Origem `O(0,0,0)` + eixos `+X/+Y/+Z` + mini-bússola**, **Luzes** (`Pt`, `Spot` com seta de direção e 4 arestas do cone externo, `Dir` com seta de propagação) e **Pivô ativo** (`Pivo`).
- **Pendência Planejada:** definição do tema e montagem da cena temática final **`FinalScene` (`M5`)** (e modelos `.obj` finais em `assets/models/`) mantidas em aberto para decisão conjunta da equipe.
- **Evidências de Validação (`Release` MSVC + CTest):**
  - `cmake --build build --config Release` compilou `cg_core`, `raycaster_cli`, `raycaster_gui` e os 5 executáveis de teste sem erros.
  - `ctest --test-dir build -C Release --output-on-failure`: **5/5 testes passaram (`100% tests passed`)** — `test_vec3`, `test_math`, `test_intersections`, `test_octant_validation` e `test_camera_picker`.
  - `raycaster_cli.exe --pick 400 300 --out output/verify_cli.ppm`: `[OK][1o Octante]` e render `800x600` concluído em `84 ms`.
