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

struct PointLight { // 点光源
    vec3 position;
    vec3 color;
    Attenuation attenuation;
};

layout(location = 5) uniform PointLight uLight;

void main()
{
    // Frag 中进行归一化
    vec3 N = normalize(fs_in.worldNormal);

    // Fragment -> Light
    vec3 toLight = uLight.position - fs_in.worldPosition;
    float lightDistance = length(toLight);      // 距离
    vec3 L = toLight / max(lightDistance, 1e-4);    // 方向向量

    // Ambient: 环境光 - 常量
    vec3 ambient = vec3(0.1);

    // Diffuse: 漫反射
    float diff = max(dot(N, L), 0.0);
    vec3 diffuse = diff * uLight.color;

    // Attenuation: 光照强度模拟 -> 计算衰减
    Attenuation att = uLight.attenuation;

    float attenuation = 1.0 / (
        att.constant
        + att.linear * lightDistance
        + att.quadratic * lightDistance * lightDistance
    );

    vec3 lighting = ambient + diffuse * attenuation;

    FragColor = vec4(lighting, 1.0);
}