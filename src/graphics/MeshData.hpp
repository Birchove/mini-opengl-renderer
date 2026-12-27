#pragma once

#include "graphics/Vertex.hpp"

#include <cstdint>
#include <vector>

// CPU-side geometry data
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};