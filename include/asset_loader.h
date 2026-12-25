#pragma once
#include "lightfeather_renderer.h"
#include <cstdint>
#include <string>
#include <vector>

// Small self-contained asset loaders used by the game:
//  - LMF1 (.lmesh): immutable mesh files written by tools/generate_models.mjs
//  - TGA (.tga): uncompressed 24/32-bit true-color textures written by
//    tools/generate_textures.ps1
namespace game::assets {

struct MeshData {
    std::vector<lightfeather::Vertex3D> vertices;
    std::vector<uint32_t> indices;
};

struct TextureData {
    std::vector<uint8_t> rgba;
    int width = 0;
    int height = 0;
};

bool ResolvePath(const char* relativePath, std::string& resolved);
bool LoadLmesh(const char* relativePath, MeshData& out);
bool LoadTga(const char* relativePath, TextureData& out);
lightfeather::Renderer::MeshId CreateMeshFromFile(lightfeather::Renderer& renderer,
                                                  const char* relativePath,
                                                  MeshData* loaded = nullptr);

} // namespace game::assets
