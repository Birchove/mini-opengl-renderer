# Mini OpenGL Renderer 开发规范

本仓库是现代 C++ OpenGL 学习 / 实验工程。当前阶段只验证环境，后续再逐步加入渲染内容。

## 技术约束

- 使用 C++20、OpenGL 4.6 Core Profile、GLSL 4.60。
- 使用 GLFW、GLAD 2、GLM、CMake。
- 依赖通过 CMake FetchContent 管理，并固定版本。
- GLAD 必须使用 GLAD 2 接口：`#include <glad/gl.h>` 与 `gladLoadGL()`。
- 无法创建 OpenGL 4.6 Context 时直接失败，禁止静默降级到 3.3 或其他版本。

## 代码规范

- 禁止使用 OpenGL Fixed Function Pipeline。
- 禁止使用 `glBegin()`、`glEnd()` 等旧式立即模式 API。
- 不要提前设计复杂的 Renderer 架构。
- 不要引入暂时不需要的依赖。
- 修改后应能用 MSVC x64 的 Debug / Release 配置编译通过。

## 目录约定

- `src/`：C++ 源码
- `shaders/`：GLSL 着色器
- `assets/`：纹理等资源
- `build/`：本地构建目录，不入库
