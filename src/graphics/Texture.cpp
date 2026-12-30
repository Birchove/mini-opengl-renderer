#include "Texture.hpp"

// 必须在整个工程中有且仅有一个 .cpp 在包含前定义该宏，以生成 stb_image 的函数实现
#define STB_IMAGE_IMPLEMENTATION
/*
标准的预处理宏（Preprocessor Macro）。整个项目中，只能在一个 .c 或 .cpp 文件中定义这个宏
单头文件图像库 stb_image.h 采用的一种工程技巧，被称为 Single-Header Library（单头文件库）模式。
告诉预处理器，把 stb_image.h 里的具体实现代码也展开到当前源文件中，相当于把这个头文件变成了一个 .c/.cpp 源文件。
*/
#include <stb_image.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <algorithm>
#include <bit>

Texture::Texture(
    const std::filesystem::path& path,
    TextureColorSpace colorSpace,
    bool flipVertically
) {
    // 非零(1/true)时在加载时垂直翻转图像，适配 OpenGL 纹理坐标原点在左下角
    // 使用线程局部版本，避免修改进程全局状态
    stbi_set_flip_vertically_on_load_thread(flipVertically ? 1 : 0);

    int width = 0, height = 0, channels = 0;

    const std::string pathStr = path.string();

    // OpenGL Core 只有 RGB/RGBA 的 sRGB 格式。
    // 灰度图作为颜色纹理加载时，由 stb_image 扩展为 RGB（带 alpha 时扩展为 RGBA）。
    // Linear 数据贴图保持原始通道数。
    int desiredChannels = 0;
    if (colorSpace == TextureColorSpace::SRGB &&
        stbi_info(pathStr.c_str(), &width, &height, &channels) &&
        channels < 3) {
        desiredChannels = (channels == 1) ? 3 : 4;
    }

    unsigned char* data = stbi_load(pathStr.c_str(), &width, &height, &channels, desiredChannels);
    // 从磁盘解码图片为原始像素字节数组, 宽/高/通道数 存入对应变量

    // 检查是否正常解析
    if (data == nullptr) {
        throw std::runtime_error("ERROR::TEXTURE::LOAD_FAILED: " + pathStr);
    }

    // stbi_load 写回的 channels 始终是文件原始通道数，这里改用实际解码出的通道数
    if (desiredChannels != 0) {
        channels = desiredChannels;
    }

    // 自动兼容不同通道数图片
    GLenum format = GL_RGB;         // CPU 格式
    GLenum internalFormat = GL_RGB8;    // GPU 格式
    // 兜底：sRGB 纹理必须是 RGB 或 RGBA
    if (colorSpace == TextureColorSpace::SRGB && channels < 3) {
        stbi_image_free(data);
        throw std::runtime_error(
            "ERROR::TEXTURE::SRGB_REQUIRES_RGB_OR_RGBA: " + pathStr
        );
    }
        
    switch (channels)
    {
    case 1:
        format = GL_RED;
        internalFormat = GL_R8;
        break;
    case 2:
        format = GL_RG;
        internalFormat = GL_RG8;
        break;
    case 3:
        format = GL_RGB;
        // RGB. RGBA 使用sRGB读取, 单通道或双通道视为数据贴图
        internalFormat =
            (colorSpace == TextureColorSpace::SRGB)
            ? GL_SRGB8
            : GL_RGB8;
        break;
    case 4:
        format = GL_RGBA;
        internalFormat =
            (colorSpace == TextureColorSpace::SRGB)
            ? GL_SRGB8_ALPHA8
            : GL_RGBA8;
        break;
    default:
        // 不存在的通道数情况, 释放资源后报错
        stbi_image_free(data);
        throw std::runtime_error(
            "ERROR::TEXTURE::UNSUPPORTED_CHANNELS (" +
            std::to_string(channels) + "): " + pathStr
        );
    }

    // DSA 创建纹理
    glCreateTextures(GL_TEXTURE_2D, 1, &textureId_);
    if (textureId_ == 0) {
        stbi_image_free(data);
        throw std::runtime_error("ERROR::TEXTURE::CREATE_FAILED: " + pathStr);
    }

    const std::string textureLabel = "Texture: " + path.filename().string();
    glObjectLabel(
        GL_TEXTURE,
        textureId_,
        static_cast<GLsizei>(textureLabel.size()),
        textureLabel.c_str()
    );

    // 根据最大边长计算mipmap层数, 即 bit 位数
    const GLsizei miplevels = static_cast<GLsizei>(
        std::bit_width(
            static_cast<unsigned>(std::max(width, height))
        )
    );

    glTextureStorage2D(
        textureId_, miplevels, internalFormat, width, height
    );

    glTextureParameteri(textureId_, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTextureParameteri(textureId_, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTextureParameteri(textureId_, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(textureId_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 启用各向异性过滤（OpenGL 4.6 Core），缓解斜视角下的纹理摩尔纹与闪烁
    GLfloat maxAnisotropy = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxAnisotropy);
    glTextureParameterf(
        textureId_,
        GL_TEXTURE_MAX_ANISOTROPY,
        std::clamp(maxAnisotropy, 1.0f, 16.0f)
    );

    GLint previousAlignment = 4;    // 存储最初的像素解包状态
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);     // 查询到当前的像素解包状态

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // 防止像素不是4的倍数, 导致错位

    glTextureSubImage2D(
        textureId_,     // id
        0,              // mipmap级别, 0为默认
        0, 0,           // Xoffset (对于texel)
        width, height,  // Yoffset
        format,         // 此Texel CPU 格式
        GL_UNSIGNED_BYTE, // texel 数据类型
        data            // texel 数据指针
    );

    // 回复OpenGL全局初始状态
    glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);

    // 为当前texture生成mipmap
    glGenerateTextureMipmap(textureId_);

    // 释放绑定状态
    stbi_image_free(data);

}


Texture::~Texture() {
    if (textureId_ != 0) {
        // 删除对应纹理, 释放GPU显存
        // 数量, 对应数组指针)即id
        glDeleteTextures(1, &textureId_);
    }
}


Texture::Texture(Texture&& other) noexcept
    : textureId_(std::exchange(other.textureId_, 0)) {}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        if (textureId_ != 0) {
            glDeleteTextures(1, &textureId_);
        }
        textureId_ = std::exchange(other.textureId_, 0);
    }
    return *this;
}

void Texture::bind(GLuint unit) const {
    // 封装textureId_, 不对外展示
    // 作用: 激活指定的纹理单元槽位，使随后的 glBindTexture 绑定到该槽位
    // 一次绘制可以同时用多张纹理，所以多了一个 unit 参数来区分插槽
    glBindTextureUnit(unit, textureId_);
}

