#include "Shader.hpp"
#include "Texture.hpp"
#include "Transform.hpp"
#include "Camera.hpp"

#include <glad/gl.h>        // GLAD: opengl 函数加载器，管理opengl的指针
#include <GLFW/glfw3.h>     // GLFW: 窗口和输入管理器， FrameWork
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <exception>
#include <filesystem>
#include <iostream>

// 调整window大小时, 视口大小应同步改变.
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;  // 消除 MSVC /W4 未使用参数警告
    glViewport(0, 0, width, height);
}

// 处理键盘事件流
void processInput(
    GLFWwindow* window,
    Camera& camera,
    float deltaTime
) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    glm::vec2 movement(0.0f);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        movement.y += 1.0f;

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        movement.y -= 1.0f;

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        movement.x += 1.0f;

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        movement.x -= 1.0f;

    camera.move(movement, deltaTime);
}


// 鼠标输入状态
struct CameraInputState {
    Camera* camera = nullptr;

    bool firstMouse = true; // 首次鼠标事件不能移动, 防止闪屏
    double lastX = 0.0;
    double lastY = 0.0;
};


// 鼠标光标移动事件处理
void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    // glfwGetWindowUserPointer(window)
    // 输入: GLFW 窗口指针
    // 输出: 与窗口关联的 void* 用户指针
    // 作用: 获取之前保存的 CameraInputState
    auto* state = static_cast<CameraInputState*>(
        glfwGetWindowUserPointer(window)
    );

    if (state == nullptr || state->camera == nullptr)
        return;

    // 第一次只记录位置，避免突然跳转
    if (state->firstMouse) {
        state->lastX = xpos;
        state->lastY = ypos;
        state->firstMouse = false;
        return;
    }

    const float xOffset =
        static_cast<float>(xpos - state->lastX);

    // GLFW 的窗口坐标 Y 轴向下，因此反转符号
    const float yOffset =
        static_cast<float>(state->lastY - ypos);

    state->lastX = xpos;
    state->lastY = ypos;

    state->camera->processMouseMovement(xOffset, yOffset);
}

// 鼠标滚轮事件处理
void scrollCallback(GLFWwindow* window, double xOffset, double yOffset) {
    (void)xOffset;

    auto* state = static_cast<CameraInputState*>(
        glfwGetWindowUserPointer(window)
    );

    if (state == nullptr || state->camera == nullptr)
        return;

    state->camera->processMouseScroll(
        static_cast<float>(yOffset)
    );
}




int main() {
    // 初始化的同时, 检查 glfwInit 返回值. 防止初始时加载失败崩溃
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    // glfwWindowHint: 配置GLFW，第一个param为所选选项，下一个是对应值
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);  // 主版本
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);  // 次版本， 合起来就是 4.6
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);  // 使用core profile

    // 操作系统的窗口尺寸, exe程序的窗口大小
    GLFWwindow* window = glfwCreateWindow(1600, 1200, "MiniRenderer", nullptr, nullptr);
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

    // 视口大小, window 内的位置: 从window左下角开始 
    // 查询到真实的 Framebuffer 尺寸
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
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

        GLuint VAO, VBO, EBO;

        // 1. 使用现代DSA(Direct State Access)创建对象并给予默认状态.
        glCreateVertexArrays(1, &VAO);
        glCreateBuffers(1, &VBO);
        glCreateBuffers(1, &EBO);

        // 2. 配置VBO/EBO, 使用不可变存储
        //                  名称, 大小,             顶点数组指针, ...
        glNamedBufferStorage(VBO, sizeof(vertices), vertices, 0);
        glNamedBufferStorage(EBO, sizeof(indices), indices, 0);

        // 3. 设置VAO顶点缓冲绑定
        constexpr GLsizei stride = 8 * sizeof(float);   // 设置超参数, 便于后续修改
        //                       VAO名称, 缓冲区索引, 缓冲区名称, 数据起始偏移量, 步长
        glVertexArrayVertexBuffer(VAO, 0, VBO, 0, stride);
        glVertexArrayElementBuffer(VAO, EBO);


        // 4. 配置顶点属性
        // 位置属性 (location = 0)
        glEnableVertexArrayAttrib(VAO, 0);
                                // 名称, location, 顶点分量数, type, 是否normalize, 起始偏移量
        glVertexArrayAttribFormat(VAO, 0, 3, GL_FLOAT, GL_FALSE, 0);
                                // name, 属性索引, 顶点缓冲区索引
        glVertexArrayAttribBinding(VAO, 0, 0);


        // 颜色属性 (location = 1)
        glEnableVertexArrayAttrib(VAO, 1);
        glVertexArrayAttribFormat(VAO, 1, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float));
        glVertexArrayAttribBinding(VAO, 1, 0);

        // 纹理坐标属性 (location = 2)：2 个 float，偏移跳过 6 个 float
        glEnableVertexArrayAttrib(VAO, 2);
        glVertexArrayAttribFormat(VAO, 2, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float));
        glVertexArrayAttribBinding(VAO, 2, 0);

        // 5. [原本是]解除绑定, 使用DSA方式不会修改当前context, 所以无需解绑

        // Rendering: 清空颜色缓存
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);   // 清空后填充的颜色, 状态设置, 可以在循环外
        // 调用对应shader
        shader.use();                   // 着色器不改变, 所以可以循环外设置
        catTexture.bind(0);             // 把 Cat03.jpg 绑定到 0 号纹理单元
        mioTexture.bind(1);             // texture 循环中不变, 可以拿出来

        // Model
        constexpr GLint MODEL_LOCATION = 1;
        Transform transform;
        transform.setPosition({0.3f, 0.0f, 0.0f});
        transform.setRotationEulerXYZ({0.0f, 0.0f, 0.523599f});
        transform.setScale({0.8f, 0.8f, 1.0f});

        const glm::mat4 model = transform.modelMatrix();
        shader.setMat4(MODEL_LOCATION, model);

        // View
        constexpr GLint VIEW_LOCATION = 2;
        Camera camera(
            glm::vec3(0.0f, 4.0f, 3.0f), // position
            glm::vec3(0.0f, 0.0f, 0.0f), // target
            glm::vec3(0.0f, 1.0f, 0.0f), // worldup
            45.0f                        // FOV
        );
        CameraInputState cameraInput{&camera};
        
        // 作用: 将 CameraInputState 关联到窗口，供回调使用
        glfwSetWindowUserPointer(window, &cameraInput);

        // 输入: GLFW 窗口指针、鼠标位置回调函数
        // 输出: 原先注册的回调函数
        // 作用: 注册鼠标移动事件
        glfwSetCursorPosCallback(window, mouseCallback);

        // 作用: 注册鼠标滚轮事件
        glfwSetScrollCallback(window, scrollCallback);

        // glfwSetInputMode(window, mode, value)
        // 输入: 窗口、输入模式、模式对应的值
        // 输出: 无
        // 作用: 隐藏并捕获鼠标光标
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

        // Projection
        constexpr GLint PROJECTION_LOCATION = 3;
        // 只有窗口尺寸变化时, 才需要更新projection
        // 后续控制部分需要放到循环体内, 因为每帧都更新
        int framebufferWidth = 0;
        int framebufferHeight = 0;
        // 记录上一次使用的 Framebuffer 尺寸
        int lastWidth = -1;
        int lastHeight = -1;

        // 上一帧的时间, 配合计算实际移动距离
        double lastFrame = glfwGetTime();

        //  FOV 缓存
        float lastFovDegrees = -1.0f;

        // 渲染循环, 保持窗口开启, 始终在绘制图像
        while (!glfwWindowShouldClose(window)) {
            const double currentFrame = glfwGetTime();
            const float deltaTime =
                static_cast<float>(currentFrame - lastFrame);
            
            lastFrame = currentFrame;

            // 输入: 检查键盘, 鼠标事件
            processInput(window, camera, deltaTime);

            // 每帧更新 View Matrix
            shader.setMat4(VIEW_LOCATION, camera.viewMatrix());
            
            // render:
            glClear(GL_COLOR_BUFFER_BIT);           // 清空color空间的缓存, 状态使用

            // 需求: 颜色随时间变化
            // 获取自 glfwInit() 起经过的秒数，用于驱动动画或随时间变化的 shader 参数
            const double timeValue = glfwGetTime();

            shader.setFloat(0, static_cast<float>(timeValue));

            glBindVertexArray(VAO);     // 因为我们实际上没有修改VAO, 所以每次赋值回来就可以

            // 检查窗口变化(frame大小, fov大小), 应用projection变换
            const float currentFov = camera.fovDegrees();
            glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
            if (framebufferHeight > 0 && framebufferWidth > 0
                && (framebufferWidth != lastWidth || 
                    framebufferHeight != lastHeight || 
                    currentFov != lastFovDegrees)) {
                    const float aspect = static_cast<float> (framebufferWidth) / framebufferHeight;

                    const glm::mat4 projection = camera.projectionMatrix(aspect);

                    shader.setMat4(PROJECTION_LOCATION, projection);

                    lastWidth = framebufferWidth;
                    lastHeight = framebufferHeight;
                    lastFovDegrees = currentFov;
                }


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