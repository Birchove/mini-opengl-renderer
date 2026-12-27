#pragma once

#include <glm/glm.hpp>


// 点光源数据
// 衰减方程
struct Attenuation {
    float constant = 1.0f;
    float linear = 0.09f;
    float quadratic = 0.032f;
};

// 点光源
struct PointLight {
    glm::vec3 position{1.2f, 2.0f, 2.0f};
    glm::vec3 color{1.0f, 1.0f, 1.0f};

    Attenuation attenuation;    // 距离相关
    float intensity = 1.0f;     // 光源本身的性质
};