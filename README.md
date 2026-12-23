# Mini OpenGL Renderer

现代 C++ OpenGL 工程，当前阶段只做环境验证：创建 OpenGL 4.6 Core Context，加载函数指针，并输出 GPU / 版本信息。

## 技术栈

| 依赖 | 版本 | 作用 |
|---|---|---|
| C++ | 20 | 语言标准 |
| OpenGL | 4.6 Core Profile | 可编程渲染 API，禁止 Fixed Function Pipeline |
| GLSL | 4.60 | 着色器语言，后续渲染阶段使用 |
| GLFW | 3.5.1 | 创建窗口、处理输入、创建 OpenGL Context |
| GLAD 2 | 2.0.8 | 生成并加载 OpenGL 4.6 Core 函数指针 |
| GLM | 1.0.3 | 向量 / 矩阵数学库，后续变换使用 |
| CMake | 3.20+ | 构建系统，通过 FetchContent 拉取固定版本依赖 |

依赖由 CMake FetchContent 自动下载，不需要全局安装 GLFW / GLM / GLAD。

GLAD 2 在构建时生成 OpenGL 4.6 Core Profile Loader，因此本机需要：

- Python 3
- Python 包 `jinja2`

```powershell
python -m pip install jinja2
```

## 目录结构

```text
mini-opengl-renderer/
├── CMakeLists.txt
├── README.md
├── AGENTS.md
├── .gitignore
├── src/
│   └── main.cpp
├── shaders/
└── assets/
```

## 编译

使用 MSVC x64，支持 Debug 和 Release。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Debug
cmake --build build --config Release
```

如果本机 CMake 找不到 Python，可显式指定解释器：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DPython_EXECUTABLE="C:/path/to/python.exe"
```

## 运行

```powershell
.\build\Debug\mini-opengl-renderer.exe
.\build\Release\mini-opengl-renderer.exe
```

程序会输出实际 OpenGL Version、GPU Vendor、Renderer 和 GLSL Version。按 `Esc` 或关闭窗口退出。

如果无法创建 OpenGL 4.6 Core Context，程序会直接失败，不会降级到 3.3。

## 当前范围

- 初始化 GLFW
- 创建 OpenGL 4.6 Core Context
- 初始化 GLAD 2
- 清屏并进入窗口事件循环

当前不绘制三角形，也不加载 Shader。
