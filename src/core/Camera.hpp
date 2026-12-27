#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

class Camera {
public:
    Camera (
        const glm::vec3& position,
        const glm::vec3& target,
        const glm::vec3& worldUp,
        float fovDegrees
    ) : position_(position),
        worldUp_(worldUp),
        fovDegrees_(fovDegrees) {
        
            // 相机朝向
            glm::vec3 direction = target - position_;
            
            // 避免 position 与 target 重合时出现零向量归一化
            if (glm::dot(direction, direction) < 1e-8)
                direction = glm::vec3(0.0f, 0.0f, -1.0f);
            
            // 得到单位方向向量
            direction = glm::normalize(direction);

            // 根据方向向量计算水平旋转角 yaw
            // yaw 水平方向允许旋转360°, 所以需要两个坐标确定象限
            yaw_ = std::atan2(direction.z, direction.x);
            
            // 俯仰角范围[- pi/ 2, pi/2]. 半圆内sin严格单调，没有象限歧义
            // clamp 只是为了防止归一化后, 出现浮点越界误差
            pitch_ = std::asin(std::clamp(direction.y, -1.0f, 1.0f));
            
            pitch_ = std::clamp(
                pitch_,
                -glm::radians(pitchLimitDegrees_),
                glm::radians(pitchLimitDegrees_)
            );

            updateCameraVectors();

    }

    // View Matrix
    [[nodiscard]] glm::mat4 viewMatrix() const {
        // glm::lookAt(eye, center, up)
        // 输入: 相机位置、观察目标、相机上方向
        // 输出: 4x4 View Matrix
        // 作用: 将世界坐标变换到相机坐标系
        // 第二个参数只需要体现方向, 而后会normalize, 所以大小无所谓
        return glm::lookAt(position_, position_ + front_, up_);
    }

    // Projection Matrix
    [[nodiscard]] glm::mat4 projectionMatrix(
        float aspect,
        float nearPlane = 0.1f,
        float farPlane = 100.0f
    ) const {
        // glm::perspective(fovy, aspect, near, far)
        // 输入: 垂直视野角（弧度）、宽高比、近裁剪面、远裁剪面
        // 输出: 4x4 Perspective Projection Matrix
        // 作用: 将相机空间坐标变换到裁剪空间, 即Frustun 变为cube
        return glm::perspective(
            glm::radians(fovDegrees_),
            aspect,
            nearPlane,
            farPlane
        );
    }

    // Keyboard Movement
    // direction.x 左右, .y为前后
    void move(const glm::vec2& direction, float deltaTime) {
        // delta_time: 点按时间
        if (deltaTime <= 0.0f) return ;

        // 此处实现的是FPS相机, 人物y轴不能通过wasd控制
        // 所以人物的移动被限制在xOz平面
        // 得到xOz平面中的Front(WS), 即做投影
        glm::vec3 horizontalFront(front_.x, 0.0f, front_.z);
        horizontalFront = glm::normalize(horizontalFront);

        // 同时得到向右的方向(AD)
        // 这里叉乘第二项是世界坐标向上点, 所以AD方向不会因为抬头而改变
        const glm::vec3 horizontalRight =
            glm::normalize(glm::cross(horizontalFront, worldUp_));

        glm::vec3 velocity = 
            horizontalRight * direction.x + 
            horizontalFront * direction.y;
        
        // 避免斜向移动更快
        // 这里不能直接归一化, 1. 速度为0时报错; 2. 手柄带平滑输入, 可能速度小于0
        if (glm::dot(velocity, velocity) > 1.0f)
            velocity = glm::normalize(velocity);

            // velocity: 速度方向 + 输入强度; movementSpeed_: 最大移动速率
        position_ += velocity * movementSpeed_ * deltaTime;
    }

    // Mouse Movement
    // 注意mouse movement 实际上是捕捉光标移动的像素差
    void processMouseMovement(float xOffset, float yOffset) {
        yaw_ += glm::radians(xOffset * mouseSensitivity_);
        pitch_ += glm::radians(yOffset * mouseSensitivity_);

        // pitch 有范围要求
        pitch_ = std::clamp(
            pitch_,
            -glm::radians(pitchLimitDegrees_),
            glm::radians(pitchLimitDegrees_)
        );

        updateCameraVectors();
    }

    // Mouse Scroll
    // 捕捉无量纲的相对滚动量, os提供给GLFW
    void processMouseScroll(float yOffset) {
        fovDegrees_ = std::clamp(
            fovDegrees_ - yOffset,
            minFovDegrees_,
            maxFovDegrees_
        );
    }

    [[nodiscard]] float fovDegrees() const noexcept {
        return fovDegrees_;
    }

    // Bling - Phong 要读取相机坐标, 提供接口
    [[nodiscard]] const glm::vec3& position() const noexcept {
        return position_;
    }

private:
    void updateCameraVectors() {
        // 根据 yaw 和 pitch 重建观察方向
        // 基准零点是(1, 0, 0). 套用旋转矩阵的公式, 可以得到如下内容
        // 绕+Z转pitch, 绕+Y转-yaw
        front_.x = std::cos(yaw_) * std::cos(pitch_);
        front_.y = std::sin(pitch_);
        front_.z = std::sin(yaw_) * std::cos(pitch_);

        front_ = glm::normalize(front_);

        // 得到另外两个相机方向向量
        right_ = glm::normalize(glm::cross(front_, worldUp_));
        up_ = glm::normalize(glm::cross(right_, front_));
    }

private:
    glm::vec3 position_;

    // yaw 和 pitch 两条线确定 FOV 的中心线
    float yaw_ = 0.0f;     // 相对固定世界 +X 轴的绝对水平方位角（类似指南针读数）
    float pitch_ = 0.0f;    // 相对固定世界 +Y 轴竖直俯仰
    // glm::vec3 target_; 可通过 yaw 和 pitch 确定方向
    
    glm::vec3 worldUp_;     // 世界中的向上的方向

    // 相对于摄像机的, 三个单位方向向量
    glm::vec3 front_{0.0f, 0.0f, -1.0f};
    glm::vec3 right_{1.0f, 0.0f, 0.0f};
    glm::vec3 up_{0.0f, 1.0f, 0.0f};

    float fovDegrees_ = 45.0f;

    // 键盘移动速度, 以及鼠标灵敏度
    float movementSpeed_ = 2.5f;
    float mouseSensitivity_ = 0.05f;

    // 鼠标所能控制的, 各个方面的最大值
    static constexpr float pitchLimitDegrees_ = 89.0f;
    static constexpr float minFovDegrees_ = 1.0f;
    static constexpr float maxFovDegrees_ = 75.0f;
};
