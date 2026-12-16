# `cg-raycaster` — Ray Caster em C++17

Motor de **Ray Casting em CPU** desenvolvido em **C++17** com build via **CMake**, paralelização com **OpenMP** e interface gráfica interativa opcional em **GLFW + OpenGL3 + Dear ImGui**, criado para o trabalho final da disciplina de **Computação Gráfica**.

> **Status atual:** **Frentes do Membro A (`M1`–`M3`), Membro B (`M1`–`M3`) e Membro C (`M1`–`M4`) integradas na `main`** (álgebra `Mat4`/`Quaternion`, todas as 6 transformações em `Transform`, primitivas `Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader`, iluminação com 4 fontes, sombras, materiais, texturas UV, `Renderer` OpenMP + SSAA, `Camera` Perspectiva/Ortográfica/Oblíqua + `projectPoint`, presets de 1/2/3+ pontos de fuga, `Picker`, CLI completo e GUI interativa em Dear ImGui com pivô arbitrário, alvo da `SpotLight` e overlays de Origem/Luzes/Pivô).  
> **Pendências:** definição e montagem do cenário temático final **`FinalScene` (`M5`)** e modelos `.obj` finais em `assets/models/`.

---

## Equipe

- **Pedro Henrique Teixeira Tavares** *(Membro C — Câmera, Projeções, Picking, CLI, GUI & CMake)*
- **Misael Lemos Monteiro** *(Membro B — Cena, Luzes, Materiais, Texturas & Render)*
- **Vinicius Viana Lima** *(Membro A — Matemática, Transformações, Geometria 3D & ObjLoader)*

*(A divisão de módulos em 3 frentes paralelas — Membro A, Membro B e Membro C — está detalhada em [`PLANO.md`](./PLANO.md) e [`CONTRIBUTING.md`](./CONTRIBUTING.md).)*

---

## Destaques da Arquitetura

- **Biblioteca central desacoplada (`cg_core`):** nenhuma dependência de janela ou GPU no núcleo. O mesmo motor alimenta:
  - `raycaster_cli` — executável *headless* (obrigatório) que gera os renders oficiais e executa `pick` no terminal;
  - `raycaster_gui` — executável interativo (`-DCG_BUILD_GUI=ON`) usando **GLFW 3.4 + OpenGL3 + Dear ImGui v1.91.5** via `FetchContent` (a GPU apenas exibe o framebuffer calculado em CPU).
- **Rigor algébrico em tempo de compilação (`math/Vec3.h`):** `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB) são `struct`s distintas — operações inválidas como `Point3 + Point3` são barradas pelo compilador (comprovado por `static_assert` em `tests/test_vec3.cpp`).
- **Precisão `double` (64 bits):** reduz drasticamente *shadow acne* e erros numéricos em interseções de quádricas e malhas.
- **Transformação inversa do raio (`Transform` + `Object3D`):** cada objeto guarda $M$, $M^{-1}$ e $(M^{-1})^T$. Ao intersectar, o raio é transformado para o espaço local **sem normalizar `direction`** (preservando $t_{\text{local}} \equiv t_{\text{world}}$), garantindo suporte automático a escala não-uniforme, cisalhamento e espelhamento em todas as primitivas.
- **Padrão Composite (`CompositeObject`):** agrupa primitivas sob uma mesma transformação com `AABB` própria, preservando `rootObject` e `object` no `HitRecord` para o `Pick` e mantendo auto-sombreamento interno.
- **Validação automática do 1º octante (`Scene::validateFirstOctant()`):** garante em runtime que todos os objetos respeitem estritamente $x > 0,\; y > 0,\; z > 0$.
- **Paralelização CPU com OpenMP** (`#pragma omp parallel for schedule(dynamic)`) + SSAA $N \times N$ + resolução de assets via `CG_ASSETS_DIR`.

### Grafo de Camadas

```mermaid
flowchart BT
    MATH["math (Vec2, Vec3, Point3, Color, Mat4, Quaternion, AABB)"]
    TRANS["transform (Transform)"]
    GEOM["geometry (Ray, HitRecord, Object3D, CompositeObject, Primitivas)"]
    SCENE["scene (Material, Texture, Lights, Scene, TestScenes)"]
    CAM["camera (Camera, CameraPresets)"]
    RENDER["render (ImageBuffer, PhongShader, Renderer)"]
    PICK["picking (Picker)"]
    IO["io (ObjLoader, ImageTexture, ImageWriter)"]
    UI["ui (GuiApp - GLFW + Dear ImGui)"]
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

---

## Estrutura de Pastas

```text
cg-raycaster/
├── CMakeLists.txt              # Build C++17 + OpenMP + cg_core + raycaster_cli + raycaster_gui + CTest
├── PLANO.md                    # Arquitetura completa, contratos, divisão e matriz de rastreabilidade
├── LOG.md                      # Log cronológico e documentação detalhada arquivo por arquivo
├── CONTRIBUTING.md             # Fluxo Git, Conventional Commits e propriedade de pastas
├── RELATORIO_MEMBRO_C.md       # Guia técnico e roteiro de apresentação da frente do Membro C
├── README.md                   # Este arquivo
├── assets/
│   └── textures/
│       └── test_grid.ppm       # Textura UV de calibração
├── external/
│   └── stb/                    # Onde colocar stb_image.h / stb_image_write.h para PNG/JPG (opcional)
├── include/cg/
│   ├── math/                   # MathUtils.h, Vec2.h, Vec3.h, Mat4.h, Quaternion.h, AABB.h
│   ├── transform/              # Transform.h
│   ├── geometry/               # Ray.h, HitRecord.h, Object3D.h, CompositeObject.h, Sphere.h, Cylinder.h, Cone.h, BoundedPlane.h, Triangle.h, Mesh.h, MeshBuilder.h
│   ├── scene/                  # Texture.h, Material.h, Light.h, PointLight.h, SpotLight.h, DirectionalLight.h, Scene.h, TestScenes.h
│   ├── camera/                 # Camera.h, CameraPresets.h
│   ├── render/                 # ImageBuffer.h, PhongShader.h, Renderer.h
│   ├── picking/                # Picker.h
│   ├── io/                     # ImageTexture.h, ImageWriter.h, ObjLoader.h
│   └── ui/                     # GuiApp.h
├── src/                        # Implementações correspondentes (.cpp)
├── apps/
│   ├── main_cli.cpp            # Executável CLI (--render-all-demos, --pick, etc.)
│   └── main_gui.cpp            # Executável da interface gráfica interativa
├── tests/
│   ├── test_vec3.cpp           # Testes de tipos algébricos, Ray, AABB e Camera
│   ├── test_math.cpp           # Testes de Mat4, Quaternion, Transform, AABB e pivô de Object3D
│   ├── test_intersections.cpp  # Testes de primitivas, MeshBuilder, CompositeObject e ObjLoader
│   ├── test_octant_validation.cpp # Testes de 1º octante, 4 luzes, Phong, sombras, texturas e render
│   └── test_camera_picker.cpp  # Testes de projeções, 6-DOF, presets 1/2/3 PF, projectPoint e Picker
├── build/                      # Ignorado pelo Git (artefatos de compilação)
└── output/                     # Ignorado pelo Git (imagens .ppm / .png geradas)
```

---

## Checklist do Trabalho e Status Atual

| Categoria | Requisito | Valor | Frente | Status Atual |
| :--- | :--- | :---: | :---: | :--- |
| **Cenário** | 1º octante ($x,y,z > 0$) com `validateFirstOctant()` | Obrigatório | A + B | **Implementado e testado** (`Scene.cpp`, `test_octant_validation`) |
| **Cenário** | Coerência temática (`FinalScene`) | Obrigatório | Equipe | Em planejamento para `M5` (*TBD*) |
| **Objetos** | Esfera, Cilindro, Cone, Malha (`.obj` + procedural) | Obrigatório | Membro A | **Implementado e testado** (`Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader`); integração na `FinalScene` pendente (`M5`) |
| **Materiais / Textura** | $\ge 4$ materiais distintos e $\ge 1$ textura UV | Obrigatório | Membro B | **Implementado** (`MaterialLibrary` com 5 materiais + `ImageTexture`/`Checker`) |
| **Transformações** | Translação, Rotação X/Y/Z, Eixo arbitrário (Quatérnios), Escala | Obrigatório | Membro A | **Implementado e testado** (`Transform.cpp`, `Quaternion.h`, `test_math`) |
| **Transformações** | Cisalhamento (+0,5) e Espelho em plano arbitrário (+0,5) | Bônus (+1,0) | Membro A | **Implementado e testado** (`Transform::shear`, `Transform::mirror` com Householder afim) |
| **Iluminação** | Ambiente e Pontual | Obrigatório | Membro B | **Implementado e testado** (`PointLight`, `PhongShader`) |
| **Iluminação** | Spot (+1,0) e Direcional (+0,5) | Bônus (+1,5) | Membro B | **Implementado e testado** (`SpotLight`, `DirectionalLight`) |
| **Câmera** | `Eye`, `At`, `Up point`, distância focal $d$, janela `xmin..ymax` | Obrigatório | Membro C | **Implementado e testado** (`Camera.cpp`) |
| **Projeções** | Perspectiva + Zoom In / Zoom Out | Obrigatório | Membro C | **Implementado e testado** (`Camera.cpp`, `CameraPresets`, `main_cli`) |
| **Projeções** | 1, 2 e 3+ Pontos de Fuga (+1,5), Ortográfica (+0,5), Oblíqua (+0,5) | Bônus (+2,5) | Membro C | **Implementado e testado** (`Camera.cpp`, `CameraPresets`, `main_cli`) |
| **Sombras** | Shadow rays com `SHADOW_BIAS` | Obrigatório | Membro B | **Implementado e testado** (`Scene::occluded`, `PhongShader`) |
| **Interatividade** | Função de `Pick` | Obrigatório | Membro C | **Implementado e testado** (`Picker.cpp`, CLI e GUI) |
| **Interatividade** | Interface Gráfica (GLFW + OpenGL3 + Dear ImGui) | Bônus (+0,5~1,0) | Membro C | **Implementado e funcional** (`GuiApp.cpp`, `raycaster_gui`) |
| **Saída** | Imagem $\ge 500 \times 500$ pixels por ray casting | Obrigatório | B + C | **Implementado** (`Renderer` OpenMP + SSAA, `ImageWriter` PPM) |
| **Acabamento** | Criatividade e beleza (+ SSAA $2\times 2$) | Bônus (até +1,0) | Equipe | SSAA $2\times 2$ pronto; `FinalScene` pendente para `M5` |

---

## Como Compilar, Testar e Executar

### Pré-requisitos
- Compilador com suporte a **C++17** e **OpenMP**:
  - **Windows:** Visual Studio 2019/2022/2026 (MSVC), **CMake** $\ge 3.16$ e **Git** (para baixar GLFW/Dear ImGui via `FetchContent`).
  - **Linux (Ubuntu/Debian):**
    ```bash
    sudo apt update
    sudo apt install build-essential cmake git xorg-dev libgl1-mesa-dev
    ```
    *(Os pacotes `xorg-dev` e `libgl1-mesa-dev` são necessários apenas ao compilar com `-DCG_BUILD_GUI=ON`.)*

---

### Opção A — Windows (Visual Studio / MSVC)

> **Importante:** no Windows, o CMake usa gerador *multi-config*, então passe `--config Release` no build e `-C Release` no `ctest`. Compilar em **`Release`** deixa o ray caster e a GUI ~10× mais rápidos que `Debug` (~19 ms por frame em `640×480`).

#### 1. Compilar com Interface Gráfica (`raycaster_gui`), CLI e Testes
*(Na primeira execução com `-DCG_BUILD_GUI=ON`, o CMake baixa GLFW 3.4 e Dear ImGui v1.91.5 em modo silencioso via `FetchContent` — pode levar 1 a 3 minutos sem imprimir texto enquanto clona.)*

```cmd
cmake -S . -B build -DCG_BUILD_GUI=ON
cmake --build build --config Release -j
```

*(Caso queira compilar apenas o CLI e os testes sem baixar GLFW/ImGui, omita `-DCG_BUILD_GUI=ON`.)*

#### 2. Rodar a Suíte de Testes Unitários (CTest)
```cmd
ctest --test-dir build -C Release --output-on-failure
```

#### 3. Executar a Interface Gráfica Interativa (Recomendado)
```cmd
.\build\Release\raycaster_gui.exe
```

**Controles rápidos na GUI:**
- **Clique esquerdo** na imagem: executa `Pick`, desenha a mira amarela e abre os dados do objeto na aba `Objeto / Pick`.
- **`W / A / S / D` + `Q / E`**: move a câmera (frente/trás, esquerda/direita, baixo/cima).
- **Setas ou arrastar com botão direito**: gira a câmera (`yaw` / `pitch`); **`Z / X`**: `roll`.
- **Abas `Cena`, `Camera`, `Objeto / Pick`, `Luzes`**: troca de cena, resolução (`500×500` a `1000×800`), SSAA `2×2`, toggles de guias visuais no viewport (Origem `(0,0,0)` + eixos XYZ + mini-bússola, posição/direção/cone das luzes e pivô), edição numérica de `Eye`/`At`/`Up point`, janela, zoom, projeções/presets (1/2/3+ PF, Ortográfica, Cavalier, Cabinet), seletor de **pivô arbitrário** (`Pivo (x,y,z)` + atalhos `Centro`, `Base minY`, `Topo maxY`, `Esq/Dir/Tras/Frente`, `Ponto do Pick`, `Origem`), transformações ao vivo, edição de cor/material e controle de todas as luzes incluindo campo `Alvo (x,y,z)` + `Apontar para Alvo`/`Pick` na `SpotLight`.

#### 4. Executar o CLI e Gerar Todos os Renders de Demonstração
```cmd
:: Gera os renders obrigatorios + bateria completa de bonus (output/*.ppm) e log de Pick
.\build\Release\raycaster_cli.exe --render-all-demos
```

---

### Opção B — Linux / macOS (GCC / Clang)

```bash
# 1. Configurar e compilar em Release (com GUI + CLI + Testes)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCG_BUILD_GUI=ON
cmake --build build -j

# 2. Rodar testes unitarios
ctest --test-dir build --output-on-failure

# 3. Gerar renders no CLI
./build/raycaster_cli --render-all-demos

# 4. Abrir GUI interativa
./build/raycaster_gui
```

---

### Opções do `raycaster_cli`

| Flag | Descrição | Exemplo |
| :--- | :--- | :--- |
| `--help` | Exibe ajuda completa | `--help` |
| `--scene <primitives\|box>` | Seleciona a cena de calibração | `--scene box` |
| `--preset <slug>` | Aplica preset (`default`, `zoom-in`, `zoom-out`, `1pf`, `2pf`, `3pf`, `ortho`, `cavalier`, `cabinet`) | `--preset 2pf` |
| `--width <W>` / `--height <H>` | Define resolução da imagem (padrão `800×600`) | `--width 1000 --height 800` |
| `--spp <1\|2>` | Subamostragem SSAA ($1\times 1$ ou $2\times 2$) | `--spp 2` |
| `--no-shadows` | Desativa *shadow rays* | `--no-shadows` |
| `--out <arquivo.ppm>` | Caminho do PPM de saída | `--out output/teste.ppm` |
| `--pick <px> <py>` | Executa `Pick` no pixel `(px, py)` e imprime detalhes no console | `--pick 400 300` |
| `--render-mandatory` | Gera renders obrigatórios ($\ge 500\times 500$, zoom in/out) + `Pick` | `--render-mandatory` |
| `--render-all-demos` | Gera `--render-mandatory` + 1/2/3 PF, Ortográfica, Cavalier e Cabinet | `--render-all-demos` |

> **Sobre PNG e Texturas (`external/stb/`):** o formato PPM funciona nativamente sem dependências. Quando `stb_image.h` e `stb_image_write.h` forem adicionados em `external/stb/`, `ImageTexture` e `ImageWriter::savePNG` habilitam PNG/JPG automaticamente via `__has_include`.

---

## Roadmap (Marcos)

- [x] **`M0` — Setup & Contrato Congelado:** CMake, OpenMP, tipos algébricos, contratos `.h`, `Camera` perspectiva, `ImageWriter` PPM e `test_vec3`.
- [x] **`M1`–`M3` (Frente B — Misael):** `PointLight`, `SpotLight`, `DirectionalLight`, `PhongShader`, sombras, `Renderer` OpenMP + SSAA, materiais, `CheckerTexture`, `ImageTexture`, `TestScenes` e `test_octant_validation`.
- [x] **`M1`–`M4` (Frente C — Câmera, Picking, CLI & GUI):** `Camera` Ortográfica/Oblíqua/6-DOF, `CameraPresets` (1/2/3+ PF), `Picker`, `main_cli`, `test_camera_picker` e `GuiApp` em Dear ImGui.
- [x] **`M1`–`M3` (Frente A):** `Mat4::inverse`, `Transform` (translação, rotação X/Y/Z, `Quaternion`, escala, `shear`, `mirror`), `Object3D` (`PivotAnchor`), `Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader`, `test_math` e `test_intersections`.
- [ ] **`M5` — Cenário Temático Final (*TBD*) & Polimento:** definição do tema, montagem de `FinalScene` no 1º octante, modelos `.obj` em `assets/models/`, recalibração final e render de entrega com SSAA $2\times 2$.

---

## Fluxo de Trabalho (Git)

- **Branches:** `main` (marcos estáveis), `develop` (integração) e branches curtas `feat/<modulo>-<tarefa>` / `fix/<modulo>-<bug>`.
- **Commits:** padrão *Conventional Commits*, ex.: `feat(camera): implementa projecoes ortografica e obliqua`.
- **Regras anti-conflito:** manter o contrato congelado alinhado entre os 3 integrantes e manter as listas de fontes no `CMakeLists.txt` em ordem alfabética (1 arquivo por linha).

---

## Documentação Complementar

- [`PLANO.md`](./PLANO.md) — Especificação completa da arquitetura, contratos `.h`, divisão de tarefas, matriz de rastreabilidade e armadilhas de ray casting.
- [`LOG.md`](./LOG.md) — Registro cronológico de desenvolvimento e documentação detalhada por frente (`M0`–`M4`).
- [`CONTRIBUTING.md`](./CONTRIBUTING.md) — Regras de contribuição, fluxo Git e propriedade de pastas por membro.
- [`RELATORIO_MEMBRO_C.md`](./RELATORIO_MEMBRO_C.md) — Explicação detalhada dos arquivos do Membro C e roteiro para a arguição.
