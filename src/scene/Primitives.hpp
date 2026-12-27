// Primitives 负责生成几何体

#pragma once

#include "graphics/MeshData.hpp"

namespace primitives {

    [[nodiscard]] MeshData makePlane();

    [[nodiscard]] MeshData makeCube();

}