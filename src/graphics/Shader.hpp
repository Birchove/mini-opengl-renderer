#pragma once

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <filesystem>
#include <string>
#include <string_view>

class Shader {
  public:
    // Constructor: 读取 vertexShader 和 FragmentShader
    // 生成 OpenGL 着色器程序
    Shader(const std::filesystem::path& vertexPath,
           const std::filesystem::path& fragmentPath);

    // destructor
    ~Shader();

    // copy constructor: 禁止拷贝构造
    Shader(const Shader&) = delete;

    // copy assignment operator: 禁止拷贝赋值
    Shader& operator=(const Shader&) = delete;

    // move semantics
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    // 在 OpenGL 当前 context 中激活本程序
    void use() const;

    // 不应丢弃返回值   返回程序ID, 如果为0说明空对象
    [[nodiscard]] GLuint id() const noexcept {return programId_; };

    // 向着色器中指定名称的 bool 型 uniform 变量传值
    // name 为 GLSL 中的 uniform 变量的 变量名
    // 末尾const: 不修改当前 instance 的状态
    void setBool(std::string_view name, bool value) const;
    
    void setInt(std::string_view name, int value) const;

    void setFloat(std::string_view name, float value) const;

    // 增加重载: 直接通过location指定对应值
    void setFloat(GLint location, float value) const;
 
    void setMat4(GLint location, const glm::mat4& value) const;
    void setMat3(GLint location, const glm::mat3& value) const;
    void setVec3(GLint location, const glm::vec3& value) const;

  private:
    // GL unsigned int
    GLuint programId_ = 0;

    // 将文本文件读取为字符串, 可直接把 GLSL 作为string处理
    // 需包含异常处理
    static std::string readFile(const std::filesystem::path& path);

    // 创建单个着色器对象, 需包含异常处理
    // 输入: type - 着色器类型(如 GL_VERTEX_SHADER); source - GLSL 源码; path - 源码路径(用于报错)
    static GLuint compileShader(GLenum type, const std::string& source, const std::filesystem::path& path);

    // 作用: 检查着色器程序链接状态，失败时打印日志、释放程序并抛异常
    static void checkLinkErrors(GLuint program);


};