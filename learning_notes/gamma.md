# 渲染管线中的线性空间与 Gamma 校正（Linear Workflow & Gamma Correction）

在现代图形渲染管线中，标准的 **Gamma 校正 / 线性工作流** 本质上是在解决一个核心矛盾：

> **物理世界的光学计算是线性的，而日常存储的图片（JPG/PNG）与显示器电信号是非线性的。**

---

## 一、 什么是光线计算的线性空间（Linear Space）？

**线性空间**是指：**数值大小与物理光能（辐射亮度 / 照度）成严格正比关系**的色彩空间。

在线性空间中：
* 亮度值 `0.5` 的光，其物理能量恰好是 `1.0` 的一半；
* 两束 `0.5` 的光叠加（`0.5 + 0.5`），物理能量恰好等于 `1.0`。

### 为什么渲染计算必须在线性空间中进行？
图形学中几乎所有的光照与图像处理公式，都建立在**物理能量线性可加/可乘**的前提之上：
* **光照着色**：漫反射率（Albedo）$\times$ 光照强度、Blinn-Phong / PBR 着色模型；
* **光照衰减**：现实中点光源能量随距离平方反比衰减（$1 / d^2$）；
* **混合与滤波**：Alpha 混合、抗锯齿、Mipmap 下采样、纹理双线性/三线性插值。

如果输入的数据不在线性空间，即便 Shader 中的数学公式完全正确，算出的明暗过渡、阴影和高光也会失真。

---

## 二、 为什么 JPG / PNG 图片需要转换？（核心原理）

从网络下载或使用 PS 导出的绝大多数 8 位 JPG、PNG 颜色贴图（如 Albedo / Diffuse 贴图），**默认都不是线性存储的，而是经过了 sRGB 编码（近似于 Gamma $\approx 1/2.2$ 次幂压缩）**。

### 1. 历史与感知原因
* **顺应人眼感知（韦伯-费希纳定律）**：
  人眼对暗部的亮度变化非常敏感，对亮部的变化相对迟钝。8 位图像每个通道只有 `0~255` 共 256 个色阶。如果在线性空间下均匀分配色阶，有限的精度会大量浪费在人眼不敏感的亮部，而暗部则会因为色阶不足出现明显的**色带（Banding）**。
  通过 sRGB 曲线（提亮暗部、压缩亮部）编码存储，可以把更多比特位分配给暗部，显著提升视觉上的色彩过渡精度。
* **早期 CRT 显示器物理特性**：
  老式显像管的物理发光亮度 $L$ 与输入电压 $V$ 之间恰好呈近似 $2.2$ 次幂的非线性关系（$L \propto V^{2.2}$）。在图片存储时预先做一次约 $1/2.2$ 次幂的编码（$V = L^{1/2.2}$），信号送到显示器后再被“压暗”，两者刚好负负得正，还原出正确的物理亮度：
  $$(L^{1/2.2})^{2.2} = L$$

### 2. 不转换直接计算的后果（双重 Gamma 失真）
* **数值含义错误**：
  一张 sRGB 图片中存储的中灰色 `0.5`，其真实对应的物理反射率并不是 `0.5`，而是：
  $$0.5^{2.2} \approx 0.218$$
* **双重压暗（Double Gamma）**：
  如果不解码直接拿 sRGB 数值 `0.5` 去算光照，输出后显示器还会默认再做一次约 $2.2$ 次幂的“解码”。结果就是图像被压暗了两次，表现为**整体偏暗、暗部死黑、对比度生硬、高光和阴影过渡失真**。
* **混合与插值错误**：
  在 sRGB 空间下做双线性过滤、Alpha 混合或光源叠加时，中灰区域的亮度会明显偏黑。

---

## 三、 转换的数学原理

sRGB 与 Linear RGB 之间的转换是一个**闭环流程**：**进线性 $\to$ 做计算 $\to$ 出 sRGB**。

工程上常使用 $2.2$ 次幂作为近似，而精确的 sRGB 标准是一个**分段函数**（极暗部为线性段，其余部分为幂函数）：

* **解码（sRGB $\to$ Linear）**：
  $$C_{\text{linear}} = \begin{cases} \dfrac{C_{\text{sRGB}}}{12.92}, & C_{\text{sRGB}} \le 0.04045 \\ \left(\dfrac{C_{\text{sRGB}} + 0.055}{1.055}\right)^{2.4}, & C_{\text{sRGB}} > 0.04045 \end{cases} \approx C_{\text{sRGB}}^{2.2}$$

* **编码（Linear $\to$ sRGB）**：
  $$C_{\text{sRGB}} = \begin{cases} 12.92 \cdot C_{\text{linear}}, & C_{\text{linear}} \le 0.0031308 \\ 1.055 \cdot C_{\text{linear}}^{1/2.4} - 0.055, & C_{\text{linear}} > 0.0031308 \end{cases} \approx C_{\text{linear}}^{1/2.2}$$

---

## 四、 OpenGL 中的标准转换流程

现代渲染管线遵循 **“sRGB 纹理输入 $\to$ 硬件解码 $\to$ 线性空间着色 $\to$ sRGB 帧缓冲硬件编码输出”** 的流程。

### 方式一：GPU 硬件自动转换（强烈推荐）

1. **sRGB 纹理（输入解码）**
   创建颜色贴图时，将**内部格式（internalFormat）** 指定为 `GL_SRGB8` 或 `GL_SRGB8_ALPHA8`：
   ```cpp
   // 传统写法
   glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
   // DSA 写法
   glTextureStorage2D(tex, mipLevels, GL_SRGB8_ALPHA8, width, height);
   ```
   > **为什么硬件自动解码更优？**
   > 在片元着色器调用 `texture()` 采样时，GPU 会**先**将 texel 从 sRGB 解码为 Linear RGB，**再**进行双线性/三线性插值过滤。这在物理上才是正确的，而手动在 Shader 中做 `pow` 无法改变插值发生时的色彩空间。

2. **Fragment Shader（线性计算）**
   着色器中无需编写任何 Gamma 转换代码，直接按物理公式计算 Blinn-Phong 或 PBR 光照即可。

3. **sRGB Framebuffer（输出编码）**
   开启帧缓冲的 sRGB 写入：
   ```cpp
   glEnable(GL_FRAMEBUFFER_SRGB);
   ```
   当渲染目标支持 sRGB（如默认窗口帧缓冲或 sRGB FBO）时，GPU 会在输出阶段自动将 Linear 颜色编码回 sRGB，再交给显示器呈现。

### 方式二：手动在 Shader 中转换（备选）
仅在无法使用 `GL_SRGB8` 或 `GL_FRAMEBUFFER_SRGB` 的特殊场景下使用：
```glsl
// 采样后手动解码（近似）
vec3 albedo = pow(texture(albedoMap, uv).rgb, vec3(2.2));
// ... 在线性空间做光照计算得到 color ...
// 输出前手动编码（近似）
FragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
```
* **缺点**：纹理过滤仍在 sRGB 空间完成（存在轻微误差），且增加了额外的 `pow` 指令开销。

---

## 五、 常见误区与注意事项

### 1. 哪些纹理**不能**设为 `GL_SRGB8`？
* **需要开启 sRGB 的贴图**：仅限人眼直接观看的**颜色贴图**（如 Albedo / Diffuse 漫反射贴图、Emission 自发光贴图）。
* **必须保持线性的贴图**：所有**数据类贴图**本身就在线性空间中，若误设为 `GL_SRGB8`，GPU 会对其做错误的 $2.2$ 次幂解码，导致渲染结果彻底出错：
  * 法线贴图（Normal Map）
  * 粗糙度（Roughness）、金属度（Metallic）
  * 环境光遮蔽（AO）
  * 高光强度（Specular Map）
  * 高度/置换贴图（Height / Displacement）

### 2. HDR 渲染管线中的处理顺序
若后续引入 HDR 渲染（输出到 `GL_RGBA16F` 等浮点帧缓冲），通常**不在**几何渲染阶段开启 `GL_FRAMEBUFFER_SRGB`，而是先在线性空间中完成光照计算和后处理（Tone Mapping 色调映射），最后在输出到屏幕前的那一步统一做一次 sRGB 编码。