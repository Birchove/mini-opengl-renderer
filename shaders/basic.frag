// Fragment Shader
#version 460 core
in vec3 ourColor;   // 接收来自顶点着色器的插值颜色
out vec4 FragColor;

uniform float uTime;

void main()
{   
    // 对插值颜色叠加随时间变化的相位偏移，再用 sin 映射到 [0.0, 1.0]
    // 0.0 / 2.094 / 4.188 大约是 0° / 120° / 240°，让 RGB 错开循环
    vec3 dynamicColor = 0.5 + 0.5 * sin(uTime + ourColor * 3.14159 + vec3(0.0, 2.094, 4.188));

    FragColor = vec4(dynamicColor, 1.0);
}