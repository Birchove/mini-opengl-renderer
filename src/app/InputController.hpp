// InputController 不直接管理 Shader、Texture 或 Mesh
// 只负责接收输入、更新 Camera 和 PointLight 的状态，并报告 Gamma 开关是否发生变化

#pragma once

#include "core/Camera.hpp"
#include "scene/Light.hpp"

#include <GLFW/glfw3.h>

class InputController  {

public:
    InputController(
        GLFWwindow* window,
        Camera& camera,
        PointLight& pointlight
    );

    ~InputController();

    // 全部禁用
    InputController(const InputController&) = delete;
    InputController& operator=(const InputController&) = delete;

    InputController(InputController&&) = delete;
    InputController& operator=(InputController&&) = delete;

    // 处理当前帧输入, 返回Gamma Correction是否发生切换
    bool process(float deltaTime);

    [[nodiscard]] bool gammaCorrectionEnabled() const noexcept {
        return gammaCorrectionEnabled_;
    }

private:
    // 之所以需要下面两个callback函数, 原因详见
    //   learning notes/glfw.md

    // GLFW Callbacks
    static void cursorPositionCallback(
        GLFWwindow* window,
        double xpos,
        double ypos
    );

    static void scrollCallback(
        GLFWwindow* window,
        double xOffset,
        double yOffset
    );

    // Internal Input Handling
    void processCameraMovement(float deltaTime);
    void processLightMovement(float deltaTime);
    bool processGammaToggle();
    void processCursorToggle();

    void handleMouseMovement(double xpos, double ypos);
    void handleMouseScroll(double yOffset);

private:
    GLFWwindow* window_;

    Camera& camera_;
    PointLight& pointLight_;

    // Mouse State
    bool firstMouse_ = true;
    double lastX_ = 0.0;
    double lastY_ = 0.0;
    bool cursorCaptured_ = true;
    bool cursorToggleKeyWasPressed_ = false;

    // Gamma State
    bool gammaCorrectionEnabled_ = true;
    bool gammaToggleKeyWasPressed_ = false;

};