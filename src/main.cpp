#include "graphics/Shader.hpp"
#include "graphics/ShaderLocations.hpp"
#include "graphics/Texture.hpp"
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

#include <glad/gl.h>        // GLAD: OpenGL 函数加载器
#include <GLFW/glfw3.h>     // GLFW: 窗口与输入管理
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <system_error>
#include <vector>

namespace {

using ProfileClock = std::chrono::steady_clock;

struct WindowContext {
    GLFWwindow* window = nullptr;
    bool srgbSupported = false;
};

// 聚合每秒打印一次的帧耗时统计状态
struct FrameProfilerState {
    ProfileClock::time_point windowStart = ProfileClock::now();
    double cpuSubmitSumMs = 0.0;
    std::uint64_t cpuSampleCount = 0;
    std::uint64_t frameCount = 0;
};

// 解析可执行文件所在目录，供资源定位使用
std::filesystem::path resolveExecutableDir(int argc, char* argv[]) {
    if (argc <= 0 || argv == nullptr || argv[0] == nullptr) {
        return {};
    }

    std::error_code ec;
    const std::filesystem::path executablePath =
        std::filesystem::weakly_canonical(std::filesystem::path(argv[0]), ec);
    return ec ? std::filesystem::path{} : executablePath.parent_path();
}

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

// 调整窗口大小时同步更新视口
void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    (void)window;  // 消除 MSVC /W4 未使用参数警告
    // 窗口最小化时宽高可能为 0，跳过无效 glViewport
    if (width <= 0 || height <= 0) {
        return;
    }
    glViewport(0, 0, width, height);
}

// 创建 OpenGL 4.6 Core Profile 窗口与上下文，并检测默认 Framebuffer 的 sRGB 支持
WindowContext createWindowAndContext(int width, int height, const char* title) {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return {};
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    // 请求 GLFW 创建支持 sRGB 编码的默认 Framebuffer
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (window == nullptr) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return {};
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return {};
    }

    // 检查默认 Framebuffer 是否支持硬件 sRGB 编码；不支持时降级运行（兼容远程桌面/部分驱动）
    GLint framebufferEncoding = GL_LINEAR;
    glGetFramebufferAttachmentParameteriv(
        GL_FRAMEBUFFER,
        GL_BACK_LEFT,
        GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING,
        &framebufferEncoding
    );

    const bool srgbSupported = (framebufferEncoding == GL_SRGB);
    if (srgbSupported) {
        glEnable(GL_FRAMEBUFFER_SRGB);
    } else {
        std::cerr << "WARNING: sRGB default framebuffer is not supported; "
                     "continuing without hardware sRGB encoding."
                  << std::endl;
    }

    // 查询真实的 Framebuffer 像素尺寸并初始化视口
    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth > 0 && framebufferHeight > 0) {
        glViewport(0, 0, framebufferWidth, framebufferHeight);
    }

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    return {window, srgbSupported};
}

// 在场景外围生成 16 个实例化 Cube 的世界变换矩阵，保留中央区域给原有物体
std::vector<glm::mat4> buildCubeInstanceTransforms() {
    std::vector<glm::mat4> transforms;
    transforms.reserve(16);

    for (int x = -2; x <= 2; ++x) {
        for (int z = -2; z <= 2; ++z) {
            // 只保留外围一圈
            if (x > -2 && x < 2 && z > -2 && z < 2) {
                continue;
            }

            glm::mat4 model(1.0f);
            model = glm::translate(
                model,
                glm::vec3(
                    static_cast<float>(x) * 1.7f,
                    -0.225f,
                    static_cast<float>(z) * 1.7f
                )
            );

            const float angle = glm::radians(static_cast<float>((x - z) * 10));
            model = glm::rotate(model, angle, glm::vec3(0.0f, 1.0f, 0.0f));
            model = glm::scale(model, glm::vec3(0.55f));

            transforms.push_back(model);
        }
    }

    return transforms;
}

// 根据平行光方向构建阴影贴图使用的正交光空间矩阵
glm::mat4 computeLightSpaceMatrix(const DirectionalLight& directionalLight) {
    const glm::vec3 lightDirection = glm::normalize(directionalLight.direction);
    const glm::vec3 shadowTarget{0.0f, 0.0f, 0.0f};

    // 将光源观察点放在光线传播方向的反方向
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

    return lightProjection * lightView;
}

// 上传渲染期间固定不变的光源属性与光空间矩阵
void uploadStaticLightUniforms(
    const Shader& shader,
    const PointLight& pointLight,
    const DirectionalLight& directionalLight,
    const glm::mat4& lightSpaceMatrix
) {
    // Point Light 固定属性（位置每帧更新）
    shader.setVec3(ShaderLocations::Main::LIGHT_COLOR, pointLight.color);
    shader.setFloat(ShaderLocations::Main::LIGHT_CONSTANT, pointLight.attenuation.constant);
    shader.setFloat(ShaderLocations::Main::LIGHT_LINEAR, pointLight.attenuation.linear);
    shader.setFloat(ShaderLocations::Main::LIGHT_QUADRATIC, pointLight.attenuation.quadratic);
    shader.setFloat(ShaderLocations::Main::LIGHT_INTENSITY, pointLight.intensity);

    // Directional Light 固定属性
    shader.setVec3(ShaderLocations::Main::DIRECTIONAL_LIGHT_DIRECTION, directionalLight.direction);
    shader.setVec3(ShaderLocations::Main::DIRECTIONAL_LIGHT_COLOR, directionalLight.color);
    shader.setFloat(ShaderLocations::Main::DIRECTIONAL_LIGHT_INTENSITY, directionalLight.intensity);

    // 方向光固定不变，循环外设置一次即可
    shader.setMat4(ShaderLocations::Main::LIGHT_SPACE_MATRIX, lightSpaceMatrix);
}

void applyMaterial(const Shader& shader, const Material& material) noexcept {
    shader.setVec3(ShaderLocations::Main::MATERIAL_AMBIENT, material.ambient);
    shader.setVec3(ShaderLocations::Main::MATERIAL_DIFFUSE, material.diffuse);
    shader.setVec3(ShaderLocations::Main::MATERIAL_SPECULAR, material.specular);
    shader.setFloat(ShaderLocations::Main::MATERIAL_SHININESS, material.shininess);
}

// Shadow Pass：从平行光视角渲染深度贴图
void renderShadowPass(
    const ShadowMap& shadowMap,
    const Shader& depthShader,
    const glm::mat4& lightSpaceMatrix,
    const Mesh& planeMesh,
    const Transform& planeTransform,
    const Mesh& cubeMesh,
    const Transform& cubeTransform,
    const Model& sampleModel,
    const Transform& sampleTransform,
    int framebufferWidth,
    int framebufferHeight
) {
    if (framebufferWidth <= 0 || framebufferHeight <= 0) {
        return;
    }

    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 1, -1, "Shadow Pass");

    shadowMap.bindForWriting();
    glViewport(0, 0, shadowMap.width(), shadowMap.height());
    // ShadowMap 只有深度缓冲，仅清除深度附件
    glClear(GL_DEPTH_BUFFER_BIT);

    depthShader.use();
    depthShader.setMat4(ShaderLocations::Depth::LIGHT_SPACE_MATRIX, lightSpaceMatrix);

    // 普通物体使用 uModel
    depthShader.setBool(ShaderLocations::Depth::USE_INSTANCING, false);

    depthShader.setMat4(ShaderLocations::Depth::MODEL, planeTransform.modelMatrix());
    planeMesh.draw();

    depthShader.setMat4(ShaderLocations::Depth::MODEL, cubeTransform.modelMatrix());
    cubeMesh.draw();

    depthShader.setMat4(ShaderLocations::Depth::MODEL, sampleTransform.modelMatrix());
    sampleModel.draw();

    // 实例化 Cube 使用实例缓冲中的模型矩阵
    depthShader.setBool(ShaderLocations::Depth::USE_INSTANCING, true);
    cubeMesh.drawInstanced();

    // 恢复默认 Framebuffer 与窗口视口
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, framebufferWidth, framebufferHeight);

    glPopDebugGroup();
}

// Main Pass：采样阴影贴图并绘制场景物体与点光源标识
void renderMainPass(
    const ShadowMap& shadowMap,
    const Shader& shader,
    const Shader& lightShader,
    const Texture& groundTexture,
    const Texture& mioTexture,
    const Texture& catTexture,
    const Mesh& planeMesh,
    const Transform& planeTransform,
    const Material& planeMaterial,
    const Mesh& cubeMesh,
    const Transform& cubeTransform,
    const Material& cubeMaterial,
    const Model& sampleModel,
    const Transform& sampleTransform,
    const Transform& lightTransform,
    const PointLight& pointLight
) {
    shadowMap.bindForSampling(TextureUnits::SHADOW_MAP);

    glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 2, -1, "Main Pass");

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 主渲染与光源绘制切换了 Shader，因此每帧显式绑定
    shader.use();
    shader.setBool(ShaderLocations::Main::USE_INSTANCING, false);

    // Draw Plane
    shader.setMat4(ShaderLocations::Main::MODEL, planeTransform.modelMatrix());
    shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, planeTransform.normalMatrix());
    groundTexture.bind(TextureUnits::DIFFUSE);
    applyMaterial(shader, planeMaterial);
    planeMesh.draw();

    // Draw Cube
    shader.setMat4(ShaderLocations::Main::MODEL, cubeTransform.modelMatrix());
    shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, cubeTransform.normalMatrix());
    catTexture.bind(TextureUnits::DIFFUSE);
    applyMaterial(shader, cubeMaterial);
    cubeMesh.draw();

    // Draw Instanced Cubes
    shader.setBool(ShaderLocations::Main::USE_INSTANCING, true);
    catTexture.bind(TextureUnits::DIFFUSE);
    applyMaterial(shader, cubeMaterial);
    cubeMesh.drawInstanced();
    // 恢复普通绘制模式，避免影响后续模型绘制
    shader.setBool(ShaderLocations::Main::USE_INSTANCING, false);

    // Draw Imported Model
    shader.setMat4(ShaderLocations::Main::MODEL, sampleTransform.modelMatrix());
    shader.setMat3(ShaderLocations::Main::NORMAL_MATRIX, sampleTransform.normalMatrix());
    mioTexture.bind(TextureUnits::DIFFUSE);
    applyMaterial(shader, cubeMaterial);
    sampleModel.draw();

    // Draw Light Source
    lightShader.setMat4(ShaderLocations::Light::MODEL, lightTransform.modelMatrix());
    lightShader.setVec3(ShaderLocations::Light::COLOR, pointLight.color);
    lightShader.use();
    cubeMesh.draw();

    glPopDebugGroup();
}

// 累计每帧统计数据，并每秒输出一次 FPS、CPU 提交耗时与最新 GPU 执行耗时
void updateProfilingStats(
    FrameProfilerState& state,
    double cpuSubmitTimeMs,
    const GpuProfiler& gpuProfiler
) {
    state.cpuSubmitSumMs += cpuSubmitTimeMs;
    ++state.cpuSampleCount;
    ++state.frameCount;

    const auto now = ProfileClock::now();
    const double elapsedSeconds =
        std::chrono::duration<double>(now - state.windowStart).count();
    if (elapsedSeconds < 1.0) {
        return;
    }

    const double fps = static_cast<double>(state.frameCount) / elapsedSeconds;
    const double avgCpuSubmitMs =
        state.cpuSubmitSumMs / static_cast<double>(state.cpuSampleCount);

    std::cout << std::fixed << std::setprecision(2)
              << "FPS: " << fps
              << " | CPU Render Submit: " << avgCpuSubmitMs << " ms"
              << " | GPU Execution (latest): ";

    if (gpuProfiler.hasResult()) {
        std::cout << std::setprecision(3) << gpuProfiler.latestGpuTimeMs() << " ms";
    } else {
        std::cout << "N/A";
    }
    std::cout << std::endl;

    state.cpuSubmitSumMs = 0.0;
    state.cpuSampleCount = 0;
    state.frameCount = 0;
    state.windowStart = now;
}

} // namespace

int main(int argc, char* argv[]) {
    const std::filesystem::path executableDir = resolveExecutableDir(argc, argv);

    const WindowContext ctx = createWindowAndContext(1600, 1200, "MiniRenderer");
    if (ctx.window == nullptr) {
        return -1;
    }

    int exitCode = 0;

    // 独立作用域：确保所有 OpenGL RAII 资源在 glfwTerminate() 销毁上下文前完成析构
    try {
        // 加载着色器、纹理、几何体与模型
        const std::filesystem::path shaderDir = resolveResourceDir(executableDir, SHADER_DIR);
        Shader shader(shaderDir / "basic.vert", shaderDir / "basic.frag");
        Shader lightShader(shaderDir / "light.vert", shaderDir / "light.frag");
        Shader depthShader(shaderDir / "depth.vert", shaderDir / "depth.frag");

        const std::filesystem::path textureDir = resolveResourceDir(executableDir, TEXTURE_DIR);
        Texture catTexture(textureDir / "Cat03.jpg", TextureColorSpace::SRGB);  // 3 channels
        Texture mioTexture(textureDir / "mio11.png", TextureColorSpace::SRGB);  // 4 channels
        Texture groundTexture(textureDir / "concrete_pavement_disp_2k.png", TextureColorSpace::SRGB);  // 1 channel, expanded to RGB

        Mesh planeMesh(primitives::makePlane());
        Mesh cubeMesh(primitives::makeCube());
        // 实例数据只需上传一次，Shadow Pass 与 Main Pass 复用同一组缓冲
        cubeMesh.setInstanceTransforms(buildCubeInstanceTransforms());

        ShadowMap shadowMap(2048, 2048);
        GpuProfiler gpuProfiler;

        const std::filesystem::path modelDir = resolveResourceDir(executableDir, MODEL_DIR);
        Model sampleModel(modelDir / "sample.obj");

        // 全局渲染管线状态
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glEnable(GL_DEPTH_TEST);
        // 启用背面剔除（封闭实体背面不可见，可减少片元着色开销）
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        // 初始化光源与固定 uniform
        PointLight pointLight{};
        DirectionalLight directionalLight{};
        const glm::mat4 lightSpaceMatrix = computeLightSpaceMatrix(directionalLight);
        uploadStaticLightUniforms(shader, pointLight, directionalLight, lightSpaceMatrix);

        // 初始化场景变换与材质
        Transform planeTransform;
        planeTransform.setPosition({0.0f, -0.5f, 0.0f});
        planeTransform.setScale({10.0f, 1.0f, 10.0f});

        Transform cubeTransform;
        cubeTransform.setPosition({0.0f, 0.0f, 0.0f});

        Transform sampleTransform;
        sampleTransform.setPosition({1.5f, -0.5f, 0.0f});
        sampleTransform.setScale({0.8f, 0.8f, 0.8f});

        Transform lightTransform;
        lightTransform.setScale({0.15f, 0.15f, 0.15f});

        const Material planeMaterial{
            {0.1f, 0.1f, 0.1f},    // Ambient
            {1.0f, 1.0f, 1.0f},    // Diffuse
            {0.04f, 0.04f, 0.04f}, // Specular
            8.0f                   // Shininess
        };

        const Material cubeMaterial{
            {0.1f, 0.1f, 0.1f},
            {1.0f, 1.0f, 1.0f},
            {0.5f, 0.5f, 0.5f},
            64.0f
        };

        // 初始化相机与输入控制器
        Camera camera(
            glm::vec3(0.0f, 4.0f, 3.0f), // position
            glm::vec3(0.0f, 0.0f, 0.0f), // target
            glm::vec3(0.0f, 1.0f, 0.0f), // worldUp
            45.0f                        // FOV
        );
        InputController input(ctx.window, camera, pointLight);

        // 投影矩阵缓存与帧计时状态
        int framebufferWidth = 0;
        int framebufferHeight = 0;
        int lastWidth = -1;
        int lastHeight = -1;
        float lastFovDegrees = -1.0f;
        double lastFrameTime = glfwGetTime();
        FrameProfilerState profilerState{};

        // 主渲染循环
        while (!glfwWindowShouldClose(ctx.window)) {
            const double currentFrameTime = glfwGetTime();
            // 限制最大 deltaTime，避免拖动窗口或暂停调试时物体瞬移
            const float deltaTime =
                std::min(static_cast<float>(currentFrameTime - lastFrameTime), 0.1f);
            lastFrameTime = currentFrameTime;

            const bool gammaToggled = input.process(deltaTime);

            // 阴影 Pass 与主 Pass 必须共享同一帧的变换，否则阴影会落后一帧
            cubeTransform.rotateLocal(deltaTime * 0.5f, glm::vec3(0.0f, 1.0f, 0.0f));

            if (gammaToggled) {
                if (ctx.srgbSupported) {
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

            // 更新每帧变化的相机与光源位置 uniform
            shader.setMat4(ShaderLocations::Main::VIEW, camera.viewMatrix());
            shader.setVec3(ShaderLocations::Main::VIEW_POSITION, camera.position());
            shader.setVec3(ShaderLocations::Main::LIGHT_POSITION, pointLight.position);

            lightTransform.setPosition(pointLight.position);
            lightShader.setMat4(ShaderLocations::Light::VIEW, camera.viewMatrix());

            // 仅在窗口尺寸或 FOV 变化时重新计算并上传投影矩阵
            const float currentFov = camera.fovDegrees();
            glfwGetFramebufferSize(ctx.window, &framebufferWidth, &framebufferHeight);
            if (framebufferWidth > 0 && framebufferHeight > 0 &&
                (framebufferWidth != lastWidth ||
                 framebufferHeight != lastHeight ||
                 currentFov != lastFovDegrees)) {
                const float aspect =
                    static_cast<float>(framebufferWidth) / static_cast<float>(framebufferHeight);
                const glm::mat4 projection = camera.projectionMatrix(aspect);

                shader.setMat4(ShaderLocations::Main::PROJECTION, projection);
                lightShader.setMat4(ShaderLocations::Light::PROJECTION, projection);

                lastWidth = framebufferWidth;
                lastHeight = framebufferHeight;
                lastFovDegrees = currentFov;
            }

            // 记录本帧 CPU 提交与 GPU 执行耗时
            const auto cpuSubmitStart = ProfileClock::now();
            gpuProfiler.beginFrame();

            renderShadowPass(
                shadowMap,
                depthShader,
                lightSpaceMatrix,
                planeMesh,
                planeTransform,
                cubeMesh,
                cubeTransform,
                sampleModel,
                sampleTransform,
                framebufferWidth,
                framebufferHeight
            );

            renderMainPass(
                shadowMap,
                shader,
                lightShader,
                groundTexture,
                mioTexture,
                catTexture,
                planeMesh,
                planeTransform,
                planeMaterial,
                cubeMesh,
                cubeTransform,
                cubeMaterial,
                sampleModel,
                sampleTransform,
                lightTransform,
                pointLight
            );

            gpuProfiler.endFrame();
            const auto cpuSubmitEnd = ProfileClock::now();

            const double cpuSubmitTimeMs =
                std::chrono::duration<double, std::milli>(cpuSubmitEnd - cpuSubmitStart).count();

            gpuProfiler.poll();
            updateProfilingStats(profilerState, cpuSubmitTimeMs, gpuProfiler);

            // 双缓冲交换与事件轮询
            glfwSwapBuffers(ctx.window);
            glfwPollEvents();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        exitCode = -1;
    }

    glfwDestroyWindow(ctx.window);
    glfwTerminate();
    return exitCode;
}
