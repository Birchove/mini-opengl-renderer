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

Texture::Texture(const std::filesystem::path& path, bool flipVertically) {
    
    // 非零(1/true)时在加载时垂直翻转图像
    // 自动适配 OpenGL 纹理坐标原点在左下角（大多数图片文件原点在左上角）
    stbi_set_flip_vertically_on_load(flipVertically ? 1 : 0);

    int width = 0, height = 0, channels = 0;

    const std::string pathStr = path.string();
    unsigned char* data = stbi_load(pathStr.c_str(), &width, &height, &channels, 0);
    // 从磁盘解码图片为原始像素字节数组, 宽/高/通道数 存入对应变量

    // 检查是否正常解析
    if (data == nullptr) {
        throw std::runtime_error("ERROR::TEXTURE::LOAD_FAILED: " + pathStr);
    }

    // 自动兼容不同通道数图片
    GLenum format = GL_RGB;
    if (channels == 1) {
        format = GL_RED;
    } else if (channels == 3) {
        format = GL_RGB;
    } else if (channels == 4) {
        format = GL_RGBA;
    } else {
        // 不合理的通道数, 释放读取图片的内存
        stbi_image_free(data);
        throw std::runtime_error("ERROR::TEXTURE::UNSUPPORTED_CHANNELS (" +
                                 std::to_string(channels) + "): " + pathStr);
    }

    // 在 GPU 端申请纹理对象句柄
    glGenTextures(1, &textureId_);

    // 将指定纹理绑定到当前纹理单元的目标上，后续纹理状态操作均作用于它
    glBindTexture(GL_TEXTURE_2D, textureId_);

    // 配置纹理坐标超出 [0,1] 时的环绕行为与缩放采样过滤方式
    // target - 纹理目标; pname - 参数名(环绕方式/过滤方式); param - 参数枚举值
    // S对应X. T对应Y
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // 缩小的时候, 采用mipmap线性插值
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    // 放大时, 采用线性插值
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 防止图片宽度不是 4 的倍数时上传 RGB 纹理出现斜切错位
    // pname - 像素存储模式参数名; param - 对齐字节数(1 表示按字节紧密排列)
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // 输入: target - GL_TEXTURE_2D; level - Mipmap 层级(0 为原图); internalformat - GPU 存储格式;
    //       width/height - 宽高; border - 历史遗留恒为 0; format - 源像素格式; type - 像素数据类型; pixels - 像素指针
    // 作用: 将 CPU 端图像数据上传到当前绑定的 GPU 纹理对象
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(format), width,
                 height, 0, format, GL_UNSIGNED_BYTE, data);

    // 为当前texture生成mipmap
    glGenerateMipmap(GL_TEXTURE_2D);

    // 释放两个绑定状态
    stbi_image_free(data);
    glBindTexture(GL_TEXTURE_2D, 0);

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
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, textureId_);
}

