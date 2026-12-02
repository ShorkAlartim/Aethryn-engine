#pragma once

#include "aethryn/common.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace aethryn {

struct MeshVertex {
    float px = 0.0f;
    float py = 0.0f;
    float pz = 0.0f;
    float nx = 0.0f;
    float ny = 1.0f;
    float nz = 0.0f;
};

struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
    std::string source;
};

MeshData makeCubeMesh();
MeshData makeSphereMesh(int segments = 24, int rings = 16);
MeshData makePlaneMesh();
MeshData makeCylinderMesh(int segments = 24);

bool loadMeshFile(const std::string& path, MeshData& out, std::string& error);
bool importObjToAemesh(const std::string& sourcePath, const std::string& outputPath, std::string& error);

struct ImportStats {
    int meshes = 0;
    int copied = 0;
};

bool importAssets(const std::string& sourcePath, const std::string& outputDirectory,
                  ImportStats& stats, std::string& error);

std::string resolveAssetPath(const std::string& assetRoot, const std::string& path);

} // namespace aethryn
