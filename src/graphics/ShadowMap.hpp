// 创建深度贴图, 可以辅助我们表示/计算影子

#pragma once

#include <glad/gl.h>

class ShadowMap final {

public:
    // 贴图的size: 1. 通常为正方形; 2. 2的幂次;
    // 3. 常见甜点配置: 2048 * 2048, 按需调节
    explicit ShadowMap(
        GLsizei width = 2048,
        GLsizei height = 2048
    );

    ~ShadowMap();

    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    ShadowMap(ShadowMap&& other) noexcept;
    ShadowMap& operator=(ShadowMap&& other) noexcept;

    // 将 Shadow Map 的 FBO 绑定为当前绘制目标
    void bindForWriting() const noexcept;

    // 将深度纹理绑定到指定纹理单元
    void bindForSampling(GLuint textureUnit) const noexcept;

    [[nodiscard]] GLsizei width() const noexcept {
        return width_;
    }

    [[nodiscard]] GLsizei height() const noexcept {
        return height_;
    }

private:
    GLuint framebuffer_ = 0;
    GLuint depthTexture_ = 0;

    GLsizei width_ = 0;
    GLsizei height_ = 0;

    void release() noexcept;
};