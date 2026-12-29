// 深度着色器
// 本程序渲染: 
// "从光源视角出发、记录每个像素离光源最近距离”的深度数据图

// 相当于把摄像机挪到光源位置拍照
#version 460 core

layout(location = 0) in vec3 aPos;
layout(location = 3) in mat4 aInstanceModel;

// Shadow Pass uniforms
layout(location = 0) uniform mat4 uLightSpaceMatrix;
layout(location = 1) uniform mat4 uModel;
layout(location = 2) uniform bool uUseInstancing;

// 当 GPU 执行完这个 Pass 后
// 之前创建的 depthTexture_ 里就存满了一张 2048 × 2048 的灰度数值表, 值在 0.0 到 1.0 之间

void main()
{
    mat4 modelMatrix = uUseInstancing
        ? aInstanceModel
        : uModel;

    gl_Position =
        uLightSpaceMatrix
        * modelMatrix
        * vec4(aPos, 1.0);
}