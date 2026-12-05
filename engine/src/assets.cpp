#include "aethryn/assets.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "stb_image.h"

namespace aethryn {

namespace {

constexpr float kRadius = 0.5f;

std::string lowerExtension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext;
}

void addQuad(MeshData& mesh, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& normal) {
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    const Vec3 points[4] = {a, b, c, d};
    const float uvs[4][2] = {{0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}};
    for (int i = 0; i < 4; ++i) {
        const Vec3& p = points[i];
        mesh.vertices.push_back(MeshVertex{p.x, p.y, p.z, normal.x, normal.y, normal.z, uvs[i][0], uvs[i][1]});
    }
    mesh.indices.insert(mesh.indices.end(), {base + 0, base + 1, base + 2, base + 0, base + 2, base + 3});
}

struct AemeshHeader {
    char magic[8];
    uint32_t version;
    uint32_t vertexCount;
    uint32_t indexCount;
};

bool writeAemesh(const MeshData& mesh, const std::string& path, std::string& error) {
    std::error_code ec;
    const std::filesystem::path outputPath(path);
    if (outputPath.has_parent_path()) {
        std::filesystem::create_directories(outputPath.parent_path(), ec);
        if (ec) {
            error = "cannot create output directory: " + ec.message();
            return false;
        }
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "cannot open output file '" + path + "'";
        return false;
    }

    AemeshHeader header{};
    std::memcpy(header.magic, "AEMESH1", 7);
    header.magic[7] = '\0';
    header.version = 2;
    header.vertexCount = static_cast<uint32_t>(mesh.vertices.size());
    header.indexCount = static_cast<uint32_t>(mesh.indices.size());
    out.write(reinterpret_cast<const char*>(&header), sizeof(header));
    out.write(reinterpret_cast<const char*>(mesh.vertices.data()),
              static_cast<std::streamsize>(mesh.vertices.size() * sizeof(MeshVertex)));
    out.write(reinterpret_cast<const char*>(mesh.indices.data()),
              static_cast<std::streamsize>(mesh.indices.size() * sizeof(uint32_t)));
    if (!out.good()) {
        error = "write error while creating '" + path + "'";
        return false;
    }
    return true;
}

struct LegacyMeshVertex {
    float px, py, pz;
    float nx, ny, nz;
};

bool readAemesh(const std::string& path, MeshData& out, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open mesh file '" + path + "'";
        return false;
    }
    AemeshHeader header{};
    in.read(reinterpret_cast<char*>(&header), sizeof(header));
    if (!in || std::memcmp(header.magic, "AEMESH1", 7) != 0) {
        error = "'" + path + "' is not a valid .aemesh file";
        return false;
    }
    if (header.version != 1 && header.version != 2) {
        error = "unsupported .aemesh version in '" + path + "'";
        return false;
    }
    if (header.vertexCount > 10'000'000 || header.indexCount > 30'000'000) {
        error = "mesh in '" + path + "' is unreasonably large";
        return false;
    }
    out.vertices.resize(header.vertexCount);
    out.indices.resize(header.indexCount);
    if (header.version == 1) {
        std::vector<LegacyMeshVertex> legacy(header.vertexCount);
        in.read(reinterpret_cast<char*>(legacy.data()),
                static_cast<std::streamsize>(legacy.size() * sizeof(LegacyMeshVertex)));
        for (size_t i = 0; i < legacy.size(); ++i) {
            out.vertices[i] = MeshVertex{legacy[i].px, legacy[i].py, legacy[i].pz,
                                         legacy[i].nx, legacy[i].ny, legacy[i].nz, 0.0f, 0.0f};
        }
    } else {
        in.read(reinterpret_cast<char*>(out.vertices.data()),
                static_cast<std::streamsize>(out.vertices.size() * sizeof(MeshVertex)));
    }
    in.read(reinterpret_cast<char*>(out.indices.data()),
            static_cast<std::streamsize>(out.indices.size() * sizeof(uint32_t)));
    if (!in) {
        error = "truncated .aemesh file '" + path + "'";
        return false;
    }
    out.source = path;
    return true;
}

bool parseObj(const std::string& path, MeshData& out, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open OBJ file '" + path + "'";
        return false;
    }

    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<std::pair<float, float>> texcoords;
    std::string line;
    int lineNumber = 0;

    while (std::getline(in, line)) {
        ++lineNumber;
        std::istringstream stream(line);
        std::string tag;
        stream >> tag;
        if (tag.empty() || tag[0] == '#') continue;

        if (tag == "v") {
            Vec3 p;
            if (!(stream >> p.x >> p.y >> p.z)) {
                error = "invalid vertex on line " + std::to_string(lineNumber);
                return false;
            }
            positions.push_back(p);
        } else if (tag == "vn") {
            Vec3 n;
            if (!(stream >> n.x >> n.y >> n.z)) {
                error = "invalid normal on line " + std::to_string(lineNumber);
                return false;
            }
            normals.push_back(n);
        } else if (tag == "vt") {
            float u = 0.0f;
            float v = 0.0f;
            if (!(stream >> u)) {
                error = "invalid texture coordinate on line " + std::to_string(lineNumber);
                return false;
            }
            stream >> v;
            texcoords.emplace_back(u, v);
        } else if (tag == "f") {
            struct Corner {
                int positionIndex = -1;
                int texcoordIndex = -1;
                int normalIndex = -1;
            };
            std::vector<Corner> corners;
            std::string token;
            while (stream >> token) {
                Corner corner;
                std::vector<std::string> parts;
                std::string current;
                for (char c : token) {
                    if (c == '/') {
                        parts.push_back(current);
                        current.clear();
                    } else {
                        current.push_back(c);
                    }
                }
                parts.push_back(current);
                try {
                    if (parts.empty() || parts[0].empty()) throw std::invalid_argument("position");
                    int positionIndex = std::stoi(parts[0]);
                    corner.positionIndex = positionIndex > 0
                        ? positionIndex - 1
                        : static_cast<int>(positions.size()) + positionIndex;
                    if (parts.size() >= 2 && !parts[1].empty()) {
                        int texcoordIndex = std::stoi(parts[1]);
                        corner.texcoordIndex = texcoordIndex > 0
                            ? texcoordIndex - 1
                            : static_cast<int>(texcoords.size()) + texcoordIndex;
                    }
                    if (parts.size() >= 3 && !parts[2].empty()) {
                        int normalIndex = std::stoi(parts[2]);
                        corner.normalIndex = normalIndex > 0
                            ? normalIndex - 1
                            : static_cast<int>(normals.size()) + normalIndex;
                    }
                } catch (const std::exception&) {
                    error = "invalid face on line " + std::to_string(lineNumber);
                    return false;
                }
                if (corner.positionIndex < 0 || corner.positionIndex >= static_cast<int>(positions.size())) {
                    error = "face references a missing vertex on line " + std::to_string(lineNumber);
                    return false;
                }
                corners.push_back(corner);
            }
            if (corners.size() < 3) {
                error = "face with fewer than 3 vertices on line " + std::to_string(lineNumber);
                return false;
            }

            Vec3 faceNormal = cross(positions[corners[0].positionIndex] - positions[corners[1].positionIndex],
                                    positions[corners[0].positionIndex] - positions[corners[2].positionIndex]);
            faceNormal = faceNormal.normalized();
            if (faceNormal.lengthSq() < 0.5f) faceNormal = {0.0f, 1.0f, 0.0f};

            const uint32_t base = static_cast<uint32_t>(out.vertices.size());
            for (const Corner& corner : corners) {
                Vec3 normal = faceNormal;
                if (corner.normalIndex >= 0 && corner.normalIndex < static_cast<int>(normals.size())) {
                    normal = normals[static_cast<size_t>(corner.normalIndex)].normalized();
                }
                const Vec3& p = positions[static_cast<size_t>(corner.positionIndex)];
                float u = 0.0f;
                float v = 0.0f;
                if (corner.texcoordIndex >= 0 && corner.texcoordIndex < static_cast<int>(texcoords.size())) {
                    u = texcoords[static_cast<size_t>(corner.texcoordIndex)].first;
                    v = texcoords[static_cast<size_t>(corner.texcoordIndex)].second;
                }
                out.vertices.push_back(MeshVertex{p.x, p.y, p.z, normal.x, normal.y, normal.z, u, v});
            }
            for (size_t i = 1; i + 1 < corners.size(); ++i) {
                out.indices.push_back(base);
                out.indices.push_back(base + static_cast<uint32_t>(i));
                out.indices.push_back(base + static_cast<uint32_t>(i + 1));
            }
        }
    }

    if (out.vertices.empty() || out.indices.empty()) {
        error = "OBJ file '" + path + "' contains no triangle geometry";
        return false;
    }
    out.source = path;
    return true;
}

bool copyFile(const std::filesystem::path& from, const std::filesystem::path& to, std::string& error) {
    std::error_code ec;
    if (to.has_parent_path()) {
        std::filesystem::create_directories(to.parent_path(), ec);
        if (ec) {
            error = "cannot create directory: " + ec.message();
            return false;
        }
    }
    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        error = "cannot copy '" + from.string() + "': " + ec.message();
        return false;
    }
    return true;
}

} // namespace

MeshData makeCubeMesh() {
    MeshData mesh;
    const float h = 0.5f;
    addQuad(mesh, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}, {0, 0, 1});
    addQuad(mesh, {h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}, {0, 0, -1});
    addQuad(mesh, {-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}, {-1, 0, 0});
    addQuad(mesh, {h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}, {1, 0, 0});
    addQuad(mesh, {-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}, {0, 1, 0});
    addQuad(mesh, {-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}, {0, -1, 0});
    mesh.source = "<cube>";
    return mesh;
}

MeshData makeSphereMesh(int segments, int rings) {
    MeshData mesh;
    segments = std::max(3, segments);
    rings = std::max(2, rings);
    for (int y = 0; y <= rings; ++y) {
        const float v = static_cast<float>(y) / static_cast<float>(rings);
        const float theta = v * kPi;
        for (int x = 0; x <= segments; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(segments);
            const float phi = u * 2.0f * kPi;
            const Vec3 normal{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
            const Vec3 p = normal * kRadius;
            mesh.vertices.push_back(MeshVertex{p.x, p.y, p.z, normal.x, normal.y, normal.z, u, 1.0f - v});
        }
    }
    for (int y = 0; y < rings; ++y) {
        for (int x = 0; x < segments; ++x) {
            const uint32_t a = static_cast<uint32_t>(y * (segments + 1) + x);
            const uint32_t b = a + static_cast<uint32_t>(segments + 1);
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    mesh.source = "<sphere>";
    return mesh;
}

MeshData makePlaneMesh() {
    MeshData mesh;
    const float h = 0.5f;
    addQuad(mesh, {-h, 0.0f, -h}, {-h, 0.0f, h}, {h, 0.0f, h}, {h, 0.0f, -h}, {0, 1, 0});
    mesh.source = "<plane>";
    return mesh;
}

MeshData makeCylinderMesh(int segments) {
    MeshData mesh;
    segments = std::max(3, segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = (static_cast<float>(i) / segments) * 2.0f * kPi;
        const float a1 = (static_cast<float>(i + 1) / segments) * 2.0f * kPi;
        const Vec3 n0{std::cos(a0), 0.0f, std::sin(a0)};
        const Vec3 n1{std::cos(a1), 0.0f, std::sin(a1)};
        const Vec3 p0 = n0 * kRadius;
        const Vec3 p1 = n1 * kRadius;
        addQuad(mesh, {p0.x, -0.5f, p0.z}, {p1.x, -0.5f, p1.z},
                {p1.x, 0.5f, p1.z}, {p0.x, 0.5f, p0.z}, (n0 + n1).normalized());

        const float cu0 = 0.5f + 0.5f * std::cos(a0);
        const float cv0 = 0.5f + 0.5f * std::sin(a0);
        const float cu1 = 0.5f + 0.5f * std::cos(a1);
        const float cv1 = 0.5f + 0.5f * std::sin(a1);

        const uint32_t centerBottom = static_cast<uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(MeshVertex{0, -0.5f, 0, 0, -1, 0, 0.5f, 0.5f});
        mesh.vertices.push_back(MeshVertex{p0.x, -0.5f, p0.z, 0, -1, 0, cu0, cv0});
        mesh.vertices.push_back(MeshVertex{p1.x, -0.5f, p1.z, 0, -1, 0, cu1, cv1});
        mesh.indices.insert(mesh.indices.end(), {centerBottom, centerBottom + 2, centerBottom + 1});

        const uint32_t centerTop = static_cast<uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(MeshVertex{0, 0.5f, 0, 0, 1, 0, 0.5f, 0.5f});
        mesh.vertices.push_back(MeshVertex{p0.x, 0.5f, p0.z, 0, 1, 0, cu0, cv0});
        mesh.vertices.push_back(MeshVertex{p1.x, 0.5f, p1.z, 0, 1, 0, cu1, cv1});
        mesh.indices.insert(mesh.indices.end(), {centerTop, centerTop + 1, centerTop + 2});
    }
    mesh.source = "<cylinder>";
    return mesh;
}

bool loadImageFile(const std::string& path, ImageData& out, std::string& error) {
    out = ImageData{};
    stbi_set_flip_vertically_on_load(1);
    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!pixels) {
        const char* reason = stbi_failure_reason();
        error = "cannot load texture '" + path + "'" + (reason ? std::string(": ") + reason : "");
        return false;
    }
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        stbi_image_free(pixels);
        error = "texture '" + path + "' has invalid dimensions";
        return false;
    }
    out.width = width;
    out.height = height;
    out.rgba.assign(pixels, pixels + static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    stbi_image_free(pixels);
    return true;
}

bool loadMeshFile(const std::string& path, MeshData& out, std::string& error) {
    out = MeshData{};
    const std::string ext = lowerExtension(path);
    if (ext == ".aemesh") {
        return readAemesh(path, out, error);
    }
    if (ext == ".obj") {
        return parseObj(path, out, error);
    }
    error = "unsupported mesh format '" + ext + "' (use .obj or .aemesh)";
    return false;
}

bool importObjToAemesh(const std::string& sourcePath, const std::string& outputPath, std::string& error) {
    MeshData mesh;
    if (!parseObj(sourcePath, mesh, error)) {
        return false;
    }
    return writeAemesh(mesh, outputPath, error);
}

bool importAssets(const std::string& sourcePath, const std::string& outputDirectory,
                  ImportStats& stats, std::string& error) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path source(sourcePath);
    if (!fs::exists(source, ec) || ec) {
        error = "input path does not exist: " + sourcePath;
        return false;
    }

    fs::create_directories(outputDirectory, ec);
    if (ec) {
        error = "cannot create output directory: " + ec.message();
        return false;
    }

    std::ostringstream manifest;
    manifest << "# AETHRYN asset manifest\n";

    auto process = [&](const fs::path& file, const fs::path& relative) -> bool {
        const std::string ext = lowerExtension(file);
        fs::path outputRelative = relative;
        if (ext == ".obj") {
            outputRelative.replace_extension(".aemesh");
            const fs::path outputPath = fs::path(outputDirectory) / outputRelative;
            if (!importObjToAemesh(file.string(), outputPath.string(), error)) {
                return false;
            }
            ++stats.meshes;
            manifest << "mesh\t" << relative.generic_string() << "\t" << outputRelative.generic_string() << "\n";
            return true;
        }
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
            ext == ".tga" || ext == ".wav" || ext == ".ogg" || ext == ".mp3") {
            const fs::path outputPath = fs::path(outputDirectory) / outputRelative;
            if (!copyFile(file, outputPath, error)) {
                return false;
            }
            ++stats.copied;
            manifest << "copy\t" << relative.generic_string() << "\t" << outputRelative.generic_string() << "\n";
            return true;
        }
        return true;
    };

    try {
        if (fs::is_regular_file(source)) {
            if (!process(source, source.filename())) {
                return false;
            }
        } else if (fs::is_directory(source)) {
            for (const auto& entry : fs::recursive_directory_iterator(source)) {
                if (!entry.is_regular_file()) continue;
                const fs::path relative = fs::relative(entry.path(), source, ec);
                if (ec) {
                    error = "cannot compute relative path: " + ec.message();
                    return false;
                }
                if (!process(entry.path(), relative)) {
                    return false;
                }
            }
        } else {
            error = "input path is neither a file nor a directory";
            return false;
        }
    } catch (const std::exception& ex) {
        error = std::string("asset import failed: ") + ex.what();
        return false;
    }

    std::ofstream manifestFile(fs::path(outputDirectory) / "aethryn.manifest", std::ios::trunc);
    if (manifestFile) {
        manifestFile << manifest.str();
    }
    return true;
}

std::string resolveAssetPath(const std::string& assetRoot, const std::string& path) {
    if (path.empty()) return path;
    const std::filesystem::path p(path);
    if (p.is_absolute() || assetRoot.empty()) {
        return p.string();
    }
    return (std::filesystem::path(assetRoot) / p).string();
}

} // namespace aethryn
