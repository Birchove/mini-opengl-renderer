#include "graphics/Shader.hpp"
#include "graphics/Texture.hpp"
#include "graphics/Vertex.hpp"
#include "graphics/MeshData.hpp"
#include "graphics/Mesh.hpp"
#include "graphics/ShadowMap.hpp"
#include "graphics/GpuProfiler.hpp"

#include "core/Transform.hpp"
#include "core/Camera.hpp"

#include "app/InputController.hpp"

#include "scene/Light.hpp"
#include "scene/Material.hpp"
#include "scene/Model.hpp"
#include "scene/Primitives.hpp"

#include <glad/gl.h>        // GLAD: opengl 函数加载器，管理opengl的指针
#include <GLFW/glfw3.h>     // GLFW: 窗口和输入管理器， FrameWork
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <exception>
#include <filesystem>
#include <iostream>
#include <cstddef>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <cstdint>
#include <system_error>
#include <vector>

// 集中管理各 Shader 的 uniform location（需与 shaders/ 中的 layout(location) 保持一致）
namespace ShaderLocations {

namespace Main {
// Transform
constexpr GLint MODEL = 1;
constexpr GLint VIEW = 2;
constexpr GLint PROJECTION = 3;
constexpr GLint NORMAL_MATRIX = 4;

// Point Light
constexpr GLint LIGHT_POSITION = 5;
constexpr GLint LIGHT_COLOR = 6;
constexpr GLint LIGHT_CONSTANT = 7;
constexpr GLint LIGHT_LINEAR = 8;
constexpr GLint LIGHT_QUADRATIC = 9;
constexpr GLint LIGHT_INTENSITY = 10;

// Camera
constexpr GLint VIEW_POSITION = 11;

// Material
constexpr GLint MATERIAL_AMBIENT = 12;
constexpr GLint MATERIAL_DIFFUSE = 13;
constexpr GLint MATERIAL_SPECULAR = 14;
constexpr GLint MATERIAL_SHININESS = 15;

// Directional Light
constexpr GLint DIRECTIONAL_LIGHT_DIRECTION = 16;
constexpr GLint DIRECTIONAL_LIGHT_COLOR = 17;
constexpr GLint DIRECTIONAL_LIGHT_INTENSITY = 18;

// Shadow / Instancing
constexpr GLint LIGHT_SPACE_MATRIX = 19;
constexpr GLint USE_INSTANCING = 20;
} // namespace Main

namespace Depth {
constexpr GLint LIGHT_SPACE_MATRIX = 0;
constexpr GLint MODEL = 1;
constexpr GLint USE_INSTANCING = 2;
} // namespace Depth

namespace Light {
constexpr GLint MODEL = 1;
constexpr GLint VIEW = 2;
constexpr GLint PROJECTION = 3;
constexpr GLint COLOR = 4;
} // namespace Light

} // namespace ShaderLocations

namespace TextureUnits {
constexpr GLuint DIFFUSE = 0;
constexpr GLuint SHADOW_MAP = 1;
} // namespace TextureUnits

// 优先从可执行文件同级目录定位运行时资源（配合 CMake POST_BUILD 拷贝），找不到时回退到当前工作目录
std::filesystem::path resolveResourceDir(
    const std::filesystem::path& executableDir,
    const char* relativeDir
) {
    std::error_code ec;
    const std::filesystem::path nextToExecutable = executableDir / relativeDir;
    if (!executableDir.empty() && std::filesystem::exists(nextToExecutable, ec)) {
        return nextToExecutable;
    }

    return std::filesystem::path(relativeDir);
}

// 调整window大小时, 视口大小应同步改变.
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;  // 消除 MSVC /W4 未使用参数警告
    // 窗口最小化时宽高可能为 0，跳过无效 glViewport
    if (width <= 0 || height <= 0) {
        return;
    }
    glViewport(0, 0, width, height);
}


int main(int argc, char* argv[]) {
    std::filesystem::path executableDir;
    if (argc > 0 && argv != nullptr && argv[0] != nullptr) {
        std::error_code ec;
        const std::filesystem::path executablePath =
            std::filesystem::weakly_canonical(std::filesystem::path(argv[0]), ec);
        if (!ec) {
            executableDir = executablePath.parent_path();
        }
    }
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

    // 默认 Framebuffer 不支持 sRGB 时降级运行而非直接退出（兼容远程桌面/部分驱动）
    bool srgbFramebufferSupported = (framebufferEncoding == GL_SRGB);
    if (srgbFramebufferSupported) {
        // 启用硬件 sRGB 输出编码
        glEnable(GL_FRAMEBUFFER_SRGB);
    } else {
        std::cerr << "WARNING: sRGB default framebuffer is not supported; "
                     "continuing without hardware sRGB encoding."
                  << std::endl;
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
        const std::filesystem::path shaderDir = resolveResourceDir(executableDir, SHADER_DIR);
        Shader shader(shaderDir / "basic.vert", shaderDir / "basic.frag");
        Shader lightShader(shaderDir / "light.vert",shaderDir / "light.frag");
        Shader depthShader(shaderDir / "depth.vert", shaderDir / "depth.frag");

        // 加载 Texture
        const std::filesystem::path textureDir = resolveResourceDir(executableDir, TEXTURE_DIR);
        Texture catTexture(textureDir / "Cat03.jpg", TextureColorSpace::SRGB);   // channels == 3
        Texture mioTexture(textureDir / "mio11.png", TextureColorSpace::SRGB);   // channels == 4

        // Create Plane and Cube geometry
        Mesh planeMesh(primitives::makePlane());
        Mesh cubeMesh(primitives::makeCube());

        // 实例化绘制16个cube
        // Create Cube Instances
        std::vector<glm::mat4> cubeInstanceTransforms;
        cubeInstanceTransforms.reserve(16);

        // 在场景外围排列 16 个 Cube，保留中央区域给原有物体
        for (int x = -2; x <= 2; ++x) {
            for (int z = -2; z <= 2; ++z) {

                // 只保留外围一圈
                if (x > -2 && x < 2 && z > -2 && z < 2) {
                    continue;
                }

                glm::mat4 model(1.0f);

                // Translation
                model = glm::translate(
                    model,
                    glm::vec3(
                        static_cast<float>(x) * 1.7f,
                        -0.225f,
                        static_cast<float>(z) * 1.7f
                    )
                );

                // Rotation
                const float angle = glm::radians(
                    static_cast<float>((x - z) * 10)
                );

                model = glm::rotate(
                    model,
                    angle,
                    glm::vec3(0.0f, 1.0f, 0.0f)
                );

                // Uniform Scale
                model = glm::scale(
                    model,
                    glm::vec3(0.55f)
                );

                cubeInstanceTransforms.push_back(model);
            }
        }

        // Upload instance transforms once
        cubeMesh.setInstanceTransforms(cubeInstanceTransforms);
        
        // ---------------- 16 cube 创建完成 --------------
        
        // 创建阴影贴图
        // Create Shadow Map
        ShadowMap shadowMap(2048, 2048);

        // 创建gpu计时对象
        GpuProfiler gpuProfiler;

        // Create obj (from imported)
        const std::filesystem::path modelDir = resolveResourceDir(executableDir, MODEL_DIR);

        Model sampleModel(modelDir / "sample.obj");

        Transform sampleTransform;
        sampleTransform.setPosition({1.5f, -0.5f, 0.0f});
        sampleTransform.setScale({0.8f, 0.8f, 0.8f});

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

        
        PointLight pointLight{};
        DirectionalLight directionalLight{};

        // point light properties
        shader.setVec3(
            ShaderLocations::Main::LIGHT_COLOR,
            pointLight.color
        );

        shader.setFloat(
            ShaderLocations::Main::LIGHT_CONSTANT,
            pointLight.attenuation.constant
        );

        shader.setFloat(
            ShaderLocations::Main::LIGHT_LINEAR,
            pointLight.attenuation.linear
        );

        shader.setFloat(
            ShaderLocations::Main::LIGHT_QUADRATIC,
            pointLight.attenuation.quadratic
        );

        shader.setFloat(
            ShaderLocations::Main::LIGHT_INTENSITY,
            pointLight.intensity
        );

        // Direction Light
        shader.setVec3(
            ShaderLocations::Main::DIRECTIONAL_LIGHT_DIRECTION,
            directionalLight.direction
        );

        shader.setVec3(
            ShaderLocations::Main::DIRECTIONAL_LIGHT_COLOR,
            directionalLight.color
        );

        shader.setFloat(
            ShaderLocations::Main::DIRECTIONAL_LIGHT_INTENSITY,
            directionalLight.intensity
        );

        // Light Space Matrix
        const glm::vec3 lightDirection =
            glm::normalize(directionalLight.direction);

        const glm::vec3 shadowTarget{0.0f, 0.0f, 0.0f};

        // 将观察位置放在光线传播方向的反方向
        const glm::mat4 lightView = glm::lookAt(
            shadowTarget - lightDirection * 15.0f,
            shadowTarget,
            glm::vec3(0.0f, 1.0f, 0.0f)
        );

        // 正交投影：覆盖当前场景范围
        const glm::mat4 lightProjection = glm::ortho(
            -8.0f, 8.0f,
            -8.0f, 8.0f,
            1.0f, 30.0f
        );

        const glm::mat4 lightSpaceMatrix =
            lightProjection * lightView;

        // 方向光固定不变, 所以循环外设置即可
        shader.setMat4(
            ShaderLocations::Main::LIGHT_SPACE_MATRIX,
            lightSpaceMatrix
        );

        // Model - Plane
        Transform planeTransform;
        planeTransform.setPosition({0.0f, -0.5f, 0.0f});
        planeTransform.setScale({10.0f, 1.0f, 10.0f});

        // Model - Cube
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
        Camera camera(
            glm::vec3(0.0f, 4.0f, 3.0f), // position
            glm::vec3(0.0f, 0.0f, 0.0f), // target
            glm::vec3(0.0f, 1.0f, 0.0f), // worldup
            45.0f                        // FOV
        );

        InputController input(window, camera, pointLight);

        // Projection
        // 只有窗口尺寸变化时, 才需要更新projection
        // 后续控制部分需要放到循环体内, 因为每帧都更新
        int framebufferWidth = 0;
        int framebufferHeight = 0;
        // 记录上一次使用的 Framebuffer 尺寸
        int lastWidth = -1;
        int lastHeight = -1;

        // 上一帧的时间, 配合计算实际移动距离
        double lastFrame = glfwGetTime();

        // Profiling statistics, 包含:fps, cpu工作耗时, gpu工作耗时
        using ProfileClock = std::chrono::steady_clock;

        auto profileWindowStart = ProfileClock::now();

        double cpuSubmitTimeSumMs = 0.0;
        std::uint64_t cpuSubmitSampleCount = 0;
        std::uint64_t frameCount = 0;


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

            // 阴影预渲染和主渲染必须使用同一帧的物体变换, 否则阴影会落后于物体的位置
            cubeTransform.rotateLocal(
                    deltaTime * 0.5f,
                    glm::vec3(0.0f, 1.0f, 0.0f)
                );

            if (gammaToggled) {
                if (srgbFramebufferSupported) {
                    if (input.gammaCorrectionEnabled()) {
                        glEnable(GL_FRAMEBUFFER_SRGB);
                    } else {
                        glDisable(GL_FRAMEBUFFER_SRGB);
                    }

                    std::cout << "Gamma Correction: "
                              << (input.gammaCorrectionEnabled() ? "ON" : "OFF")
                              << std::endl;
                } else {
                    std::cout << "Gamma Correction toggle ignored: "
                                 "sRGB default framebuffer is not supported."
                              << std::endl;
                }
            }

            // 每帧更新 Camera Uniform
            shader.setMat4(ShaderLocations::Main::VIEW, camera.viewMatrix());
            shader.setVec3(ShaderLocations::Main::VIEW_POSITION, camera.position());
            
            // Light uniform, 供shader计算其表面数值
            shader.setVec3(ShaderLocations::Main::LIGHT_POSITION, pointLight.position);
            
            // light 本身的位置, 变换以及本身的shader, 用于展示light自己
            lightTransform.setPosition(pointLight.position);
            lightShader.setMat4(ShaderLocations::Light::VIEW, camera.viewMatrix());

            // 检查窗口变化(frame大小, fov大小), 应用projection变换
            const float currentFov = camera.fovDegrees();
            glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
            if (framebufferHeight > 0 && framebufferWidth > 0
                && (framebufferWidth != lastWidth || 
                    framebufferHeight != lastHeight || 
                    currentFov != lastFovDegrees)) {
                    const float aspect = static_cast<float> (framebufferWidth) / framebufferHeight;

                    const glm::mat4 projection = camera.projectionMatrix(aspect);

                    shader.setMat4(ShaderLocations::Main::PROJECTION, projection);
                    // Light Shader
                    lightShader.setMat4(ShaderLocations::Light::PROJECTION, projection);

                    lastWidth = framebufferWidth;
                    lastHeight = framebufferHeight;
                    lastFovDegrees = currentFov;
                }
            
            // cpu开始计时
            const auto cpuSubmitStart = ProfileClock::now();
            // gpu开始计时
            gpuProfiler.beginFrame();

            // Shadow Pass
            if (framebufferWidth > 0 && framebufferHeight > 0) {

                glPushDebugGroup(
                    GL_DEBUG_SOURCE_APPLICATION,
                    1,
                    -1,
                    "Shadow Pass"
                );

                // 1. Bind Shadow Map
                shadowMap.bindForWriting();

                // 2. Set Shadow Map viewport
                glViewport(
                    0, 0,
                    shadowMap.width(),
                    shadowMap.height()
                );

                // 3. Clear depth buffer
                // ShadowMap只有深度缓冲, 清除该深度缓冲
                glClear(GL_DEPTH_BUFFER_BIT);

                // 4. Use depth shader
                depthShader.use();

                depthShader.setMat4(
                    ShaderLocations::Depth::LIGHT_SPACE_MATRIX,
                    lightSpaceMatrix
                );

                // 普通物体使用 uModel
                depthShader.setBool(
                    ShaderLocations::Depth::USE_INSTANCING,
                    false
                );

                // Draw Plane
                depthShader.setMat4(
                    ShaderLocations::Depth::MODEL,
                    planeTransform.modelMatrix()
                );
                planeMesh.draw();

                // Draw Cube
                depthShader.setMat4(
                    ShaderLocations::Depth::MODEL,
                    cubeTransform.modelMatrix()
                );
                cubeMesh.draw();

                // Draw Imported Model
                depthShader.setMat4(
                    ShaderLocations::Depth::MODEL,
                    sampleTransform.modelMatrix()
                );
                sampleModel.draw();

                // Draw Instanced Cubes
                depthShader.setBool(
                    ShaderLocations::Depth::USE_INSTANCING,
                    true
                );
                cubeMesh.drawInstanced();

                // 5. Restore default framebuffer
                glBindFramebuffer(GL_FRAMEBUFFER, 0);

                // 6. Restore window viewport
                glViewport(
                    0, 0,
                    framebufferWidth,
                    framebufferHeight
                );

                // debug信息pop
                glPopDebugGroup();
            }

            // 绑定shadow map
            shadowMap.bindForSampling(TextureUnits::SHADOW_MAP);

            // 清除窗口自身的深度缓冲 + 颜色缓冲
            glPushDebugGroup(
                GL_DEBUG_SOURCE_APPLICATION,
                2,
                -1,
                "Main Pass"
            );      // 标记debug
            
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);    // 清空color空间的缓存, 状态使用

            // 因为同时用了lightshader, 所以需要在循环内use()
            shader.use();

            // 覆盖instance的transform矩阵, 还原原有矩阵
            // Default: ordinary model transformation
            shader.setBool(
                ShaderLocations::Main::USE_INSTANCING,
                false
            );

            // Draw Plane
            {
                shader.setMat4(ShaderLocations::Main::MODEL, planeTransform.modelMatrix());
                shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, planeTransform.normalMatrix());

                mioTexture.bind(TextureUnits::DIFFUSE);

                shader.setVec3(ShaderLocations::Main::MATERIAL_AMBIENT, planeMaterial.ambient);
                shader.setVec3(ShaderLocations::Main::MATERIAL_DIFFUSE, planeMaterial.diffuse);
                shader.setVec3(ShaderLocations::Main::MATERIAL_SPECULAR, planeMaterial.specular);
                shader.setFloat(ShaderLocations::Main::MATERIAL_SHININESS, planeMaterial.shininess);

                planeMesh.draw();
            }

            // Draw Cube
            {
                shader.setMat4(ShaderLocations::Main::MODEL, cubeTransform.modelMatrix());
                shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, cubeTransform.normalMatrix());

                catTexture.bind(TextureUnits::DIFFUSE);

                shader.setVec3(ShaderLocations::Main::MATERIAL_AMBIENT, cubeMaterial.ambient);
                shader.setVec3(ShaderLocations::Main::MATERIAL_DIFFUSE, cubeMaterial.diffuse);
                shader.setVec3(ShaderLocations::Main::MATERIAL_SPECULAR, cubeMaterial.specular);
                shader.setFloat(ShaderLocations::Main::MATERIAL_SHININESS, cubeMaterial.shininess);

                cubeMesh.draw();
            }

            // Draw Instanced Cubes
            {
                shader.setBool(
                    ShaderLocations::Main::USE_INSTANCING,
                    true
                );

                catTexture.bind(TextureUnits::DIFFUSE);

                shader.setVec3(
                    ShaderLocations::Main::MATERIAL_AMBIENT,
                    cubeMaterial.ambient
                );

                shader.setVec3(
                    ShaderLocations::Main::MATERIAL_DIFFUSE,
                    cubeMaterial.diffuse
                );

                shader.setVec3(
                    ShaderLocations::Main::MATERIAL_SPECULAR,
                    cubeMaterial.specular
                );

                shader.setFloat(
                    ShaderLocations::Main::MATERIAL_SHININESS,
                    cubeMaterial.shininess
                );

                cubeMesh.drawInstanced();

                // Restore ordinary drawing mode
                shader.setBool(
                    ShaderLocations::Main::USE_INSTANCING,
                    false
                );
            }

            // Draw Imported Model
            {
                shader.setMat4(ShaderLocations::Main::MODEL, sampleTransform.modelMatrix());
                shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, sampleTransform.normalMatrix());

                catTexture.bind(TextureUnits::DIFFUSE);

                shader.setVec3(ShaderLocations::Main::MATERIAL_AMBIENT, cubeMaterial.ambient);
                shader.setVec3(ShaderLocations::Main::MATERIAL_DIFFUSE, cubeMaterial.diffuse);
                shader.setVec3(ShaderLocations::Main::MATERIAL_SPECULAR, cubeMaterial.specular);
                shader.setFloat(ShaderLocations::Main::MATERIAL_SHININESS, cubeMaterial.shininess);

                sampleModel.draw();
            }

            // Draw Light Source
            {
                lightShader.setMat4(ShaderLocations::Light::MODEL, lightTransform.modelMatrix());
                lightShader.setVec3(ShaderLocations::Light::COLOR, pointLight.color);
                lightShader.use();

                cubeMesh.draw();
            }
            // debug部分pop
            glPopDebugGroup();

            // gpu结束计时
            gpuProfiler.endFrame();

            // End CPU render submission timing
            const auto cpuSubmitEnd = ProfileClock::now();

            const double cpuSubmitTimeMs =
                std::chrono::duration<double, std::milli>(
                    cpuSubmitEnd - cpuSubmitStart
                ).count();

            cpuSubmitTimeSumMs += cpuSubmitTimeMs;
            ++cpuSubmitSampleCount;

            // 检查是否有已经完成的测量结果
            gpuProfiler.poll();

            // 输出统计结果
            // Count rendered frames
            ++frameCount;

            // Report profiling statistics once per second
            const auto reportNow = ProfileClock::now();

            const double reportElapsedSeconds =
                std::chrono::duration<double>(
                    reportNow - profileWindowStart
                ).count();

            if (reportElapsedSeconds >= 1.0) {

                const double fps =
                    static_cast<double>(frameCount)
                    / reportElapsedSeconds;

                const double averageCpuSubmitMs =
                    cpuSubmitTimeSumMs
                    / static_cast<double>(cpuSubmitSampleCount);

                std::cout
                    << std::fixed << std::setprecision(2)
                    << "FPS: " << fps
                    << " | CPU Render Submit: "
                    << averageCpuSubmitMs << " ms"
                    << " | GPU Execution (latest): ";

                if (gpuProfiler.hasResult()) {
                    std::cout
                        << std::setprecision(3)
                        << gpuProfiler.latestGpuTimeMs()
                        << " ms";
                } else {
                    std::cout << "N/A";
                }

                std::cout << std::endl;

                // Reset statistics for the next interval
                cpuSubmitTimeSumMs = 0.0;
                cpuSubmitSampleCount = 0;
                frameCount = 0;

                profileWindowStart = reportNow;
            }
            

            // 更新画面
            glfwSwapBuffers(window);    // double buffer[双缓冲绘图], 使得整个图像可以瞬间被显示.
                                        // 前缓冲在屏幕展示, 后缓冲计算下一个屏幕图像, 交换后完成更新
            glfwPollEvents();       // 检查事件并更新
        }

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