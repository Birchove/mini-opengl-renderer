#include "InputController.hpp"

#include <glm/glm.hpp>

#include <algorithm>

InputController::InputController(
    GLFWwindow* window, 
    Camera& camera,
    PointLight& pointLight
)
    : window_(window),
      camera_(camera),
      pointLight_(pointLight)
    {
        glfwSetWindowUserPointer(window_, this);

        // 绑定回调函数
        glfwSetCursorPosCallback(
            window_,
            cursorPositionCallback
        );

        glfwSetScrollCallback(
            window_,
            scrollCallback
        );

        glfwSetInputMode(
            window_,
            GLFW_CURSOR,
            GLFW_CURSOR_DISABLED
        );
    }



// Destructor
InputController::~InputController() {
    // 只清理仍然指向当前对象的回调状态
    if (glfwGetWindowUserPointer(window_) == this) {
        glfwSetCursorPosCallback(window_, nullptr);
        glfwSetScrollCallback(window_, nullptr);
        glfwSetWindowUserPointer(window_, nullptr);
    }
}


// Main Input Processing
bool InputController::process(float deltaTime) {
    if (glfwGetKey(window_, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window_, true);
    }

    processCursorToggle();
    processCameraMovement(deltaTime);
    processLightMovement(deltaTime);

    return processGammaToggle();
}


// Cursor Capture Toggle
void InputController::processCursorToggle() {
    const bool pressed =
        glfwGetKey(window_, GLFW_KEY_TAB) == GLFW_PRESS;

    if (pressed && !cursorToggleKeyWasPressed_) {
        cursorCaptured_ = !cursorCaptured_;
        glfwSetInputMode(
            window_,
            GLFW_CURSOR,
            cursorCaptured_ ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL
        );
        // 重新捕获时重置基准位置，避免视角跳变
        firstMouse_ = true;
    }

    cursorToggleKeyWasPressed_ = pressed;
}


// Camera Movement
void InputController::processCameraMovement(float deltaTime) {
    glm::vec2 movement(0.0f);

    if (glfwGetKey(window_, GLFW_KEY_W) == GLFW_PRESS)
        movement.y += 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_S) == GLFW_PRESS)
        movement.y -= 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_D) == GLFW_PRESS)
        movement.x += 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_A) == GLFW_PRESS)
        movement.x -= 1.0f;

    camera_.move(movement, deltaTime);
}



// Point Light Movement
void InputController::processLightMovement(float deltaTime) {
    glm::vec3 movement(0.0f);

    if (glfwGetKey(window_, GLFW_KEY_LEFT) == GLFW_PRESS)
        movement.x -= 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_RIGHT) == GLFW_PRESS)
        movement.x += 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_UP) == GLFW_PRESS)
        movement.z -= 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_DOWN) == GLFW_PRESS)
        movement.z += 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_PAGE_UP) == GLFW_PRESS)
        movement.y += 1.0f;

    if (glfwGetKey(window_, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS)
        movement.y -= 1.0f;

    if (glm::dot(movement, movement) > 1.0f)
        movement = glm::normalize(movement);

    constexpr float LIGHT_SPEED = 2.0f;

    pointLight_.position += movement * LIGHT_SPEED * deltaTime;
}


// Gamma Correction Toggle
bool InputController::processGammaToggle() {
    const bool pressed =
        glfwGetKey(window_, GLFW_KEY_G) == GLFW_PRESS;

    const bool toggled =
        pressed && !gammaToggleKeyWasPressed_;

    if (toggled) {
        gammaCorrectionEnabled_ = !gammaCorrectionEnabled_;
    }

    gammaToggleKeyWasPressed_ = pressed;

    return toggled;
}


// Mouse Callback
void InputController::cursorPositionCallback(
    GLFWwindow* window,
    double xpos,
    double ypos
) {
    auto* controller = static_cast<InputController*>(
        glfwGetWindowUserPointer(window)
    );

    if (controller == nullptr)
        return;

    controller->handleMouseMovement(xpos, ypos);
}


void InputController::handleMouseMovement(
    double xpos,
    double ypos
) {
    if (!cursorCaptured_)
        return;

    if (firstMouse_) {
        lastX_ = xpos;
        lastY_ = ypos;
        firstMouse_ = false;
        return;
    }

    const float xOffset =
        static_cast<float>(xpos - lastX_);

    const float yOffset =
        static_cast<float>(lastY_ - ypos);

    lastX_ = xpos;
    lastY_ = ypos;

    camera_.processMouseMovement(xOffset, yOffset);
}


// Scroll Callback
// 这里拆成两个函数, 原因见 learningnotes/glfw.md
void InputController::scrollCallback(
    GLFWwindow* window,
    double xOffset,     // 触控板可以模拟xoffset的滚轮,所以需要接受这个输入
    double yOffset
) {
    (void)xOffset;

    auto* controller = static_cast<InputController*>(
        glfwGetWindowUserPointer(window)
    );

    if (controller == nullptr)
        return;

    controller->handleMouseScroll(yOffset);
}

void InputController::handleMouseScroll(double yOffset) {
    camera_.processMouseScroll(
        static_cast<float>(yOffset)
    );
}