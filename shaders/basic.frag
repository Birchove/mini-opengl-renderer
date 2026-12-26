#version 460 core

in vec3 NormalColor;

out vec4 FragColor;

void main()
{
    // 画面颜色直接反映法线
    FragColor = vec4(NormalColor, 1.0);
}