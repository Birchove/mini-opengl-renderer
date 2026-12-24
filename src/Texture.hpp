#pragma once

#include <glad/gl.h>

#include <filesystem>

class Texture {
public:
    // explicit关键字只能用于修饰只有一个参数的类构造函数
    // 准确而言, 是除了第一个参数外其余都有默认值. 它的作用是表明该构造函数是显示的, 而非隐式的
    // 即该构造函数必须传参
    explicit Texture(const std::filesystem::path& path, bool flipVertically = true);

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