#include "Shader.hpp"
#include "Texture.hpp"

#include <glad/gl.h>        // GLAD: opengl 函数加载器，管理opengl的指针
#include <GLFW/glfw3.h>     // GLFW: 窗口和输入管理器， FrameWork

#include <exception>
#include <filesystem>
#include <iostream>

// 调整window大小时, 视口大小应同步改变.
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;  // 消除 MSVC /W4 未使用参数警告
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow* window) {
    // 如果没有按下 esc, 那么返回 GLFW_RELEASE, 反之↓
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
}

int main() {
    glfwInit();
    // glfwWindowHint: 配置GLFW，第一个param为所选选项，下一个是对应值
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);  // 主版本
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);  // 次版本， 合起来就是 4.6
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);  // 使用core profile

    // 操作系统的窗口尺寸, exe程序的窗口大小
    GLFWwindow* window = glfwCreateWindow(800, 600, "LearnOpenGL", NULL, NULL);
    // width, height, title, ..., ...

    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress)) {  // glad 2 api形式
        std::cout << "Fail to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    // 视口大小, window 内的位置: 此处即从window左下角开始, 占满window
    glViewport(0, 0, 800, 600);
    // first two: 左下; width, height

    // 定义函数之后, 必须完成注册; 此处注册窗口尺寸变化回调
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    int exitCode = 0;

    // 独立作用域：确保 shader 在 glfwTerminate() 销毁上下文前完成析构
    try {
        // [首次出现] std::filesystem::path(const char*) 构造及 operator/ 重载
        // 输入: 路径字符串（此处由 CMake 注入 SHADER_DIR 宏）；右侧为子文件名
        // 输出: 拼接后的跨平台路径对象
        // 作用: 自动处理路径分隔符，定位 shaders/ 目录下的着色器源码文件
        const std::filesystem::path shaderDir(SHADER_DIR);
        Shader shader(shaderDir / "basic.vert", shaderDir / "basic.frag");

        // 加载 Texture
        const std::filesystem::path textureDir(TEXTURE_DIR);
        Texture catTexture(textureDir / "Cat03.jpg");   // channels == 3
        Texture mioTexture(textureDir / "mio11.png");   // channels == 4

        // 顶点数据：位置(3) + 颜色(3，色环等距) + 纹理坐标UV(2)
        float vertices[] = {
            // 位置                // 颜色                // UV
             0.5f,  0.5f, 0.0f,   1.0f, 0.0f, 0.0f,     1.0f, 1.0f,  // 右上
             0.5f, -0.5f, 0.0f,   0.5f, 1.0f, 0.0f,     1.0f, 0.0f,  // 右下
            -0.5f, -0.5f, 0.0f,   0.0f, 1.0f, 1.0f,     0.0f, 0.0f,  // 左下
            -0.5f,  0.5f, 0.0f,   0.5f, 0.0f, 1.0f,     0.0f, 1.0f   // 左上
        };

        unsigned int indices[] = {
            0, 1, 3,
            1, 2, 3
        };

        // 实际上 glVertexAttribPointer, glEnableVertexAttribArray 属于VAO[如何解析]的部分
        // - VBO（Vertex Buffer Object）：存储顶点数据。
        // - VAO（Vertex Array Object）：记录如何解析这些顶点数据，以及使用哪些 VBO。

        unsigned int VAO, VBO, EBO;

        // 创建三个对象
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);

        // 1. 绑定 VAO
        glBindVertexArray(VAO);

        // 2. 绑定并配置 VBO
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

        // 3. 绑定并配置 EBO
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

        // 4. 配置顶点属性
        // 位置属性 (location = 0)
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);

        // 颜色属性 (location = 1)
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        // 纹理坐标属性 (location = 2)：2 个 float，偏移跳过 6 个 float
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                              reinterpret_cast<void*>(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        // 5. 解除绑定
        glBindBuffer(GL_ARRAY_BUFFER, 0);   // VBO 已经被写入VAO了, 可解绑
        glBindVertexArray(0);               // VAO已经存起来了, 这个状态可清空

        // Rendering: 清空颜色缓存
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);   // 清空后填充的颜色, 状态设置, 可以在循环外

        // 渲染循环, 保持窗口开启, 始终在绘制图像
        while (!glfwWindowShouldClose(window)) {
            // 输入: 检查esc
            processInput(window);

            // render:
            glClear(GL_COLOR_BUFFER_BIT);           // 清空color空间的缓存, 状态使用

            // 调用对应shader
            shader.use();
            // 给shader设置纹理(规定是哪个unit)
            shader.setInt("uTexture1", 0);  // 告诉采样器读取 0 号纹理单元
            catTexture.bind(0);             // 把 Cat03.jpg 绑定到 0 号纹理单元
            shader.setInt("uTexture2", 1);  // uTexture2 -> GL_TEXTURE1
            mioTexture.bind(1);

            // 需求: 颜色随时间变化
            // 获取自 glfwInit() 起经过的秒数，用于驱动动画或随时间变化的 shader 参数
            const double timeValue = glfwGetTime();

            shader.setFloat("uTime", static_cast<float>(timeValue));

            glBindVertexArray(VAO);     // 因为我们实际上没有修改VAO, 所以每次赋值回来就可以

            // 绘制实心矩形:
            // glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);   // shape, #indices, type of index, 偏移量

            // 绘制一半线框, 一半实心:
                // 第一个三角形：实心
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_INT, nullptr);

                // 第二个三角形：线框
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_INT,
                        (void*)(3 * sizeof(unsigned int)));

            glfwSwapBuffers(window);    // double buffer[双缓冲绘图], 使得整个图像可以瞬间被显示.
                                        // 前缓冲在屏幕展示, 后缓冲计算下一个屏幕图像, 交换后完成更新
            glfwPollEvents();       // 检查事件并更新
        }

        // [首次出现] glDeleteVertexArrays(n, arrays)
        // 输入: n - 待删除的 VAO 数量; arrays - 存放 VAO ID 的数组指针
        // 输出: 无
        // 作用: 释放 GPU 上的顶点数组对象
        glDeleteVertexArrays(1, &VAO);

        // [首次出现] glDeleteBuffers(n, buffers)
        // 输入: n - 待删除的缓冲对象数量; buffers - 存放缓冲 ID 的数组指针
        // 输出: 无
        // 作用: 释放 GPU 上的 VBO / EBO 缓冲对象
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
    } catch (const std::exception& e) {
        // [首次出现] std::exception::what()
        // 输入: 无
        // 输出: const char*（异常携带的错误描述字符串）
        // 作用: 获取捕获到的异常信息并打印，方便定位文件读取/编译/链接错误
        std::cerr << e.what() << std::endl;
        exitCode = -1;
    }

    glfwTerminate();    // 停止渲染并释放所有资源.
    return exitCode;
}