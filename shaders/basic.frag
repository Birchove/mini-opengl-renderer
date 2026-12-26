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

// Material
struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

layout(location = 12) uniform Material uMaterial;

// 纹理贴图
layout(binding = 0) uniform sampler2D uDiffuseMap;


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

    // Diffuse Map
    vec3 albedo = texture(
        uDiffuseMap,        // 采样器
        fs_in.texCoord      // uv纹理坐标
    ).rgb * uMaterial.diffuse;  // 丢弃alpha通道
            // ↑材质影响RGB三通道的保留率
    
    // Ambient: 环境光 - 常量
    vec3 ambient = uMaterial.ambient * albedo;

    // Diffuse: 漫反射
    float diff = max(dot(N, L), 0.0);
    vec3 lightRadiance = uLight.color * uLight.intensity;
    vec3 diffuse = diff * lightRadiance * albedo;

    // Specular (Blinn-Phong)

    float spec = 0;
    // 发生镜面反射前提
    if (diff > 0.0) {                       //  指数, 高光的光斑大小和锐利度
        spec = pow(max(dot(N, H), 0.0), uMaterial.shininess);
    }
                    // 乘数, 高光的整体亮度, 不影响形状
    vec3 specular = uMaterial.specular * spec * lightRadiance;
// 注意到, albedo 没有作用于specular. 这里是因为我们认为, 镜面反射的颜色主要由光源决定
// 漫反射和环境光才跟物体本身的颜色有关, 这样能更好地模拟白色高亮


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