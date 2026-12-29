# RenderDoc 简介：图形帧捕获与调试工具

**RenderDoc** 是一款开源、跨平台、工业界最常用的**图形帧捕获与调试工具（Frame Debugger）**。它支持 OpenGL（Core Profile）、Vulkan、Direct3D 11/12 以及 OpenGL ES，广泛用于游戏开发和自定义渲染器的画面排错。

## 一、 核心定位

* **查“对不对”（功能/画面调试）**：RenderDoc 的核心强项是定位渲染逻辑错误，例如模型消失、黑屏、阴影偏移（Shadow Acne / Peter Panning）、法线计算错误、纹理采样异常、Uniform 参数漏传等。
* **不适合查“快不快”（精准性能分析）**：由于 RenderDoc 在抓帧和回放时会拦截 API 并插入额外的同步操作，会改变程序原本的执行节奏。虽然它自带粗略的耗时统计，但精准的性能调优应使用程序内的 GPU 计时器（如环形缓冲 `Query`）或 **NVIDIA Nsight Graphics** 等专业性能分析工具。

## 二、 工作原理：拦截 + 回放

RenderDoc 展示的信息并不是由 GPU 主动“打包汇报”的，而是由**工具拦截**与 **GPU 回放返回**共同完成的，整个过程分为两个阶段：

### 1. 抓帧阶段（Intercept）—— CPU 端 API 拦截
当使用 RenderDoc 启动渲染器并按下抓帧快捷键（默认 `F12`）时，RenderDoc 会作为**挂载（Hook）在应用程序与显卡驱动之间的中间人**，完整记录这一帧内 CPU 发出的所有图形 API 调用及数据，并保存为一个独立的 `.rdc` 文件：
* **命令流**：所有绘制调用（DrawCall）与管线状态切换指令（如 `glUseProgram`、`glBindVertexArray`、`glDrawElements`）。
* **资源副本**：顶点缓冲（VBO）、索引缓冲（EBO）、Shader 源码、Uniform 变量值以及上传的纹理数据。

### 2. 回放阶段（Replay）—— GPU 真实执行与读回
在 RenderDoc 界面中打开 `.rdc` 文件并点击任意一条 DrawCall 时，RenderDoc 会在后台创建一个独立的渲染上下文，将记录下来的命令按顺序**重新提交给 GPU 执行到选中的那一步**，并将结果读回展示：
* **渲染结果读回**：画面、深度缓冲（Depth Buffer）、阴影贴图（Shadow Map）等都是由 GPU 真实光栅化后读回内存的。
* **中间状态抓取**：顶点着色器变换前后的坐标、三角形线框等管线中间数据，通过回放机制提取出来。

## 三、 核心调试视图与功能

1. **Event Browser（事件浏览器）**
   按执行顺序列出整帧所有的 Render Pass 与 DrawCall。点击任意节点，即可观察该步执行完毕后的画面状态，相当于对渲染管线进行“单步调试”。
2. **Texture Viewer（纹理查看器）**
   实时查看当前绑定的 Color Buffer、Depth Buffer、Shadow Map 或任意输入纹理。支持查看单个像素的精确 RGBA / 深度值、切换颜色通道（R/G/B/A）以及调整亮度范围（对 HDR 或线性深度值尤其有用）。
3. **Pipeline State（管线状态）**
   完整展示当前 DrawCall 生效时的所有 GPU 状态：包括输入装配（VAO/VBO）、Vertex/Fragment Shader、Uniform 数值、光栅化设置（剔除模式、线框模式）、深度/模板测试及混合状态（Blending）。
4. **Mesh Viewer（网格查看器）**
   对比查看顶点进入 Vertex Shader 前（VS In）与变换后（VS Out / Post-VS）的 3D 网格形状和顶点属性（位置、法线、UV），用于快速排查 MVP 矩阵、坐标系或顶点布局错误。
5. **Pixel History & Shader Debugging（像素历史与着色器调试）**
   选中画面上的某个像素，可以查看这一帧内有哪些 DrawCall 修改过它、是否通过了深度/混合测试；并支持对特定像素的 Fragment Shader 进行单步调试（通常通过 CPU 端软件模拟器逐行复现 Shader 运算，实时查看变量值）。

## 四、 基本使用流程

1. **启动捕获**：打开 RenderDoc，在 `Launch Application` 页面填写渲染器可执行文件路径（`.exe`）和工作目录，点击 `Launch`。
2. **抓取一帧**：在渲染器运行过程中按下 `F12`（或 `PrintScreen`），程序界面左上角会提示已捕获的帧。
3. **离线分析**：关闭渲染器，回到 RenderDoc 主界面双击刚生成的 `.rdc` 缩略图，即可开始逐 DrawCall 排查问题。
4. **常见问题提示**：OpenGL 项目需确保使用 **Core Profile** 上下文（RenderDoc 对旧版固定管线 Compatibility Profile 支持有限）。
5. 注意, 安装的qrenderdoc.exe是gui界面; renderdoc是命令行工具.


## 五. 代码调试标记：`glPushDebugGroup` 与 `glPopDebugGroup`

在 RenderDoc 中，添加调试标记**不是必须的，但非常推荐**。即使不加任何调试函数，RenderDoc 依然可以正常抓帧、回放、查看纹理和调试 Shader。两者的主要区别在于 **Event Browser** 的可读性：

- **不加标记**：左侧列表会显示一长串扁平的 `glClear`、`glDrawElements`、`glDrawArrays`，当 Render Pass 和物体增多时，很难快速区分某条绘制命令属于哪个阶段。
- **加上标记**：相关调用会被组织成**可折叠、带名称的树状分组**，便于一眼定位到对应的渲染阶段或物体批次。

### 5.1 应该在哪里补充？

按渲染逻辑的**层级边界**成对调用（支持任意嵌套）：

1. **Render Pass 级别（最推荐）**：在每个主要渲染阶段前后包裹一层，例如 `Shadow Map Pass`、`Main Scene Pass`、`Skybox Pass`、`Post-Processing Pass`、`ImGui Pass`。
2. **物体或批次级别（可选）**：当某个 Pass 内的 DrawCall 较多时，可以在其内部继续嵌套分组（如 `Opaque Objects`、`Floor`、`Debug Lights`）。只需要包裹会产生绘制或清屏的区块，无需给零碎的状态切换打标记。

### 5.2 推荐写法：RAII 作用域封装

直接手写成对的 `glPushDebugGroup` 与 `glPopDebugGroup` 容易在函数提前 `return` 时遗漏 `Pop`，导致分组层级错乱。在 OpenGL 4.3+ / 4.6 Core Profile 中，推荐用轻量 RAII 结构体绑定到 C++ 作用域生命周期：

```cpp
#include <glad/gl.h>
#include <string_view>

struct ScopedDebugGroup {
    explicit ScopedDebugGroup(std::string_view label, GLuint id = 0) noexcept {
        glPushDebugGroup(
            GL_DEBUG_SOURCE_APPLICATION,
            id,
            static_cast<GLsizei>(label.size()),
            label.data()
        );
    }

    ~ScopedDebugGroup() noexcept {
        glPopDebugGroup();
    }

    ScopedDebugGroup(const ScopedDebugGroup&) = delete;
    ScopedDebugGroup& operator=(const ScopedDebugGroup&) = delete;
};
```