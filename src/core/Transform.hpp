#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

// 纯CPU变换组件, 得到 Model Matrix
class Transform {
public:
    // --Positison

    // 直接规定位置, 输入世界位置坐标
    void setPosition(const glm::vec3& position) noexcept {
        position_ = position;
    }

    // Translate
    void translate(const glm::vec3& offset) {
        position_ += offset;
    }

    // Rotation: 接口按照Euler Angle定义. 先X后Y后Z
    // 输入单位为弧度, 得到世界坐标系下, 分别绕x, y, z 旋转的矩阵
    void setRotationEulerXYZ(const glm::vec3& radians) {
        const glm::quat rx = glm::angleAxis(
            radians.x, glm::vec3(1.0f, 0.0f, 0.0f)
        );
        const glm::quat ry = glm::angleAxis(
            radians.y, glm::vec3(0.0f, 1.0f, 0.0f)
        );
        const glm::quat rz = glm::angleAxis(
            radians.z, glm::vec3(0.0f, 0.0f, 1.0f)
        );
        // 输出的矩阵需要倒序
        rotation_ = glm::normalize(rz*ry*rx);
    }


    // 施加旋转, axis 为旋转轴
    // 得到局部坐标系下, 绕局部旋转轴某角度(弧度)得到的矩阵
    void rotateLocal(float radian, const glm::vec3& axis) {
        // 先计算模长, 防止normalize除0
        const float axisLenSq = glm::dot(axis, axis);
        if (axisLenSq < 1e-8f) return;

        const glm::vec3 normalizedAxis = glm::normalize(axis);

        // 根据旋转角度和转轴, 转换为四元数
        const glm::quat delta = glm::angleAxis(radian, normalizedAxis);

        rotation_ = glm::normalize(rotation_ * delta);

    }

    // Scale
    void setScale(const glm::vec3& scale) {
        scale_ = scale;
    }

    void scaleBy(const glm::vec3& factor) {
        scale_ *= factor;
    }

    // 得到 Model Matrix
    [[nodiscard]] glm::mat4 modelMatrix() const {
        // Translate
        // glm::translate(), 在原矩阵上追加平移, 此处原矩阵即单位阵
        const glm::mat4 translation = glm::translate(glm::mat4(1.0f), position_);

        // 四元数转化为矩阵
        const glm::mat4 rotation = glm::mat4_cast(rotation_);

        const glm::mat4 scaling = glm::scale(glm::mat4(1.0f), scale_);

        // M = T * R * S
        return translation * rotation * scaling;
    }

    // 得到normalMatrix
    [[nodiscard]] glm::mat3 normalMatrix() const {
        return glm::transpose(
            glm::inverse(glm::mat3(modelMatrix()))
        );
    }


private:
    glm::vec3 position_ {0.0f};
    glm::quat rotation_ {1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale_ {1.0f};

};