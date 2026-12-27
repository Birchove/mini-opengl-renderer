// 封装GPU绘制, 使得main更简洁

#include "Mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

Mesh::Mesh(MeshData data) {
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

    indexCount_ = static_cast<GLsizei>(data.indices.size());

    glCreateVertexArrays(1, &vao_);
    glCreateBuffers(1, &vbo_);
    glCreateBuffers(1, &ebo_);

    if (vao_ == 0 || vbo_ == 0 || ebo_ == 0) {
        release();
        throw std::runtime_error("Failed to create OpenGL mesh objects.");
    }

    glNamedBufferStorage(
        vbo_,
        static_cast<GLsizeiptr>(data.vertices.size() * sizeof(Vertex)),
        data.vertices.data(),
        0
    );

    glNamedBufferStorage(
        ebo_,
        static_cast<GLsizeiptr>(data.indices.size() * sizeof(std::uint32_t)),
        data.indices.data(),
        0
    );

    constexpr GLuint VERTEX_BINDING = 0;

    glVertexArrayVertexBuffer(
        vao_,
        VERTEX_BINDING,
        vbo_,
        0,
        static_cast<GLsizei>(sizeof(Vertex))
    );

    glVertexArrayElementBuffer(vao_, ebo_);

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

    configureAttribute(
        0, 3, static_cast<GLuint>(offsetof(Vertex, position))
    );

    configureAttribute(
        1, 3, static_cast<GLuint>(offsetof(Vertex, normal))
    );

    configureAttribute(
        2, 2, static_cast<GLuint>(offsetof(Vertex, uv))
    );
}

Mesh::~Mesh() {
    release();
}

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

    indexCount_ = 0;
}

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