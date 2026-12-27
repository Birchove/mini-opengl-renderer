// 把顶点/索引数据传给 GPU，然后提供 draw() 方法
// 它是一个典型的 RAII 资源封装类

#pragma once

#include "graphics/MeshData.hpp"

#include <glad/gl.h>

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

    void draw() const noexcept;

    [[nodiscard]] GLsizei indexCount() const noexcept {
        return indexCount_;
    }

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;

    GLsizei indexCount_ = 0;

    void release() noexcept;
};