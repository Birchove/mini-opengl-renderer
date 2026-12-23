# OpenGL 中 VAO、VBO 与 EBO 的区别和联系

## 1. 核心区别

| 对象 | 全称 | 主要职责 | 保存的内容 |
|---|---|---|---|
| **VAO** | Vertex Array Object（顶点数组对象） | 描述如何读取顶点数据 | 顶点属性的启用状态、格式、偏移、步长，以及各属性关联的 VBO；还保存 EBO 的绑定 |
| **VBO** | Vertex Buffer Object（顶点缓冲对象） | 存储顶点数据 | 位置、颜色、法线、纹理坐标等顶点属性数据 |
| **EBO** | Element Buffer Object（元素缓冲对象，也称 Index Buffer Object） | 存储顶点索引 | 指向 VBO 中顶点数据的索引序列 |

可以先记住：

- **VBO 存顶点数据。**
- **EBO 存顶点索引。**
- **VAO 记录如何读取这些数据，以及使用哪个 EBO。**

## 2. 为什么需要 EBO？

例如，要绘制一个矩形。它由两个三角形组成，但矩形只有四个不同的顶点。

如果使用 `glDrawArrays()`，通常需要按绘制顺序在 VBO 中提供六个顶点（共享顶点可能重复存储）。使用 EBO，则可以在 VBO 中只保存四个顶点，再用索引描述两个三角形：

```cpp
float vertices[] = {
    // 位置：x, y, z
    -0.5f, -0.5f, 0.0f, // 顶点 0
     0.5f, -0.5f, 0.0f, // 顶点 1
     0.5f,  0.5f, 0.0f, // 顶点 2
    -0.5f,  0.5f, 0.0f  // 顶点 3
};

unsigned int indices[] = {
    0, 1, 2, // 第一个三角形
    0, 2, 3  // 第二个三角形
};
```

EBO 中的数字是顶点索引，不是顶点坐标。索引 `0` 表示使用 VBO 中的第 0 个顶点。

## 3. 三者如何关联？

配置顶点数据时，通常按以下顺序操作：

1. 创建 VAO、VBO、EBO。
2. 绑定 VAO，指定当前要配置的顶点数组对象。注意VAO必须最先绑定
3. 绑定 VBO，并通过 `glBufferData()` 上传顶点数据。
4. 调用 `glVertexAttribPointer()` 描述顶点属性格式。该调用会把当时绑定的 VBO 记录到当前 VAO 对应的顶点属性中。
5. 绑定 EBO，并通过 `glBufferData()` 上传索引数据。`GL_ELEMENT_ARRAY_BUFFER` 的绑定会直接记录在当前 VAO 中。

关系示意：

```text
                  VAO
        ┌──────────────────────┐
        │ 顶点属性配置          │
        │ 位置 → VBO            │
        │ 颜色 → VBO（如有）    │
        │ EBO 绑定              │
        └───────┬────────┬─────┘
                │        │
                ▼        ▼
              VBO        EBO
          顶点属性数据   顶点索引
```

**注意两个容易混淆的细节：**

- `GL_ARRAY_BUFFER` 的当前绑定本身不是 VAO 状态；但调用 `glVertexAttribPointer()` 时，当前绑定的 VBO 会被记录到对应顶点属性中。因此，之后执行 `glBindBuffer(GL_ARRAY_BUFFER, 0)` 不会清除这项关联。
- `GL_ELEMENT_ARRAY_BUFFER` 的绑定属于 VAO 状态。因此，配置完 EBO 后，如果仍然绑定着该 VAO，不要为了“解绑”而执行 `glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0)`，否则会把 VAO 中记录的 EBO 解绑。通常直接解绑 VAO 即可。

## 4. 基本配置代码

```cpp
unsigned int VAO, VBO, EBO;
glGenVertexArrays(1, &VAO);
glGenBuffers(1, &VBO);
glGenBuffers(1, &EBO);

// 先绑定 VAO，再配置它的顶点属性和 EBO
glBindVertexArray(VAO);

// 上传顶点数据
glBindBuffer(GL_ARRAY_BUFFER, VBO);
glBufferData(GL_ARRAY_BUFFER, sizeof(vertices),
             vertices, GL_STATIC_DRAW);

// 描述位置属性：每个顶点 3 个 float
glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE,
                      3 * sizeof(float), (void*)0);
glEnableVertexAttribArray(0);

// 上传索引数据；EBO 绑定会被当前 VAO 记录
glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices),
             indices, GL_STATIC_DRAW);

// GL_ARRAY_BUFFER 可以解绑；顶点属性已经记录了 VBO
glBindBuffer(GL_ARRAY_BUFFER, 0);

// 解绑 VAO，结束配置
glBindVertexArray(0);
```

## 5. 绘制时有什么区别？

### 不使用 EBO：`glDrawArrays()`

```cpp
glBindVertexArray(VAO);
glDrawArrays(GL_TRIANGLES, 0, 6);
```

OpenGL 按顺序读取顶点数据。这里的 `6` 表示使用 6 个顶点。

### 使用 EBO：`glDrawElements()`

```cpp
glBindVertexArray(VAO);
glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
```

OpenGL 根据 VAO 中记录的 EBO 读取索引，再按索引访问顶点数据。参数 `6` 表示读取 6 个索引，`GL_UNSIGNED_INT` 表示索引元素的类型，最后的 `0` 表示从 EBO 的起始偏移处读取。

## 6. 总结

| 对比 | VAO | VBO | EBO |
|---|---|---|---|
| 存储顶点坐标等实际数据 | 否 | 是 | 否 |
| 存储顶点索引 | 否 | 否 | 是 |
| 记录顶点属性格式 | 是 | 否 | 否 |
| 记录与顶点属性关联的 VBO | 是 | — | — |
| 记录 EBO 绑定 | 是 | — | — |

**一句话总结：VBO 保存顶点属性数据，EBO 保存顶点索引，VAO 保存顶点输入配置。绘制时绑定 VAO，再调用 `glDrawArrays()` 或 `glDrawElements()`。**
