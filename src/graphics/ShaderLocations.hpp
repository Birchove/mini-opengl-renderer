#pragma once

#include <glad/gl.h>

// 集中管理各 Shader 的 uniform location（需与 shaders/ 中的 layout(location) 保持一致）
namespace ShaderLocations {

namespace Main {
// Transform
constexpr GLint MODEL = 1;
constexpr GLint VIEW = 2;
constexpr GLint PROJECTION = 3;
constexpr GLint NORMAL_MATRIX = 4;

// Point Light
constexpr GLint LIGHT_POSITION = 5;
constexpr GLint LIGHT_COLOR = 6;
constexpr GLint LIGHT_CONSTANT = 7;
constexpr GLint LIGHT_LINEAR = 8;
constexpr GLint LIGHT_QUADRATIC = 9;
constexpr GLint LIGHT_INTENSITY = 10;

// Camera
constexpr GLint VIEW_POSITION = 11;

// Material
constexpr GLint MATERIAL_AMBIENT = 12;
constexpr GLint MATERIAL_DIFFUSE = 13;
constexpr GLint MATERIAL_SPECULAR = 14;
constexpr GLint MATERIAL_SHININESS = 15;

// Directional Light
constexpr GLint DIRECTIONAL_LIGHT_DIRECTION = 16;
constexpr GLint DIRECTIONAL_LIGHT_COLOR = 17;
constexpr GLint DIRECTIONAL_LIGHT_INTENSITY = 18;

// Shadow / Instancing
constexpr GLint LIGHT_SPACE_MATRIX = 19;
constexpr GLint USE_INSTANCING = 20;
} // namespace Main

namespace Depth {
constexpr GLint LIGHT_SPACE_MATRIX = 0;
constexpr GLint MODEL = 1;
constexpr GLint USE_INSTANCING = 2;
} // namespace Depth

namespace Light {
constexpr GLint MODEL = 1;
constexpr GLint VIEW = 2;
constexpr GLint PROJECTION = 3;
constexpr GLint COLOR = 4;
} // namespace Light

} // namespace ShaderLocations

// 集中管理纹理单元槽位（需与 shaders/basic.frag 中的 layout(binding) 保持一致）
namespace TextureUnits {
constexpr GLuint DIFFUSE = 0;
constexpr GLuint SHADOW_MAP = 1;
} // namespace TextureUnits
