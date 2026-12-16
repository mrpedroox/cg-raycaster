# Relatório Técnico e Guia de Apresentação — Frente do Membro C (`M1`–`M4`)

> **Escopo deste documento:** catalogar **todas as entregas do Membro C** implementadas até o momento (`Camera`, `CameraPresets`, `Picker`, `main_cli`, `test_camera_picker`, `GuiApp` em Dear ImGui + GLFW + OpenGL3 e build via `CMakeLists.txt`), explicar detalhadamente o papel e a matemática de **cada arquivo** e servir como **roteiro prático para a arguição** com o professor.

---

## 1. Visão Geral e Rastreabilidade do Enunciado

A frente do **Membro C** é responsável por toda a camada de **Câmera, Projeções, Picking, CLI e Interface Gráfica**, consumindo o núcleo `cg_core` de forma 100% desacoplada das primitivas finais do Membro A.

### 1.1. Requisitos Cobertos pelo Membro C

| ID | Requisito do Enunciado | Tipo / Valor | Arquivos Responsáveis | Status |
| :--- | :--- | :---: | :--- | :---: |
| **2.1.1** | Câmera: Posição (`Eye`) | Obrigatório | `include/cg/camera/Camera.h`, `src/camera/Camera.cpp` | Concluído |
| **2.1.2** | Câmera: Direcionamento (`At point`) | Obrigatório | `include/cg/camera/Camera.h`, `src/camera/Camera.cpp` | Concluído |
| **2.1.3** | Câmera: Orientação (`Up point`) | Obrigatório | `include/cg/camera/Camera.h`, `src/camera/Camera.cpp` | Concluído |
| **2.2.1** | Câmera: Distância focal ($d$) | Obrigatório | `include/cg/camera/Camera.h`, `src/camera/Camera.cpp` | Concluído |
| **2.2.2** | Câmera: Campo de visão (`xmin, xmax, ymin, ymax`) | Obrigatório | `include/cg/camera/Camera.h`, `src/camera/Camera.cpp` | Concluído |
| **3.1** | Projeção Perspectiva | Obrigatório | `src/camera/Camera.cpp`, `apps/main_cli.cpp` | Concluído |
| **3.1.1.1** | Aumentar campo de visão (*Zoom Out*) | Obrigatório | `Camera::zoom`, `CameraPresets`, `GuiApp`, `main_cli` | Concluído |
| **3.1.1.2** | Diminuir campo de visão (*Zoom In*) | Obrigatório | `Camera::zoom`, `CameraPresets`, `GuiApp`, `main_cli` | Concluído |
| **3.1.2.1** | Perspectiva com 1 ponto de fuga | **Bônus (+0,5)** | `CameraPresets`, `main_cli`, `GuiApp` | Concluído |
| **3.1.2.2** | Perspectiva com 2 pontos de fuga | **Bônus (+0,5)** | `CameraPresets`, `main_cli`, `GuiApp` | Concluído |
| **3.1.2.3** | Perspectiva com 3 ou mais pontos de fuga | **Bônus (+0,5)** | `CameraPresets`, `main_cli`, `GuiApp` | Concluído |
| **3.2** | Projeção Ortográfica | **Bônus (+0,5)** | `Camera::generateRay`, `CameraPresets`, `GuiApp` | Concluído |
| **3.3** | Projeção Oblíqua (Cavalier / Cabinet) | **Bônus (+0,5)** | `Camera::generateRay`, `CameraPresets`, `GuiApp` | Concluído |
| **5.1** | Interatividade: função de `Pick` | Obrigatório | `include/cg/picking/Picker.h`, `src/picking/Picker.cpp`, `GuiApp`, `main_cli` | Concluído |
| **5.2** | Uso de Interface Gráfica | **Bônus (+0,5 a +1,0)** | `include/cg/ui/GuiApp.h`, `src/ui/GuiApp.cpp`, `apps/main_gui.cpp` | Concluído |

> **Total da frente do Membro C:** 100% dos requisitos obrigatórios de câmera, projeções e `Pick` + **+3,0 a +3,5 pontos em bônus** já implementados e validados.

### 1.2. Evidências de Validação Obtidas

- **Compilação limpa (MSVC 19.51 `/W4`, C++17, OpenMP 2.0):** `cg_core`, `raycaster_cli`, `raycaster_gui` e os 5 executáveis de teste compilaram sem erros em `Release`.
- **Testes automatizados (`ctest --test-dir build -C Release --output-on-failure`):** **5/5 passaram (`100% tests passed`)** (`test_vec3`, `test_math`, `test_intersections`, `test_octant_validation` e `test_camera_picker`, incluindo `testProjectPointRoundTrip`).
- **Execução CLI (`raycaster_cli.exe --pick 400 300 --out output/verify_cli.ppm`):** validação `[OK][1o Octante]` aprovada, `Pick` sobre `Sphere_Gold_Metal` validado e imagem `800×600` gerada em **84 ms**. *(Na bateria anterior `--render-all-demos`, os 9 renders `800×600` em `output/*.ppm` também foram validados.)*
- **Execução GUI (`raycaster_gui.exe` em `Release`):** janela aberta e validada visualmente em execução anterior (~19 ms por frame final em CPU + OpenMP) e recompilada em `Release` com os novos seletores de pivô arbitrário, alvo da `SpotLight` e guias visuais (Origem/Luzes/Pivô) sobre o viewport.

---

## 2. Arquitetura e Fluxo de Dados do Membro C

```mermaid
flowchart LR
    CAM["Camera + CameraPresets"] --> REN["Renderer (CPU + OpenMP)"]
    CAM --> PICK["Picker (px + 0.5, py + 0.5)"]
    SCENE["Scene (Luzes + Objetos)"] --> REN
    SCENE --> PICK
    REN --> BUF["ImageBuffer (RGBA8 / RGB8)"]
    BUF --> CLI["raycaster_cli -> .ppm (output/)"]
    BUF --> GUI["GuiApp (glTexSubImage2D -> ImGui::Image)"]
    PICK --> CLI
    PICK --> GUI
```

**Ponto fundamental para explicar na arguição:** o OpenGL na GUI **não** faz rasterização nem ray tracing na GPU. Todo o cálculo dos raios, interseções, sombras e Phong acontece **100% na CPU** dentro de `Renderer::render(...)` paralelizado com **OpenMP**. O OpenGL apenas exibe o `ImageBuffer` como uma textura 2D dentro de `ImGui::Image`.

---

## 3. Explicação Detalhada Arquivo por Arquivo

### 3.1. `include/cg/camera/Camera.h` e `src/camera/Camera.cpp`
Responsáveis pelo modelo matemático da câmera virtual, sistema de coordenadas da câmera, geração de raios nas 3 projeções e navegação 6-DOF.

- **Sistema de Coordenadas da Câmera (`setLookAt`):**
  - Recebe `eye` ($E$), `at` ($A$) e `upPoint` ($U_p$).
  - **Detalhe importante cobrado pelo professor:** `upPoint` é tratado rigorosamente como um **ponto no mundo**, e não como vetor:
    $$\mathbf{v}_{\text{up}} = U_p - E$$
  - Constrói a base ortonormal destrógira $(\mathbf{i}_c, \mathbf{j}_c, \mathbf{k}_c)$:
    $$\mathbf{k}_c = \frac{E - A}{\|E - A\|}, \qquad \mathbf{i}_c = \frac{\mathbf{v}_{\text{up}} \times \mathbf{k}_c}{\|\mathbf{v}_{\text{up}} \times \mathbf{k}_c\|}, \qquad \mathbf{j}_c = \mathbf{k}_c \times \mathbf{i}_c$$
    *(A câmera olha na direção $-\mathbf{k}_c$.)*
  - Valida degenerescências (`eye == at` ou `upPoint - eye` colinear ao eixo de visada).
  - Também expõe `setLookAtWithUpVector(eye, at, upVector)` como atalho explícito (`upPoint = eye + upVector`).
- **Janela de Visão e Zoom (`setWindow`, `zoom`):**
  - Armazena distância focal $d$ (`focalDistance`) e limites `[xmin, xmax] × [ymin, ymax]`.
  - `zoom(factor)` preserva o centro da janela $(c_x, c_y)$ e divide metade da largura/altura por `factor`:
    - `factor > 1.0` diminui a janela $\rightarrow$ **Zoom In** (`3.1.1.2`).
    - `0 < factor < 1.0` aumenta a janela $\rightarrow$ **Zoom Out** (`3.1.1.1`).
  - Getters aditivos (`at()`, `upPoint()`, `xmin()`, `xmax()`, `ymin()`, `ymax()`, `obliqueScaleL()`, `obliqueAngleRad()`) permitem à GUI sincronizar e editar qualquer parâmetro ao vivo.
- **Mapeamento Pixel $\rightarrow$ Coordenada da Janela (`generateRay`):**
  - Para `pixelX` em `[0, W]` e `pixelY` em `[0, H]` com origem no canto superior esquerdo:
    $$x_c = x_{\min} + \frac{\text{pixelX}}{W}(x_{\max} - x_{\min}), \qquad y_c = y_{\max} - \frac{\text{pixelY}}{H}(y_{\max} - y_{\min})$$
  - **Perspectiva (`ProjectionType::Perspective`):**
    - Origem: $E$; Direção: $\text{normalize}(x_c\mathbf{i}_c + y_c\mathbf{j}_c - d\mathbf{k}_c)$.
  - **Ortográfica (`ProjectionType::Orthographic`, bônus +0,5):**
    - Raios paralelos com origem sobre o plano da janela: $O = E + x_c\mathbf{i}_c + y_c\mathbf{j}_c$ e direção constante $-\mathbf{k}_c$.
  - **Oblíqua (`ProjectionType::Oblique`, bônus +0,5):**
    - Origem sobre o plano da janela: $O = E + x_c\mathbf{i}_c + y_c\mathbf{j}_c$.
    - Direção paralela inclinada por fator $L$ e ângulo $\alpha$:
      $$\mathbf{d} = \text{normalize}\big(-\mathbf{k}_c - (L\cos\alpha)\mathbf{i}_c - (L\sin\alpha)\mathbf{j}_c\big)$$
    - **Cavalier:** $L = 1.0$ (profundidade sem encurtamento); **Cabinet:** $L = 0.5$ (profundidade reduzida pela metade); quando $L = 0$, degenera exatamente para Ortográfica.
- **`Camera::projectPoint` (projeção 3D $\rightarrow$ 2D):** implementa a inversa exata de `generateRay` para os três modos (`Perspective`, `Orthographic` e `Oblique`), retornando `false` quando o ponto está atrás do plano da câmera ($z_{\text{front}} \le 10^{-4}$). É usada pelo `GuiApp` para desenhar os guias visuais de origem `(0,0,0)`, luzes e pivô diretamente sobre o viewport.
- **Navegação 6-DOF (`moveLocal`, `pitch`, `yaw`, `roll`):**
  - `moveLocal(dRight, dUp, dForward)` desloca `m_eye`, `m_at` e `m_upPoint` juntos na base local $(\mathbf{i}_c, \mathbf{j}_c, -\mathbf{k}_c)$.
  - `pitch`, `yaw` e `roll` usam a **fórmula de rotação de Rodrigues** (`rotateAroundAxis`) em torno de $\mathbf{i}_c$, $\mathbf{j}_c$ e $-\mathbf{k}_c$, re-ortonormalizam os eixos com produto vetorial para evitar erro acumulado e mantêm `m_at` e `m_upPoint` coerentes.

---

### 3.2. `include/cg/camera/CameraPresets.h` e `src/camera/CameraPresets.cpp`
Centraliza as configurações calibradas no 1º octante ($x, y, z > 0$) para demonstrar todos os itens obrigatórios e de bônus de câmera/projeção com 1 chamada (ou 1 clique na GUI).

- **Enum `CameraPresetId`:** `DefaultPerspective`, `ZoomIn`, `ZoomOut`, `OnePointPerspective`, `TwoPointPerspective`, `ThreePointPerspective`, `Orthographic`, `ObliqueCavalier`, `ObliqueCabinet`.
- **Fundamento geométrico dos Pontos de Fuga (bônus +1,5):**
  Para arestas alinhadas aos eixos do mundo $(X_w, Y_w, Z_w)$, o número de pontos de fuga é igual ao número de componentes não-nulos do vetor $\mathbf{k}_c = \text{normalize}(E - A)$:
  1. **`OnePointPerspective` (+0,5):** $E=(6.0, 3.8, 15.0)$, $A=(6.0, 3.8, 5.5) \implies \mathbf{k}_c = (0, 0, 1)$ (apenas $Z_w$ converge).
  2. **`TwoPointPerspective` (+0,5):** $E=(14.0, 3.8, 14.0)$, $A=(5.5, 3.8, 5.5) \implies E_y = A_y \implies k_y = 0$ (arestas verticais continuam paralelas; $X_w$ e $Z_w$ convergem).
  3. **`ThreePointPerspective` (+0,5):** $E=(13.8, 9.2, 13.8)$, $A=(5.5, 2.5, 5.5) \implies k_x, k_y, k_z \neq 0$ (todos os 3 eixos principais convergem; objetos rotacionados adicionam pontos extras).
- **Centralização da janela oblíqua:** em `ObliqueCavalier` e `ObliqueCabinet`, desloca o centro da janela por $(c_x, c_y) = (6.5\,L\cos\alpha,\; 6.5\,L\sin\alpha)$ para que o centro da cena à distância $6.5$ caia exatamente no centro da imagem.
- **Utilitários CLI/GUI:** `presetName(id)`, `presetSlug(id)` e `parseSlug(slug, outId)`.

---

### 3.3. `include/cg/picking/Picker.h` e `src/picking/Picker.cpp`
Implementa a função obrigatória de **Pick** (`5.1`).

- **`Picker::pick(pixelX, pixelY, imageWidth, imageHeight, camera, scene)`:**
  - Valida os limites `[0, imageWidth) × [0, imageHeight)`.
  - Gera o raio passando pelo centro do pixel `(pixelX + 0.5, pixelY + 0.5)` via `camera.generateRay(...)` — **exatamente a mesma convenção do `Renderer`**, garantindo que o clique na tela bata exatamente no pixel renderizado.
  - Executa `scene.intersect(ray, EPSILON, INF, result.record)` e preenche `PickResult { hit, record }`, devolvendo:
    - `record.rootObject` (grupo semântico raiz, ex.: `CompositeObject`);
    - `record.object` (primitiva folha atingida);
    - `record.material` (material do ponto);
    - `record.point`, `record.normal`, `record.t`, `(record.u, record.v)`.

---

### 3.4. `apps/main_cli.cpp`
Executável *headless* (`raycaster_cli`) para geração automatizada de imagens, validação em lote e testes via terminal.

- **Flags suportadas:**
  - `--scene <primitives|box>`: alterna entre `TestScenes::buildPrimitivesAndTexture` e `TestScenes::buildCalibrationBox`.
  - `--preset <slug>`: aplica qualquer `CameraPresetId` (`default`, `zoom-in`, `zoom-out`, `1pf`, `2pf`, `3pf`, `ortho`, `cavalier`, `cabinet`).
  - `--width <W>` / `--height <H>` / `--spp <1|2>` / `--no-shadows` / `--out <caminho.ppm>`.
  - `--pick <px> <py>`: executa `Picker::pick` e imprime `rootObject`, `object`, `material`, `t`, `point`, `normal`, `uv` e `worldBounds`.
  - `--render-mandatory`: valida 1º octante, gera `m2_primitives_default.ppm`, `m2_zoom_in.ppm`, `m2_zoom_out.ppm` (mínimo `500×500`) e imprime 5 exemplos de `Pick`.
  - `--render-all-demos`: executa `--render-mandatory` + gera as 6 demonstrações de bônus `M3` (`1p`, `2p`, `3p`, `ortografica`, `cavalier`, `cabinet`).
- **Validação automática:** chama `scene.validateFirstOctant()` antes de renderizar.

---

### 3.5. `tests/test_camera_picker.cpp`
Suíte unitária executada pelo **CTest** cobrindo integralmente o módulo do Membro C:

1. **`testWindowGettersAndZoom`:** valida getters (`at`, `upPoint`, `xmin..ymax`) e invariância do centro da janela sob `zoom(2.0)` e `zoom(0.5)`.
2. **`testOrthographicProjection`:** verifica raios paralelos a $-\mathbf{k}_c$ e origens exatas nos cantos e centro da janela.
3. **`testObliqueProjection`:** verifica degeneração para ortográfica com $L = 0$, paralelismo dos raios e interseção exata de $(0, 0, -1)$ na janela em $(L\cos\alpha,\; L\sin\alpha)$.
4. **`testSixDofNavigation`:** testa `moveLocal` e rotações acumuladas (`4 × 90°`) em `yaw`, `pitch` e `roll`, verificando ortonormalidade e retorno exato à base inicial.
5. **`testCameraPresetsVanishingPointsAndOctant`:** garante que todos os presets posicionam a câmera estritamente no 1º octante e satisfazem as propriedades geométricas de $\mathbf{k}_c$ para 1, 2 e 3+ pontos de fuga.
6. **`testPicker`:** confirma acerto na esfera dourada central (com `point` no 1º octante e ponteiros não-nulos), fundo retornando `hit == false` e coordenadas fora da imagem retornando `hit == false`.
7. **`testProjectPointRoundTrip`:** valida a ida-e-volta (`projectPoint` $\rightarrow$ `generateRay`) nas projeções Perspectiva, Ortográfica e Oblíqua, além da rejeição de pontos atrás da câmera.

---

### 3.6. `include/cg/ui/GuiApp.h`, `src/ui/GuiApp.cpp` e `apps/main_gui.cpp`
Interface gráfica interativa (**GLFW + OpenGL3 + Dear ImGui**) projetada especificamente para demonstrar **todos os requisitos da arguição ao vivo sem precisar editar nem recompilar código**:

- **Viewport + Preview Adaptativo + Pick Visual + Overlays 3D (`drawViewportPanel`):**
  - Converte `ImageBuffer::toRGBA8()` e atualiza a textura OpenGL (`glTexImage2D` / `glTexSubImage2D`).
  - Mantém a proporção da imagem dentro da janela mesmo ao redimensionar.
  - Durante navegação contínua ou sliders (`interactiveMove = true`), renderiza preview rápido em `240px` de largura (`spp = 1`); após **150 ms** ocioso, refina automaticamente para a resolução final configurada (`500×500`, `640×480`, `800×600` ou `1000×800`, com ou sem SSAA `2×2`).
  - **Clique esquerdo** converte a posição do mouse relativa ao retângulo exato de `ImGui::Image` (`GetItemRectMin`/`Max`), chama `Picker::pick`, seleciona o objeto e desenha uma **mira amarela** no ponto clicado.
  - **Guias Visuais no Viewport (`ImDrawList` via `Camera::projectPoint` com clipping frontal):**
    - **Origem `(0,0,0)` e Eixos XYZ:** desenha setas RGB em `(0,0,0)` (`+X`, `+Y`, `+Z`) com rótulo `O(0,0,0)` + **mini-bússola** fixa no canto inferior esquerdo;
    - **Luzes:** mostra posição de `PointLight` (`Pt`), posição + seta de direção + 4 arestas do cone de abertura externa de `SpotLight` (`Spot`) e seta de propagação de `DirectionalLight` (`Dir`);
    - **Pivô ativo:** marcador losango magenta (`Pivo`) na coordenada atual de rotação/escala/cisalhamento.
  - **Navegação 6-DOF fluida (`handleKeyboardNavigation` + arrasto direito):** `W/S` (frente/trás), `A/D` (esquerda/direita), `Q/E` (baixo/cima), setas ou botão direito do mouse (`yaw`/`pitch`), `Z/X` (`roll`), bloqueada automaticamente quando algum campo numérico está sendo digitado (`WantTextInput`).
- **Painel Esquerdo com 4 Abas:**
  1. **Barra Superior fixa:** badge `[OK] 1o Octante (x, y, z > 0)` (ou alerta com tooltip detalhado se algum objeto sair do 1º octante) + tempo de render em `ms`.
  2. **Aba `Cena`:** alterna entre cenas de teste, presets de resolução (`500×500` a `1000×800`), SSAA `2×2`, liga/desliga sombras, exporta `output/gui_export.ppm` e controla os toggles dos overlays (`Mostrar Origem (0,0,0) e Eixos XYZ`, `Mostrar Posicao e Direcao das Luzes`, `Mostrar Pivo de Transformacao`).
  3. **Aba `Camera`:** edição direta de `Eye`, `At`, `Up point`, distância focal `d`, janela `xmin..ymax`, `Zoom In/Out`, seletor de projeção (`Perspectiva`, `Ortográfica`, `Oblíqua` com fator `L` e ângulo) e botões de 1 clique para os presets de pontos de fuga e projeções.
  4. **Aba `Objeto / Pick`:**
     - Inspeção do último `Pick` (`rootObject`, `object`, `material`, ponto no mundo, normal, `t`, `UV`) + `AABB Min/Max/Centro` do objeto selecionado.
     - **Seletor de Pivô de Transformação (`Pivo (x,y,z)`):** campo numérico livre + toggle `Seguir centro AABB automaticamente` + atalhos de 1 clique calculados pela `worldBounds()` real do objeto (`Centro`, `Base minY`, `Topo maxY`, `Esq minX`, `Dir maxX`, `Tras minZ`, `Frente maxZ`, `Ponto do Pick` e `Origem (0,0,0)`), além de botões `[Copiar Pivo -> Eixo P0]` e `[Copiar Pivo -> Plano P0]`.
     - **Transformações ao vivo** (usando o pivô escolhido):
       - **Mover para coordenada exata `(x, y, z)`**;
       - **Translação relativa `(dx, dy, dz)`**;
       - **Rotação X/Y/Z** em torno do `Pivo (x,y,z)` (`T(p) * R * T(-p)`);
       - **Rotação em eixo arbitrário** (`P0`, direção e ângulo via `Quaternion`);
       - **Escala `(sx, sy, sz)`** em torno do `Pivo (x,y,z)` (`Transform::scaleAround`);
       - **Cisalhamento** (`shXY..shZY`) em torno do `Pivo (x,y,z)` (`Transform::shear`);
       - **Espelho em plano arbitrário** (`planePoint`, `planeNormal` via Householder afim), permitindo mover o objeto espelhado livremente depois;
       - **Resetar Transformação**.
     - **Editor de Cor e Material ao vivo:** clona o material e aplica via `Object3D::setMaterial(...)` alterando `Ka`, `Kd` (cor difusa), `Ks` (especular), `Shininess` e toggle para ativar/desativar textura original.
  5. **Aba `Luzes`:** color picker para `AmbientLight` e `BackgroundColor`, além de controles individuais para cada `PointLight`, `SpotLight` e `DirectionalLight` (ativar/desativar, intensidade/cor, posição, direção, ângulos `Inner`/`Outer` do Spot e campo `Alvo (x,y,z)` com botões `Apontar para Alvo` e `Apontar para Pick` chamando `SpotLight::setTarget`).

---

### 3.7. `include/cg/geometry/Object3D.h` (Adição de 1 linha)
- Adicionado `#include <utility>` e o método retrocompatível:
  ```cpp
  void setMaterial(std::shared_ptr<const Material> material) { m_material = std::move(material); }
  ```
- **Por quê:** o contrato original só expunha o getter `material()`, impedindo a troca de cor/material de um objeto ao vivo na GUI. Essa adição não quebra nenhuma assinatura existente.

---

### 3.8. `CMakeLists.txt` e `LOG.md`
- **`CMakeLists.txt`:**
  - Adicionados `src/camera/CameraPresets.cpp`, `src/picking/Picker.cpp`, `src/geometry/Sphere.cpp` e `src/geometry/Triangle.cpp` em ordem alfabética em `CG_CORE_SOURCES` (além da ordenação alfabética de `src/geometry/BoundedPlane.cpp`).
  - Registrado o teste `test_camera_picker` no CTest.
  - Implementado o bloco `if(CG_BUILD_GUI)`: baixa **GLFW 3.4** e **Dear ImGui v1.91.5** via `FetchContent`, compila `imgui_lib` e gera o executável `raycaster_gui` linkado a `cg_core`, `imgui_lib`, `glfw` e `OpenGL::GL`.
- **`LOG.md`:**
  - Adicionadas a **Seção 7** (entregas iniciais do Membro C `M1`–`M4`) e a **Seção 8** (integração da Frente A, correções de build, `Camera::projectPoint` e blindagem da GUI para arguição).

---

## 4. Roteiro Prático para a Apresentação / Arguição

Baseado nos relatos de apresentações anteriores (`transcricoes.md`), siga esta sequência na hora de apresentar:

### 4.1. Demonstração Inicial (~2 min)
1. Abra `.\build\Release\raycaster_gui.exe` (em `Release` o render leva ~19 ms!).
2. Mostre no topo o badge **`[OK] 1o Octante (x, y, z > 0)`**, os **eixos da origem `O(0,0,0)`** (`+X`, `+Y`, `+Z`) no viewport (evitando confundir o canto do piso com a origem) e explique que todo objeto é validado em runtime por `Scene::validateFirstOctant()`.
3. Mostre os materiais e texturas na cena inicial e clique com o botão esquerdo sobre os objetos mostrando o **`Pick`** (mira amarela + painel exibindo grupo, primitiva, material, normal e ponto no mundo).

### 4.2. Demonstração dos Requisitos de Câmera, Projeções, Transformações e Luzes (~3 min)
1. **Aba `Camera`:**
   - Mostre o movimento fluido com `WASD/QE` + arrasto com botão direito (preview rápido $\rightarrow$ refino automático).
   - Clique em **Zoom In / Zoom Out** e mostre os valores `xmin..ymax` mudando em torno do centro.
   - Altere `Eye`, `At` ou `Up point` numericamente e clique em `Aplicar LookAt`.
   - Mostre os presets de **1 Ponto de Fuga**, **2 Pontos de Fuga**, **3+ Pontos de Fuga** (na cena `Caixa de Calibracao`), **Ortográfica**, **Cavalier** (`L=1.0`) e **Cabinet** (`L=0.5`).
2. **Aba `Luzes`:**
   - Troque para `Caixa de Calibracao (Spot + Dir)` na aba `Cena` e deixe os guias visuais de luzes ativos no viewport (setas + cone da `SpotLight`).
   - Mude intensidade, posição da `PointLight`, direção/ângulos `Inner`/`Outer` da `SpotLight`, use `Alvo (x,y,z)` + **`Apontar para Alvo`** / **`Apontar para Pick`**, ajuste a `DirectionalLight` e a `Luz Ambiente` ao vivo.
3. **Aba `Objeto / Pick`:**
   - Demonstre o **Pivô de Transformação** usando os atalhos **`Base minY`** (para escalar ou cisalhar em Y sem atravessar o chão), **`Esq minX`** / **`Dir maxX`** (para esticar apenas para um lado), **`Ponto do Pick`** (para rotacionar pela quina/ponta clicada) e coordenada digitada manualmente em `Pivo (x,y,z)`.
   - Demonstre translação (`Mover para Coordenada` / `Delta`), rotação X/Y/Z, rotação em eixo arbitrário (`Quaternion`), escala, cisalhamento, espelho em plano arbitrário (e mover o objeto espelhado depois) e troca de cor/material (`Kd`, `Shininess`, textura).

### 4.3. Respostas Prontas para Perguntas Conceituais Frequentes
- **"Como o render ficou tão rápido quando vocês mexem a câmera?"**
  - Duas técnicas implementadas por nós (sem biblioteca externa de ray tracing):
    1. Paralelização na CPU por linha da imagem com **OpenMP** (`#pragma omp parallel for schedule(dynamic)` em `Renderer.cpp`);
    2. **Preview adaptativo** na GUI: durante movimento renderiza em `240px` com 1 amostra e, após 150 ms parado, refina para a resolução final (`640×480` ou `800×600`). O OpenGL só exibe a textura pronta na tela.
- **"Qual a diferença entre `Up point` e `Up vector` na câmera?"**
  - O roteiro pede **Up point** ($U_p$), que é um **ponto no mundo**. Por isso, em `Camera::setLookAt`, calculamos $\mathbf{v}_{\text{up}} = U_p - E$ antes de fazer $\mathbf{i}_c = \text{normalize}(\mathbf{v}_{\text{up}} \times \mathbf{k}_c)$.
- **"Como vocês garantem que o `Pick` acerta o mesmo pixel que foi renderizado?"**
  - Tanto o `Renderer` (com `spp = 1`) quanto o `Picker::pick` passam `(pixelX + 0.5, pixelY + 0.5)` para a mesma função `Camera::generateRay`. Na GUI, o clique ainda desconta o deslocamento e a escala da imagem (`GetItemRectMin` / `GetItemRectMax`) para funcionar em qualquer tamanho de janela.
- **"Como vocês determinam 1, 2 e 3 pontos de fuga?"**
  - Pela direção do plano de projeção $\mathbf{k}_c = \text{normalize}(E - A)$: se $\mathbf{k}_c$ é paralelo a um eixo ($k_x = k_y = 0$), apenas o eixo $Z$ tem ponto de fuga (**1 PF**); se $E_y = A_y$ ($k_y = 0$), verticais permanecem paralelas e $X, Z$ convergem (**2 PF**); se $k_x, k_y, k_z \neq 0$, os três eixos convergem (**3+ PF**).
- **"E as transformações / cilindro / cone / malha / cena final?"**
  - As transformações (`Mat4::inverse`, `Quaternion`, `Transform.cpp` com translação, rotação X/Y/Z, eixo arbitrário, escala, cisalhamento em torno de pivô e espelho por Householder afim) e todas as primitivas (`Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `MeshBuilder`, `ObjLoader`) já estão implementadas no `cg_core`, conectadas à GUI (com seletor de pivô arbitrário) e validadas por testes unitários. A montagem da cena temática final (`FinalScene`, marco `M5`) segue em planejamento pela equipe.

---

## 5. Comandos Rápidos de Build e Execução (Windows / MSVC)

```cmd
:: 1. Configurar e compilar com GUI + Testes em Release (mais rapido)
cmake -S . -B build -DCG_BUILD_GUI=ON
cmake --build build --config Release -j

:: 2. Rodar todos os testes unitarios (CTest)
ctest --test-dir build -C Release --output-on-failure

:: 3. Gerar todos os renders CLI obrigatorios e de bonus (output/*.ppm)
.\build\Release\raycaster_cli.exe --render-all-demos

:: 4. Abrir a Interface Gráfica Interativa
.\build\Release\raycaster_gui.exe
```
