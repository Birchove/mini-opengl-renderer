#version 460 core

// GLSL 里的 Interface Block（接口块）
// 之所以必须这样写（不能先定义类型、再单独声明实例），是因为它不是真正的通用数据类型。
in VS_OUT {
    vec3 worldPosition;
    vec3 worldNormal;
    vec2 texCoord;
    vec4 lightSpacePosition;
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

struct DirectionalLight {
    vec3 direction;
    vec3 color;
    float intensity;
};

layout(location = 16) uniform DirectionalLight uDirectionalLight;

layout(location = 5) uniform PointLight uLight; // 占用 6 location
layout(location = 11) uniform vec3 uViewPosition;

// Material
struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

layout(location = 12) uniform Material uMaterial;   // 占用3location

// 纹理贴图
layout(binding = 0) uniform sampler2D uDiffuseMap;
layout(binding = 1) uniform sampler2D uShadowMap;


// PCF (Percentage-Closer Filtering，百分比渐近滤波)
// Calculate shadow using 3x3 PCF
// PCF 的核心思想非常简单：不要只采样当前像素对应的那 1 个深度值,
// 而是同时采样它周围的一圈纹素. 例如 $3 \times 3$ 共 9 个，分别判断它们是否在阴影中，最后求一个平均值
float calculateShadow(
    vec4 lightSpacePosition,
    vec3 normal,
    vec3 lightDirection
) {
    // 1. 透视除法，并把坐标从 [-1, 1] 映射到纹理 UV 范围 [0, 1]
    // Perspective divide: Clip Space -> NDC
    vec3 projCoords =
        lightSpacePosition.xyz / lightSpacePosition.w;

    // NDC [-1, 1] -> Texture Coordinates [0, 1]
    projCoords = projCoords * 0.5 + 0.5;

    // Outside light frustum: no shadow
    if (
        projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0 ||
        projCoords.z < 0.0 || projCoords.z > 1.0
    ) {
        return 0.0;
    }

    // Slope-dependent bias
    float bias = max(
        0.005 * (1.0 - dot(normal, lightDirection)),
        0.0005
    );

    // Shadow map texel size
    vec2 texelSize =
        1.0 / vec2(textureSize(uShadowMap, 0));

    // 3x3 PCF
    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {

            float closestDepth = texture(
                uShadowMap,
                projCoords.xy
                    + vec2(x, y) * texelSize
            ).r;

            // 比较并记录邻域内比自身depth小的texture个数
            shadow +=
                (projCoords.z - bias > closestDepth)
                ? 1.0
                : 0.0;
        }
    }
    // 求平均
    return shadow / 9.0;
}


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

    // Directional Light
    vec3 directionalL = normalize(-uDirectionalLight.direction);

    float directionalDiff = max(dot(N, directionalL), 0.0);
    vec3 directionalH = normalize(directionalL + V);

    float directionalSpec = 0.0;

    if (directionalDiff > 0.0) {
        directionalSpec = pow(
            max(dot(N, directionalH), 0.0),
            uMaterial.shininess
        );
    }

    vec3 directionalRadiance =
        uDirectionalLight.color * uDirectionalLight.intensity;

    vec3 directionalDiffuse =
        directionalDiff * directionalRadiance * albedo;

    vec3 directionalSpecular =
        uMaterial.specular * directionalSpec * directionalRadiance;

    // ---------------- Shadow ----------------

    float shadow = calculateShadow(
        fs_in.lightSpacePosition,
        N,
        directionalL
    );

    // 阴影只衰减方向光的贡献, 环境光和点光源的阴影不对应这个贴图
    // 同时计算较复杂, 此处没有计算除了方向光以外的阴影
    vec3 directionalLighting =
        (1.0 - shadow)
        * (directionalDiffuse + directionalSpecular);

    // Final lighting
    vec3 lighting =
    ambient
    + (diffuse + specular) * attenuation
    + directionalLighting;
    // 散射光无衰减

    FragColor = vec4(lighting, 1.0);
}