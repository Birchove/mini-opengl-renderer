#include "ShadowMap.hpp"

#include <stdexcept>
#include <string>
#include <utility>

ShadowMap::ShadowMap(GLsizei width, GLsizei height)
    : width_(width), height_(height) {

    // -------------尺寸数据检查---------------
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument(
            "ShadowMap dimensions must be positive."
        );
    }

    // 检查 GPU 支持的最大2D纹理尺寸
    GLint maxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);

    if (width > maxTextureSize || height > maxTextureSize) {
        throw std::invalid_argument(
            "ShadowMap dimensions exceed GL_MAX_TEXTURE_SIZE."
        );
    }


    // 创建深度纹理和 Framebuffer
    glCreateTextures(GL_TEXTURE_2D, 1, &depthTexture_);
    glCreateFramebuffers(1, &framebuffer_);

    // 检查正确创建
    if (depthTexture_ == 0 || framebuffer_ == 0) {
        release();
        throw std::runtime_error(
            "Failed to create ShadowMap OpenGL objects."
        );
    }

    // Label OpenGL objects for graphics debugging
    glObjectLabel(
        GL_TEXTURE,
        depthTexture_,
        -1,
        "Shadow Map Depth Texture"
    );

    glObjectLabel(
        GL_FRAMEBUFFER,
        framebuffer_,
        -1,
        "Shadow Map FBO"
    );

    // 分配深度纹理存储
    glTextureStorage2D(
        depthTexture_,
        1,
        GL_DEPTH_COMPONENT24,
        width_,
        height_
    );

    // Shadow Map 不需要颜色信息，也不需要 Mipmap
    glTextureParameteri(
        depthTexture_,
        GL_TEXTURE_MIN_FILTER,
        GL_NEAREST      // 最近邻过滤
    );

    glTextureParameteri(
        depthTexture_,
        GL_TEXTURE_MAG_FILTER,
        GL_NEAREST
    );

    // 投影范围之外的采样返回最大深度值，避免产生阴影
    glTextureParameteri(
        depthTexture_,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_BORDER  // 限制在边界色中
    );

    glTextureParameteri(
        depthTexture_,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_BORDER
    );

    constexpr GLfloat BORDER_COLOR[] = {
        1.0f, 1.0f, 1.0f, 1.0f
    };

    glTextureParameterfv(
        depthTexture_,
        GL_TEXTURE_BORDER_COLOR,
        BORDER_COLOR
    );

    // 使用普通 sampler2D 进行手动深度比较
    glTextureParameteri(
        depthTexture_,
        GL_TEXTURE_COMPARE_MODE,
        GL_NONE     // 普通数据纹理, GLSL中手动比较
    );

    // 将深度纹理附加到 FBO
    glNamedFramebufferTexture(
        framebuffer_,
        GL_DEPTH_ATTACHMENT,
        depthTexture_,
        0
    );

    // FBO 默认要求必须有颜色附件 Color Attachment 才算“完整”
    // 所以这里显式设置为none
    // Depth-only Framebuffer：关闭颜色读写
    glNamedFramebufferDrawBuffer(
        framebuffer_,
        GL_NONE
    );

    glNamedFramebufferReadBuffer(
        framebuffer_,
        GL_NONE
    );

    // 检查 Framebuffer 是否完整
    const GLenum status = glCheckNamedFramebufferStatus(
        framebuffer_,
        GL_FRAMEBUFFER
    );

    if (status != GL_FRAMEBUFFER_COMPLETE) {
        release();

        throw std::runtime_error(
            "ShadowMap framebuffer is incomplete. Status: "
            + std::to_string(status)
        );
    }
}

ShadowMap::~ShadowMap() {
    release();
}

ShadowMap::ShadowMap(ShadowMap&& other) noexcept
    : framebuffer_(std::exchange(other.framebuffer_, 0)),
      depthTexture_(std::exchange(other.depthTexture_, 0)),
      width_(std::exchange(other.width_, 0)),
      height_(std::exchange(other.height_, 0)) {}

ShadowMap& ShadowMap::operator=(ShadowMap&& other) noexcept {
    if (this != &other) {
        release();

        framebuffer_ = std::exchange(other.framebuffer_, 0);
        depthTexture_ = std::exchange(other.depthTexture_, 0);
        width_ = std::exchange(other.width_, 0);
        height_ = std::exchange(other.height_, 0);
    }

    return *this;
}

void ShadowMap::release() noexcept {
    if (framebuffer_ != 0) {
        glDeleteFramebuffers(1, &framebuffer_);
        framebuffer_ = 0;
    }

    if (depthTexture_ != 0) {
        glDeleteTextures(1, &depthTexture_);
        depthTexture_ = 0;
    }

    width_ = 0;
    height_ = 0;
}

// 绑定 FBO 后，接下来的所有绘制指令都会渲染到 depthTexture_ 中
void ShadowMap::bindForWriting() const noexcept {
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
}

// 把刚刚生成的深度纹理绑定到指定的纹理单元（如 0、1、2 号槽位），供片元着色器的 uniform sampler2D shadowMap; 读取
void ShadowMap::bindForSampling(GLuint textureUnit) const noexcept {
    glBindTextureUnit(textureUnit, depthTexture_);
}