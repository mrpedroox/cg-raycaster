# `cg-raycaster` — Ray Caster em C++17

Motor de **Ray Casting em CPU** desenvolvido em **C++17** com build via **CMake**, paralelização com **OpenMP**, aceleração espacial (BVH plana + cache de AABBs) e interface gráfica interativa em **GLFW + OpenGL3 + Dear ImGui**, criado para o trabalho final da disciplina de **Computação Gráfica (UFC)**.

> **Status atual:** **Projeto 100% concluído e validado (`M0`–`M5`)** — todas as frentes (Membros A, B e C) integradas no cenário temático **Pos Ronda Noturno • Tung Tung Sahur** (`FinalScene`), com todos os requisitos obrigatórios e bônus implementados, 4 suítes de testes passando (`test_vec3`, `test_octant_validation`, `test_camera_picker`, `test_full_project`) e otimizações de renderização interativa em tempo real.

---

## Equipe

- **Pedro Henrique Teixeira Tavares**
- **Misael Lemos Monteiro**
- **Vinicius Viana Lima**

*(A divisão de módulos em 3 frentes paralelas — Membro A, Membro B e Membro C — está detalhada em [`PLANO.md`](./PLANO.md) e [`CONTRIBUTING.md`](./CONTRIBUTING.md).)*

---

## Destaques da Arquitetura

- **Biblioteca central desacoplada (`cg_core`):** nenhuma dependência de janela ou GPU no núcleo. O mesmo motor alimenta:
  - `raycaster_cli` — executável *headless* (obrigatório) que gera os renders oficiais em PPM e executa `pick` no terminal;
  - `raycaster_gui` — **Bancada Raycaster 3D** interativa (`-DCG_BUILD_GUI=ON`, padrão) usando **GLFW 3.4 + OpenGL3 + Dear ImGui v1.91.5** via `FetchContent` (a GPU apenas exibe o framebuffer calculado em CPU via `glTexSubImage2D` e desenha os guias 2D de overlay).
- **Rigor algébrico em tempo de compilação (`math/Vec3.h`):** `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB) são `struct`s distintas — operações inválidas como `Point3 + Point3` são barradas pelo compilador (comprovado por `static_assert` em `tests/test_vec3.cpp`).
- **Precisão `double` (64 bits):** reduz drasticamente *shadow acne* e erros numéricos em interseções de quádricas e malhas.
- **Transformação inversa do raio (`Transform` + `Object3D`):** cada objeto guarda $M$, $M^{-1}$ e $(M^{-1})^T$. Ao intersectar, o raio é transformado para o espaço local **sem normalizar `direction`** (preservando $t_{\text{local}} \equiv t_{\text{world}}$), garantindo suporte automático a translação, rotação X/Y/Z, rotação em eixo arbitrário via **Quatérnios**, escala não-uniforme, **cisalhamento** e **espelhamento de Householder** em todas as primitivas.
- **Aceleração CPU (BVH + `RayAccel` + OpenMP + `occluded`):**
  - `CompositeObject` mantém cache de AABBs dos filhos e uma **BVH binária plana** com travessia *front-to-back* sem alocações na heap;
  - `Scene` prepara cache temporário de AABBs de topo via RAII antes do laço paralelo `#pragma omp parallel for schedule(dynamic, 4)`;
  - `RayAccel` pré-calcula `1.0 / d` uma única vez por raio (zero divisões nos testes de slab) e `Object3D::occluded` / `Mesh::occludedLocal` / `Sphere::occludedLocal` fazem *early-exit* para raios de sombra sem computar normais ou UVs.
- **Validação automática do 1º octante (`Scene::validateFirstOctant()`):** garante em runtime que todos os objetos respeitem estritamente $x > 0,\; y > 0,\; z > 0$, com indicador ao vivo na barra superior da GUI.

### Grafo de Camadas

```mermaid
flowchart BT
    MATH["math (Vec2, Vec3, Point3, Color, Mat4, Quaternion, AABB, RayAccel)"]
    TRANS["transform (Transform)"]
    GEOM["geometry (Ray, HitRecord, Object3D, CompositeObject + BVH, Sphere, Cylinder, Cone, BoundedPlane, Triangle, Mesh)"]
    SCENE["scene (Material, Texture, Lights, Scene, TestScenes, FinalScene)"]
    CAM["camera (Camera, CameraPresets)"]
    RENDER["render (ImageBuffer, PhongShader, Renderer OpenMP + SSAA)"]
    PICK["picking (Picker)"]
    IO["io (ImageTexture, ImageWriter)"]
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
├── CMakeLists.txt                  # Build C++17 + OpenMP + cg_core + raycaster_cli + raycaster_gui + CTest
├── PLANO.md                        # Especificação da arquitetura, contratos e matriz de rastreabilidade
├── LOG.md                          # Log cronológico de desenvolvimento
├── CONTRIBUTING.md                 # Fluxo Git, Conventional Commits e propriedade de pastas
├── RELATORIO_MEMBRO_C.md           # Guia técnico da frente de Câmera, Picking, CLI e GUI
├── README.md                       # Este arquivo
├── assets/
│   ├── models/
│   │   ├── house_roof.obj          # Telhado de duas águas carregado via Mesh::loadOBJ
│   │   └── test_mesh.obj           # Malha .obj de calibração
│   └── textures/
│       ├── pos_ronda_sign.ppm      # Placa "PENTUNGAN / POS RONDA"
│       ├── hazard_stripes.ppm      # Textura listrada de sinalização
│       └── test_grid.ppm           # Textura UV de calibração
├── external/
│   └── stb/                        # Opcional: stb_image.h / stb_image_write.h para PNG/JPG
├── include/cg/
│   ├── math/                       # MathUtils.h, Vec2.h, Vec3.h, Mat4.h, Quaternion.h, AABB.h
│   ├── transform/                  # Transform.h
│   ├── geometry/                   # Ray.h, HitRecord.h, Object3D.h, CompositeObject.h,
│   │                               # Sphere.h, Cylinder.h, Cone.h, BoundedPlane.h, Triangle.h, Mesh.h
│   ├── scene/                      # Texture.h, Material.h, Light.h, PointLight.h, SpotLight.h,
│   │                               # DirectionalLight.h, Scene.h, TestScenes.h, FinalScene.h
│   ├── camera/                     # Camera.h, CameraPresets.h
│   ├── render/                     # ImageBuffer.h, PhongShader.h, Renderer.h
│   ├── picking/                    # Picker.h
│   ├── io/                         # ImageTexture.h, ImageWriter.h
│   └── ui/                         # GuiApp.h
├── src/                            # Implementações correspondentes (.cpp)
├── apps/
│   ├── main_cli.cpp                # Executável CLI (--render-all-demos, --pick, etc.)
│   └── main_gui.cpp                # Executável da Bancada 3D interativa (GUI)
├── tests/
│   ├── test_vec3.cpp               # Tipos algébricos, Ray, AABB e Camera
│   ├── test_octant_validation.cpp  # 1º octante, 4 luzes, Phong, sombras, texturas e render >=500x500
│   ├── test_camera_picker.cpp      # Projeções, 6-DOF, presets 1/2/3 PF e Picker
│   └── test_full_project.cpp       # Mat4::inverse, Quatérnios, 4 primitivas, .obj e FinalScene
├── build/                          # Ignorado pelo Git (artefatos de compilação e executáveis)
└── output/                         # Ignorado pelo Git (imagens .ppm geradas)
```

---

## Checklist do Trabalho e Status Atual

| Categoria | Requisito | Valor | Status Atual |
| :--- | :--- | :---: | :--- |
| **Cenário** | 1º octante ($x,y,z > 0$) com `validateFirstOctant()` | Obrigatório | **Implementado e testado** (`Scene.cpp`, `test_octant_validation`) |
| **Cenário** | Coerência temática (`FinalScene` — Pos Ronda Noturno • Tung Tung Sahur) | Obrigatório | **Implementado e testado** (`FinalScene.cpp`, `test_full_project`) |
| **Objetos** | Esfera, Cilindro, Cone, Malha (`.obj` + procedural) e Plano Limitado | Obrigatório | **Implementado e testado** (`Sphere`, `Cylinder`, `Cone`, `Mesh`, `BoundedPlane`) |
| **Materiais / Textura** | $\ge 4$ materiais distintos e $\ge 1$ textura UV | Obrigatório | **Implementado e testado** (`MaterialLibrary` + `ImageTexture` + `CheckerTexture`) |
| **Transformações** | Translação, Rotação X/Y/Z, Eixo arbitrário (Quatérnios), Escala | Obrigatório | **Implementado e testado** (`Transform.cpp`, `Quaternion.cpp`, `test_full_project`) |
| **Transformações** | Cisalhamento (+0,5) e Espelho em plano arbitrário (+0,5) | Bônus (+1,0) | **Implementado e testado** (`Transform::shear`, `Transform::mirror`) |
| **Iluminação** | Ambiente e Pontual | Obrigatório | **Implementado e testado** (`PointLight`, `PhongShader`) |
| **Iluminação** | Spot (+1,0) e Direcional (+0,5) | Bônus (+1,5) | **Implementado e testado** (`SpotLight`, `DirectionalLight`) |
| **Câmera** | `Eye`, `At`, `Up point`, distância focal $d$, janela `xmin..ymax` | Obrigatório | **Implementado e testado** (`Camera.cpp`, `test_camera_picker`) |
| **Projeções** | Perspectiva + Zoom In / Zoom Out | Obrigatório | **Implementado e testado** (`Camera.cpp`, `CameraPresets`, CLI e GUI) |
| **Projeções** | 1, 2 e 3+ Pontos de Fuga (+1,5), Ortográfica (+0,5), Oblíqua (+0,5) | Bônus (+2,5) | **Implementado e testado** (`Camera.cpp`, `CameraPresets`, CLI e GUI) |
| **Sombras** | Shadow rays com `SHADOW_BIAS` e *early-exit* (`occluded`) | Obrigatório | **Implementado e testado** (`Scene::occluded`, `PhongShader`) |
| **Interatividade** | Função de `Pick` (grupo + sub-peça + coordenada 3D + material) | Obrigatório | **Implementado e testado** (`Picker.cpp`, CLI e GUI) |
| **Interatividade** | Interface Gráfica (GLFW + OpenGL3 + Dear ImGui) | Bônus (+0,5~1,0) | **Implementado e funcional** (`GuiApp.cpp`, `raycaster_gui`) |
| **Saída** | Imagem $\ge 500 \times 500$ pixels por ray casting | Obrigatório | **Implementado e testado** (`Renderer` OpenMP + SSAA, `ImageWriter` PPM) |
| **Acabamento** | Criatividade, cenário completo, SSAA $2\times 2$ e preview interativo 60+ FPS | Bônus (até +1,0) | **Implementado e testado** (`FinalScene`, BVH + OpenMP + SSAA $2\times 2$) |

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

> **Importante:** no Windows, o CMake usa gerador *multi-config*, então passe `--config Release` no build e `-C Release` no `ctest`. Compilar em **`Release`** deixa o ray caster e a GUI ~10× mais rápidos que `Debug`.

#### 1. Configurar e Compilar (GUI + CLI + Testes)
*(Na primeira configuração com GUI habilitada — que é o padrão — o CMake baixa GLFW 3.4 e Dear ImGui v1.91.5 via `FetchContent`, podendo levar 1 a 3 minutos.)*

```cmd
cmake -S . -B build -DCG_BUILD_GUI=ON
cmake --build build --config Release -j
```

*(Caso queira compilar **apenas** o CLI e os testes sem baixar GLFW/ImGui, passe explicitamente `-DCG_BUILD_GUI=OFF`.)*

#### 2. Rodar a Suíte de Testes Unitários (CTest)
```cmd
ctest --test-dir build -C Release --output-on-failure
```

#### 3. Executar a Interface Gráfica Interativa (Recomendado)
```cmd
.\build\Release\raycaster_gui.exe
```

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

# 2. Rodar todos os testes unitários (4 suítes)
ctest --test-dir build --output-on-failure

# 3. Abrir a Bancada 3D interativa (GUI)
./build/raycaster_gui

# 4. Gerar renders oficiais e demos de bônus via CLI (salvos em output/)
./build/raycaster_cli --render-all-demos
```

*(Para compilar **apenas** CLI e testes sem GUI/OpenGL, use `-DCG_BUILD_GUI=OFF` na etapa 1.)*

---

### Controles da Bancada 3D (`raycaster_gui`)

- **Viewport 3D:**
  - **Clique esquerdo:** executa `Pick` exato no pixel clicado, exibe telemetria 3D (grupo, peça, material, ponto no mundo, normal e UV) e seleciona o objeto.
  - **`Alt + Clique esquerdo`:** seleciona diretamente a sub-peça clicada dentro de um `CompositeObject`.
  - **`Shift + Arrastar esquerdo`:** move o objeto selecionado ao vivo (**`+ Ctrl`** move em profundidade).
  - **Botão direito (arrastar)** ou **Setas:** gira a câmera (`yaw` / `pitch`); **`Z / X`:** `roll`.
  - **`W / A / S / D` + `Q / E`:** voo livre 6-DOF da câmera.
  - **Scroll do mouse:** afasta/aproxima suavemente a câmera (*dolly*) em Perspectiva sem distorcer o FOV (**`Ctrl + Scroll`** ajusta o zoom óptico da janela; em Ortográfica/Oblíqua o Scroll ajusta o zoom óptico diretamente).
- **Barra superior:** presets de resolução (`500×500`, `800×600`, `1000×750`), `AA 2×2`, `Sombras`, **`Salvar PNG`** (gera `output/camera_NNN.png` em resolução completa), `Exportar PPM`, `Restaurar`, alternância de tema (`Escuro`/`Claro`), indicador ao vivo do `1º Octante` e tempo de render (`ms`).
- **Barra de guias e projeções:** toggles de guias 3D (`Origem (0,0,0) e Eixos`, `Vetores de Luz`, `Caixa AABB e Pivô`) e presets rápidos (`Vista da Cena`, `1 Fuga`, `2 Fugas`, `3 Fugas`, `Perspectiva`, `Ortográfica`, `Cabinet`, `Cavalier`, `Zoom +`, `Zoom -`).
- **Painel direito (Outliner + Inspetor):**
  - **Outliner:** alterna entre `Objetos na Cena` (com expansão de sub-peças) e `Fontes de Luz`.
  - **`Geometria`:** alterna escopo (`Grupo Inteiro` vs `Sub-peça`), seletor visual **3×3 de Pivô** (`Centro`, `Base Chão`, `Quina`, `Ponto do Pick`, `Origem`, customizado) e as 5 operações (`Mover`, `Girar` X/Y/Z e Quatérnio, `Escalar`, `Cisalhar`, `Espelhar`).
  - **`Aparência`:** edição ao vivo de `Kd`, `Ks`, `Ka`, expoente especular `m`, textura UV e acabamentos rápidos (`Fosco`, `Plástico`, `Ouro Polido`).
  - **`Luzes`:** luz ambiente, cor do céu, criação/remoção dinâmica de fontes (`Pontual`, `Spot`, `Direcional`) e edição ao vivo de posição, alvo, abertura de cone e intensidade.
  - **`Câmera`:** edição numérica de `Eye`, `At`, `Up Point`, distância focal `d`, janela `[xmin, xmax] × [ymin, ymax]`, parâmetros oblíquos (`L` e `α`), velocidade de navegação e botão **`Salvar Imagem PNG da Câmera`**.

---

### Opções do `raycaster_cli`

| Flag | Descrição | Exemplo |
| :--- | :--- | :--- |
| `--help` | Exibe ajuda completa | `--help` |
| `--list-scenes` | Lista o cenário disponível no 1º octante | `--list-scenes` |
| `--scene <sahur>` | Seleciona o cenário (padrão: `sahur` — Pos Ronda Noturno) | `--scene sahur` |
| `--preset <slug>` | Aplica preset (`default`, `zoom-in`, `zoom-out`, `1pf`, `2pf`, `3pf`, `ortho`, `cavalier`, `cabinet`) | `--preset 2pf` |
| `--width <W>` / `--height <H>` | Define resolução da imagem (padrão `800×600`) | `--width 1000 --height 750` |
| `--spp <1\|2>` | Subamostragem SSAA ($1\times 1$ ou $2\times 2$) | `--spp 2` |
| `--no-shadows` | Desativa *shadow rays* | `--no-shadows` |
| `--out <arquivo.ppm\|.png>` | Caminho do arquivo PPM ou PNG de saída (padrão `output/render_default.ppm`) | `--out output/camera.png` |
| `--pick <px> <py>` | Executa `Pick` no pixel `(px, py)` e imprime detalhes no console | `--pick 400 300` |
| `--render-mandatory` | Gera renders obrigatórios ($\ge 500\times 500$, zoom in/out) + `Pick` | `--render-mandatory` |
| `--render-all-demos` | Gera `--render-mandatory` + 1/2/3 PF, Ortográfica, Cavalier e Cabinet | `--render-all-demos` |

> **Sobre PNG e Texturas (`external/stb/`):** tanto **PPM** quanto **PNG** (`ImageWriter::savePNG`, botão **`Salvar PNG`** na GUI e `--out arquivo.png` no CLI) funcionam **nativamente em C++17 sem dependências externas**. Caso `stb_image.h` seja adicionado em `external/stb/`, `ImageTexture` também habilita leitura de texturas PNG/JPG automaticamente via `__has_include`.

---

## Roadmap (Marcos)

- [x] **`M0` — Setup & Contrato Congelado:** CMake, OpenMP, tipos algébricos, contratos `.h`, `Camera` perspectiva, `ImageWriter` PPM e `test_vec3`.
- [x] **`M1`–`M3` (Frente A — Matemática, Transformações & Primitivas):** `Mat4::inverse`, `Transform` (translação, rotação X/Y/Z, `Quaternion`, escala, `shear`, `mirror`), `Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh` (`.obj` + box/pyramid) e `CompositeObject`.
- [x] **`M1`–`M3` (Frente B — Cena, Iluminação, Materiais & Render):** `PointLight`, `SpotLight`, `DirectionalLight`, `PhongShader`, sombras, `Renderer` OpenMP + SSAA, materiais, `CheckerTexture`, `ImageTexture`, `TestScenes` e `test_octant_validation`.
- [x] **`M1`–`M4` (Frente C — Câmera, Picking, CLI & GUI):** `Camera` Ortográfica/Oblíqua/6-DOF, `CameraPresets` (1/2/3+ PF), `Picker`, `main_cli`, `test_camera_picker` e `GuiApp` (Bancada 3D em Dear ImGui).
- [x] **`M5` — Cenário Temático Final & Otimizações:** montagem do cenário **Pos Ronda Noturno • Tung Tung Sahur** (`FinalScene`) no 1º octante, `test_full_project`, BVH plana em `CompositeObject`, `RayAccel`, *early-exit* `occluded` para sombras e arrasto interativo fluido na GUI.

---

## Fluxo de Trabalho (Git)

- **Branches:** `main` (marcos estáveis), `develop` (integração) e branches curtas `feat/<modulo>-<tarefa>` / `fix/<modulo>-<bug>` / `versao-otimizada`.
- **Commits:** padrão *Conventional Commits*, ex.: `perf: acelera ray casting (BVH, AABB, occluded) e fluidez de arrasto na GUI`.
- **Regras anti-conflito:** manter as listas de fontes no `CMakeLists.txt` em ordem alfabética (1 arquivo por linha) e nunca commitar `build/`, `output/` ou binários compilados (`.exe`, `.o`, `.a`).

---

## Documentação Complementar

- [`PLANO.md`](./PLANO.md) — Especificação completa da arquitetura, contratos `.h`, divisão de tarefas, matriz de rastreabilidade e armadilhas de ray casting.
- [`LOG.md`](./LOG.md) — Registro cronológico de desenvolvimento e documentação detalhada por frente.
- [`CONTRIBUTING.md`](./CONTRIBUTING.md) — Regras de contribuição, fluxo Git e propriedade de pastas por membro.
- [`RELATORIO_MEMBRO_C.md`](./RELATORIO_MEMBRO_C.md) — Explicação detalhada dos módulos de Câmera, Picking, CLI e GUI.
