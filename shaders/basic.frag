// Fragment Shader
#version 460 core
in vec3 ourColor;   // 接收来自顶点着色器的插值颜色
in vec2 TexCoord;   // UV coordinates

out vec4 FragColor;

uniform sampler2D uTexture1;
uniform sampler2D uTexture2;
uniform float uTime;

void main()
{   
    // 对插值颜色叠加随时间变化的相位偏移，再用 sin 映射到 [0.0, 1.0]
    // 0.0 / 2.094 / 4.188 大约是 0° / 120° / 240°，让 RGB 错开循环
    vec3 dynamicColor = 0.5 + 0.5 * sin(uTime + ourColor * 3.14159 + vec3(0.0, 2.094, 4.188));

    // texture(sampler, uv)：根据插值后的 UV 坐标从绑定纹理中采样 RGBA 颜色
    // mix(x, y, a) = x * (1.0 - a) + y * a
    FragColor = mix(texture(uTexture1, TexCoord), texture(uTexture2, TexCoord), 0.7)
         * vec4(dynamicColor, 1.0);
}