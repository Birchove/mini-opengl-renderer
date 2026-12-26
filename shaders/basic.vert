// vertex shader
#version 460 core
// VBO
layout (location = 0) in vec3 aPos; // 拿到CPU中的顶点数据(VOA)
layout (location = 1) in vec3 aNormal;  // 顶点法线：对应 VAO 1 号槽位
layout (location = 2) in vec2 aTexCoord;  // 纹理坐标UV, 对应到VOA2号槽位

// 这部分是UBO(uniform ..), 只要是不同的buffer object, 存储空间就不同, location就可重
layout (location = 1) uniform mat4 uModel; 
layout (location = 2) uniform mat4 uView;
layout (location = 3) uniform mat4 uProjection;

// 带拉伸的mvp变换会使法线变换失效
// 单独给出法线矩阵, 使得其在任何情况下都能正确变换
layout (location = 4) uniform mat3 uNormalMatrix;

out vec3 NormalColor;  // 输出给片元着色器的法线可视化(作为颜色展示)（光栅化阶段会自动插值）
out vec2 TexCoord;

void main()
{
    // 增加Model Transformation
    // 此变量名完全不可修改, opengl隐式传递, 用于确认当前顶点应该映射到世界坐标的哪一个
    gl_Position = uProjection * uView * uModel * vec4(aPos, 1.0);
    // 变换到对应世界中的法线坐标
    vec3 worldNormal = normalize(uNormalMatrix * aNormal);
    
    // 将 [-1, 1] 映射到 [0, 1]，用于法线可视化
    NormalColor = worldNormal * 0.5 + vec3(0.5);
    TexCoord = aTexCoord;
}