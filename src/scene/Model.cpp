#include "scene/Model.hpp"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

MeshData convertMesh(const aiMesh& sourceMesh) {
    MeshData data;

    if (!sourceMesh.HasPositions()) {
        return data;
    }

    data.vertices.reserve(sourceMesh.mNumVertices);

    for (unsigned int i = 0; i < sourceMesh.mNumVertices; ++i) {
        const aiVector3D& position = sourceMesh.mVertices[i];

        const aiVector3D normal = sourceMesh.HasNormals()
            ? sourceMesh.mNormals[i]
            : aiVector3D(0.0f, 1.0f, 0.0f);

        const aiVector3D uv = sourceMesh.HasTextureCoords(0)
            ? sourceMesh.mTextureCoords[0][i]
            : aiVector3D(0.0f, 0.0f, 0.0f);

        data.vertices.push_back({
            {
                static_cast<float>(position.x),
                static_cast<float>(position.y),
                static_cast<float>(position.z)
            },
            {
                static_cast<float>(normal.x),
                static_cast<float>(normal.y),
                static_cast<float>(normal.z)
            },
            {
                static_cast<float>(uv.x),
                static_cast<float>(uv.y)
            }
        });
    }

    for (unsigned int i = 0; i < sourceMesh.mNumFaces; ++i) {
        const aiFace& face = sourceMesh.mFaces[i];

        if (face.mNumIndices != 3) {
            continue;
        }

        for (unsigned int j = 0; j < 3; ++j) {
            data.indices.push_back(
                static_cast<std::uint32_t>(face.mIndices[j])
            );
        }
    }

    return data;
}

} // namespace

Model::Model(const std::filesystem::path& path) {
    Assimp::Importer importer;

    constexpr unsigned int IMPORT_FLAGS =
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices |
        aiProcess_PreTransformVertices;

    const aiScene* scene = importer.ReadFile(
        path.string(),
        IMPORT_FLAGS
    );

    if (!scene ||
        (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) ||
        !scene->mRootNode) {
        throw std::runtime_error(
            "Failed to load model '" + path.string() +
            "': " + importer.GetErrorString()
        );
    }

    meshes_.reserve(scene->mNumMeshes);

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
        const aiMesh* sourceMesh = scene->mMeshes[i];

        if (!sourceMesh) {
            continue;
        }

        MeshData data = convertMesh(*sourceMesh);

        if (!data.indices.empty()) {
            meshes_.emplace_back(std::move(data));
        }
    }

    if (meshes_.empty()) {
        throw std::runtime_error(
            "Model contains no drawable meshes: " + path.string()
        );
    }
}

void Model::draw() const noexcept {
    for (const Mesh& mesh : meshes_) {
        mesh.draw();
    }
}