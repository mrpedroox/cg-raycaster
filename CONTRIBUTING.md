# Guia de Contribuição — `cg-raycaster`

Este guia define o fluxo de trabalho, as convenções de código e as regras anti-conflito para a equipe (**Pedro Henrique Teixeira Tavares**, **Misael Lemos Monteiro** e **Vinicius Viana Lima**) trabalhar em paralelo com segurança ao longo dos marcos `M0` a `M5`.

Para o detalhamento completo da arquitetura e dos marcos, consulte [`PLANO.md`](./PLANO.md) e [`LOG.md`](./LOG.md).

---

## 1. Divisão de Pastas (Propriedade Exclusiva)

Para evitar conflitos de merge, cada frente de desenvolvimento possui diretórios exclusivos:

| Frente | Pastas Exclusivas | Escopo Principal |
| :--- | :--- | :--- |
| **Membro A** | `include/cg/math/`, `src/math/`, `include/cg/transform/`, `src/transform/`, `include/cg/geometry/`, `src/geometry/`, `io/ObjLoader.*`, `tests/test_math_*`, `tests/test_intersections.*` | Álgebra (`Mat4`, `Quaternion`), `Transform` (todas as 6 transformações), primitivas (`Sphere`, `Cylinder`, `Cone`, `BoundedPlane`, `Triangle`, `Mesh`, `CompositeObject`) e `ObjLoader`. |
| **Membro B** | `include/cg/scene/`, `src/scene/`, `include/cg/render/`, `src/render/`, `io/ImageTexture.*`, `io/ImageWriter.*`, `tests/test_octant_*` | Materiais, texturas, todas as 4 fontes de luz (`Ambient`, `Point`, `Spot`, `Directional`), `Scene`, `PhongShader`, `Renderer` (sombras, OpenMP, SSAA) e `TestScenes`. |
| **Membro C** | `include/cg/camera/`, `src/camera/`, `include/cg/picking/`, `src/picking/`, `include/cg/ui/`, `src/ui/`, `apps/`, `CMakeLists.txt` | `Camera`, projeções (Perspectiva, Ortográfica, Oblíqua), presets de 1/2/3+ pontos de fuga, navegação 6-DOF, `Picker`, CLI e `GuiApp` (GLFW + Dear ImGui). |

> **Regra de convivência:** evite editar `.cpp` fora da sua frente sem avisar o colega responsável antes.

---

## 2. Setup e Validação Local

### Build oficial com CMake (Recomendado)
```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/raycaster_cli
```

### Build rápido direto com `g++` (caso o CMake não esteja instalado)
Consulte o comando completo em [`README.md`](./README.md#opção-2--build-direto-com-g-sem-cmake).

---

## 3. Fluxo de Git e Convenção de Commits

### 3.1. Estrutura de Branches
- **`main`**: sempre compilável e estável; recebe merges ao concluir cada marco (`v0.1-m0`, `v0.2-m1`, ..., `v1.0-final`).
- **`develop`**: branch de integração contínua da equipe.
- **Branches de tarefa (vida curta: 1–2 dias):**
  - `feat/<escopo>-<descricao>` (ex.: `feat/geometry-sphere`, `feat/render-phong-shadows`)
  - `fix/<escopo>-<descricao>` (ex.: `fix/cone-apex-normal`, `fix/shadow-bias`)
  - `refactor/<escopo>-<descricao>`
  - `test/<escopo>-<descricao>`
  - `docs/<descricao>`

### 3.2. Fluxo Diário Recomendado
```bash
# 1. Atualizar a base antes de começar
git checkout develop
git pull --rebase origin develop

# 2. Criar branch curta para sua tarefa
git checkout -b feat/geometry-sphere

# 3. Implementar, compilar sem warnings e rodar os testes
cmake --build build -j && ctest --test-dir build --output-on-failure

# 4. Commitar seguindo Conventional Commits e subir a branch
git add <arquivos>
git commit -m "feat(geometry): implementa intersecao e uv de Sphere"
git push -u origin feat/geometry-sphere
```
Abra um **Pull Request** curto (< ~300 linhas sempre que possível) para `develop`.

### 3.3. Convenção de Commits (*Conventional Commits*)
Formato obrigatório:
```text
<tipo>(<escopo>): <descrição imperativa curta>
```
- **Tipos:** `feat`, `fix`, `refactor`, `test`, `docs`, `build`, `chore`.
- **Escopos:** `math`, `transform`, `geometry`, `scene`, `camera`, `render`, `picking`, `io`, `ui`, `apps`, `build`, `docs`, `m0`..`m5`.
- **Exemplos:**
  - `feat(math): implementa determinante e inversa 4x4 em Mat4`
  - `feat(render): adiciona PhongShader com shadow ray e bias`
  - `fix(camera): corrige degenerescencia quando upPoint e colinear a visada`
  - `test(geometry): adiciona testes de intersecao de Sphere e AABB`

---

## 4. Regras Técnicas e Padrão de Código (C++17)

1. **Contrato congelado:** não altere assinaturas públicas dos headers do contrato (`Vec3.h`, `Ray.h`, `HitRecord.h`, `Transform.h`, `Object3D.h`, `CompositeObject.h`, `Material.h`, `Texture.h`, `Light.h`, `Camera.h`) sem combinar previamente com os outros 2 integrantes.
2. **`CMakeLists.txt` anti-conflito:** ao adicionar um novo `.cpp` em `CG_CORE_SOURCES`, insira **1 arquivo por linha em ordem alfabética**.
3. **Cabeçalhos limpos:**
   - Use sempre `#pragma once` e `namespace cg`.
   - **Nunca** coloque `using namespace std;` em arquivos `.h`.
   - Mantenha nomes de classes, métodos e variáveis em **inglês**; comentários e docs em PT-BR ou EN de forma clara.
4. **Rigor matemático e numérico:**
   - Use **`double`** (64 bits) em toda a geometria e iluminação.
   - Respeite a separação de tipos `Point3` ($w=1$), `Vec3` ($w=0$) e `Color` (RGB), usando funções explícitas `dot`, `cross`, `reflect` e `hadamard`.
   - **Nunca** normalize `localRay.direction` dentro de `Transform::inverseTransformRay` (isso preserva $t_{\text{local}} \equiv t_{\text{world}}$ sob escala e cisalhamento).
   - Transforme normais sempre por $(M^{-1})^T$ (`Transform::transformNormal`) e oriente via `HitRecord::setFaceNormal`.
5. **1º Octante e Assets:**
   - Qualquer cena construída deve passar em `Scene::validateFirstOctant()` ($x, y, z > 0$ estrito; evite planos infinitos e cota $0.0$).
   - Nunca use caminhos relativos frágeis como `"../Assets/..."` — use sempre a macro `CG_ASSETS_DIR`.
6. **Zero warnings:** todo código deve compilar limpo com `-Wall -Wextra -Wpedantic` (GCC/Clang) ou `/W4` (MSVC).

---

## 5. Checklist Obrigatório Antes de Abrir um PR

- [ ] Compila sem erros e com **zero warnings** (`-Wall -Wextra -Wpedantic`).
- [ ] Todos os testes unitários passam (`ctest --test-dir build --output-on-failure`).
- [ ] Render de teste do marco gerado e verificado visualmente (quando aplicável).
- [ ] Nenhum arquivo de `build/` ou `output/` está incluído no commit (`git status` limpo de artefatos).
- [ ] Novos arquivos adicionados em ordem alfabética no `CMakeLists.txt` e registrados no [`LOG.md`](./LOG.md).
- [ ] Revisado por pelo menos **1 outro integrante** antes do merge em `develop`.
