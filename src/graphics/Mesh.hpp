// 把顶点/索引数据传给 GPU，然后提供 draw() 方法
// 它是一个典型的 RAII 资源封装类

#pragma once

#include "MeshData.hpp"

#include <glad/gl.h>

#include <span>

// final 表示本class不能被继承.
// 即, 组合优于继承的理念
class Mesh final {
public:
    explicit Mesh(MeshData data);
    ~Mesh();

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    // 普通绘制
    void draw() const noexcept;

    // 增加实例化绘制
    void drawInstanced() const noexcept;

    // 因为不同的instance可能对应的变换不同, 所以需要规定实例变换
    void setInstanceTransforms(
        std::span<const glm::mat4> transforms
    );

    [[nodiscard]] GLsizei indexCount() const noexcept {
        return indexCount_;
    }

    [[nodiscard]] GLsizei instanceCount() const noexcept {
        return instanceCount_;
    }

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;

    GLsizei indexCount_ = 0;
    GLsizei instanceCount_ = 0;

    // Instance Buffers
    GLuint instanceVBO_ = 0;
    GLuint instanceNormalVBO_ = 0;

    void release() noexcept;
};