# GLSL 变量 `location` 占用规则与推荐声明指南

在编写 GLSL（本文以 **OpenGL 4.5 / GLSL 450** 为基准）时，一个常见疑问是：为什么同样的 `mat4`，放在顶点输入或阶段间变量里占 **4 个 `location`**，放在普通 `uniform` 里却只占 **1 个**？而 `vec2` 明明只有两个 `float`，却也独占 1 个完整的 `location`？

答案在于：**`location` 在不同阶段对应的“计量单位”不同**。本文系统整理各类变量的 `location` 占用规律，首次出现的术语会就地给出简要说明，最后附上现代渲染器中推荐的声明习惯。

---

## 1. 先理清核心术语与“计量单位”

在看表之前，先快速认识本文会用到的基础概念：

- **`location`**：GLSL 中用于给接口变量（顶点输入、阶段间传递、片元输出、普通 uniform）分配槽位编号的关键字。不同阶段的 `location` 属于彼此独立的编号空间，互不冲突。
- **`binding`**：用于把缓冲块或纹理/图像资源连接到 OpenGL 上下文**全局绑定表**的编号，和 `location` 是两套独立系统。
- **普通 `uniform`（Default Uniform）**：直接写在着色器全局作用域、没有包进缓冲块的 `uniform` 变量。它由 CPU 通过 `glUniform*` / `glProgramUniform*` 直接推送，存储在 Shader Program 内部的常量表里。
- **阶段间变量（Inter-stage Variable）**：从前一着色器阶段传给后一阶段的变量，最常见的是 Vertex Shader（VS）输出给 Fragment Shader（FS）的 `out` / `in` 变量。在光栅化阶段，这类变量默认会被线性插值。
- **矩阵记法 `matCxR`**：GLSL 中矩阵是**列主序（column-major）**。`C` 表示列数（Columns），`R` 表示行数（Rows）。例如 `mat2x3` 表示 2 列、每列是一个 `vec3`；方阵 `mat4` 等价于 `mat4x4`。
- **双精度类型 `double` / `dvec*` / `dmatCxR`**：64 位浮点类型（普通 `float` 是 32 位）。其中 `dvec2` 占 2×64 = 128 bit，`dvec3` 占 192 bit，`dvec4` 占 256 bit；`dmatCxR` 是由 `C` 列 `dvecR` 组成的双精度矩阵。
- **`flat` 限定符**：禁用阶段间变量在光栅化时的插值，让整个三角形的所有片元都直接使用激发顶点（provoking vertex）的原始值。整型和双精度变量不支持插值，跨阶段传递时必须加 `flat`。
- **UBO（Uniform Buffer Object）**：存放多个 Shader 共享的只读常量块的缓冲对象，通常配合 **`std140`** 内存布局规则使用。
- **SSBO（Shader Storage Buffer Object）**：容量远大于 UBO 且支持 Shader 读写的缓冲对象，通常配合 **`std430`** 内存布局规则使用。
- **`std140` 与 `std430`**：两种跨 CPU/GPU 的结构体字节对齐标准。`std140` 规则偏保守（例如 `vec3` 按 16 字节对齐，普通数组每个元素步长也被抬升到 16 字节）；`std430` 更紧凑（数组不再强制 16 字节步长，且允许末尾放运行时长度未知的数组），通常用于 SSBO。
- **Interface Block（接口块）**：用花括号把一组 `in`、`out`、`uniform` 或 `buffer` 变量打包在一起的语法结构，既能统一管理阶段间变量，也是定义 UBO 和 SSBO 的语法。
- **`component` 限定符**：OpenGL 4.4 / GLSL 440 引入的精细布局参数，允许在**同一个**阶段间 `location` 的 4 个分量槽（0、1、2、3）里塞进多个小变量（例如两个 `vec2`）。
- **不透明类型（Opaque Types）**：不能当普通数值运算、只能通过内置函数访问的资源句柄，包括采样器 **`sampler2D`**（只读采样纹理像素）、图像 **`image2D`**（按整数像素坐标随机读写纹理，常用于 Compute Shader）和原子计数器 **`atomic_uint`**（支持多线程无竞争自增/自减的计数变量）。
- **`glDrawBuffers`**：C++ 端用来建立“片元输出 `layout(location = k) out` → FBO 颜色附件 `GL_COLOR_ATTACHMENTm`”映射关系的 API。

理清这些概念后，只需记住两句话就能解释几乎所有规则：

1. **顶点输入 `in`、阶段间 `out/in`、片元输出 `out` 是“硬件槽位模型”**：每个 `location` 的物理容量上限是 **1 个 4 分量 32 位向量（128 bit，等价于 `vec4`）**。因此 `vec2` 虽不满 4 个分量也占 1 个完整槽位；矩阵超过 1 列就按列拆开；`dvec3` / `dvec4` 超过 128 bit 就会跨槽。
2. **普通 `uniform` 是“逻辑变量表模型”**：编译器按单个变量（或数组的单个元素）分配逻辑编号。无论单个元素是 `float`、`vec4`、`mat4` 还是 `dmat4`，都只占 **1 个 `uniform location`**。

---

## 2. 各类变量 `location` 占用总表

下表中“不适用”表示 GLSL 规范不允许该类型出现在对应位置；`C` 为矩阵列数，`R` 为行数。

| 变量类型（代表例子） | 顶点输入 `in` | 阶段间 `out / in` | 片元输出 `out` | 普通 `uniform` |
| :--- | :---: | :---: | :---: | :---: |
| **32 位标量与向量**<br>`float` / `int` / `uint` / `bool`<br>`vec2` / `vec3` / `vec4`（含 `i/u/bvec*`） | **1** | **1**<br>（4.4+ 可用 `component` 拼槽） | **1** | **1** |
| **双精度 ≤ 128 bit**<br>`double` / `dvec2` | **1** | **1**<br>（需加 `flat`） | 不适用 | **1** |
| **双精度 > 128 bit**<br>`dvec3` / `dvec4` | **1 个编号**<br>（算配额时按 **2** 个计） | **2**<br>（需加 `flat`） | 不适用 | **1** |
| **32 位矩阵**<br>`mat2` / `mat3` / `mat4` / `matCxR` | **C**<br>（`mat4` 占 4） | **C**<br>（`mat4` 占 4） | 不适用 | **1** |
| **双精度矩阵**<br>`dmatCxR` | **C 个编号**<br>（若 `R ≥ 3`，配额按 **2C** 计） | `R ≤ 2`：**C**<br>`R ≥ 3`：**2C**（`dmat4` 占 8） | 不适用 | **1** |
| **数组 `T arr[N]`**<br>例：`float w[4]` / `mat4 m[2]` | **N × 单个 `T`**<br>（4 / 8） | **N × 单个 `T`**<br>（4 / 8） | **N**<br>（仅限 32 位标量/向量数组） | **N × 单个 `T`**<br>（4 / 2） |
| **结构体 `struct S`** | 不适用 | 按成员递归展开累加 | 不适用 | 按基础成员递归展开累加 |
| **采样器 / 图像**<br>`sampler2D` / `image2D` 等 | 不适用 | 不适用 | 不适用 | **1**<br>（存储值为单元号 `unit`） |
| **原子计数器 `atomic_uint`** | 不适用 | 不适用 | 不适用 | **0**<br>（不占 `location`，用 `binding + offset`） |
| **UBO / SSBO 接口块**<br>`uniform Block {}` / `buffer Block {}` | 不适用 | 不适用 | 不适用 | **0**<br>（不占 `location`，用 `binding`） |

---

## 3. 容易踩坑的 4 个规范细节

### 3.1 `dvec3` / `dvec4` 顶点输入：编号与配额分离
在 **OpenGL 4.1+** 中，`layout(location = 0) in dvec4 a;` 在编号上只占 **1 个 `location`**（下一变量可以紧接着写 `location = 1`）。但驱动校验硬件上限 **`GL_MAX_VERTEX_ATTRIBS`**（规范保底 16）时，会把 `dvec3` 和 `dvec4` 算作 **2 个槽位配额**。如果全用 `dvec4`，最多只能声明 8 个。

此外需要留意跨 API 差异：**Vulkan GLSL** 中顶点输入的 `dvec3` / `dvec4` 会直接占用 **2 个连续 `location` 编号**。若希望代码习惯未来能平滑迁移到 Vulkan，顶点输入也可以主动给 `dvec3` / `dvec4` 留出 2 个编号。

### 3.2 数组按元素累加，但“单个元素”按当前阶段算
同样是数组 `float w[4]` 与 `mat4 m[2]`：
- 在**顶点输入**和**阶段间变量**中，`float w[4]` 每个元素各占 1 个完整的 `vec4` 槽位，因此占 **4 个**；`mat4 m[2]` 每个矩阵占 4 列，因此占 **8 个**。
- 在**普通 `uniform`** 中，单个 `mat4` 只占 1 个位置，因此 `uniform mat4 m[2]` 只占 **2 个**连续 `location`（例如骨骼蒙皮 `uniform mat4 bones[64]` 占 64 个）。C++ 端调用 `glGetUniformLocation(prog, "bones")` 返回首元素 `bones[0]` 的位置，后续第 `i` 个元素位于 `loc + i`。

### 3.3 `struct` 不能给内部字段单独指定 `location`
结构体作为阶段间变量或普通 `uniform` 时，会按成员声明顺序递归展开累加各自占用的 `location`。但 GLSL 不允许在 `struct` 定义内部写 `layout(location = N)`；你只能把 `layout(location = N)` 标注在最外层的变量声明上，由编译器连续分配。

### 3.4 `sampler2D` 和 `image2D` 的 `location` 与 `binding` 并存
虽然在现代写法中我们通常只写 `layout(binding = 2) uniform sampler2D uAlbedo;`，但 `sampler2D` 和 `image2D` 在底层依然消耗 **1 个 `uniform location`**，存储着一个整数值（对应纹理单元或图像单元的下标）。`layout(binding = 2)` 只是在编译期给这个整数赋了初值 `2`；运行期仍可以通过 `glProgramUniform1i` 修改它（尽管通常不建议动态乱改）。`atomic_uint` 则完全不同，它不占 `uniform location`，只依赖 `binding` 与字节 `offset`。

---

## 4. 推荐的声明方式（按使用习惯分类）

下面按场景给出推荐写法；同一种声明习惯对应多种类型时，各取一个典型示例。

### 4.1 顶点输入：紧打包小字段，留意 `mat4` 占用范围
尽量不要在顶点输入里声明零散标量数组（例如 `float w[4]` 会白白浪费 3 个槽位），而是打包成向量；声明矩阵时显式跳过它占用的后续列编号。

```glsl
layout(location = 0) in vec4 aWeights;
layout(location = 1) in mat4 aModel;
layout(location = 5) in vec2 aTexCoord;
```

上面的 `aWeights` 只占 `location 0`，`aModel` 占 `1、2、3、4`，所以下一个属性 `aTexCoord` 必须从 `5` 开始。对于大规模实例化渲染，更推荐把 `aModel` 矩阵放进 SSBO，在 Vertex Shader 里直接用内置变量 `gl_InstanceID` 索引，既省 VAO 配置又不占顶点属性槽位。

### 4.2 阶段间变量：显式 `location` + Interface Block
把跨阶段变量打包进 Interface Block 并显式写一次起始 `location`，编译器会顺序分配块内成员编号，减少跨 Shader 文件拼接出错。

```glsl
layout(location = 0) out VS_OUT {
    vec3 worldPos;
    vec2 uv;
} vs_out;
```

如果阶段间变量数量逼近硬件上限 **`GL_MAX_VARYING_COMPONENTS`**（规范保底 60 个浮点数分量），可以使用 GLSL 440+ 的 `component` 把两个 `vec2` 拼进同一个 `location`（前一个从分量 0 开始占 0、1；后一个从分量 2 开始占 2、3）：

```glsl
layout(location = 2, component = 0) out vec2 vLightUV;
layout(location = 2, component = 2) out vec2 vDetailUV;
```

### 4.3 双精度与整型跨阶段变量：务必加 `flat`
当需要在 VS 和 FS 之间传递 `int`、`uint`、`double`、`dvec*` 或 `dmat*` 时，必须加上 `flat` 限定符禁用插值，同时为 `dvec3` / `dvec4` 预留 2 个连续槽位。

```glsl
layout(location = 0) flat out dvec3 vPrecisePos;
layout(location = 2) flat out int   vMaterialId;
```

这里 `vPrecisePos` 在阶段间占用 `0` 和 `1`，因此 `vMaterialId` 从 `2` 开始。

### 4.4 普通 `uniform`：只放少数高频小参数并显式编号
把普通 `uniform` 留给少量独立参数（如全局时间、当前物体索引或单个矩阵），避免把大型结构体或成百上千个元素塞进默认 `uniform`。

```glsl
layout(location = 0) uniform float uTime;
layout(location = 1) uniform mat4  uLocalToWorld;
```

单个 `mat4` 在此处只消耗 `location 1`，后续如果再加标量参数可以直接从 `2` 开始。

### 4.5 共享常量与批量数组：优先使用 UBO / SSBO
跨多个 Shader 共享的只读常量（相机矩阵、环境参数）放进 **UBO**，使用 `std140` 布局；元素数量多、需要动态扩容或由 Shader 写回的数据（骨骼矩阵、物体变换列表、光源数组）放进 **SSBO**，使用 `std430` 布局。两者走独立的 `binding` 表，不占任何 `uniform location`。

```glsl
layout(std140, binding = 0) uniform Camera {
    mat4 view;
    mat4 proj;
};

layout(std430, binding = 0) readonly buffer Bones {
    mat4 matrices[];
};
```

注意 UBO 与 SSBO 的 `binding` 命名空间彼此独立，因此两者可以同时使用 `binding = 0`；此外 C++ 端对应 `std140` 结构体若含 `vec3`，记得使用 `alignas(16)` 或手动补齐填充。

### 4.6 纹理、图像与原子计数器：直接声明 `binding`
使用 `layout(binding = ...)` 可以直接在编译期指定资源单元，省掉 C++ 端繁琐的字符串查表和 `glUniform1i` 调用。

```glsl
layout(binding = 2) uniform sampler2D uAlbedo;
layout(binding = 0, rgba8) uniform writeonly image2D uOutput;
layout(binding = 0, offset = 0) uniform atomic_uint uCounter;
```

这三类资源的 `binding` 表同样彼此独立：`sampler2D` 查纹理单元表，`image2D` 查 Image 单元表，`atomic_uint` 查原子计数器缓冲绑定表（同一 `binding` 内放多个计数器时靠 `offset` 字节区分）。

### 4.7 片元输出：显式 `location`，与 `glDrawBuffers` 对齐
无论单目标还是多目标渲染（MRT / GBuffer），都推荐在片元着色器显式标出输出 `location`，并在 C++ 端用 `glNamedFramebufferDrawBuffers` 建立明确映射。

```glsl
layout(location = 0) out vec4 oAlbedo;
layout(location = 1) out vec4 oNormal;
```

请记住，`layout(location = k) out` 写入哪张附件是由 `drawBuffers[k]` 的值决定的，而不是死板绑定到 `GL_COLOR_ATTACHMENTk`。
