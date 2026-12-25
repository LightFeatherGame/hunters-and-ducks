// Runtime asset I/O shared by the scene and UI. No exceptions cross the game
// boundary: malformed or missing files simply return false and let the caller
// use its built-in procedural fallback.
#include "asset_loader.h"
#include <array>
#include <cstring>
#include <fstream>
#include <limits>

namespace game::assets {
namespace {

constexpr uint32_t kLmeshMagic = 0x314D464C; // "LFM1" little-endian
constexpr uint32_t kLmeshVersion = 1;
constexpr uint32_t kMaxVertices = 500000;
constexpr uint32_t kMaxIndices = 1500000;

struct LmeshHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t vertexCount;
    uint32_t indexCount;
};

bool TryRead(const std::string& file, std::vector<uint8_t>& bytes) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamoff size = in.tellg();
    if (size <= 0 || size > 64 * 1024 * 1024) return false;
    bytes.resize((size_t)size);
    in.seekg(0, std::ios::beg);
    in.read(reinterpret_cast<char*>(bytes.data()), size);
    return in.good() || in.gcount() == size;
}

} // namespace

bool ResolvePath(const char* relativePath, std::string& resolved) {
    if (!relativePath || !*relativePath) return false;
    static constexpr const char* kRoots[] = { "", "../", "../../", "../../../" };
    for (const char* prefix : kRoots) {
        std::string candidate = std::string(prefix) + relativePath;
        std::ifstream probe(candidate, std::ios::binary);
        if (probe.good()) {
            resolved = candidate;
            return true;
        }
    }
    return false;
}

bool LoadLmesh(const char* relativePath, MeshData& out) {
    out = {};
    std::string file;
    if (!ResolvePath(relativePath, file)) return false;
    std::vector<uint8_t> bytes;
    if (!TryRead(file, bytes) || bytes.size() < sizeof(LmeshHeader)) return false;
    LmeshHeader h{};
    std::memcpy(&h, bytes.data(), sizeof(h));
    if (h.magic != kLmeshMagic || h.version != kLmeshVersion ||
        h.vertexCount == 0 || h.vertexCount > kMaxVertices ||
        h.indexCount == 0 || h.indexCount > kMaxIndices || (h.indexCount % 3) != 0) {
        return false;
    }
    const size_t expected = sizeof(LmeshHeader) +
                            (size_t)h.vertexCount * sizeof(lightfeather::Vertex3D) +
                            (size_t)h.indexCount * sizeof(uint32_t);
    if (bytes.size() != expected) return false;

    const uint8_t* ptr = bytes.data() + sizeof(LmeshHeader);
    out.vertices.resize(h.vertexCount);
    std::memcpy(out.vertices.data(), ptr, (size_t)h.vertexCount * sizeof(lightfeather::Vertex3D));
    ptr += (size_t)h.vertexCount * sizeof(lightfeather::Vertex3D);
    out.indices.resize(h.indexCount);
    std::memcpy(out.indices.data(), ptr, (size_t)h.indexCount * sizeof(uint32_t));
    for (uint32_t index : out.indices) {
        if (index >= h.vertexCount) {
            out = {};
            return false;
        }
    }
    return true;
}

bool LoadTga(const char* relativePath, TextureData& out) {
    out = {};
    std::string file;
    if (!ResolvePath(relativePath, file)) return false;
    std::vector<uint8_t> bytes;
    if (!TryRead(file, bytes) || bytes.size() < 18) return false;
    const uint8_t* h = bytes.data();
    const uint8_t idLength = h[0];
    const uint8_t colorMapType = h[1];
    const uint8_t imageType = h[2];
    const int width = (int)h[12] | ((int)h[13] << 8);
    const int height = (int)h[14] | ((int)h[15] << 8);
    const int bpp = h[16];
    const uint8_t descriptor = h[17];
    if (colorMapType != 0 || imageType != 2 || width <= 0 || height <= 0 ||
        width > 8192 || height > 8192 || (bpp != 24 && bpp != 32)) {
        return false;
    }
    const int bytesPerPixel = bpp / 8;
    const size_t offset = 18u + (size_t)idLength;
    const size_t pixelBytes = (size_t)width * (size_t)height * (size_t)bytesPerPixel;
    if (offset + pixelBytes > bytes.size()) return false;

    const bool topOrigin = (descriptor & 0x20u) != 0;
    const bool rightOrigin = (descriptor & 0x10u) != 0;
    out.width = width;
    out.height = height;
    out.rgba.resize((size_t)width * (size_t)height * 4u);
    for (int y = 0; y < height; ++y) {
        const int sy = topOrigin ? y : (height - 1 - y);
        for (int x = 0; x < width; ++x) {
            const int sx = rightOrigin ? (width - 1 - x) : x;
            const uint8_t* src = bytes.data() + offset +
                ((size_t)sy * (size_t)width + (size_t)sx) * (size_t)bytesPerPixel;
            uint8_t* dst = out.rgba.data() + ((size_t)y * (size_t)width + (size_t)x) * 4u;
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = (bytesPerPixel == 4) ? src[3] : 255u;
        }
    }
    return true;
}

lightfeather::Renderer::MeshId CreateMeshFromFile(lightfeather::Renderer& renderer,
                                                  const char* relativePath,
                                                  MeshData* loaded) {
    MeshData local;
    MeshData& mesh = loaded ? *loaded : local;
    if (!LoadLmesh(relativePath, mesh)) return lightfeather::Renderer::InvalidMesh;
    return renderer.CreateMesh(mesh.vertices.data(), (int)mesh.vertices.size(),
                               mesh.indices.data(), (int)mesh.indices.size());
}

} // namespace game::assets
