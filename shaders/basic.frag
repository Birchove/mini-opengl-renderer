#version 460 core

// GLSL 里的 Interface Block（接口块）
// 之所以必须这样写（不能先定义类型、再单独声明实例），是因为它不是真正的通用数据类型。
in VS_OUT {
    vec3 worldPosition;
    vec3 worldNormal;
    vec2 texCoord;
} fs_in;

out vec4 FragColor;

// 普通定义结构体, 和上面不同
struct Attenuation {    // 衰减
    float constant;
    float linear;
    float quadratic;
};

struct PointLight { // 点光源, 注意顺序要和main中location对应
    vec3 position;
    vec3 color;
    Attenuation attenuation;
    float intensity;
};

layout(location = 5) uniform PointLight uLight; // 占用 6 location
layout(location = 11) uniform vec3 uViewPosition;

void main()
{
    // Frag 中进行归一化, Surface Normal
    vec3 N = normalize(fs_in.worldNormal);

    // Fragment -> Light
    vec3 toLight = uLight.position - fs_in.worldPosition;
    float lightDistance = length(toLight);      // 距离
    vec3 L = toLight / max(lightDistance, 1e-4);    // 方向向量

    // View Direction
    vec3 toView = uViewPosition - fs_in.worldPosition;
    vec3 V = normalize(toView);

    // Halfway Vector
    vec3 H = normalize(L + V);

    // Ambient: 环境光 - 常量
    const float ambientStrength = 0.1;
    vec3 ambient = vec3(ambientStrength);

    // Diffuse: 漫反射
    float diff = max(dot(N, L), 0.0);
    vec3 lightRadiance = uLight.color * uLight.intensity;
    vec3 diffuse = diff * lightRadiance;

    // Specular (Blinn-Phong)
    const float specularStrength  = 0.5;    // 乘数, 高光的整体亮度, 不影响形状
    const float shininess = 32.0;   //  指数, 高光的光斑大小和锐利度

    float spec = 0;
    // 发生镜面反射前提
    if (diff > 0.0) {
        spec = pow(max(dot(N, H), 0.0), shininess);
    }

    vec3 specular = specularStrength * spec * lightRadiance;

    // Attenuation: 模拟物理: 随距离衰减 -> 计算衰减
    Attenuation att = uLight.attenuation;

    float attenuation = 1.0 / (
        att.constant
        + att.linear * lightDistance
        + att.quadratic * lightDistance * lightDistance
    );

    // Final lighting
    vec3 lighting = ambient + (diffuse + specular) * attenuation;

    FragColor = vec4(lighting, 1.0);
}