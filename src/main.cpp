#include <glad/gl.h>        // GLAD: opengl 函数加载器，管理opengl的指针
#include <GLFW/glfw3.h>     // GLFW: 窗口和输入管理器， FrameWork

#include <iostream>

// 硬编码着色器源代码(后续再分离)
const char* vertexShaderSource = "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"
    "void main()\n"
    "{\n"
    "   gl_Position = vec4(aPos.x, aPos.y, aPos.z, 1.0);\n"
    "}\0";

// 硬编码 fragment shader, 这两种定义char方式都相同
const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;

void main()
{
    FragColor = vec4(1.0f, 0.5f, 0.2f, 1.0f);
}
)";

// 调整window大小时, 视口大小应同步改变. 
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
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
        return -1;
    }

    // 视口大小, window 内的位置: 此处即从window左下角开始, 占满window
    glViewport(0, 0, 800, 600);
    // first two: 左下; width, height

    // 定义函数之后, 必须完成注册; 此处注册窗口尺寸变化回调
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    
    // 创建着色器对象. 赋予对应ID
    unsigned int vertexShader;
    vertexShader = glCreateShader(GL_VERTEX_SHADER);    // 类型为顶点着色器

    // 待编译着色器, 源码字符串数量, 源码字符串, ...
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);   // compile

    // ---- 检验着色器编译是否成功
    int success;
    char infolog[512];
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);

    if (!success) {
        glGetShaderInfoLog(vertexShader, 512, NULL, infolog);
        std::cout << "ERROR: 编译失败\n" << infolog << std::endl;
    }
    // ---- 检查着色器编译, 若失败则输出日志

    unsigned int fragmentShader;    // ID
    fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);     // type
    // 第三个参数实际上是字符串指针数组(长度为第二个参数). 所以需要传入char*的地址, 即使用 & 
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);


    // 创建着色器程序 object: 连接并使用多个着色器
    unsigned int shaderProgram;     // ID
    shaderProgram = glCreateProgram();  // Create

    // Attach shaders
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);
    
    // --- 检查shader链接是否出错
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(shaderProgram, 512, NULL, infolog);
        std::cout << "ERROR: Shader链接时出错\n" << infolog << std::endl;
    }
    // --- 检查完毕

    // Link 完成后, Program已经拥有对应程序, 不需要原有的Shader对象
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    // 建立顶点数组对象
    float vertices[] = {
        0.5f, 0.5f, 0.0f,
        0.5f, -0.5f, 0.0f,
        -0.5f, -0.5f, 0.0f,
        -0.5f, 0.5f, 0.0f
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
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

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

        glUseProgram(shaderProgram);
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

    glfwTerminate();    // 停止渲染并释放所有资源.
    return 0;

}