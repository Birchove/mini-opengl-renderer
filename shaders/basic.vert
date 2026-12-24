// vertex shader
#version 460 core
layout (location = 0) in vec3 aPos; // 拿到CPU中的顶点数据(VOA)
layout (location = 1) in vec3 aColor;  // 颜色属性：对应 VAO 1 号槽位
layout (location = 2) in vec2 aTexCoord;  // 纹理坐标UV, 对应到VOA2号槽位

out vec3 ourColor;  // 输出给片元着色器的颜色（光栅化阶段会自动插值）
out vec2 TexCoord;

void main()
{
    gl_Position = vec4(aPos.x, aPos.y, aPos.z, 1.0);
    ourColor = aColor;
    TexCoord = aTexCoord;
}