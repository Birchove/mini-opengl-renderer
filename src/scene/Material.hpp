#pragma once

#include <glm/glm.hpp>

// 材质参数
struct Material {
    glm::vec3 ambient {0.05f};
    glm::vec3 diffuse {1.0f};
    glm::vec3 specular {0.5f};
    float shininess = 32.0f;
};