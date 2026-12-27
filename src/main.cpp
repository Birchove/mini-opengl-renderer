#include "graphics/Shader.hpp"
#include "graphics/Texture.hpp"
#include "core/Transform.hpp"
#include "core/Camera.hpp"
#include "app/InputController.hpp"
#include "scene/Light.hpp"
#include "scene/Material.hpp"

#include <glad/gl.h>        // GLAD: opengl 函数加载器，管理opengl的指针
#include <GLFW/glfw3.h>     // GLFW: 窗口和输入管理器， FrameWork
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <exception>
#include <filesystem>
#include <iostream>
#include <cstddef>
#include <algorithm>

// 调整window大小时, 视口大小应同步改变.
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;  // 消除 MSVC /W4 未使用参数警告
    glViewport(0, 0, width, height);
}

// 顶点数据
struct Vertex {
    glm::vec3 position; // 顶点位置
    glm::vec3 normal;   // 法向量(单位)
    glm::vec2 uv;       // 映射到的纹理坐标
};


// 全局的辅助VAO配置函数, 避免重复codes
void configureMeshVAO(GLuint vao, GLuint vbo, GLuint ebo) {
    constexpr GLuint VERTEX_BINDING = 0;

    glVertexArrayVertexBuffer(
        vao,
        VERTEX_BINDING,
        vbo,
        0,
        static_cast<GLsizei>(sizeof(Vertex))
    );

    // ebo 直接绑定就行
    glVertexArrayElementBuffer(vao, ebo);

    // 统一配置参数: 匿名函数封装
    const auto configureAttribute = [vao] (GLuint location, GLuint componentCount, GLuint offset) {
        glEnableVertexArrayAttrib(vao, location);

        glVertexArrayAttribFormat(
            vao,
            location,
            componentCount,
            GL_FLOAT,
            GL_FALSE,
            offset
        );

        glVertexArrayAttribBinding(
            vao,
            location,
            VERTEX_BINDING
        );

    };

    // 分别配置顶点的位置, 法线, uv
    configureAttribute(
        0, 3, static_cast<GLuint>(offsetof(Vertex, position))
    );

    configureAttribute(
        1, 3, static_cast<GLuint>(offsetof(Vertex, normal))
    );

    configureAttribute(
        2, 2, static_cast<GLuint>(offsetof(Vertex, uv))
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
    // 请求 GLFW 创建支持 sRGB 编码的默认 Framebuffer
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);

    // 操作系统的窗口尺寸, exe程序的窗口大小
    GLFWwindow* window = glfwCreateWindow(1600, 1200, "MiniRenderer", nullptr, nullptr);
    // width, height, title, ..., ...

    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    // 检查GLAD初始化
    if (!gladLoadGL(glfwGetProcAddress)) {  // glad 2 api形式
        std::cout << "Fail to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    // 检查Framebuffer是否支持sRGB编码
    GLint framebufferEncoding = GL_LINEAR;

    glGetFramebufferAttachmentParameteriv(
        GL_FRAMEBUFFER,
        GL_BACK_LEFT,
        GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING,
        &framebufferEncoding
    );

    if (framebufferEncoding != GL_SRGB) {
        std::cerr << "ERROR: sRGB framebuffer is not supported."
                << std::endl;

        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    // 启用硬件 sRGB 输出编码
    glEnable(GL_FRAMEBUFFER_SRGB);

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
        Shader lightShader(shaderDir / "light.vert",shaderDir / "light.frag");

        // 加载 Texture
        const std::filesystem::path textureDir(TEXTURE_DIR);
        Texture catTexture(textureDir / "Cat03.jpg", TextureColorSpace::SRGB);   // channels == 3
        Texture mioTexture(textureDir / "mio11.png", TextureColorSpace::SRGB);   // channels == 4

        // 创建水平地面
        Vertex planeVertices[] = {
            // Position          Normal       UV

            {{-0.5f, 0.0f, -0.5f}, {0, 1, 0}, {0, 0}},
            {{-0.5f, 0.0f,  0.5f}, {0, 1, 0}, {0, 5}},
            {{ 0.5f, 0.0f,  0.5f}, {0, 1, 0}, {5, 5}},
            {{ 0.5f, 0.0f, -0.5f}, {0, 1, 0}, {5, 0}}
        };

        GLuint planeIndices[] = {
            0, 1, 2,
            0, 2, 3
        };

        // Cube: 6 faces × 4 vertices = 24 vertices
        Vertex cubeVertices[] = {
            // Front (+Z)
            {{-0.5f, -0.5f,  0.5f}, { 0,  0,  1}, {0, 0}},
            {{ 0.5f, -0.5f,  0.5f}, { 0,  0,  1}, {1, 0}},
            {{ 0.5f,  0.5f,  0.5f}, { 0,  0,  1}, {1, 1}},
            {{-0.5f,  0.5f,  0.5f}, { 0,  0,  1}, {0, 1}},

            // Back (-Z)
            {{ 0.5f, -0.5f, -0.5f}, { 0,  0, -1}, {0, 0}},
            {{-0.5f, -0.5f, -0.5f}, { 0,  0, -1}, {1, 0}},
            {{-0.5f,  0.5f, -0.5f}, { 0,  0, -1}, {1, 1}},
            {{ 0.5f,  0.5f, -0.5f}, { 0,  0, -1}, {0, 1}},

            // Right (+X)
            {{ 0.5f, -0.5f,  0.5f}, { 1,  0,  0}, {0, 0}},
            {{ 0.5f, -0.5f, -0.5f}, { 1,  0,  0}, {1, 0}},
            {{ 0.5f,  0.5f, -0.5f}, { 1,  0,  0}, {1, 1}},
            {{ 0.5f,  0.5f,  0.5f}, { 1,  0,  0}, {0, 1}},

            // Left (-X)
            {{-0.5f, -0.5f, -0.5f}, {-1,  0,  0}, {0, 0}},
            {{-0.5f, -0.5f,  0.5f}, {-1,  0,  0}, {1, 0}},
            {{-0.5f,  0.5f,  0.5f}, {-1,  0,  0}, {1, 1}},
            {{-0.5f,  0.5f, -0.5f}, {-1,  0,  0}, {0, 1}},

            // Top (+Y)
            {{-0.5f,  0.5f,  0.5f}, { 0,  1,  0}, {0, 0}},
            {{ 0.5f,  0.5f,  0.5f}, { 0,  1,  0}, {1, 0}},
            {{ 0.5f,  0.5f, -0.5f}, { 0,  1,  0}, {1, 1}},
            {{-0.5f,  0.5f, -0.5f}, { 0,  1,  0}, {0, 1}},

            // Bottom (-Y)
            {{-0.5f, -0.5f, -0.5f}, { 0, -1,  0}, {0, 0}},
            {{ 0.5f, -0.5f, -0.5f}, { 0, -1,  0}, {1, 0}},
            {{ 0.5f, -0.5f,  0.5f}, { 0, -1,  0}, {1, 1}},
            {{-0.5f, -0.5f,  0.5f}, { 0, -1,  0}, {0, 1}}
        };

        // 6 faces × 2 triangles × 3 indices = 36 indices
        unsigned int cubeIndices[] = {
            0,  1,  2,   0,  2,  3,  // Front
            4,  5,  6,   4,  6,  7,  // Back
            8,  9, 10,   8, 10, 11,  // Right
            12, 13, 14,  12, 14, 15,  // Left
            16, 17, 18,  16, 18, 19,  // Top
            20, 21, 22,  20, 22, 23   // Bottom
        };

        // 实际上 glVertexAttribPointer, glEnableVertexAttribArray 属于VAO[如何解析]的部分
        // - VBO（Vertex Buffer Object）：存储顶点数据。
        // - VAO（Vertex Array Object）：记录如何解析这些顶点数据，以及使用哪些 VBO。

        GLuint planeVAO = 0;
        GLuint planeVBO = 0;
        GLuint planeEBO = 0;

        // 1. 使用现代DSA(Direct State Access)创建对象并给予默认状态.
        glCreateVertexArrays(1, &planeVAO);
        glCreateBuffers(1, &planeVBO);
        glCreateBuffers(1, &planeEBO);

        // 2. 配置VBO/EBO, 使用不可变存储
        //                  名称, 大小,             顶点数组指针, ...
       glNamedBufferStorage(
            planeVBO,
            sizeof(planeVertices),
            planeVertices,
            0
        );

        glNamedBufferStorage(
            planeEBO,
            sizeof(planeIndices),
            planeIndices,
            0
        );
        // 3. 设置VAO顶点缓冲绑定, 使用定义的辅助函数简化代码
        configureMeshVAO(planeVAO, planeVBO, planeEBO);


        GLuint cubeVAO, cubeVBO, cubeEBO;

        glCreateVertexArrays(1, &cubeVAO);
        glCreateBuffers(1, &cubeVBO);
        glCreateBuffers(1, &cubeEBO);

        // Immutable buffer storage
        glNamedBufferStorage(
            cubeVBO, sizeof(cubeVertices), cubeVertices, 0
        );
        glNamedBufferStorage(
            cubeEBO, sizeof(cubeIndices), cubeIndices, 0
        );

        configureMeshVAO(cubeVAO, cubeVBO, cubeEBO);

        // Rendering: 清空颜色缓存
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);   // 清空后填充的颜色, 状态设置, 可以在循环外
        // 启用深度测试
        glEnable(GL_DEPTH_TEST);

        // 启用背面剔除, 可以节省一半的计算. 被模型自身遮挡的背面像素就不再计算了
        // 但注意, 非封闭的面片, 如果背向观察就会消失. 所以往往用于封闭实体
        glEnable(GL_CULL_FACE);   // 1. 开启面剔除开关
        glCullFace(GL_BACK);      // 2. 剔除哪一面：背面
        glFrontFace(GL_CCW);      // 3. 怎么定义正面：逆时针
        
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);  // 规定实心展示

        
        // 循环中修改, 所以需要放到循环可见的位置
        constexpr GLint VIEW_POSITION_LOCATION = 11;

        // 材质分量的对应location
        constexpr GLint MATERIAL_AMBIENT_LOCATION = 12;
        constexpr GLint MATERIAL_DIFFUSE_LOCATION = 13;
        constexpr GLint MATERIAL_SPECULAR_LOCATION = 14;
        constexpr GLint MATERIAL_SHININESS_LOCATION = 15; 

        // Point Light
        constexpr GLint LIGHT_POSITION_LOCATION = 5;
        constexpr GLint LIGHT_COLOR_LOCATION = 6;

        constexpr GLint LIGHT_CONSTANT_LOCATION = 7;
        constexpr GLint LIGHT_LINEAR_LOCATION = 8;
        constexpr GLint LIGHT_QUADRATIC_LOCATION = 9;
        constexpr GLint LIGHT_INTENSITY_LOCATION = 10;

        PointLight pointLight{};

        // Static light properties
        shader.setVec3(
            LIGHT_COLOR_LOCATION,
            pointLight.color
        );

        shader.setFloat(
            LIGHT_CONSTANT_LOCATION,
            pointLight.attenuation.constant
        );

        shader.setFloat(
            LIGHT_LINEAR_LOCATION,
            pointLight.attenuation.linear
        );

        shader.setFloat(
            LIGHT_QUADRATIC_LOCATION,
            pointLight.attenuation.quadratic
        );

        shader.setFloat(
            LIGHT_INTENSITY_LOCATION,
            pointLight.intensity
        );

        // Model - Plane
        constexpr GLint MODEL_LOCATION = 1;
        Transform planeTransform;
        planeTransform.setPosition({0.0f, -0.5f, 0.0f});
        planeTransform.setScale({10.0f, 1.0f, 10.0f});

        // Model - Cube
        constexpr GLint NORMAL_MATRIX_LOCATION = 4;
        Transform cubeTransform;
        cubeTransform.setPosition({0.0f, 0.0f, 0.0f});

        // Model - light
        Transform lightTransform;
        lightTransform.setScale({0.15f, 0.15f, 0.15f});

        // Material - Plane
        const Material planeMaterial{
            {0.1f, 0.1f, 0.1f},  // Ambient
            {1.0f, 1.0f, 1.0f},  // Diffuse
            {0.04f, 0.04f, 0.04f}, // Specular
            8.0f                 // Shininess
        };

        // Material - Cube
        const Material cubeMaterial{
            {0.1f, 0.1f, 0.1f},
            {1.0f, 1.0f, 1.0f},
            {0.5f, 0.5f, 0.5f},
            64.0f
        };

        // View
        constexpr GLint VIEW_LOCATION = 2;
        Camera camera(
            glm::vec3(0.0f, 4.0f, 3.0f), // position
            glm::vec3(0.0f, 0.0f, 0.0f), // target
            glm::vec3(0.0f, 1.0f, 0.0f), // worldup
            45.0f                        // FOV
        );

        InputController input(window, camera, pointLight);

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
            const float deltaTime = // 避免拖动窗口/暂停时瞬移
                std::min(static_cast<float>(currentFrame - lastFrame), 0.1f);
            
            lastFrame = currentFrame;

            // Gamma Correction Toggle (G)
            const bool gammaToggled = input.process(deltaTime);

            if (gammaToggled) {
                if (input.gammaCorrectionEnabled()) {
                    glEnable(GL_FRAMEBUFFER_SRGB);
                } else {
                    glDisable(GL_FRAMEBUFFER_SRGB);
                }

                std::cout << "Gamma Correction: "
                        << (input.gammaCorrectionEnabled() ? "ON" : "OFF")
                        << std::endl;
            }

            // 每帧更新 Camera Uniform
            shader.setMat4(VIEW_LOCATION, camera.viewMatrix());
            shader.setVec3(VIEW_POSITION_LOCATION, camera.position());
            
            // Light uniform, 供shader计算其表面数值
            shader.setVec3(LIGHT_POSITION_LOCATION, pointLight.position);
            
            // light 本身的位置, 变换以及本身的shader, 用于展示light自己
            lightTransform.setPosition(pointLight.position);
            lightShader.setMat4(2, camera.viewMatrix());

            // render:
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);           // 清空color空间的缓存, 状态使用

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
                    // Light Shader
                    lightShader.setMat4(3, projection);

                    lastWidth = framebufferWidth;
                    lastHeight = framebufferHeight;
                    lastFovDegrees = currentFov;
                }

            shader.use();   // 使用shader
            // 因为同时用了lightshader, 所以需要在循环内use()

            // Draw Plane
            {
                // model 本身绘制
                const glm::mat4 model = planeTransform.modelMatrix();

                const glm::mat3 normalMatrix = planeTransform.normalMatrix();

                shader.setMat4(MODEL_LOCATION, model);
                shader.setMat3(NORMAL_MATRIX_LOCATION, normalMatrix);

                // 材质/纹理 的绘制
                // Bind Diffuse Map
                mioTexture.bind(0);

                // Apply Material
                shader.setVec3(
                    MATERIAL_AMBIENT_LOCATION,
                    planeMaterial.ambient
                );

                shader.setVec3(
                    MATERIAL_DIFFUSE_LOCATION,
                    planeMaterial.diffuse
                );

                shader.setVec3(
                    MATERIAL_SPECULAR_LOCATION,
                    planeMaterial.specular
                );

                shader.setFloat(
                    MATERIAL_SHININESS_LOCATION,
                    planeMaterial.shininess
                );

                // 完成绑定
                glBindVertexArray(planeVAO);

                glDrawElements(
                    GL_TRIANGLES,
                    6,
                    GL_UNSIGNED_INT,
                    nullptr
                );
            }

            // Draw Cube
            {
                cubeTransform.rotateLocal(
                    deltaTime * 0.5f,
                    glm::vec3(0.0f, 1.0f, 0.0f)
                );

                const glm::mat4 model = cubeTransform.modelMatrix();

                const glm::mat3 normalMatrix = cubeTransform.normalMatrix();

                shader.setMat4(MODEL_LOCATION, model);
                shader.setMat3(NORMAL_MATRIX_LOCATION, normalMatrix);

                // 材质/纹理 绑定
                // Bind Diffuse Map
                catTexture.bind(0);

                // Apply Material
                shader.setVec3(
                    MATERIAL_AMBIENT_LOCATION,
                    cubeMaterial.ambient
                );

                shader.setVec3(
                    MATERIAL_DIFFUSE_LOCATION,
                    cubeMaterial.diffuse
                );

                shader.setVec3(
                    MATERIAL_SPECULAR_LOCATION,
                    cubeMaterial.specular
                );

                shader.setFloat(
                    MATERIAL_SHININESS_LOCATION,
                    cubeMaterial.shininess
                );

                // 完成绑定
                glBindVertexArray(cubeVAO);

                glDrawElements(
                    GL_TRIANGLES,
                    36,
                    GL_UNSIGNED_INT,
                    nullptr
                );
            }

            // Draw Light Source
            {
                lightShader.setMat4(
                    1,
                    lightTransform.modelMatrix()
                );

                lightShader.setVec3(
                    4,
                    pointLight.color
                );

                lightShader.use();

                glBindVertexArray(cubeVAO);

                glDrawElements(
                    GL_TRIANGLES,
                    36,
                    GL_UNSIGNED_INT,
                    nullptr
                );
            }
            
            glfwSwapBuffers(window);    // double buffer[双缓冲绘图], 使得整个图像可以瞬间被显示.
                                        // 前缓冲在屏幕展示, 后缓冲计算下一个屏幕图像, 交换后完成更新
            glfwPollEvents();       // 检查事件并更新
        }
        
        // [首次出现] glDeleteVertexArrays(n, arrays)
        // 输入: n - 待删除的 VAO 数量; arrays - 存放 VAO ID 的数组指针
        // 输出: 无
        // 作用: 释放 GPU 上的顶点数组对象
        glDeleteVertexArrays(1, &planeVAO);

        // [首次出现] glDeleteBuffers(n, buffers)
        // 输入: n - 待删除的缓冲对象数量; buffers - 存放缓冲 ID 的数组指针
        // 输出: 无
        // 作用: 释放 GPU 上的 VBO / EBO 缓冲对象
        glDeleteBuffers(1, &planeVBO);
        glDeleteBuffers(1, &planeEBO);

        // 释放Cube资源
        glDeleteVertexArrays(1, &cubeVAO);
        glDeleteBuffers(1, &cubeVBO);
        glDeleteBuffers(1, &cubeEBO);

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