#include "Shader.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>


Shader::Shader(const std::filesystem::path& vertexPath,
        const std::filesystem::path& fragmentPath) {
    GLuint vertexShader = 0;
    GLuint fragmentShader = 0;
    // 因为两个Shader有可能分别初始化失败, 所以需要一个try, 统一处理所有可能的失败情况

    try {
        // 读取 GLSL 文件
        const std::string vertexSource = readFile(vertexPath);
        const std::string fragmentSource = readFile(fragmentPath);

        vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource, vertexPath);
        fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource, fragmentPath);

        // 输出: 新建程序对象的 ID (GLuint)，失败返回 0
        // 作用: 在 GPU 端创建一个空的着色器程序对象，用于链接多个着色器阶段
        programId_ = glCreateProgram();

        if (programId_ == 0) {
            throw std::runtime_error("Failed to create shader program.");
        }

        glAttachShader(programId_, vertexShader);
        glAttachShader(programId_, fragmentShader);

        // 作用: 将已附加的顶点/片元着色器链接成一个可执行的 GPU 渲染管线程序
        glLinkProgram(programId_);
        checkLinkErrors(programId_);
    } catch(...) {
        // 哪个初始化成功了, 就把哪个释放掉
        if (vertexShader != 0) {
            glDeleteShader(vertexShader);
        }

        if (fragmentShader != 0) {
            glDeleteShader(fragmentShader);
        }

        if (programId_ != 0) {
            glDeleteProgram(programId_);
            programId_ = 0;
        }

        throw;
    }

    // Link 完成后, 不再需要中间编译对象
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

}


Shader::~Shader() {
    if (programId_ != 0) {
        // 释放 GPU 上的着色器程序对象及其关联资源
        glDeleteProgram(programId_);
    }
}

// std::exchange(obj, new_value); 
// 用于移动构造/赋值中安全转移句柄并清零源对象
Shader::Shader(Shader&& other) noexcept
    : programId_(std::exchange(other.programId_, 0)) {}

// 两个 move semantic 不同的原因:
// 移动构造是在“新建对象”，而移动赋值是在“覆盖一个已经活着的旧对象”
Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        if (programId_ != 0) {
            glDeleteProgram(programId_);
        }
        programId_ = std::exchange(other.programId_, 0);
    }
    return *this;
}

void Shader::use() const {
    // 作用: 激活指定的着色器程序，后续绘制命令将使用该程序
    glUseProgram(programId_);
}

void Shader::setBool(std::string_view name, bool value) const {

    const std::string key(name);
    // std::string(std::string_view) 构造重载
    // 输入: name - 只读字符串视图（不保证以 '\0' 结尾）
    // 输出: 拥有独立内存且保证以 '\0' 结尾的 std::string
    // 作用: 将 string_view 转换为 C 风格 API 可安全读取的空终止字符串


    // 输入: location - uniform 位置索引; v0 - 待写入的 GLint 值
    // 作用: 向当前激活的着色器程序中指定位置写入一个整型（或布尔型）uniform 值
    glUniform1i(glGetUniformLocation(programId_, key.c_str()), value);

    // glGetUniformLocation(program, name)
    // 输入: program - 着色器程序 ID; name - uniform 变量名（C 字符串）
    // 输出: GLint 位置索引（变量不存在或被编译器优化掉时返回 -1）
    // 作用: 查询指定 uniform 变量在着色器程序中的索引位置

    // key.c_str()
    // 输入: 无
    // 输出: const char*（指向以 '\0' 结尾的内部字符数组）
    // 作用: 获取供 C API（OpenGL）使用的字符串指针
}

void Shader::setInt(std::string_view name, int value) const {
    const std::string key(name);
    glUniform1i(glGetUniformLocation(programId_, key.c_str()), value);
}

void Shader::setFloat(std::string_view name, float value) const {
    const std::string key(name);

    // glUniform1f(location, v0)
    // 输入: location - uniform 位置索引; v0 - 待写入的 GLfloat 值
    // 作用: 向当前激活的着色器程序中指定位置写入一个单精度浮点 uniform 值
    glUniform1f(glGetUniformLocation(programId_, key.c_str()), value);
}

void Shader::setFloat(GLint location, float value) const {
    glProgramUniform1f(programId_, location, value);
}

void Shader::setMat4(GLint location, const glm::mat4& value) const {
    glProgramUniformMatrix4fv(
        programId_, //   program - Shader Program ID
        location,   //   location - uniform 位置
        1,          //   count - 要上传的矩阵数量
        GL_FALSE,   //   transpose - 是否转置矩阵
        glm::value_ptr(value) // 获取连续存储的矩阵数据，供 OpenGL API 使用, 即得到指针
    );
}

void Shader::setMat3(GLint location, const glm::mat3& value) const {
    glProgramUniformMatrix3fv(
        programId_,
        location,
        1,
        GL_FALSE,
        glm::value_ptr(value)
    );
}

void Shader::setVec3(GLint location, const glm::vec3& value) const {
    glProgramUniform3fv(
        programId_,
        location,
        1,
        glm::value_ptr(value)
    );
}


std::string Shader::readFile(const std::filesystem::path& path) {
    // 作用: 创建并尝试打开用于读取的本地文件流
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error("ERROR::SHADER::FILE_OPEN_FAILED: " + path.string());
        // 检查并抛错
    }

    // 空的内存字符串流对象 buffer , 在内存中临时接收和拼接流数据
    std::stringstream buffer;

    // file.rdbuf()
    // 输出: std::filebuf*（指向文件流底层缓冲区的指针）
    // 作用: 获取文件流的底层缓冲区，便于一次性转存全部内容
    buffer << file.rdbuf();
    // operator<<(std::streambuf*) 流输出重载
    // 输入: 右操作数为指向源缓冲区的指针
    // 输出: 目标流自身引用 (std::ostream&)
    // 作用: 将源缓冲区中的所有可读字符一次性写入 buffer
    
    // 将流缓存转化为string
    return buffer.str();

}


GLuint Shader::compileShader(GLenum type, const std::string& source, const std::filesystem::path &path) {
    // glCreateShader(shaderType)
    // 输入: shaderType - 着色器类型枚举（如 GL_VERTEX_SHADER / GL_FRAGMENT_SHADER）
    // 输出: 新建着色器对象的 ID (GLuint)，失败返回 0
    // 作用: 在 GPU 端创建一个空的着色器对象
    const GLuint shader = glCreateShader(type);

    const char* src = source.c_str();

    // glShaderSource(shader, count, string, length)
    // 输入: shader - 着色器 ID; count - 字符串数组元素个数;
    // string - 源码 C 字符串指针数组; length - 各字符串长度数组(nullptr 表示以 '\0' 结尾)
    // 作用: 将 GLSL 源代码绑定到指定的着色器对象上
    glShaderSource(shader, 1, &src, nullptr);

    // 作用: 调用显卡驱动编译着色器源码
    glCompileShader(shader);

    GLint success = 0;

    // 查询着色器对象的状态参数, 并写入末尾指针
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);

        // 预分配内存: 长度为 count、内容全为 ch 的 std::string
        std::string infoLog(static_cast<std::size_t>(logLength), '\0');

        // 输入: shader - 着色器 ID; maxLength - 缓冲区最大容量; 
        // length - 接收实际写入长度(可为 nullptr); infoLog - 接收日志文本的缓冲区
        glGetShaderInfoLog(shader, logLength, nullptr, infoLog.data());

        glDeleteShader(shader);

        // 及时抛错
        std::cerr << "ERROR::SHADER::COMPILATION_FAILED (" << path.string() << ")\n"
                  << infoLog << std::endl;
        throw std::runtime_error("Shader compilation failed: " + path.string());

    }

    return shader;

}


void Shader::checkLinkErrors(GLuint program) {
    GLint success = 0;
    // iv: integer vector; 传出类型为整形指针 GLint* 
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string infoLog(static_cast<std::size_t>(logLength), '\0');

        glGetProgramInfoLog(program, logLength, nullptr, infoLog.data());

        // glDeleteProgram(program); 将资源清理统一放到constructor中处理
        std::cerr << "ERROR::SHADER::PROGRAM_LINK_FAILED\n" << infoLog << std::endl;
        throw std::runtime_error("Shader program linking failed.");
    }
}
