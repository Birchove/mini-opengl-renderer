#version 460 core

layout(location = 4) uniform vec3 uLightColor;

out vec4 FragColor;

void main()
{
    // 直接输出光源自身颜色
    FragColor = vec4(uLightColor, 1.0);
}