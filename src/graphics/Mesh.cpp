// 封装GPU绘制, 使得main更简洁

#include "Mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

Mesh::Mesh(MeshData data) {

    // ---------------数据安全检查------
    if (data.vertices.empty() || data.indices.empty()) {
        throw std::invalid_argument("Mesh data cannot be empty.");
    }

    if (data.indices.size() >
        static_cast<std::size_t>(std::numeric_limits<GLsizei>::max())) {
        throw std::length_error("Too many indices for OpenGL draw call.");
    }

    const std::size_t maxBufferSize =
        static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max());

    if (data.vertices.size() > maxBufferSize / sizeof(Vertex) ||
        data.indices.size() > maxBufferSize / sizeof(std::uint32_t)) {
        throw std::length_error("Mesh buffer is too large.");
    }

    for (const std::uint32_t index : data.indices) {
        if (index >= data.vertices.size()) {
            throw std::invalid_argument("Mesh contains an invalid index.");
        }
    }

    // -----------------------------------------------

    indexCount_ = static_cast<GLsizei>(data.indices.size());

    glCreateVertexArrays(1, &vao_); // VAO, 如何处理顶点数据, 同时顶点数据存在哪里
    glCreateBuffers(1, &vbo_);  // VBO, 存放Vertex数组的显存块
    glCreateBuffers(1, &ebo_);  // EBO, 存放顶点索引的现存块
    glCreateBuffers(1, &instanceVBO_);  // 当前instance的buffer

    if (vao_ == 0 || vbo_ == 0 || ebo_ == 0 || instanceVBO_ == 0) {
        release();
        throw std::runtime_error("Failed to create OpenGL mesh objects.");
    }

    // ---------------- Vertex Buffer ----------------
    glNamedBufferStorage(
        vbo_,
        static_cast<GLsizeiptr>(data.vertices.size() * sizeof(Vertex)),
        data.vertices.data(),
        0
    );

    // ---------------- Element Buffer ----------------
    glNamedBufferStorage(
        ebo_,       // buffer, 目标缓冲对象id
        static_cast<GLsizeiptr>(data.indices.size() * sizeof(std::uint32_t)),   // 分配显存字节数
        data.indices.data(),    // CPU数据的指针
        0       // 存储标志位, 0代表不可变
    );

    // ---------------- Instance Buffer ----------------
    // 普通 draw() 也会使用该 VAO。
    // 因此先放入一个单位矩阵，作为默认实例数据。
    const glm::mat4 identity(1.0f);

    // 使用可变存储, instance数据可能在运行时更新
    glNamedBufferData(
        instanceVBO_,
        static_cast<GLsizeiptr>(sizeof(glm::mat4)),
        &identity,
        GL_DYNAMIC_DRAW  // 频繁修改, 多次绘制
    );


    // ---------------- VAO Configuration ----------------
    constexpr GLuint VERTEX_BINDING = 0;    // VBO绑定在0号槽位
    constexpr GLuint INSTANCE_BINDING = 1;

    // Vertex Buffer
    glVertexArrayVertexBuffer(
        vao_,
        VERTEX_BINDING,
        vbo_,
        0,
        static_cast<GLsizei>(sizeof(Vertex))
    );
    // Element buffer
    glVertexArrayElementBuffer(vao_, ebo_);

    // Configure Vertex Attributes
    const auto configureAttribute =
        [this](GLuint location, GLint componentCount, GLuint offset) {
            glEnableVertexArrayAttrib(vao_, location);

            glVertexArrayAttribFormat(
                vao_,
                location,
                componentCount,
                GL_FLOAT,
                GL_FALSE,
                offset
            );

            glVertexArrayAttribBinding(
                vao_,
                location,
                VERTEX_BINDING
            );
        };

    // 0号槽位的不同location对应不同的属性, GLSL中对应取到
    configureAttribute(
        0, 3, static_cast<GLuint>(offsetof(Vertex, position))
    );

    configureAttribute(
        1, 3, static_cast<GLuint>(offsetof(Vertex, normal))
    );

    configureAttribute(
        2, 2, static_cast<GLuint>(offsetof(Vertex, uv))
    );


    // ---------------- Instance Attributes ----------------
    glVertexArrayVertexBuffer(
        vao_,
        INSTANCE_BINDING,
        instanceVBO_,
        0,
        static_cast<GLsizei>(sizeof(glm::mat4))
    );

    // 一个 mat4 对应四个 vec4 属性
    for (GLuint column = 0; column < 4; ++column) {

        const GLuint location = 3 + column;

        glEnableVertexArrayAttrib(
            vao_,
            location
        );

        glVertexArrayAttribFormat(
            vao_,
            location,
            4,
            GL_FLOAT,
            GL_FALSE,
            column * static_cast<GLuint>(
                sizeof(glm::vec4)
            )
        );

        glVertexArrayAttribBinding(
            vao_,
            location,
            INSTANCE_BINDING
        );
    }

    // 每个实例读取一次矩阵，而不是每个顶点读取一次
    glVertexArrayBindingDivisor(
        vao_,
        INSTANCE_BINDING,
        1
    );
}

Mesh::~Mesh() {
    release();
}


// Move Semantics

Mesh::Mesh(Mesh&& other) noexcept
    : vao_(std::exchange(other.vao_, 0)),
      vbo_(std::exchange(other.vbo_, 0)),
      ebo_(std::exchange(other.ebo_, 0)),
      indexCount_(std::exchange(other.indexCount_, 0)) {}

Mesh& Mesh::operator=(Mesh&& other) noexcept {
    if (this != &other) {
        release();

        vao_ = std::exchange(other.vao_, 0);
        vbo_ = std::exchange(other.vbo_, 0);
        ebo_ = std::exchange(other.ebo_, 0);
        indexCount_ = std::exchange(other.indexCount_, 0);
    }

    return *this;
}

void Mesh::release() noexcept {
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }

    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }

    if (ebo_ != 0) {
        glDeleteBuffers(1, &ebo_);
        ebo_ = 0;
    }

    if (instanceVBO_ != 0) {
        glDeleteBuffers(1, &instanceVBO_);
        instanceVBO_ = 0;
    }

    instanceCount_ = 0;
    indexCount_ = 0;
}


// 绑定后, 绘制函数很简单
void Mesh::draw() const noexcept {
    if (vao_ == 0 || indexCount_ == 0) {
        return;
    }

    glBindVertexArray(vao_);

    glDrawElements(
        GL_TRIANGLES,
        indexCount_,
        GL_UNSIGNED_INT,
        nullptr
    );
}


// ---------------- Instanced Drawing ----------------

void Mesh::setInstanceTransforms(
    std::span<const glm::mat4> transforms
) {

    if (instanceVBO_ == 0) {
        throw std::logic_error(
            "Cannot set instances on an empty Mesh."
        );
    }

    if (transforms.empty()) {
        instanceCount_ = 0;
        return;
    }

    if (transforms.size() >
        static_cast<std::size_t>(
            std::numeric_limits<GLsizei>::max()
        )) {
        throw std::length_error(
            "Too many mesh instances."
        );
    }

    const std::size_t maxBufferSize =
        static_cast<std::size_t>(
            std::numeric_limits<GLsizeiptr>::max()
        );

    if (transforms.size() >
        maxBufferSize / sizeof(glm::mat4)) {
        throw std::length_error(
            "Instance buffer is too large."
        );
    }

    const GLsizeiptr bufferSize =
        static_cast<GLsizeiptr>(
            transforms.size() * sizeof(glm::mat4)
        );

    // 替换动态 Buffer 存储并上传实例矩阵
    glNamedBufferData(
        instanceVBO_,
        bufferSize,
        transforms.data(),
        GL_DYNAMIC_DRAW
    );

    instanceCount_ = static_cast<GLsizei>(
        transforms.size()
    );
}


// 为什么 setInstanceTransforms() 和 drawInstanced() 分开？
// 因为实例数据只需上传一次, 后续不同的draw-pass都是使用同一组transform
/*
setInstanceTransforms()
          |
          v
    Instance Buffer
       /       \
      v         v
Shadow Pass  Main Pass
*/

void Mesh::drawInstanced() const noexcept {

    if (vao_ == 0 ||
        indexCount_ == 0 ||
        instanceCount_ == 0) {
        return;
    }

    glBindVertexArray(vao_);

    glDrawElementsInstanced(
        GL_TRIANGLES,
        indexCount_,
        GL_UNSIGNED_INT,
        nullptr,
        instanceCount_
    );
}