# `cg-raycaster` — Ray Caster em C++17

Motor de **Ray Casting em CPU** desenvolvido em **C++17** com build via **CMake** e paralelização com **OpenMP**, criado para o trabalho final da disciplina de **Computação Gráfica**.

> **Status atual:** **Marco `M0` concluído** (Setup CMake, Contrato Congelado, Câmera Perspectiva, `ImageWriter` PPM, testes unitários passando e render de teste `500×500` gerado).  
> **Estratégia:** *Engine-First* — todo o motor central (`cg_core`) é agnóstico de cenário e 100% desacoplado da interface gráfica; o tema do cenário final permanece em aberto (*TBD*) até a conclusão do motor.

---

## Equipe

- **Pedro Henrique Teixeira Tavares**
- **Misael Lemos Monteiro**
- **Vinicius Viana Lima**

*(A divisão de módulos em 3 frentes paralelas — Membro A, Membro B e Membro C — está detalhada em [`PLANO.md`](./PLANO.md).)*

---

## Destaques da Arquitetura

- **Biblioteca central desacoplada (`cg_core`):** nenhuma dependência de janela ou GPU no núcleo. O mesmo motor alimenta:
  - `raycaster_cli` — executável *headless* (obrigatório) que gera os renders oficiais e executa `pick` no terminal;
  - `raycaster_gui` — executável interativo opcional (`-DCG_BUILD_GUI=ON`, previsto para o Marco `M4`) usando **GLFW + OpenGL3 + Dear ImGui** via `FetchContent`.
- **Rigor algébrico em tempo de compilação (`math/Vec3.h`):** `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB) são `struct`s distintas — operações inválidas como `Point3 + Point3` são barradas pelo compilador (comprovado por `static_assert` em `tests/test_vec3.cpp`).
- **Precisão `double` (64 bits):** reduz drasticamente *shadow acne* e erros numéricos em interseções de quádricas e malhas.
- **Transformação inversa do raio (`Transform` + `Object3D`):** cada objeto guarda $M$, $M^{-1}$ e $(M^{-1})^T$. Ao intersectar, o raio é transformado para o espaço local **sem normalizar `direction`** (preservando $t_{\text{local}} \equiv t_{\text{world}}$), garantindo suporte automático a escala não-uniforme, cisalhamento e espelhamento em todas as primitivas.
- **Padrão Composite (`CompositeObject`):** agrupa primitivas sob uma mesma transformação com `AABB` própria, preservando `rootObject` e `object` no `HitRecord` para o `Pick` e mantendo auto-sombreamento interno.
- **Validação automática do 1º octante (`Scene::validateFirstOctant()`):** garante em runtime que todos os objetos respeitem estritamente $x > 0,\; y > 0,\; z > 0$.
- **Paralelização CPU com OpenMP** e resolução de caminhos de assets via `CG_ASSETS_DIR` (independente do diretório de execução).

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
├── CMakeLists.txt           # Build C++17 + OpenMP + cg_core + raycaster_cli + CTest
├── PLANO.md                 # Arquitetura completa, contratos, divisão e matriz de rastreabilidade
├── LOG.md                   # Log cronológico e documentação detalhada arquivo por arquivo
├── README.md                # Este arquivo
├── external/
│   └── stb/                 # Onde colocar stb_image.h / stb_image_write.h (M2+)
├── include/cg/
│   ├── math/                # MathUtils.h, Vec2.h, Vec3.h, Mat4.h, AABB.h
│   ├── transform/           # Transform.h
│   ├── geometry/            # Ray.h, HitRecord.h, Object3D.h, CompositeObject.h
│   ├── scene/               # Texture.h, Material.h, Light.h, Scene.h
│   ├── camera/              # Camera.h
│   ├── render/              # ImageBuffer.h, Renderer.h
│   ├── picking/             # Picker.h
│   └── io/                  # ImageWriter.h
├── src/                     # Implementações correspondentes (.cpp)
├── apps/
│   └── main_cli.cpp         # Executável CLI (render de teste M0 em 500x500)
├── tests/
│   └── test_vec3.cpp        # Testes unitários (tipos, Vec3/Point3/Color, Ray, AABB, Camera)
├── build/                   # Ignorado pelo Git (artefatos de compilação)
└── output/                  # Ignorado pelo Git (imagens .ppm / .png geradas)
```

---

## Checklist do Trabalho e Status Atual

| Categoria | Requisito | Valor | Marco | Status Atual |
| :--- | :--- | :---: | :---: | :--- |
| **Cenário** | 1º octante ($x,y,z > 0$) com `validateFirstOctant()` | Obrigatório | M0–M2 | Validador implementado (`Scene.cpp`) |
| **Cenário** | Coerência temática (`FinalScene`) | Obrigatório | M5 | Em aberto (*TBD*) |
| **Objetos** | Esfera, Cilindro, Cone, Malha (`.obj` + procedural) | Obrigatório | M1–M2 | Contrato pronto (`Object3D`, `CompositeObject`) |
| **Materiais / Textura** | $\ge 4$ materiais distintos e $\ge 1$ textura UV | Obrigatório | M2 | Contratos prontos (`Material.h`, `Texture.h`) |
| **Transformações** | Translação, Rotação X/Y/Z, Rotação eixo arbitrário (Quatérnios), Escala | Obrigatório | M1–M2 | Infraestrutura pronta (`Transform.h/.cpp`) |
| **Transformações** | Cisalhamento (+0,5) e Espelho em plano arbitrário (+0,5) | Bônus (+1,0) | M3 | Assinaturas congeladas em `Transform.h` |
| **Iluminação** | Ambiente e Pontual | Obrigatório | M1 | Contrato pronto (`Light.h`, `Scene`) |
| **Iluminação** | Spot (+1,0) e Direcional (+0,5) | Bônus (+1,5) | M3 | Interface polimórfica `Light::sampleLi` pronta |
| **Câmera** | `Eye`, `At`, `Up point`, distância focal $d$, janela `xmin..ymax` | Obrigatório | M0–M1 | **Implementado** (`Camera.cpp`) |
| **Projeções** | Perspectiva + Zoom In / Zoom Out | Obrigatório | M0–M1 | **Implementado** (`Camera.cpp`) |
| **Projeções** | 1, 2 e 3+ Pontos de Fuga (+1,5), Ortográfica (+0,5), Oblíqua (+0,5) | Bônus (+2,5) | M3 | Planejado |
| **Sombras** | Shadow rays com bias (`SHADOW_BIAS`) | Obrigatório | M1 | `Scene::occluded` pronto; `PhongShader` em M1 |
| **Interatividade** | Função de `Pick` | Obrigatório | M2 | Contrato pronto (`Picker.h`) |
| **Interatividade** | Interface Gráfica (GLFW + OpenGL3 + Dear ImGui) | Bônus (+0,5~1,0) | M4 | Planejado (`-DCG_BUILD_GUI=ON`) |
| **Saída** | Imagem $\ge 500 \times 500$ pixels por ray casting | Obrigatório | M0–M1 | **Funcional em PPM** (`500×500` em `main_cli.cpp`) |
| **Acabamento** | Criatividade e beleza (+ SSAA $2\times 2$) | Bônus (até +1,0) | M5 | Planejado |

---

## Como Compilar, Testar e Executar

### Pré-requisitos
- Compilador com suporte a **C++17** e **OpenMP** (`g++` $\ge 9$, `clang++` $\ge 10$ ou MSVC 2019+);
- **CMake** $\ge 3.16$.

No Ubuntu / Debian:
```bash
sudo apt update && sudo apt install build-essential cmake
```

### Opção 1 — Build Oficial com CMake (Recomendado)
```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/raycaster_cli
```

### Opção 2 — Build Direto com `g++` (Sem CMake)
```bash
mkdir -p build

g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -fopenmp \
  -Iinclude -Iexternal/stb -DCG_ASSETS_DIR=\"assets\" \
  src/camera/Camera.cpp src/geometry/CompositeObject.cpp src/geometry/Object3D.cpp \
  src/io/ImageWriter.cpp src/math/Mat4.cpp src/render/ImageBuffer.cpp \
  src/scene/Scene.cpp src/transform/Transform.cpp \
  tests/test_vec3.cpp -o build/test_vec3

g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -fopenmp \
  -Iinclude -Iexternal/stb -DCG_ASSETS_DIR=\"assets\" \
  src/camera/Camera.cpp src/geometry/CompositeObject.cpp src/geometry/Object3D.cpp \
  src/io/ImageWriter.cpp src/math/Mat4.cpp src/render/ImageBuffer.cpp \
  src/scene/Scene.cpp src/transform/Transform.cpp \
  apps/main_cli.cpp -o build/raycaster_cli

./build/test_vec3
./build/raycaster_cli
```

### Resultado Esperado (Marco `M0`)
- `./build/test_vec3` imprime: `[PASS] Todos os testes unitarios de M0 passaram!`
- `./build/raycaster_cli` gera **`output/m0_camera_rays.ppm`** (`500×500` px, formato P6 binário, `750015` bytes), exibindo um gradiente RGB suave correspondente às direções normalizadas dos raios da câmera.
- Para abrir a imagem no Linux:
  ```bash
  xdg-open output/m0_camera_rays.ppm
  ```

> **Sobre PNG e Texturas (`external/stb/`):** o formato PPM funciona nativamente sem dependências. Quando forem adicionados `stb_image.h` e `stb_image_write.h` em `external/stb/` (Marco `M2`), `ImageWriter::savePNG` é habilitado automaticamente via `__has_include`.

---

## Roadmap (Marcos)

- [x] **`M0` — Setup & Contrato Congelado:** CMake, OpenMP, tipos algébricos, contratos `.h`, `Camera` perspectiva, `ImageWriter` PPM, `test_vec3` e `m0_camera_rays.ppm`.
- [ ] **`M1` — Core do Ray Caster:** `Mat4::inverse`, `Transform::translate/scale`, `Sphere`, `PointLight`, `AmbientLight`, `PhongShader`, sombras e Zoom In/Out.
- [ ] **`M2` — Motor Obrigatório Completo:** `Quaternion`, rotações, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`/`Mesh`/`ObjLoader`, 4 materiais, `ImageTexture`, `Picker` CLI e `TestScenes`.
- [ ] **`M3` — Bônus do Motor:** `SpotLight`, `DirectionalLight`, `shear`, `mirror`, `Orthographic`, `Oblique`, presets de 1/2/3+ pontos de fuga e navegação 6-DOF.
- [ ] **`M4` — Interface Gráfica:** `GuiApp` em GLFW + OpenGL3 + Dear ImGui com `Pick` interativo e controles ao vivo.
- [ ] **`M5` — Cenário Temático Final (*TBD*) & Polimento:** definição do tema, montagem de `FinalScene` no 1º octante e render final em alta resolução com SSAA $2\times 2$.

---

## Fluxo de Trabalho (Git)

- **Branches:** `main` (marcos estáveis), `develop` (integração) e branches curtas `feat/<modulo>-<tarefa>` / `fix/<modulo>-<bug>`.
- **Commits:** padrão *Conventional Commits*, ex.: `feat(geometry): implementa intersecao de esfera`.
- **Regras anti-conflito:** manter o contrato congelado alinhado entre os 3 integrantes e manter as listas de fontes no `CMakeLists.txt` em ordem alfabética (1 arquivo por linha).

---

## Documentação Complementar

- [`PLANO.md`](./PLANO.md) — Especificação completa da arquitetura, contratos `.h`, divisão de tarefas, matriz de rastreabilidade e armadilhas de ray casting.
- [`LOG.md`](./LOG.md) — Registro cronológico de desenvolvimento e explicação detalhada de cada arquivo do repositório.
