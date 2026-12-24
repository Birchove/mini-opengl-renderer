#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera {
public:
    Camera (
        const glm::vec3& position,
        const glm::vec3& target,
        const glm::vec3& worldUp,
        float fovDegrees
    ) : position_(position),
        target_(target),
        worldUp_(worldUp),
        fovRadians_(glm::radians(fovDegrees)) {}

    // View Matrix
    [[nodiscard]] glm::mat4 viewMatrix() const {
        // glm::lookAt(eye, center, up)
        // 输入: 相机位置、观察目标、相机上方向
        // 输出: 4x4 View Matrix
        // 作用: 将世界坐标变换到相机坐标系
        return glm::lookAt(position_, target_, worldUp_);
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
            fovRadians_,
            aspect,
            nearPlane,
            farPlane
        );
    }


private:
    glm::vec3 position_;
    glm::vec3 target_;
    glm::vec3 worldUp_;
    float fovRadians_;
};