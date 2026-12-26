#version 460 core

// 为光源单独做一组shader.
// 因为我们想要可视化光源, 而光源无需法线, uv, 也无需复杂计算

layout(location = 0) in vec3 aPos;

layout(location = 1) uniform mat4 uModel;
layout(location = 2) uniform mat4 uView;
layout(location = 3) uniform mat4 uProjection;

void main()
{
    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
}