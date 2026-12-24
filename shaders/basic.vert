// vertex shader
#version 460 core
// VBO
layout (location = 0) in vec3 aPos; // 拿到CPU中的顶点数据(VOA)
layout (location = 1) in vec3 aColor;  // 颜色属性：对应 VAO 1 号槽位
layout (location = 2) in vec2 aTexCoord;  // 纹理坐标UV, 对应到VOA2号槽位

// 这部分是UBO(uniform ..), 只要是不同的buffer object, 存储空间就不同, location就可重
layout (location = 1) uniform mat4 uModel; 
layout (location = 2) uniform mat4 uView;
layout (location = 3) uniform mat4 uProjection;


out vec3 ourColor;  // 输出给片元着色器的颜色（光栅化阶段会自动插值）
out vec2 TexCoord;

void main()
{
    // 增加Model Transformation
    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
    ourColor = aColor;
    TexCoord = aTexCoord;
}