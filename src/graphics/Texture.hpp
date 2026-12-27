#pragma once

#include <glad/gl.h>

#include <filesystem>

// 增加颜色空间参数, 补充线性空间
enum class TextureColorSpace {
    Linear,
    SRGB
};

class Texture {
public:
    
    explicit Texture (
        const std::filesystem::path& path,
        TextureColorSpace colorSpace,
        bool flipVertically = true
    );

    ~Texture();

    // ban copy semantics
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // move semantics
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;
    
    // 激活指定纹理单元并将本纹理绑定到 GL_TEXTURE_2D 目标
    void bind(GLuint unit = 0) const;

    [[nodiscard]] GLuint id() const noexcept {return textureId_; };

private:
    GLuint textureId_ = 0;
};