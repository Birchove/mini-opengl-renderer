#pragma once

#include "graphics/Mesh.hpp"

#include <cstddef>
#include <filesystem>
#include <vector>

class Model final {
public:
    explicit Model(const std::filesystem::path& path);

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    Model(Model&&) noexcept = default;
    Model& operator=(Model&&) noexcept = default;

    void draw() const noexcept;

    [[nodiscard]] std::size_t meshCount() const noexcept {
        return meshes_.size();
    }

private:
    std::vector<Mesh> meshes_;
};