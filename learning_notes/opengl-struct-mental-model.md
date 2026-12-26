# 用 C++ `struct` 彻底理解现代 OpenGL：内存、编号空间与 API / GLSL 转化指南

学习 OpenGL 时，最让人困惑的往往不是图形学数学，而是 API 与 GLSL 里无处不在的数字：`location`、`binding`、`index`、`unit`、`attachment`、`offset`、`stride`……有的填成同一个数字毫无问题，有的却会悄悄互相覆盖。

这份笔记的核心方法只有一条：**不要把 OpenGL 当成一堆零散的函数命令，而是把它“翻译”成驱动里维护的一个普通 C++ 对象 `GLContext ctx`。** 一旦你看清每个数字究竟是 `ctx` 里哪张数组或字典的下标，所有困惑都会自然消散。

---

## 1. 核心心智模型：`struct GLContext`

在心智模型中，可以把整个 OpenGL 上下文（Context）看成 CPU 驱动维护的一个总结构体 `ctx`。真正的顶点、索引、矩阵和像素字节存储在 GPU 显存（VRAM）里；而 `ctx` 负责保存**句柄字典**、**当前激活指针**以及**各类资源绑定表**。

![GLContext 总体结构图](images/01-glcontext-overview.svg)

```cpp
struct GLContext {
    std::map<GLuint, Buffer>       buffers;
    std::map<GLuint, VAO>          vaos;
    std::map<GLuint, Texture>      textures;
    std::map<GLuint, Sampler>      samplers;
    std::map<GLuint, Renderbuffer> renderbuffers;
    std::map<GLuint, Framebuffer>  framebuffers;
    std::map<GLuint, ShaderOrProg> progPool;

    GLuint currentVAO     = 0;
    GLuint currentProgram = 0;
    GLuint currentDrawFBO = 0;

    BufferRange uboBindings[36];
    BufferRange ssboBindings[8];
    BufferRange atomicBindings[1];
    TextureUnit textureUnits[80];
    ImageUnit   imageUnits[8];
};
```

这个结构体直接揭示了三条最重要的规律：

1. **句柄 ID 互不冲突的根本原因**：`buffers`、`vaos`、`textures`、`samplers`、`renderbuffers`、`framebuffers` 各自是一个独立的 `std::map`。因此 `vao = 1`、`vbo = 1`、`tex = 1` 查的是不同的仓库，数字相同完全没有关系。两个特例值得记住：
   - **所有缓冲对象共用 `buffers` 池**：VBO、EBO、UBO、SSBO、Atomic Counter Buffer、Indirect Buffer 都是用 `glCreateBuffers` 创建的同一种 `Buffer` 对象，彼此不会撞 ID。
   - **`Shader` 与 `Program` 共用 `progPool`**：OpenGL 规范保证两者的 ID 不会重复。
   - **`framebuffers[0]` 永远保留给默认窗口屏幕**，不需要也不能手动创建。
2. **Draw Call 只看 3 个总控指针与 5 张绑定表**：绘制时，驱动会读取 `currentVAO`、`currentProgram`、`currentDrawFBO` 所指向的对象，并顺着它们去查阅 `uboBindings`、`ssboBindings`、`textureUnits` 等全局表。
3. **传统 3.3 与现代 DSA（4.5）的本质区别**：
   - 在 **OpenGL 3.3（Bind-to-Edit）** 中，`GLContext` 里还额外多了一堆“临时编辑指针”，例如 `activeArrayBuffer`、`activeTextureUnit`。你想修改某个对象，必须先把它绑到临时指针上，后续操作隐式修改指针指向的对象，极易串台。
   - 在 **OpenGL 4.5 DSA（Direct State Access）** 中，函数直接接收对象 ID，相当于直接写 `ctx.buffers[id].xxx` 或 `ctx.vaos[id].xxx`，完全绕开了全局编辑跳板。

---

## 2. 逐个对象的 `struct` 转化与深度解析

### 2.1 `Buffer` 与 `BufferRange`（无类型的纯字节块）

```cpp
struct Buffer {
    std::vector<std::byte> bytes;
    bool                   immutable;
    void*                  mappedPtr;
};

struct BufferRange {
    GLuint     buffer;
    GLintptr   offset;
    GLsizeiptr size;
};
```

**文字解析：**

OpenGL 里**根本不存在** `class VBO`、`class EBO`、`class UBO` 或 `class SSBO`。从显存视角看，它们全都是同一类东西：`Buffer`——一块没有类型概念的连续字节数组。

真正赋予这块字节“角色”的，是**你把它挂载到了 `ctx` 的哪张表里**：

- 挂进 `vao.bindings[b]`，它就扮演 **VBO**（存顶点属性字节）。
- 挂进 `vao.elementBuffer`，它就扮演 **EBO**（存顶点索引整数）。
- 挂进 `ctx.uboBindings[b]`，它就扮演 **UBO**（供 Shader 只读的小块常量，常用 `std140` 布局）。
- 挂进 `ctx.ssboBindings[b]`，它就扮演 **SSBO**（供 Shader 可读写的大数组，常用 `std430` 布局）。
- 挂进 `ctx.atomicBindings[b]`，它就扮演 **Atomic Counter Buffer**（原子计数器）。
- 在 `glDrawElementsIndirect` 中传给绘制指令，它就扮演 **Indirect Buffer**（把绘制参数本身放进显存）。

`BufferRange` 则说明了一个实用特性：绑定 UBO/SSBO 时，不一定要暴露整个 `Buffer`，通过 `glBindBufferRange` 可以只把其中 `[offset, offset + size)` 这一段字节映射到某个 `binding` 槽位。这在每帧多份数据共存的环形缓冲（Ring Buffer）中非常常见。

此外，`immutable` 字段对应现代写法 `glNamedBufferStorage`：一旦分配，这块显存的大小和标志位就不能再改变（区别于旧的 `glBufferData`），驱动更容易做出最优内存放置，同时它也是持久映射（`GL_MAP_PERSISTENT_BIT`）的前提。

---

### 2.2 `VAO`：双层解耦与寻址公式

VAO 是初学者最容易混淆的地方，但它翻译成结构体后其实非常简洁：它**不存任何顶点数据**，只包含**两张独立的数组**和**一个单独的 EBO 字段**。

```cpp
struct AttribState {
    bool   enabled;
    GLint  cnt;
    GLenum type;
    bool   normalized;
    GLuint rel;
    GLuint bindingindex;
};

struct BindingState {
    GLuint   vbo;
    GLintptr offset;
    GLsizei  stride;
    GLuint   divisor;
};

struct VAO {
    AttribState  attribs[16];
    BindingState bindings[16];
    GLuint       elementBuffer;
};
```

![VAO 双层解耦与字节寻址公式图](images/02-vao-addressing.svg)

#### 关键辨析 A：`glVertexArrayAttribBinding(vao, loc, b)` 最后一位 `b` 代表什么？

这个 `b` 就是 **`bindingindex`**，也就是 `vao.bindings[]` 这张表的下标。调用 `glVertexArrayAttribBinding(vao, loc, 0)` 干的事情只有一句：

```cpp
ctx.vaos[vao].attribs[loc].bindingindex = 0;
```

它建立的是 **表 A（格式描述）到表 B（缓冲来源）的连线**：

- **`attribs[loc]`（表 A）**负责描述“怎么解读数据”：分量个数 `cnt`、类型 `type`、是否归一化 `normalized`、单顶点内部字节偏移 `rel`，以及连向哪个 `bindingindex`。
- **`bindings[b]`（表 B）**负责描述“数据从哪来”：哪个 `vbo`、起始字节偏移 `offset`、相邻两条记录的步长 `stride`、以及实例化步进 `divisor`。

因为表 A 和表 B 完全解耦，你可以非常灵活地组织数据：

- **交错布局（Interleaved）**：位置 `loc=0`、法线 `loc=1`、UV `loc=2` 都在同一个 `vbo` 里，那么 `attribs[0]`、`attribs[1]`、`attribs[2]` 的 `bindingindex` 可以全部填 `0`，共同指向 `bindings[0]`。
- **分离布局（SoA）**：位置放在 `vboPos`（挂在 `bindings[0]`），UV 放在 `vboUV`（挂在 `bindings[1]`），那么 `attribs[0]` 指向 `0`，`attribs[1]` 指向 `1`。做阴影 Pass 时只需要位置数据，甚至可以减少显存带宽。
- **快速切换 Mesh**：如果两个模型顶点格式完全相同，只需要用 `glVertexArrayVertexBuffer(vao, 0, newVbo, offset, stride)` 更新 `bindings[0]`，不用重复设置所有 `attribs` 的格式。

#### 关键辨析 B：寻址公式与 `rel` vs `cnt` vs `offset`

在理解 `glVertexArrayAttribFormat(vao, loc, cnt, GL_FLOAT, GL_FALSE, rel)` 时，最容易犯两个错：一是以为 `BindingState` 存了数据本身，二是把 `rel` 和 `cnt` 的单位混为一谈，写成 `VAO[0][rel : rel + cnt]`。

正确的理解需要分清三点：

1. **数据不在 `BindingState` 里**：`BindingState` 只存指向 `ctx.buffers[vbo].bytes` 的参数。
2. **`rel` 和 `cnt` 的单位不同**：`offset`、`stride`、`rel` 的单位全都是**字节（bytes）**；而 `cnt` 的单位是**分量个数（component count）**。例如一个 `vec3` 浮点向量，`cnt = 3`，实际占用的字节数是 `3 * sizeof(float) = 12` 字节。
3. **必须加上“第 `k` 条记录”的步进**：`rel` 只是单个顶点结构体内部相对于起始位置的偏移（相当于 C++ 的 `offsetof`）。

完整的寻址过程等价于下面三行代码：

```cpp
const auto& a = vao.attribs[loc];
const auto& b = vao.bindings[a.bindingindex];
size_t k      = (b.divisor == 0) ? vertexID : (instanceID / b.divisor);
size_t base   = b.offset + k * b.stride + a.rel;
// 读取的字节切片：ctx.buffers[b.vbo].bytes[base : base + a.cnt * sizeof(a.type)]
```

以交错顶点 `struct Vertex { float pos[3]; float normal[3]; float uv[2]; }`（`stride = 32` 字节）为例：

- `pos`（`loc=0`）：`cnt = 3`，`rel = 0`，读取 `[base, base + 12)`。
- `normal`（`loc=1`）：`cnt = 3`，`rel = 12`，读取 `[base, base + 12)`。
- `uv`（`loc=2`）：`cnt = 2`，`rel = 24`，读取 `[base, base + 8)`。

还要留意一个规格上限：OpenGL 规定 `rel`（`relativeoffset`）只需要至少支持到 **2047 字节**（`GL_MAX_VERTEX_ATTRIB_RELATIVE_OFFSET`）。因此，如果你把多个模型的顶点打包进同一个超大 VBO，跳过前面整个模型数据的大偏移必须写在 `bindings[b].offset`（`glVertexArrayVertexBuffer` 的 `offset` 参数，类型是 `GLintptr`）里，而不要塞进 `rel`。

#### 关键辨析 C：为什么 `glVertexArrayElementBuffer(vao, ebo)` 没有第三个数字？

`vao.elementBuffer` 是一个**单值字段，不是数组**。一次 Draw Call 里，同一个顶点索引 `idx`（例如第 5 号顶点）必须同时用于提取该顶点的位置、法线和 UV，不可能给位置用一套索引、给法线用另一套索引。因此一个 VAO 永远最多只能绑定 **1 个 EBO**，不需要下标参数。

由此引出另外两个常问的问题：

- **EBO 位于哪个 `location`？** 它**不在任何 `location` 上**，也不占 `bindingindex`，GLSL 着色器根本看不见 EBO。它位于 Vertex Shader 之前的固定功能单元（索引读取器）：硬件先从 `vao.elementBuffer` 取出整数索引 `vid`，再把 `vid` 当作 `k` 交给上面的 VAO 寻址公式去取各个顶点属性。在 Vertex Shader 中，你只能通过内置只读变量 `gl_VertexID` 间接看到它取出的索引值。
- **EBO 和 VBO 共享空间吗？需要避免相同吗？** 要分三个层面看：
  - **槽位/下标层面**：完全无关。EBO 没有 `location` 和 `bindingindex`，不存在编号冲突。
  - **句柄 ID 层面**：两者都来自 `ctx.buffers`，创建时驱动会自动分配不重复的 `GLuint` ID。
  - **显存字节层面**：分开创建两个 Buffer 时，显存区域彼此独立。你甚至可以把顶点字节放前半段、索引字节放后半段，**放进同一个 `Buffer` 里**，只要通过 `bindings[b].offset` 与 `glDrawElements` 的字节偏移参数错开区间即可。

---

### 2.3 `Texture`、`Sampler`、`TextureUnit` 与 `ImageUnit`

```cpp
struct Texture {
    GLenum                target;
    GLenum                internalFormat;
    std::vector<MipLevel> mipmaps;
    SamplerParams         builtinParams;
};

struct Sampler {
    SamplerParams params;
};

struct TextureUnit {
    GLuint texture;
    GLuint sampler;
};

struct ImageUnit {
    GLuint texture;
    GLint  level;
    GLint  layer;
    GLenum access;
    GLenum format;
};
```

**文字解析：**

现代 OpenGL 把纹理拆成了“像素”和“采样策略”两件事：

- **`Texture`** 负责存显存里的像素和各级 Mipmap，虽然它内部附带一份默认的 `builtinParams`（兼容旧用法），但最佳实践是把过滤/环绕参数抽离出去。
- **`Sampler`** 只存过滤方式（Linear/Nearest/Mipmap）、环绕方式（Repeat/Clamp）、各向异性过滤和阴影比较模式等参数。当 `textureUnits[u].sampler != 0` 时，它会**强制覆盖**同单元上 `Texture` 自带的 `builtinParams`。这样十张材质贴图可以复用同一个线性重复 `Sampler` 对象，无需每张贴图重复设置。
- **`TextureUnit`**（`ctx.textureUnits[u]`）是供普通采样（`sampler2D`、`samplerCube` 等）使用的槽位表。在传统规范中，一个单元甚至可以同时挂不同 `target`（如 `2D` 和 `CUBE_MAP`）的纹理，但在同一次 Draw Call 中同时采样同一单元上的两种不同 `target` 属于未定义行为，现代 DSA 用 `glBindTextureUnit(u, tex)` 直接覆盖对应目标，清晰得多。
- **`ImageUnit`**（`ctx.imageUnits[u]`）是一张**完全独立的表**，供 Compute Shader 或普通 Shader 中的 `image2D` 进行任意坐标的读写（`imageLoad` / `imageStore`）。`textureUnits[0]` 与 `imageUnits[0]` 互不干扰。

![纹理采样路径与 FBO 输出路由图](images/03-texture-sampler-fbo.svg)

---

### 2.4 `Renderbuffer` (RBO)

```cpp
struct Renderbuffer {
    GLenum                 internalFormat;
    int                    width;
    int                    height;
    int                    samples;
    std::vector<std::byte> storage;
};
```

**文字解析：**

`Renderbuffer` 可以理解为“只给 FBO 当渲染输出目标、不允许被 Shader 当作 `sampler2D` 读取”的离屏显存块。因为驱动不需要为它准备纹理采样所需的布局或 Mipmap，它非常适合作为单纯的**深度/模板缓冲**（`GL_DEPTH24_STENCIL8`）以及 **MSAA 多重采样缓冲**。如果某张缓冲后续需要在另一个 Pass 的 Shader 里被采样（例如阴影贴图、延迟渲染的 GBuffer、后处理输入），则必须改用 `Texture`。

---

### 2.5 `Framebuffer` (FBO) 与 `drawBuffers[]` 路由表

```cpp
struct Attachment {
    bool   isRenderbuffer;
    GLuint id;
    GLint  mipLevel;
    GLint  layer;
};

struct Framebuffer {
    Attachment colorAttachments[8];
    Attachment depthAttachment;
    Attachment stencilAttachment;
    GLenum     drawBuffers[8];
};
```

**文字解析：**

离屏渲染（包括阴影贴图、后处理、延迟渲染多目标输出 MRT）依赖 `Framebuffer`。这里最容易产生的误解是：以为 Fragment Shader 里写 `layout(location = 1) out vec4 oNormal` 就必然写入 `GL_COLOR_ATTACHMENT1`。

从上面的结构体可以看出，中间其实还隔着一层 **`drawBuffers[]` 路由数组**：

- `colorAttachments[m]` 表示 FBO 上实际挂载了哪些纹理或 RBO（例如 `ATTACHMENT0` 挂了 `Tex#5`，`ATTACHMENT2` 挂了 `Tex#6`）。
- `drawBuffers[k]` 由 `glNamedFramebufferDrawBuffers` 设置，用来决定 Fragment Shader 的第 `k` 号输出应该写进哪个附件。比如把 `drawBuffers[1]` 设为 `GL_COLOR_ATTACHMENT2`，那么 `out location = 1` 的结果就会落入 `Tex#6`，而不是 `ATTACHMENT1`；如果设为 `GL_NONE`，该输出直接丢弃。
- `depthAttachment` 和 `stencilAttachment` **不经过 `drawBuffers[]`**，也没有对应的 GLSL `out location`，它们由光栅化后的深度/模板测试硬件直接读写。

---

### 2.6 `Program`（Shader 程序）

```cpp
struct Program {
    std::byte uniforms[/* 由编译器按活跃变量排布 */];
};
```

**文字解析：**

链接后的 `Program` 在运行时主要扮演两个角色：

- **承载 Default Uniform 常量表**：所有没有放进 `uniform` 接口块（UBO）的散装 `uniform` 变量，都会在 `prog.uniforms` 里分配一个编号，即 **`uniform location`**。它与顶点输入 `location`、阶段间 `location`、片元输出 `location` 以及各类 `binding` 全都互不干扰。如果声明的是数组 `uniform vec4 uColors[3]`，它会连续占用 `loc`、`loc+1`、`loc+2` 三个位置。
- **注意 `sampler2D` 的特殊身份**：`uniform sampler2D uAlbedo` 本身也占一个 `uniform location`，它在 `prog.uniforms` 里存的其实是一个**普通整数**，而这个整数的**值**才是 `ctx.textureUnits[]` 的下标。
- **记录各阶段接口索引**：Vertex Shader 的输入 `location`、VS→FS 之间的传递 `location`、UBO/SSBO 的 `binding`、Image 的 `binding`、Fragment Shader 的输出 `location` 都是编译期确立的“查表编号”，`Program` 本身并不保存顶点、纹理或缓冲数据。

---

## 3. OpenGL API ↔ `GLContext` 结构体等价翻译表

读任何 OpenGL API 时，只要在脑海里把它翻译成下面右列的一句赋值，就能立刻明白每个参数的归属与作用范围。

### 3.1 现代 DSA（OpenGL 4.5）核心 API

| OpenGL API 调用 | 等价的 `ctx` 操作 | 参数与下标说明 |
| :--- | :--- | :--- |
| `glCreateBuffers(1, &b)` | `b = allocNewKey(ctx.buffers);` | 从 `buffers` 池分配句柄；VBO/EBO/UBO/SSBO 共用此池 |
| `glNamedBufferStorage(b, sz, ptr, flags)` | `ctx.buffers[b].bytes = copy(ptr, sz); immutable = true;` | 分配不可变显存并可选拷贝初始字节 |
| `glNamedBufferSubData(b, off, sz, ptr)` | `memcpy(&ctx.buffers[b].bytes[off], ptr, sz);` | 局部更新已有显存内容 |
| `glCreateVertexArrays(1, &vao)` | `vao = allocNewKey(ctx.vaos);` | 从独立的 `vaos` 池分配句柄 |
| `glEnableVertexArrayAttrib(vao, loc)` | `ctx.vaos[vao].attribs[loc].enabled = true;` | 打开表 A 的第 `loc` 项 |
| `glVertexArrayAttribFormat(vao, loc, cnt, type, norm, rel)` | `ctx.vaos[vao].attribs[loc] = { cnt, type, norm, rel };` | 只描述格式与单顶点内字节偏移 `rel` |
| `glVertexArrayAttribBinding(vao, loc, b)` | `ctx.vaos[vao].attribs[loc].bindingindex = b;` | 把表 A 的 `loc` 连接到表 B 的 `b` |
| `glVertexArrayVertexBuffer(vao, b, vbo, off, stride)` | `ctx.vaos[vao].bindings[b] = { vbo, off, stride };` | 填写表 B 的第 `b` 项数据来源 |
| `glVertexArrayBindingDivisor(vao, b, div)` | `ctx.vaos[vao].bindings[b].divisor = div;` | 整个 `binding[b]` 共用实例化步进 |
| `glVertexArrayElementBuffer(vao, ebo)` | `ctx.vaos[vao].elementBuffer = ebo;` | 填入 VAO 唯一的 EBO 单槽 |
| `glBindBufferBase(GL_UNIFORM_BUFFER, b, ubo)` | `ctx.uboBindings[b] = { ubo, 0, size(ubo) };` | 写入独立的 UBO 全局绑定表 |
| `glBindBufferRange(GL_SHADER_STORAGE_BUFFER, b, ssbo, off, sz)` | `ctx.ssboBindings[b] = { ssbo, off, sz };` | 写入独立的 SSBO 全局绑定表 |
| `glProgramUniform1f(prog, loc, val)` | `writeFloat(ctx.progPool[prog].uniforms, loc, val);` | 无需先 `glUseProgram` |
| `glBindTextureUnit(u, tex)` | `ctx.textureUnits[u].texture = tex;` | 写入第 `u` 号纹理单元 |
| `glBindSampler(u, smp)` | `ctx.textureUnits[u].sampler = smp;` | 覆盖第 `u` 号单元上纹理自带的采样参数 |
| `glBindImageTexture(u, tex, lv, lay, l, acc, fmt)` | `ctx.imageUnits[u] = { tex, lv, l, acc, fmt };` | 写入独立的 Image 单元表 |
| `glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0 + m, tex, lv)` | `ctx.framebuffers[fbo].colorAttachments[m] = { false, tex, lv };` | 挂上颜色附件 `m` |
| `glNamedFramebufferRenderbuffer(fbo, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo)` | `ctx.framebuffers[fbo].depthAttachment = { true, rbo };` | 挂上深度附件（不走 `drawBuffers`） |
| `glNamedFramebufferDrawBuffers(fbo, n, bufs)` | `copy(ctx.framebuffers[fbo].drawBuffers, bufs, n);` | 建立 `out loc k → COLOR_ATTACHMENTm` 路由 |
| `glBindVertexArray(vao)` / `glUseProgram(p)` / `glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo)` | `ctx.currentVAO = vao;` 等 | 绘制前切换三个总控指针 |

### 3.2 传统 3.3（Bind-to-Edit）写法对比转化

理解旧代码或维护老项目时，只需要在 `GLContext` 上额外脑补几个全局临时指针（`editArrayBuf`、`activeTexUnit`）：

| 传统 3.3 API | 等价的临时指针操作 | 为什么容易踩坑 |
| :--- | :--- | :--- |
| `glBindBuffer(GL_ARRAY_BUFFER, vbo)` | `ctx.editArrayBuf = vbo;` | 它**不会**存入 VAO，只是个临时编辑光标 |
| `glVertexAttribPointer(loc, cnt, type, norm, stride, ptr)` | 同时改 `vao.attribs[loc]` **和**把当时的 `ctx.editArrayBuf`、`stride` 写进对应绑定 | 隐式耦合了两张表，改之前必须确保 `editArrayBuf` 没绑错 |
| `glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo)` | `ctx.vaos[ctx.currentVAO].elementBuffer = ebo;` | 与 `ARRAY_BUFFER` 不同，它会直接改写当前 VAO！绑着 VAO 时传入 `0` 会抹掉 EBO |
| `glUniformBlockBinding(prog, blkIdx, b)` | `prog.blockBinding[blkIdx] = b;` | 3.3 不支持 GLSL `layout(binding=b)`，必须先用字符串查 `blkIdx` 再映射 |
| `glActiveTexture(GL_TEXTURE0 + u)` + `glBindTexture(GL_TEXTURE_2D, tex)` | `ctx.activeTexUnit = u; ctx.textureUnits[u].texture = tex;` | 忘记切换光标会导致把纹理错绑到上一个单元 |
| `glUseProgram(prog)` + `glUniform1i(loc, u)` | `ctx.currentProgram = prog; writeInt(prog.uniforms, loc, u);` | 容易把 `loc`（uniform 下标）和 `u`（单元号）或 `tex`（纹理 ID）混淆 |

---

## 4. GLSL 声明 ↔ `ctx` 查表动作等价翻译表

GLSL 里的每一个 `layout(...)` 限定符，本质上都是在告诉编译器：**运行时应该拿着哪个数，去查 `ctx` 的哪一张表**。

| GLSL 写法 | 运行时等价查表行为 | 所属独立命名空间 |
| :--- | :--- | :--- |
| `layout(location = 0) in vec3 aPos;`（VS） | 读 `vao.attribs[0]` → 顺着 `bindingindex` 读 `vao.bindings[b]` → 从 VBO 取 12 字节解码 | VS 输入 `location` |
| `layout(location = 3) in mat4 aModel;`（VS） | 连续占用 `vao.attribs[3]`、`[4]`、`[5]`、`[6]`（每列一个 `vec4`） | VS 输入 `location`（占 4 槽） |
| `layout(location = 0) out vec2 vUV;`（VS）配对 `layout(location = 0) in vec2 vUV;`（FS） | 仅在 `Program` 内部阶段间插值传递，不查外部缓冲 | 阶段间 `location`（独立） |
| `layout(location = 0) uniform float uTime;` | 读取 `prog.uniforms[0]` 处的浮点值 | Program 内 `uniform location` |
| `layout(binding = 2) uniform sampler2D uAlbedo;` | 编译器把 `prog.uniforms[loc]` 的初值设为 `2`；采样时读 `ctx.textureUnits[2]` | 值属于 `TextureUnit`（它本身也占一个 `uniform location`） |
| `layout(std140, binding = 0) uniform Camera { mat4 V, P; };` | 读取 `ctx.uboBindings[0]` 指向的 `BufferRange`，按 `std140` 偏移取值 | UBO `binding` |
| `layout(std430, binding = 0) buffer Objs { Obj items[]; };` | 读写 `ctx.ssboBindings[0]` 指向的 `BufferRange`，按 `std430` 紧凑偏移访问 | SSBO `binding` |
| `layout(binding = 0, rgba8) uniform writeonly image2D uOut;` | 读写 `ctx.imageUnits[0]` 指向的纹理指定 Mip/Layer | Image `unit` |
| `layout(binding = 0, offset = 0) uniform atomic_uint uCounter;` | 原子操作 `ctx.atomicBindings[0]` 起始处偏移 0 字节的 `uint` | Atomic `binding`（同槽内靠 `offset` 区分） |
| `layout(location = 1) out vec4 oNormal;`（FS） | 查 `fbo.drawBuffers[1]` 得到 `m`，写入 `fbo.colorAttachments[m]` | FS 输出 `location` |

关于内存布局的两个补充：
- **`std140`（UBO 默认）** 对齐规则偏保守：`vec3` 会被对齐到 **16 字节**，普通数组的元素步长也会被抬升到 16 字节。C++ 端结构体定义必须显式使用 `alignas(16)` 或补齐填充字节，否则字段偏移会错位。
- **`std430`（SSBO 常用）** 更紧凑，数组元素不再强制 16 字节步长，并且允许在结构体末尾定义运行时长度未知的数组（如 `items[]`）。

---

## 5. 串起来：一次 `glDrawElementsInstanced` 的完整翻译

把前面的所有结构体拼在一起，一次带实例化的索引绘制在逻辑上等价于下面的执行流程。

![一次 glDrawElementsInstanced 执行流水线](images/04-draw-call-flow.svg)

```cpp
VAO&         vao  = ctx.vaos[ctx.currentVAO];
Program&     prog = ctx.progPool[ctx.currentProgram];
Framebuffer& fbo  = ctx.framebuffers[ctx.currentDrawFBO];

for (int inst = 0; inst < instanceCount; ++inst) {
    for (int i = 0; i < indexCount; ++i) {
        uint32_t vid = readIndex(ctx.buffers[vao.elementBuffer], i);

        for (int loc : prog.activeInputLocations) {
            const auto& a = vao.attribs[loc];
            const auto& b = vao.bindings[a.bindingindex];
            size_t k      = (b.divisor == 0) ? vid : (inst / b.divisor);
            vsInput[loc]  = decode(ctx.buffers[b.vbo].bytes,
                                   b.offset + k * b.stride + a.rel, a);
        }

        auto fsOut = runPipeline(prog, vsInput, ctx);

        for (int k : prog.activeOutputLocations) {
            if (fbo.drawBuffers[k] != GL_NONE) {
                int m = fbo.drawBuffers[k] - GL_COLOR_ATTACHMENT0;
                writePixel(fbo.colorAttachments[m], fsOut[k]);
            }
        }
    }
}
```

分阶段文字拆解：

1. **取索引**：从 `vao.elementBuffer`（EBO）读取第 `i` 个整数索引 `vid`。
2. **装配顶点**：遍历当前 `Program` 用到的每一个输入 `loc`，先查 `vao.attribs[loc]` 找到 `bindingindex`，再查 `vao.bindings[b]` 得到 `vbo`、`offset`、`stride` 和 `divisor`。普通属性用 `vid` 步进，实例化属性用 `inst / divisor` 步进，解码后喂给 Vertex Shader。
3. **运行着色器**：VS 和 FS 在执行时，分别从 `ctx.uboBindings`、`ctx.ssboBindings`、`ctx.textureUnits`（下标取自 `prog.uniforms` 里保存的整数值，若存在 `Sampler` 对象则覆盖纹理自带参数）和 `ctx.imageUnits` 中读写数据；VS 到 FS 的数据通过独立的阶段间 `location` 传递。
4. **测试与写入**：深度/模板测试直接读写 `fbo.depthAttachment` 与 `fbo.stencilAttachment`；颜色输出 `fsOut[k]` 则先查 `fbo.drawBuffers[k]`，再落入它所指向的 `fbo.colorAttachments[m]`（可能是纹理，也可能是 RBO）。

如果想进一步了解现代 GPU-Driven 管线，可以把这个循环外层再套一步：`glMultiDrawElementsIndirect` 会先从一块 **Indirect Buffer** 里读取 `(count, instanceCount, firstIndex, baseVertex, baseInstance)` 这些绘制参数，从而让 GPU 自己决定“画哪些物体、各画多少实例”，无需 CPU 频繁下发 Draw Call。

---

## 6. 附录：常见踩坑与规格上限速查

用 `GLContext` 结构体去套，几乎所有经典“玄学 Bug”都能一眼定位：

| 常见坑点 | 在 `struct` 模型里到底发生了什么 | 正确做法 |
| :--- | :--- | :--- |
| **`mat4` 撞车** | `layout(location=3) in mat4` 一次占满了 `vao.attribs[3..6]`；若把下一个属性放 `location=4` 会直接覆盖第 2 列。 | 下一属性从 `location=7` 开始（`dvec3/dvec4` 在阶段间也会占 2 槽，顶点输入中计双倍配额）。 |
| **误清零 EBO** | 传统模式下 `vao` 处于绑定态时执行 `glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0)`，等价于把 `vao.elementBuffer = 0`。 | 先解绑 VAO 再解绑 EBO；或者直接用 DSA 的 `glVertexArrayElementBuffer(vao, ebo)`。 |
| **`GL_ARRAY_BUFFER` 误以为存进 VAO** | 解绑 `GL_ARRAY_BUFFER` 只清空了临时指针 `ctx.editArrayBuf`，并不会破坏已经录入 `vao.bindings[]` 的 `vbo`。 | 理解它只是 3.3 时代的临时跳板；4.5 DSA 完全不用碰它。 |
| **混淆 `sampler2D` 的 `loc` 与 `unit`** | `glUniform1i(loc, 2)` 写的是 `prog.uniforms[loc] = 2`，让采样器去查 `ctx.textureUnits[2]`，不是传纹理对象 ID `tex`。 | GLSL 4.2+ 直接写 `layout(binding = 2)`，C++ 用 `glBindTextureUnit(2, tex)`。 |
| **UBO `std140` 结构体偏移错位** | `vec3` 在 `std140` 中按 16B 对齐，数组元素步长也被抬升到 16B，和 C++ 默认排布不一致。 | C++ 结构体加 `alignas(16)`，或改用 `vec4`；大数组优先考虑 `std430` 的 SSBO。 |
| **MRT 第二个附件全是黑的** | 挂载了 `colorAttachments[1]`，但没调 `glNamedFramebufferDrawBuffers`，导致 `drawBuffers[1]` 仍为 `GL_NONE`。 | 显式设置 `drawBuffers[]`，把每个 `out location` 映射到目标 `COLOR_ATTACHMENT`。 |
| **混用 `ImageUnit` 和 `TextureUnit`** | `image2D` 查的是 `ctx.imageUnits[u]`，`sampler2D` 查的是 `ctx.textureUnits[u]`，绑错函数会导致读到空数据。 | `sampler*` 用 `glBindTextureUnit`，`image*` 用 `glBindImageTexture`。 |

### 关键数组最小保底上限（`glGetIntegerv` 可查实际硬件值）

| 结构体字段 | 查询宏 | OpenGL 4.5 规范保底值 |
| :--- | :--- | :--- |
| `vao.attribs[]` | `GL_MAX_VERTEX_ATTRIBS` | 16 |
| `vao.bindings[]` | `GL_MAX_VERTEX_ATTRIB_BINDINGS` | 16 |
| `attrib.rel` | `GL_MAX_VERTEX_ATTRIB_RELATIVE_OFFSET` | 2047 字节 |
| `prog.uniforms` 位置数 | `GL_MAX_UNIFORM_LOCATIONS` | 1024 |
| `ctx.uboBindings[]` | `GL_MAX_UNIFORM_BUFFER_BINDINGS` | 36 |
| `ctx.ssboBindings[]` | `GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS` | 8 |
| `ctx.textureUnits[]`（合并） | `GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS` | 80 |
| `ctx.imageUnits[]` | `GL_MAX_IMAGE_UNITS` | 8 |
| `fbo.colorAttachments[]` | `GL_MAX_COLOR_ATTACHMENTS` | 8 |

---

> **一句话带走**：OpenGL API 里令人眼花缭乱的数字，从来不是什么神秘魔法——它们只是驱动内部 `ctx` 这个大结构体中，不同数组和字典各自的下标。读代码时先问一句“**这个数字正在索引 `ctx` 里的哪张表？**”，问题就已经解决了一大半。
