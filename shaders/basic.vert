// vertex shader
#version 460 core
// VBO
layout (location = 0) in vec3 aPos; // 拿到CPU中的顶点数据(VOA)
layout (location = 1) in vec3 aNormal;  // 顶点法线：对应 VAO 1 号槽位
layout (location = 2) in vec2 aTexCoord;  // 纹理坐标UV, 对应到VOA2号槽位
layout (location = 3) in mat4 aInstanceModel; // in 中 mat4 占用四格, 即Location 3、4、5、6
layout (location = 7) in mat3 aInstanceNormalMatrix; // 预计算的实例法线矩阵, 占用Location 7、8、9

// 这部分是uniform变量, 只要是不同的buffer object, 存储空间就不同, location就可重
layout (location = 1) uniform mat4 uModel; 
layout (location = 2) uniform mat4 uView;
layout (location = 3) uniform mat4 uProjection;

// 带拉伸的mvp变换会使法线变换失效
// 单独给出法线矩阵, 使得其在任何情况下都能正确变换
layout (location = 4) uniform mat3 uNormalMatrix;

// Shadow uniform
layout(location = 19) uniform mat4 uLightSpaceMatrix;

// 是否属于instance
layout(location = 20) uniform bool uUseInstancing;

// 定义结构体同时声明一个实例
// GLSL 里的 Interface Block（接口块）
// 之所以必须这样写（不能先定义类型、再单独声明实例），是因为它不是真正的通用数据类型。
// Vertex Shader -> Frag Shader
out VS_OUT {
    vec3 worldPosition;
    vec3 worldNormal;
    vec2 texCoord;
    vec4 lightSpacePosition;
} vs_out;

void main()
{
    // 普通绘制使用 uModel，实例化绘制使用 aInstanceModel
    mat4 modelMatrix = uUseInstancing
        ? aInstanceModel
        : uModel;

    // local space -> world space
    vec4 worldPosition = modelMatrix * vec4(aPos, 1.0);

    // 单独提取前3维, 节省计算资源, 交给frag的光栅化插值不需要w分量
    vs_out.worldPosition = worldPosition.xyz;
        
    // 实例化法线矩阵已在 CPU 端按实例预计算并随缓冲上传，避免逐顶点求逆
    mat3 normalMatrix = uUseInstancing
        ? aInstanceNormalMatrix
        : uNormalMatrix;
        // 变换到对应世界中的法线坐标
    // 这里不需要normalization, 因为vert shader进入frag shader时
    // 需要先进行插值计算, 插值得到的中间像素的向量一定小于1
    // 在Frag中做normalization才是(必需的)正确的
    vs_out.worldNormal = normalMatrix * aNormal;
    
    vs_out.texCoord = aTexCoord;

    // World Space -> Light Clip Space
    vs_out.lightSpacePosition =
        uLightSpaceMatrix * worldPosition;

    // 增加Model Transformation
    // 此变量名完全不可修改, opengl隐式传递, 用于确认当前顶点应该映射到世界坐标的哪一个
    gl_Position = uProjection * uView * worldPosition;
    

}