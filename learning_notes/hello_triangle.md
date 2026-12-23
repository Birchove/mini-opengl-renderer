以下是对官方codes中, 针对于"状态机"而言, 对于codes的一些解读.

理解这段代码，最重要的是区分两个概念：

1. **状态设置（State Configuration）**：告诉 OpenGL 接下来应该如何工作。
2. **状态使用（State Consumption）**：利用已经设置好的状态，执行具体的渲染操作。

另外，OpenGL 的状态不仅存在于全局 Context 中，也存在于 VAO、VBO、Shader Program 等对象内部。

## **1. 先理解两类状态**

| 类型            | 含义                  | 举例                                        |
| ------------- | ------------------- | ----------------------------------------- |
| Context State | 当前 OpenGL 上下文的状态    | 当前绑定的 VAO、VBO、Shader、清屏颜色                 |
| Object State  | 某个 OpenGL 对象内部保存的配置 | VAO 的顶点属性配置、VBO 的数据、Shader Program 的可执行程序 |

可以把 OpenGL 理解为一个状态机：

- 设置状态：修改状态机中的某些参数。
- 绑定对象：选择当前要操作的对象。
- 使用状态：执行操作时，OpenGL 根据当前状态决定如何执行。

## **2. 初始化阶段：创建与配置**

### **A. Shader 部分**

| 代码                      | 操作类型         | 修改了什么                |
| ----------------------- | ------------ | -------------------- |
| `glCreateShader()`      | 创建对象         | 创建 Shader 对象         |
| `glShaderSource()`      | Object State | 设置 Shader 源代码        |
| `glCompileShader()`     | Object State | 编译 Shader，保存编译结果     |
| `glGetShaderiv()`       | 查询           | 获取编译状态，不修改状态         |
| `glGetShaderInfoLog()`  | 查询           | 获取编译日志，不修改状态         |
| `glCreateProgram()`     | 创建对象         | 创建 Shader Program    |
| `glAttachShader()`      | Object State | 将 Shader 附加到 Program |
| `glLinkProgram()`       | Object State | 链接 Program，生成可执行程序   |
| `glGetProgramiv()`      | 查询           | 获取链接状态               |
| `glGetProgramInfoLog()` | 查询           | 获取链接日志               |
| `glDeleteShader()`      | 资源管理         | 标记 Shader 对象删除       |

这一部分主要是在**构建 Shader Program 对象**，还没有真正开始渲染。

### **B. VAO / VBO 部分**

这是理解 OpenGL 状态机最重要的一部分。

| 代码                                   | 操作类型          | 修改了什么                        |
| ------------------------------------ | ------------- | ---------------------------- |
| `glGenVertexArrays()`                | 创建对象名称        | 获取 VAO ID                    |
| `glGenBuffers()`                     | 创建对象名称        | 获取 VBO ID                    |
| `glBindVertexArray(VAO)`             | Context State | 设置当前 VAO                     |
| `glBindBuffer(GL_ARRAY_BUFFER, VBO)` | Context State | 设置当前 GL_ARRAY_BUFFER 绑定的 VBO |
| `glBufferData()`                     | Object State  | 为当前绑定的 VBO 分配显存并上传数据         |
| `glVertexAttribPointer()`            | Object State  | 配置当前 VAO 的顶点属性布局             |
| `glEnableVertexAttribArray()`        | Object State  | 启用当前 VAO 中对应的顶点属性            |
| `glBindBuffer(GL_ARRAY_BUFFER, 0)`   | Context State | 解除当前 GL_ARRAY_BUFFER 绑定      |
| `glBindVertexArray(0)`               | Context State | 解除当前 VAO 绑定                  |

这里特别强调三个操作：

**①&#x20;**`glBindVertexArray(VAO)`

选择当前 VAO，后续对顶点属性的配置会记录到它里面。

**②&#x20;**`glBindBuffer(GL_ARRAY_BUFFER, VBO)`

将 VBO 绑定到 `GL_ARRAY_BUFFER` 这个绑定点，后续针对该绑定点的操作就会作用于这个 VBO。

**③&#x20;**`glVertexAttribPointer()`

它比较特殊：不仅设置顶点属性的格式，还会把当前绑定的 VBO 记录到当前 VAO 对应的顶点属性配置中。

因此，即使之后执行：

```cpp
glBindBuffer(GL_ARRAY_BUFFER, 0);
```

VAO 仍然保留之前记录的 VBO 关联。

## **3. 渲染循环：使用状态并执行操作**

这一部分可以分成三类。

### **A. 修改状态**

```cpp
glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
```

状态设置

修改 Context 中的清屏颜色状态。

这个颜色会一直保留，直到下一次调用 `glClearColor()` 修改它。

### **B. 选择当前对象**

```cpp
glUseProgram(shaderProgram);
glBindVertexArray(VAO);
```

状态设置

| 函数                    | 修改的状态                |
| --------------------- | -------------------- |
| `glUseProgram()`      | 当前使用的 Shader Program |
| `glBindVertexArray()` | 当前绑定的 VAO            |

它们不会立即绘制任何东西，而是告诉 OpenGL：**接下来使用哪个 Shader 和哪套顶点数据配置。**

### **C. 执行渲染操作**

```cpp
glClear(GL_COLOR_BUFFER_BIT);

glDrawArrays(GL_TRIANGLES, 0, 3);
```

状态使用 / 执行操作

`glClear()`：

使用之前设置的清屏颜色，清除当前帧缓冲区的颜色内容。

`glDrawArrays()`：

使用当前的：

- Shader Program。
- VAO。
- VAO 中记录的顶点属性配置。
- 顶点缓冲区中的数据。

执行实际绘制，将结果写入当前帧缓冲区。

这是整个流程中真正发出绘制命令的地方。

### **D. GLFW 部分**

这两个不是 OpenGL 状态设置，而是窗口管理操作：

```cpp
glfwSwapBuffers(window);
glfwPollEvents();
```

- `glfwSwapBuffers()`：交换前后缓冲区，将渲染好的画面呈现到窗口。
- `glfwPollEvents()`：处理键盘、鼠标、窗口尺寸变化等事件。

## **4. 其他值得注意的操作**

```cpp
// glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
```

状态设置

修改多边形绘制模式：

- `GL_FILL`：填充多边形。
- `GL_LINE`：只绘制边框（线框模式）。

它修改的是 OpenGL Context 中的 Polygon Mode 状态。

因此，只要不改变这个状态，就不需要每帧重新调用。

最后的资源释放：

```cpp
glDeleteVertexArrays(1, &VAO);
glDeleteBuffers(1, &VBO);
glDeleteProgram(shaderProgram);
```

这些属于资源生命周期管理，不是普通的渲染状态设置。

## **5. 最终整理：整套代码的执行逻辑**

## **OpenGL 渲染流程**

**第一阶段：初始化**

创建对象、配置对象内部状态

- 创建并编译 Shader
- 创建并链接 Shader Program
- 创建 VBO，上传顶点数据
- 创建 VAO，配置顶点属性

**第二阶段：每帧渲染**

选择状态、执行渲染

1. `processInput()`：处理输入
2. `glClearColor()`：设置清屏颜色
3. `glClear()`：清除上一帧内容
4. `glUseProgram()`：选择 Shader
5. `glBindVertexArray()`：选择 VAO
6. `glDrawArrays()`：执行绘制
7. `glfwSwapBuffers()`：显示画面
8. `glfwPollEvents()`：处理窗口事件

**第三阶段：退出**

- 删除 VAO、VBO、Shader Program
- 终止 GLFW

## **6. 你现在最需要记住的规律**

| 函数类型          | 代表函数                                       | 是否每帧执行   |
| ------------- | ------------------------------------------ | -------- |
| 创建资源          | `glGenBuffers()`、`glCreateShader()`        | 否        |
| 修改对象配置        | `glBufferData()`、`glVertexAttribPointer()` | 通常否      |
| 修改 Context 状态 | `glUseProgram()`、`glBindVertexArray()`     | 视情况，通常每帧 |
| 执行渲染操作        | `glClear()`、`glDrawArrays()`               | 是        |
| 查询状态          | `glGetShaderiv()`                          | 通常否      |
| 释放资源          | `glDeleteBuffers()`                        | 退出或不再需要时 |

**一个特别重要的认识：OpenGL 是状态机，并不意味着每个函数都在修改状态。**

有些函数设置状态，有些函数查询状态，有些函数使用当前状态执行操作。后续学习纹理、深度测试、混合、帧缓冲时，也可以沿用这套理解方式。

另外，绑定操作本身也是状态修改：它既选择了当前对象，也决定了后续操作作用于哪个对象。