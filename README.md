# Mini OpenGL Renderer

基于现代 C++ 与 OpenGL 4.6 Core Profile 的个人图形学学习与实验工程。

项目以增量方式实现现代实时渲染技术，注重底层原理、
GPU 资源管理、渲染流程与性能分析。

## 当前功能

- OpenGL 4.6 Core Profile / GLSL 4.60
- Direct State Access (DSA) 统一资源封装与 `glProgramUniform*`
- Shader / Texture / Mesh / ShadowMap / GpuProfiler 的 C++20 RAII 封装
- Texture Color Space：Linear / sRGB 与各向异性过滤
- Hardware Gamma Correction（`G` 键实时切换）
- Camera：FPS 相机控制（WASD / 鼠标 / 滚轮缩放 FOV）
- Transform：平移、旋转、缩放及 Normal Matrix
- Cube / Plane 几何体与 Instanced Rendering（含 CPU 预计算实例法线矩阵）
- Blinn-Phong 光照模型（Point Light 距离衰减 + Directional Light）
- Shadow Map（2048×2048 深度缓冲）与 3×3 PCF 软阴影
- Assimp 模型导入（已启用 OBJ / FBX / glTF 解码器）
- 实时 FPS、CPU Render Submit 与非阻塞 GPU Execution 耗时统计（`GL_TIME_ELAPSED` 环形缓冲）
- RenderDoc 调试支持（`glPushDebugGroup` 与 `glObjectLabel`）

## 效果预览

开启Gamma矫正后:
![](images/image.png)

关闭Gamma矫正时:
![](images/image-1.png)

renderdoc捕捉frame后的绘制过程:
<video src="https://raw.githubusercontent.com/Birchove/mini-opengl-renderer/main/images/renderdoc.mp4" controls width="100%"></video>

## 技术栈

| Dependency | Version |
|---|---|
| C++ | 20 |
| OpenGL | 4.6 Core |
| GLSL | 4.60 |
| GLFW | 3.5.1 |
| GLAD | 2.0.8 |
| GLM | 1.0.3 |
| Assimp | 6.0.6 |
| stb_image | Pinned Git Commit |
| CMake | 3.22+ |

第三方依赖通过 CMake FetchContent 管理。

## Directory Structure

```text
mini-opengl-renderer/
├── CMakeLists.txt
├── README.md
├── AGENTS.md
├── src/
│   ├── main.cpp
│   ├── app/
│   │   ├── InputController.hpp
│   │   └── InputController.cpp
│   ├── core/
│   │   ├── Camera.hpp
│   │   └── Transform.hpp
│   ├── graphics/
│   │   ├── GpuProfiler.hpp
│   │   ├── GpuProfiler.cpp
│   │   ├── Mesh.hpp
│   │   ├── Mesh.cpp
│   │   ├── MeshData.hpp
│   │   ├── Shader.hpp
│   │   ├── Shader.cpp
│   │   ├── ShadowMap.hpp
│   │   ├── ShadowMap.cpp
│   │   ├── Texture.hpp
│   │   ├── Texture.cpp
│   │   └── Vertex.hpp
│   └── scene/
│       ├── Light.hpp
│       ├── Material.hpp
│       ├── Model.hpp
│       ├── Model.cpp
│       ├── Primitives.hpp
│       └── Primitives.cpp
├── shaders/
├── assets/
│   ├── models/
│   └── textures/
└── learning_notes/
```

## Build

使用 MSVC x64：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
cmake --build build --config Release
```

GLAD 2 构建需要 Python 3 和 `jinja2`；如果项目根目录存在 `.venv` 会优先使用，否则由 CMake 自动查找系统 Python：

```powershell
uv venv --python 3.10
uv pip install jinja2
```

构建完成后，CMake 会自动将 `shaders/` 和 `assets/` 拷贝到可执行文件同级目录，程序可在任意工作目录下独立运行。

## Run

```powershell
.\build\Release\mini-opengl-renderer.exe
```

## Controls

| Key | Action |
|---|---|
| `W / A / S / D` | Camera Movement |
| `Mouse` | Camera Rotation |
| `Mouse Scroll` | FOV |
| `Arrow Keys` | Light Movement |
| `Page Up / Page Down` | Light Vertical Movement |
| `G` | Gamma Correction Toggle |
| `Esc` | Exit |

## Development Principles

- OpenGL 4.6 Core Profile only.
- GLSL 4.60.
- Modern DSA APIs.
- C++20 and RAII.
- Incremental development.
- Avoid unnecessary abstractions and dependencies.

