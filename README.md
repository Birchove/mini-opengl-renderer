# Mini OpenGL Renderer

基于现代 C++ 与 OpenGL 4.6 Core Profile 的个人图形学学习与实验工程。

项目以增量方式实现现代实时渲染技术，注重底层原理、
GPU 资源管理、渲染流程与性能分析。

## 当前功能

- OpenGL 4.6 Core Profile / GLSL 4.60
- Direct State Access (DSA)
- Shader 与 Texture 封装
- Texture Color Space：Linear / sRGB
- Hardware Gamma Correction
- Camera：FPS 相机控制
- Transform：平移、旋转、缩放及 Normal Matrix
- Cube / Plane 几何体
- Blinn-Phong 光照模型
- Point Light 与距离衰减
- Material
- Texture Mapping
- Depth Testing
- Face Culling
- 动态摄像机与光源控制

## 技术栈

| Dependency | Version |
|---|---|
| C++ | 20 |
| OpenGL | 4.6 Core |
| GLSL | 4.60 |
| GLFW | 3.5.1 |
| GLAD | 2.0.8 |
| GLM | 1.0.3 |
| stb_image | Pinned Git Commit |
| CMake | 3.20+ |

第三方依赖通过 CMake FetchContent 管理。

## Directory Structure

```text
mini-opengl-renderer/
├── CMakeLists.txt
├── README.md
├── AGENTS.md
├── src/
│   ├── main.cpp
│   ├── core/
│   │   ├── Camera.hpp
│   │   └── Transform.hpp
│   └── graphics/
│       ├── Shader.hpp
│       ├── Shader.cpp
│       ├── Texture.hpp
│       └── Texture.cpp
├── shaders/
├── assets/
│   └── textures/
└── learning_notes/
```

## Build
使用 MSVC x64。
cmake -S . -B build -G "Visual Studio 18 2026" -A x64

cmake --build build --config Debug

cmake --build build --config Release


GLAD 2 构建需要项目 `.venv` 中的 Python 3 和 jinja2：

```text
uv venv --python 3.10
uv pip install jinja2
```


## Run
.\build\Debug\mini-opengl-renderer.exe


Controls
Key	Action
W / A / S / D	Camera Movement
Mouse	Camera Rotation
Mouse Scroll	FOV
Arrow Keys	Light Movement
Page Up / Page Down	Light Vertical Movement
G	Gamma Correction Toggle
Esc	Exit
Development Principles
- OpenGL 4.6 Core Profile only.
- GLSL 4.60.
- Modern DSA APIs.
- C++20 and RAII.
- Incremental development.
- Avoid unnecessary abstractions and dependencies.



后续功能增加时，只需更新功能列表和目录结构。

## 6. 更新 AGENTS.md

建议替换为：

```markdown
# Mini OpenGL Renderer — Development Guidelines

## Project

A modern C++ OpenGL renderer for learning and experimenting
with real-time graphics programming.

## Technology Constraints

- C++20
- OpenGL 4.6 Core Profile
- GLSL 4.60
- GLFW 3.5.1
- GLAD 2
- GLM
- stb_image
- CMake FetchContent

## Graphics Constraints

- No Fixed Function Pipeline.
- Use DSA for new OpenGL resource configuration.
- Keep GPU resource ownership explicit.
- OpenGL resources must be destroyed before Context destruction.
- GPU-owning classes should use RAII.
- GPU-owning classes should prohibit copying and support safe moves.

## Architecture

- src/core/: Basic CPU-side components.
- src/graphics/: GPU resources and graphics-related classes.
- src/main.cpp: Application entry and current rendering flow.
- shaders/: GLSL source files.
- assets/: Models and textures.
- learning_notes/: Learning documentation.

## Code Principles

- Prefer incremental modifications.
- Preserve existing functionality.
- Avoid unnecessary abstraction.
- Do not introduce Renderer, ResourceManager,
  SceneManager or ECS without a concrete requirement.
- Keep interfaces small and explicit.
- Avoid unrelated refactoring.
- Use descriptive names and consistent formatting.

## Development Workflow

For each implementation step:

1. Explain the design and affected files.
2. Make the smallest necessary changes.
3. Build and run the project.
4. Verify existing functionality.
5. Proceed only after the current step is complete.

## Build Verification

Target: MSVC x64.

Both Debug and Release configurations should compile successfully.

OpenGL 4.6 Context creation failure must be reported.
Do not silently downgrade the OpenGL version.