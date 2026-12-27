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
