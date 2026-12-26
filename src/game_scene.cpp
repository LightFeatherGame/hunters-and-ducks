// Procedural 3D scene: mesh generation, world queries and the 3D draw pass.
// Geometry, palette and world layout come from include/game_config.h; no
// external assets are loaded, every mesh is built once at startup.
#include "hunters_and_ducks.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

using namespace lightfeather;

namespace {

constexpr float kPi = 3.14159265359f;
constexpr float kTwoPi = 6.28318530718f;

float SmoothStep(float edge0, float edge1, float x) {
    if (edge1 <= edge0) {
        return x >= edge1 ? 1.0f : 0.0f;
    }

    const float t = Clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

Color MixColor(const Color& a, const Color& b, float t) {
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
             a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}

Color ScaleColor(const Color& c, float s) {
    return { c.r * s, c.g * s, c.b * s, c.a };
}

// ------------------------------------------------------------
// Mesh builder: flat-shaded indexed triangles, computed normals.
// ------------------------------------------------------------
class MeshBuilder {
public:
    std::vector<Vertex3D> vertices;
    std::vector<uint32_t> indices;

    void AddTriangle(const Vec3& a, const Vec3& b, const Vec3& c, const Color& color) {
        const Vec3 n = Cross(b - a, c - a);
        const float len = Length(n);
        if (len <= 0.00001f) {
            return;
        }
        const Vec3 nn = n * (1.0f / len);
        const uint32_t base = (uint32_t)vertices.size();
        vertices.push_back({ a.x, a.y, a.z, nn.x, nn.y, nn.z, color.r, color.g, color.b, color.a });
        vertices.push_back({ b.x, b.y, b.z, nn.x, nn.y, nn.z, color.r, color.g, color.b, color.a });
        vertices.push_back({ c.x, c.y, c.z, nn.x, nn.y, nn.z, color.r, color.g, color.b, color.a });
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }

    void AddQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Color& color) {
        AddTriangle(a, b, c, color);
        AddTriangle(a, c, d, color);
    }

    void AddBoxBounds(float x0, float y0, float z0, float x1, float y1, float z1,
                      const Color& color) {
        // Front (+Z)
        AddQuad({ x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 }, color);
        // Back (-Z)
        AddQuad({ x1, y0, z0 }, { x0, y0, z0 }, { x0, y1, z0 }, { x1, y1, z0 }, color);
        // Right (+X)
        AddQuad({ x1, y0, z1 }, { x1, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, color);
        // Left (-X)
        AddQuad({ x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 }, color);
        // Top (+Y)
        AddQuad({ x0, y1, z1 }, { x1, y1, z1 }, { x1, y1, z0 }, { x0, y1, z0 }, color);
        // Bottom (-Y)
        AddQuad({ x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 }, color);
    }

    void AddBox(const Vec3& center, const Vec3& half, const Color& color) {
        AddBoxBounds(center.x - half.x, center.y - half.y, center.z - half.z,
                     center.x + half.x, center.y + half.y, center.z + half.z, color);
    }

    // Cylinder / frustum / cone along +Y starting at `base`.
    void AddCylinder(const Vec3& base, float rBottom, float rTop, float height, int segments,
                     const Color& sideColor, const Color& capColor,
                     bool bottomCap = false, bool topCap = false) {
        if (segments < 3 || height <= 0.0f) {
            return;
        }
        const float y0 = base.y;
        const float y1 = base.y + height;
        for (int i = 0; i < segments; ++i) {
            const float a0 = kTwoPi * (float)i / (float)segments;
            const float a1 = kTwoPi * (float)(i + 1) / (float)segments;
            const float c0 = std::cos(a0), s0 = std::sin(a0);
            const float c1 = std::cos(a1), s1 = std::sin(a1);
            const Vec3 b0{ base.x + c0 * rBottom, y0, base.z + s0 * rBottom };
            const Vec3 b1{ base.x + c1 * rBottom, y0, base.z + s1 * rBottom };
            const Vec3 t0{ base.x + c0 * rTop, y1, base.z + s0 * rTop };
            const Vec3 t1{ base.x + c1 * rTop, y1, base.z + s1 * rTop };
            AddQuad(b0, t0, t1, b1, sideColor);
            if (bottomCap && rBottom > 0.0001f) {
                AddTriangle({ base.x, y0, base.z }, b0, b1, capColor);
            }
            if (topCap && rTop > 0.0001f) {
                AddTriangle({ base.x, y1, base.z }, t1, t0, capColor);
            }
        }
    }

    // Tube / tapered tube along +Z, used for gun barrels.
    void AddTubeZ(float cx, float cy, float z0, float z1, float r0, float r1, int segments,
                  const Color& sideColor, const Color& capColor, bool frontCap = false) {
        if (segments < 3 || z1 <= z0) {
            return;
        }

        for (int i = 0; i < segments; ++i) {
            const float a0 = kTwoPi * (float)i / (float)segments;
            const float a1 = kTwoPi * (float)(i + 1) / (float)segments;
            const float c0 = std::cos(a0), s0 = std::sin(a0);
            const float c1 = std::cos(a1), s1 = std::sin(a1);
            const Vec3 p00{ cx + c0 * r0, cy + s0 * r0, z0 };
            const Vec3 p01{ cx + c1 * r0, cy + s1 * r0, z0 };
            const Vec3 p10{ cx + c0 * r1, cy + s0 * r1, z1 };
            const Vec3 p11{ cx + c1 * r1, cy + s1 * r1, z1 };
            AddQuad(p00, p01, p11, p10, sideColor);
            if (frontCap) {
                AddTriangle({ cx, cy, z1 }, p10, p11, capColor);
            }
        }
    }

    template <typename ColorFn>
    void AddEllipsoidColored(const Vec3& center, const Vec3& radii, int latSeg, int lonSeg,
                             ColorFn colorFn) {
        if (latSeg < 2 || lonSeg < 3) return;
        const uint32_t base = (uint32_t)vertices.size();
        auto pointAt = [&](int lat, int lon, const Vec3& n) -> Vertex3D {
            const float phi = -kPi * 0.5f + kPi * (float)lat / (float)latSeg;
            const float theta = kTwoPi * (float)lon / (float)lonSeg;
            const float cp = std::cos(phi), sp = std::sin(phi);
            const Vec3 p{ center.x + cp * std::cos(theta) * radii.x,
                          center.y + sp * radii.y,
                          center.z + cp * std::sin(theta) * radii.z };
            const Color c = colorFn(p);
            return { p.x, p.y, p.z, n.x, n.y, n.z, c.r, c.g, c.b, c.a };
        };
        // Shared surface vertices keep normals continuous across every row and
        // column. The colour callback is sampled per vertex, which produces
        // smooth plumage, rock, foliage and cloud gradients from vertex paint.
        for (int lat = 0; lat <= latSeg; ++lat) {
            const float phi = -kPi * 0.5f + kPi * (float)lat / (float)latSeg;
            const float cp = std::cos(phi), sp = std::sin(phi);
            for (int lon = 0; lon <= lonSeg; ++lon) {
                const float theta = kTwoPi * (float)lon / (float)lonSeg;
                const Vec3 n = Normalize(Vec3{ cp * std::cos(theta) / (std::max)(radii.x, 0.001f),
                                               sp / (std::max)(radii.y, 0.001f),
                                               cp * std::sin(theta) / (std::max)(radii.z, 0.001f) });
                vertices.push_back(pointAt(lat, lon, n));
            }
        }
        const uint32_t stride = (uint32_t)lonSeg + 1u;
        for (int lat = 0; lat < latSeg; ++lat) {
            for (int lon = 0; lon < lonSeg; ++lon) {
                const uint32_t i0 = base + (uint32_t)lat * stride + (uint32_t)lon;
                const uint32_t i1 = i0 + 1u;
                const uint32_t i3 = i0 + stride;
                const uint32_t i2 = i3 + 1u;
                indices.push_back(i0); indices.push_back(i3); indices.push_back(i2);
                indices.push_back(i0); indices.push_back(i2); indices.push_back(i1);
            }
        }
    }

    void AddEllipsoid(const Vec3& center, const Vec3& radii, int latSeg, int lonSeg,
                      const Color& color) {
        AddEllipsoidColored(center, radii, latSeg, lonSeg,
                            [&](const Vec3&) -> Color { return color; });
    }

    Renderer::MeshId Commit(Renderer& renderer) {
        if (vertices.empty() || indices.empty()) return Renderer::InvalidMesh;
        return renderer.CreateMesh(vertices.data(), (int)vertices.size(),
                                   indices.data(), (int)indices.size());
    }
};

// ------------------------------------------------------------
// Terrain / pond queries (shared with the simulation)
// ------------------------------------------------------------
using namespace game;

float PondDistance(float x, float z) {
    const float dx = (x - World::kPondCenterX) / World::kPondRadiusX;
    const float dz = (z - World::kPondCenterZ) / World::kPondRadiusZ;
    return std::sqrt(dx * dx + dz * dz);
}

// ------------------------------------------------------------
// Landscape
// ------------------------------------------------------------
void BuildTerrainMesh(MeshBuilder& mb) {
    constexpr int cellsX = 76;
    constexpr int cellsZ = 62;
    constexpr float xMin = -78.0f, xMax = 78.0f;
    constexpr float zMin = -88.0f, zMax = 36.0f;

    auto terrainColor = [](float x, float z, float h) -> Color {
        const float d = PondDistance(x, z);
        if (h < World::kWaterLevel + 0.004f) {
            const float deep = Clamp((World::kWaterLevel - h) / 0.75f, 0.0f, 1.0f);
            return MixColor({ 0.24f, 0.28f, 0.21f, 1.0f }, { 0.07f, 0.17f, 0.23f, 1.0f }, deep);
        }
        if (d < 1.15f) {
            const float v = 0.5f + 0.5f * std::sin(x * 0.7f + z * 0.5f);
            return MixColor(Colors::kSand, { 0.66f, 0.59f, 0.42f, 1.0f }, v * 0.6f);
        }
        const float n = 0.5f + 0.30f * std::sin(x * 0.21f + 0.4f) * std::cos(z * 0.17f - 0.7f)
                      + 0.20f * std::sin((x + z) * 0.37f);
        Color c = Colors::kGrass;
        if (n < 0.40f) c = Colors::kGrassDark;
        else if (n > 0.66f) c = Colors::kGrassLight;
        const float high = SmoothStep(1.3f, 3.0f, h);
        if (high > 0.0f) {
            Color hill = n > 0.55f ? Colors::kHillB : Colors::kHillA;
            hill = MixColor(hill, Colors::kHillFar, Clamp((d - 2.2f) / 1.1f, 0.0f, 1.0f));
            c = MixColor(c, hill, high);
        }
        // Fine mottling reads as clover, dry grass and fallen leaves across the
        // banks while remaining completely static (no per-frame texture cost).
        const float patch = 0.5f + 0.5f * std::sin(x * 1.17f + std::sin(z * 0.31f) * 2.1f) *
                                          std::cos(z * 1.43f - x * 0.19f);
        const Color warm = { 0.47f, 0.47f, 0.23f, 1.0f };
        c = MixColor(c, warm, 0.09f + 0.13f * patch * (1.0f - high));
        return ScaleColor(c, 0.91f + 0.15f * patch);
    };

    auto pointAt = [](float x, float z) -> Vec3 {
        return { x, game::TerrainHeight(x, z), z };
    };

    for (int iz = 0; iz < cellsZ; ++iz) {
        const float z0 = zMin + (zMax - zMin) * (float)iz / (float)cellsZ;
        const float z1 = zMin + (zMax - zMin) * (float)(iz + 1) / (float)cellsZ;
        for (int ix = 0; ix < cellsX; ++ix) {
            const float x0 = xMin + (xMax - xMin) * (float)ix / (float)cellsX;
            const float x1 = xMin + (xMax - xMin) * (float)(ix + 1) / (float)cellsX;
            const Vec3 p00 = pointAt(x0, z0);
            const Vec3 p10 = pointAt(x1, z0);
            const Vec3 p01 = pointAt(x0, z1);
            const Vec3 p11 = pointAt(x1, z1);
            const Vec3 c0 = (p00 + p01 + p11) * (1.0f / 3.0f);
            const Vec3 c1 = (p00 + p11 + p10) * (1.0f / 3.0f);
            mb.AddTriangle(p00, p01, p11, terrainColor(c0.x, c0.z, c0.y));
            mb.AddTriangle(p00, p11, p10, terrainColor(c1.x, c1.z, c1.y));
        }
    }
}

void BuildWaterMesh(MeshBuilder& mb) {
    constexpr int rings = 12;
    constexpr int segs = 68;
    const float cx = World::kPondCenterX;
    const float cz = World::kPondCenterZ;
    const float rx = World::kPondRadiusX * 1.035f;
    const float rz = World::kPondRadiusZ * 1.035f;
    const float y = World::kWaterLevel;

    auto ringPoint = [&](int ring, int seg) -> Vec3 {
        const float r = (float)ring / (float)rings;
        const float a = kTwoPi * (float)seg / (float)segs;
        return { cx + std::cos(a) * rx * r, y, cz + std::sin(a) * rz * r };
    };
    for (int ring = 0; ring < rings; ++ring) {
        const float rMid = ((float)ring + 0.5f) / (float)rings;
        Color c = MixColor(Colors::kWaterDeep, Colors::kWater, Clamp(rMid * 1.28f, 0.0f, 1.0f));
        c = MixColor(c, Colors::kWaterLight, SmoothStep(0.72f, 1.0f, rMid) * 0.42f);
        for (int seg = 0; seg < segs; ++seg) {
            // Thin irregular bands break up the specular sheet into readable
            // ripples, especially when animated light and particles cross it.
            const float wave = std::sin((float)seg * 0.83f + (float)ring * 2.15f) *
                               std::sin((float)seg * 0.27f - (float)ring * 1.37f);
            const Color cell = ScaleColor(MixColor(c, Colors::kWaterShimmer,
                                                  0.045f + 0.025f * wave), 0.96f + 0.075f * wave);
            const Vec3 inner0 = ringPoint(ring, seg);
            const Vec3 inner1 = ringPoint(ring, seg + 1);
            const Vec3 outer0 = ringPoint(ring + 1, seg);
            const Vec3 outer1 = ringPoint(ring + 1, seg + 1);
            mb.AddQuad(inner0, inner1, outer1, outer0, cell);
        }
    }
}

void BuildDockMesh(MeshBuilder& mb) {
    const float halfW = World::kDockHalfWidth;
    const float topY = World::kDockTopY;
    const float zFar = World::kDockFarZ;
    const float zNear = World::kDockNearZ;

    // Cross planks.
    const float plankDepth = 0.40f;
    const float plankGap = 0.085f;
    int plankIndex = 0;
    for (float z = zFar + 0.22f; z + plankDepth * 0.5f <= zNear; z += plankDepth + plankGap) {
        const float z0 = z - plankDepth * 0.5f;
        const float z1 = z + plankDepth * 0.5f;
        const float inset = (plankIndex % 3 == 0) ? 0.035f : 0.0f;
        Color c = (plankIndex % 2 == 0) ? Colors::kDockWood : Colors::kDockWoodDark;
        c = ScaleColor(c, 0.92f + 0.14f * std::sin((float)plankIndex * 1.7f));
        mb.AddBoxBounds(-halfW + inset, topY - 0.075f, z0,
                         halfW - inset, topY, z1, c);
        // Thin raised grain strips give each board a hand-cut timber read.
        const float gx0 = -halfW + inset;
        const float gx1 = halfW - inset;
        for (int grain = 0; grain < 5; ++grain) {
            const float ga = (float)grain / 5.0f;
            const float gb = (float)(grain + 1) / 5.0f;
            const Color gc = ScaleColor(MixColor(c, Colors::kDockWoodDark,
                                       0.10f + 0.10f * (float)(grain % 2)),
                                        0.96f + 0.09f * std::sin((float)plankIndex * 2.1f + (float)grain));
            mb.AddBoxBounds(gx0 + (gx1 - gx0) * ga + 0.015f, topY, z0 + 0.035f,
                            gx0 + (gx1 - gx0) * gb - 0.015f, topY + 0.0035f, z1 - 0.035f, gc);
        }
        for (int side = -1; side <= 1; side += 2) {
            const float nx = (float)side * (halfW - 0.22f);
            for (int nz = 0; nz < 2; ++nz) {
                const float nzp = (nz == 0) ? z0 + 0.10f : z1 - 0.10f;
                mb.AddBoxBounds(nx - 0.025f, topY + 0.004f, nzp - 0.025f,
                                nx + 0.025f, topY + 0.012f, nzp + 0.025f, Colors::kGunMetal);
            }
        }
        ++plankIndex;
    }

    // Longitudinal support beams under the planks.
    for (float bx : { -1.55f, 0.0f, 1.55f }) {
        mb.AddBoxBounds(bx - 0.09f, topY - 0.21f, zFar + 0.1f,
                        bx + 0.09f, topY - 0.075f, zNear - 0.1f, Colors::kDockPost);
    }

    // Posts and low side rails.
    for (int i = 0; i < 5; ++i) {
        const float pz = zFar + 0.55f + (float)i * 4.15f;
        for (int side = -1; side <= 1; side += 2) {
            const float px = (float)side * (halfW - 0.10f);
            mb.AddBoxBounds(px - 0.085f, -0.70f, pz - 0.085f,
                            px + 0.085f, 1.08f, pz + 0.085f, Colors::kDockPost);
            mb.AddBoxBounds(px - 0.11f, 1.08f, pz - 0.11f,
                            px + 0.11f, 1.15f, pz + 0.11f, Colors::kDockWoodDark);
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        const float px = (float)side * (halfW - 0.10f);
        mb.AddBoxBounds(px - 0.06f, 0.86f, zFar + 0.35f,
                        px + 0.06f, 0.95f, zNear - 0.15f, Colors::kDockWood);
        mb.AddBoxBounds(px - 0.05f, 0.54f, zFar + 0.35f,
                        px + 0.05f, 0.61f, zNear - 0.15f, Colors::kDockWoodDark);
    }
}

void BuildLanternMesh(MeshBuilder& mb) {
    // Wrought-iron frame for the oil lamp on the far dock post. The glowing
    // glass is a separate mesh so emissive material affects only the flame.
    const Vec3 c{ -2.02f, 1.48f, 5.62f };
    const Color iron = Colors::kGunMetal;
    const Color ironLight = MixColor(Colors::kGunMetal, Colors::kSunLight, 0.34f);
    mb.AddBoxBounds(c.x - 0.16f, c.y - 0.23f, c.z - 0.16f,
                    c.x + 0.16f, c.y - 0.17f, c.z + 0.16f, iron);
    mb.AddBoxBounds(c.x - 0.19f, c.y + 0.14f, c.z - 0.19f,
                    c.x + 0.19f, c.y + 0.21f, c.z + 0.19f, iron);
    mb.AddCylinder({ c.x, c.y + 0.21f, c.z }, 0.24f, 0.035f, 0.16f, 12,
                   ironLight, iron, true, true);
    for (int ix = -1; ix <= 1; ix += 2) {
        for (int iz = -1; iz <= 1; iz += 2) {
            mb.AddBoxBounds(c.x + (float)ix * 0.145f - 0.018f, c.y - 0.18f,
                            c.z + (float)iz * 0.145f - 0.018f,
                            c.x + (float)ix * 0.145f + 0.018f, c.y + 0.15f,
                            c.z + (float)iz * 0.145f + 0.018f, iron);
        }
    }
}

void BuildLanternGlassMesh(MeshBuilder& mb) {
    const Vec3 c{ -2.02f, 1.48f, 5.62f };
    const Color glow = { 1.0f, 0.58f, 0.20f, 1.0f };
    mb.AddEllipsoidColored(c, { 0.120f, 0.166f, 0.120f }, 10, 16, [&](const Vec3& p) {
        const float t = Clamp((p.y - (c.y - 0.166f)) / 0.332f, 0.0f, 1.0f);
        return MixColor(glow, Color{ 1.0f, 0.88f, 0.54f, 1.0f }, 0.16f + 0.42f * t);
    });
    mb.AddEllipsoid({ c.x, c.y - 0.065f, c.z }, { 0.030f, 0.092f, 0.030f }, 6, 10,
                    { 1.0f, 0.91f, 0.66f, 1.0f });
}

void AddPine(MeshBuilder& mb, const Vec3& base, float height, float widthMul, std::mt19937& rng) {
    const Color trunk = MixColor(Colors::kTrunk, Colors::kDockPost, RandFloat(rng, 0.0f, 0.5f));
    mb.AddCylinder(base, 0.17f * widthMul, 0.10f * widthMul, height * 0.34f, 6,
                   trunk, trunk, false, true);
    for (int layer = 0; layer < 4; ++layer) {
        const float t = (float)layer / 3.0f;
        const float baseY = height * (0.17f + 0.175f * (float)layer);
        const float radius = height * (0.29f - 0.062f * (float)layer) * widthMul;
        const float coneH = height * (0.37f - 0.040f * (float)layer);
        Color c = (layer % 2 == 0) ? Colors::kPineA : Colors::kPineB;
        c = ScaleColor(c, 0.92f + 0.10f * t + RandFloat(rng, -0.03f, 0.03f));
        mb.AddCylinder({ base.x, base.y + baseY, base.z }, radius, 0.0f, coneH, 7,
                       c, c, true, false);
    }
}

void AddLeafyTree(MeshBuilder& mb, const Vec3& base, float height, float widthMul,
                  std::mt19937& rng) {
    const Color trunk = MixColor(Colors::kTrunk, Colors::kDockPost, RandFloat(rng, 0.0f, 0.4f));
    mb.AddCylinder(base, 0.19f * widthMul, 0.11f * widthMul, height * 0.62f, 6,
                   trunk, trunk, false, true);
    const float canopyY = base.y + height * 0.74f;
    const float r = height * 0.27f * widthMul;
    mb.AddEllipsoid({ base.x, canopyY, base.z }, { r, r * 0.82f, r }, 6, 8, Colors::kLeafA);
    mb.AddEllipsoid({ base.x - r * 0.62f, canopyY - r * 0.22f, base.z + r * 0.18f },
                    { r * 0.68f, r * 0.58f, r * 0.68f }, 5, 8, Colors::kLeafB);
    mb.AddEllipsoid({ base.x + r * 0.58f, canopyY - r * 0.10f, base.z - r * 0.28f },
                    { r * 0.66f, r * 0.60f, r * 0.66f }, 5, 8, Colors::kLeafA);
    mb.AddEllipsoid({ base.x + r * 0.10f, canopyY + r * 0.48f, base.z + r * 0.22f },
                    { r * 0.58f, r * 0.52f, r * 0.58f }, 5, 8,
                    MixColor(Colors::kLeafA, Colors::kLeafB, 0.55f));
    mb.AddEllipsoid({ base.x - r * 0.12f, canopyY + r * 0.08f, base.z - r * 0.46f },
                    { r * 0.72f, r * 0.68f, r * 0.72f }, 5, 8,
                    MixColor(Colors::kLeafB, Colors::kGrassLight, 0.28f));
}

void BuildPlantsMesh(MeshBuilder& mb, float density) {
    std::mt19937 rng(20260424u);
    auto denseCount = [&](int base) {
        return (std::max)(4, (int)std::lround((float)base * density));
    };

    auto aroundPond = [&](float d) -> Vec3 {
        const float ang = RandFloat(rng, 0.0f, kTwoPi);
        return { World::kPondCenterX + std::cos(ang) * World::kPondRadiusX * d,
                 0.0f,
                 World::kPondCenterZ + std::sin(ang) * World::kPondRadiusZ * d };
    };
    auto onDockLane = [](float x, float z) -> bool {
        return std::fabs(x) < 4.2f && z > 2.0f && z < 25.0f;
    };
    auto inBounds = [](const Vec3& p) -> bool {
        return std::fabs(p.x) < 74.0f && p.z > -82.0f && p.z < 28.0f;
    };

    // Pines around the lake and on the far hills.
    for (int placed = 0; placed < denseCount(44);) {
        Vec3 p = aroundPond(RandFloat(rng, 1.18f, 2.72f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        if (p.z > 14.0f && std::fabs(p.x) < 8.0f) continue;
        const float y = game::TerrainHeight(p.x, p.z);
        if (y < World::kWaterLevel + 0.04f) continue;
        p.y = y - 0.06f;
        AddPine(mb, p, RandFloat(rng, 5.4f, 10.5f), RandFloat(rng, 0.85f, 1.15f), rng);
        ++placed;
    }

    // Broadleaf trees closer to the shore.
    for (int placed = 0; placed < denseCount(24);) {
        Vec3 p = aroundPond(RandFloat(rng, 1.18f, 2.25f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        if (p.z > 12.0f && std::fabs(p.x) < 7.5f) continue;
        const float y = game::TerrainHeight(p.x, p.z);
        if (y < World::kWaterLevel + 0.04f) continue;
        p.y = y - 0.05f;
        AddLeafyTree(mb, p, RandFloat(rng, 4.4f, 7.4f), RandFloat(rng, 0.9f, 1.2f), rng);
        ++placed;
    }

    // Bushes.
    for (int placed = 0; placed < denseCount(34);) {
        Vec3 p = aroundPond(RandFloat(rng, 1.06f, 1.55f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        const float y = game::TerrainHeight(p.x, p.z);
        if (y < World::kWaterLevel + 0.02f) continue;
        const int lobes = 2 + RandInt(rng, 0, 1);
        for (int i = 0; i < lobes; ++i) {
            const float ox = (i == 0) ? 0.0f : RandFloat(rng, -0.8f, 0.8f);
            const float oz = (i == 0) ? 0.0f : RandFloat(rng, -0.8f, 0.8f);
            const float rx = RandFloat(rng, 0.65f, 1.25f);
            const float ry = RandFloat(rng, 0.45f, 0.85f);
            const Color c = (i % 2 == 0) ? Colors::kBush : Colors::kLeafA;
            mb.AddEllipsoid({ p.x + ox, y + ry * 0.72f, p.z + oz },
                            { rx, ry, rx * RandFloat(rng, 0.85f, 1.15f) }, 5, 7, c);
        }
        ++placed;
    }

    // Rocks along the bank.
    for (int placed = 0; placed < denseCount(22);) {
        Vec3 p = aroundPond(RandFloat(rng, 1.02f, 1.48f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        const float y = game::TerrainHeight(p.x, p.z);
        if (y < World::kWaterLevel) continue;
        const float rx = RandFloat(rng, 0.45f, 1.25f);
        const float ry = RandFloat(rng, 0.28f, 0.68f);
        const float rz = RandFloat(rng, 0.5f, 1.25f);
        const Color c = ScaleColor(Colors::kRock, RandFloat(rng, 0.82f, 1.06f));
        mb.AddEllipsoid({ p.x, y + ry * 0.42f, p.z }, { rx, ry, rz }, 5, 7, c);
        ++placed;
    }

    // Cattail / reed clusters at the water's edge.
    for (int placed = 0; placed < denseCount(30);) {
        Vec3 p = aroundPond(RandFloat(rng, 0.93f, 1.035f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        if (p.z > 10.0f && std::fabs(p.x) < 5.0f) continue;
        const int stems = 4 + RandInt(rng, 0, density > 1.10f ? 4 : 3);
        for (int s = 0; s < stems; ++s) {
            const float ox = RandFloat(rng, -0.42f, 0.42f);
            const float oz = RandFloat(rng, -0.42f, 0.42f);
            const float h = RandFloat(rng, 1.15f, 2.05f);
            const Color stem = ScaleColor(Colors::kReed, RandFloat(rng, 0.82f, 1.08f));
            const Vec3 base{ p.x + ox, World::kWaterLevel - 0.28f, p.z + oz };
            mb.AddCylinder(base, 0.040f, 0.028f, h, 5, stem, stem, false, false);
            mb.AddCylinder({ base.x, base.y + h - 0.22f, base.z }, 0.070f, 0.060f, 0.34f,
                           5, Colors::kReedTip, Colors::kReedTip, true, true);
        }
        ++placed;
    }

    // Lily pads and a few blossoms on the calm water.
    for (int placed = 0; placed < denseCount(26);) {
        Vec3 p = aroundPond(RandFloat(rng, 0.32f, 0.82f));
        if (std::fabs(p.x) < 3.0f && p.z > 2.5f) {
            continue;
        }
        const float r = RandFloat(rng, 0.24f, 0.44f);
        const float y = World::kWaterLevel + 0.006f;
        mb.AddCylinder({ p.x, y, p.z }, r, r, 0.025f, 12, Colors::kLily, Colors::kLily,
                       true, true);
        if (RandFloat(rng, 0.0f, 1.0f) < 0.38f) {
            mb.AddEllipsoid({ p.x + r * 0.15f, y + 0.09f, p.z - r * 0.10f },
                            { 0.16f, 0.09f, 0.16f }, 4, 7, Colors::kLilyFlower);
            mb.AddEllipsoid({ p.x + r * 0.15f, y + 0.15f, p.z - r * 0.10f },
                            { 0.06f, 0.05f, 0.06f }, 3, 5, Colors::kFlashWarm);
        }
        ++placed;
    }

    // Sedge tufts soften the shoreline and catch the low sun.
    for (int placed = 0; placed < denseCount(82);) {
        Vec3 p = aroundPond(RandFloat(rng, 1.035f, 1.47f));
        if (!inBounds(p) || onDockLane(p.x, p.z)) continue;
        const float y = game::TerrainHeight(p.x, p.z);
        if (y < World::kWaterLevel + 0.02f) continue;
        const int bladeCount = density > 1.10f ? 6 : (density > 0.9f ? 5 : 4);
        for (int blade = 0; blade < bladeCount; ++blade) {
            const float ox = RandFloat(rng, -0.16f, 0.16f);
            const float oz = RandFloat(rng, -0.16f, 0.16f);
            const float bh = RandFloat(rng, 0.22f, 0.58f);
            const Color gc = ScaleColor((blade % 2 == 0) ? Colors::kGrassLight : Colors::kReed,
                                         RandFloat(rng, 0.80f, 1.08f));
            mb.AddCylinder({ p.x + ox, y - 0.02f, p.z + oz }, 0.035f, 0.0f, bh, 4, gc, gc, false, false);
        }
        ++placed;
    }
}

void BuildBackdropMesh(MeshBuilder& mb) {
    // Two atmospheric ridge lines frame the lake behind the far bank. Their
    // higher facets are snow-tinted and the sun disc is emissive in the pass.
    auto addRidge = [&](float z, float baseY, float peak, float phase, const Color& low, const Color& high) {
        constexpr int steps = 34;
        constexpr float x0 = -122.0f;
        constexpr float x1 = 122.0f;
        auto heightAt = [&](float x) {
            const float n = 0.50f + 0.28f * std::sin(x * 0.083f + phase)
                          + 0.15f * std::sin(x * 0.193f + phase * 2.1f)
                          + 0.07f * std::sin(x * 0.43f + phase * 0.7f);
            const float envelope = 0.55f + 0.45f * std::cos((x / 122.0f) * 1.50f);
            return baseY + peak * n * envelope;
        };
        for (int i = 0; i < steps; ++i) {
            const float xa = x0 + (x1 - x0) * (float)i / (float)steps;
            const float xb = x0 + (x1 - x0) * (float)(i + 1) / (float)steps;
            const float xm = (xa + xb) * 0.5f;
            const float ya = heightAt(xa), yb = heightAt(xb), ym = heightAt(xm);
            const Color c = MixColor(low, high, Clamp((ym - baseY) / (std::max)(1.0f, peak), 0.0f, 1.0f));
            mb.AddTriangle({ xa, baseY, z }, { xb, baseY, z }, { xm, ym, z }, c);
            mb.AddTriangle({ xa, baseY, z }, { xm, ym, z }, { xa, ya, z }, MixColor(c, low, 0.16f));
            mb.AddTriangle({ xm, ym, z }, { xb, baseY, z }, { xb, yb, z }, MixColor(c, high, 0.10f));
        }
    };
    addRidge(-178.0f, -1.0f, 48.0f, 1.1f, Colors::kMountainFar,
             MixColor(Colors::kMountainFar, Colors::kFog, 0.46f));
    addRidge(-144.0f, 0.2f, 29.0f, 3.7f, Colors::kMountainNear,
             MixColor(Colors::kMountainNear, Colors::kFog, 0.24f));
    // A large low sun and a softer warm halo behind the far ridge.
    mb.AddEllipsoid({ 39.0f, 31.0f, -190.0f }, { 8.2f, 8.2f, 0.45f }, 7, 18,
                    { Colors::kSunDisc.r, Colors::kSunDisc.g, Colors::kSunDisc.b, 0.18f });
    mb.AddEllipsoid({ 39.0f, 31.0f, -189.0f }, { 5.0f, 5.0f, 0.45f }, 8, 18, Colors::kSunDisc);
}

void BuildCloudsMesh(MeshBuilder& mb) {
    struct CloudSpec {
        float x, y, z, rx, ry, rz;
    };
    const CloudSpec clouds[] = {
        { -38.0f, 38.0f, -88.0f, 13.0f, 3.2f, 6.0f },
        {  24.0f, 45.0f, -96.0f, 16.0f, 3.8f, 7.0f },
        { -66.0f, 31.0f, -66.0f, 10.0f, 2.6f, 5.0f },
        {  62.0f, 35.0f, -72.0f, 12.0f, 3.0f, 6.0f },
        {  -6.0f, 52.0f, -108.0f, 18.0f, 3.6f, 7.0f },
        {  86.0f, 42.0f, -92.0f, 11.0f, 2.8f, 5.5f },
        { -96.0f, 44.0f, -92.0f, 14.0f, 3.0f, 6.0f }
    };
    for (const auto& c : clouds) {
        mb.AddEllipsoid({ c.x, c.y, c.z }, { c.rx, c.ry, c.rz }, 5, 8, Colors::kCloud);
        mb.AddEllipsoid({ c.x - c.rx * 0.55f, c.y - c.ry * 0.22f, c.z + 0.5f },
                        { c.rx * 0.62f, c.ry * 0.78f, c.rz * 0.80f }, 4, 7, Colors::kCloud);
        mb.AddEllipsoid({ c.x + c.rx * 0.50f, c.y - c.ry * 0.12f, c.z - 0.8f },
                        { c.rx * 0.66f, c.ry * 0.84f, c.rz * 0.86f }, 4, 7, Colors::kCloud);
        mb.AddEllipsoid({ c.x + c.rx * 0.08f, c.y + c.ry * 0.55f, c.z + 0.3f },
                        { c.rx * 0.46f, c.ry * 0.72f, c.rz * 0.62f }, 4, 7, Colors::kCloud);
        mb.AddEllipsoid({ c.x + c.rx * 0.82f, c.y - c.ry * 0.30f, c.z + 0.2f },
                        { c.rx * 0.44f, c.ry * 0.62f, c.rz * 0.68f }, 4, 7,
                        MixColor(Colors::kCloud, Colors::kSunLight, 0.22f));
        mb.AddEllipsoid({ c.x - c.rx * 0.92f, c.y - c.ry * 0.38f, c.z - 0.4f },
                        { c.rx * 0.36f, c.ry * 0.54f, c.rz * 0.62f }, 4, 7,
                        MixColor(Colors::kCloud, Colors::kSunLight, 0.16f));
    }
}

// ------------------------------------------------------------
// Ducks
// ------------------------------------------------------------
void AddWingPanel(MeshBuilder& mb, float x0, float x1,
                  float zLead0, float zLead1, float zTrail0, float zTrail1,
                  float yTop0, float yTop1, float yBot0, float yBot1, const Color& c) {
    const Vec3 aT{ x0, yTop0, zLead0 };
    const Vec3 bT{ x1, yTop1, zLead1 };
    const Vec3 cT{ x1, yTop1, zTrail1 };
    const Vec3 dT{ x0, yTop0, zTrail0 };
    const Vec3 aB{ x0, yBot0, zLead0 };
    const Vec3 bB{ x1, yBot1, zLead1 };
    const Vec3 cB{ x1, yBot1, zTrail1 };
    const Vec3 dB{ x0, yBot0, zTrail0 };
    mb.AddQuad(aT, bT, cT, dT, c); // top
    mb.AddQuad(dB, cB, bB, aB, c); // bottom
    mb.AddQuad(aB, bB, bT, aT, c); // leading edge
    mb.AddQuad(cB, dB, dT, cT, c); // trailing edge
    mb.AddQuad(bB, cB, cT, bT, c); // tip
    mb.AddQuad(aB, aT, dT, dB, c); // root
}

void BuildDuckBodyMesh(MeshBuilder& mb, const game::DuckType& s) {
    const Color eye{ 0.018f, 0.020f, 0.023f, 1.0f };
    const Color glint{ 1.00f, 0.88f, 0.60f, 1.0f };
    const Color flank = MixColor(s.body, s.featherHighlight, 0.34f);
    const Color belly = MixColor(s.body, s.breast, 0.56f);
    // Layered body: warm breast, pale flank and darker mantle read as painted
    // plumage instead of a single flat ellipsoid.
    mb.AddEllipsoidColored({ 0.0f, 0.0f, 0.0f }, { 0.39f, 0.30f, 0.70f }, 10, 16,
        [&](const Vec3& p) -> Color {
            if (p.z > 0.16f && p.y < 0.20f) return s.breast;
            if (p.y < -0.07f) return belly;
            if (p.z < -0.16f) return MixColor(s.body, s.tail, 0.38f);
            if (p.z > -0.10f && p.z < 0.22f && std::fabs(p.x) > 0.20f) return flank;
            return s.body;
        });
    // Folded wings along both flanks with a bright speculum bar.
    for (int side = -1; side <= 1; side += 2) {
        const float sx = (float)side;
        mb.AddEllipsoid({ sx * 0.30f, 0.075f, -0.055f }, { 0.115f, 0.185f, 0.49f }, 7, 12,
                        MixColor(s.wing, s.body, 0.16f));
        mb.AddEllipsoid({ sx * 0.368f, 0.010f, -0.245f }, { 0.050f, 0.090f, 0.190f }, 6, 10,
                        s.wingPatch);
        mb.AddEllipsoid({ sx * 0.355f, 0.066f, -0.345f }, { 0.040f, 0.050f, 0.155f }, 5, 8,
                        s.featherHighlight);
    }
    // Three overlapping tail fans, including the mallard's curled drake feather.
    mb.AddEllipsoid({ 0.0f, 0.075f, -0.60f }, { 0.235f, 0.105f, 0.36f }, 6, 10, s.tail);
    mb.AddEllipsoid({ -0.085f, 0.12f, -0.78f }, { 0.145f, 0.060f, 0.27f }, 5, 8,
                    MixColor(s.tail, s.featherHighlight, 0.18f));
    mb.AddEllipsoid({ 0.085f, 0.12f, -0.78f }, { 0.145f, 0.060f, 0.27f }, 5, 8,
                    MixColor(s.tail, s.featherHighlight, 0.18f));
    mb.AddEllipsoid({ 0.0f, 0.215f, -0.83f }, { 0.075f, 0.105f, 0.13f }, 5, 8, s.tail);
    // S-neck, crisp collar ring and slightly larger head.
    mb.AddEllipsoid({ 0.0f, 0.145f, 0.53f }, { 0.185f, 0.275f, 0.195f }, 8, 12, s.head);
    mb.AddEllipsoid({ 0.0f, 0.255f, 0.615f }, { 0.195f, 0.050f, 0.190f }, 5, 12,
                    s.featherHighlight);
    mb.AddEllipsoid({ 0.0f, 0.345f, 0.80f }, { 0.232f, 0.218f, 0.232f }, 10, 14, s.head);
    // Cheek shading, upper/lower bill and subtle warm eye glints.
    mb.AddEllipsoid({ 0.0f, 0.390f, 0.915f }, { 0.155f, 0.115f, 0.115f }, 6, 10,
                    MixColor(s.head, s.featherHighlight, 0.12f));
    mb.AddEllipsoid({ 0.0f, 0.305f, 1.025f }, { 0.112f, 0.046f, 0.220f }, 6, 10, s.beak);
    mb.AddEllipsoid({ 0.0f, 0.265f, 1.015f }, { 0.090f, 0.025f, 0.195f }, 5, 8,
                    MixColor(s.beak, s.head, 0.28f));
    for (int side = -1; side <= 1; side += 2) {
        const float sx = (float)side;
        mb.AddEllipsoid({ sx * 0.176f, 0.382f, 0.935f }, { 0.039f, 0.039f, 0.039f }, 5, 8, eye);
        mb.AddEllipsoid({ sx * 0.203f, 0.394f, 0.948f }, { 0.012f, 0.012f, 0.012f }, 4, 6, glint);
    }
}

void BuildDuckWingMesh(MeshBuilder& mb, const game::DuckType& s) {
    const Color covert = MixColor(s.wing, s.featherHighlight, 0.15f);
    const Color darkTip = MixColor(s.tail, s.wing, 0.24f);
    // Broad inner wing with a raised leading edge.
    AddWingPanel(mb, 0.00f, 0.35f,  0.33f,  0.39f, -0.34f, -0.47f,
                 0.042f, 0.064f, -0.018f, -0.006f, s.wing);
    AddWingPanel(mb, 0.35f, 0.68f,  0.39f,  0.36f, -0.47f, -0.54f,
                 0.064f, 0.050f, -0.006f, -0.014f, covert);
    // Bright speculum and dark trailing bar, visible at a distance by design.
    AddWingPanel(mb, 0.25f, 0.63f,  0.14f,  0.07f, -0.20f, -0.23f,
                 0.077f, 0.066f, 0.061f, 0.050f, s.wingPatch);
    AddWingPanel(mb, 0.57f, 0.83f,  0.35f,  0.22f, -0.54f, -0.55f,
                 0.050f, 0.038f, -0.014f, -0.018f, darkTip);
    // Five splayed primary feathers form the fingered wingtip.
    for (int f = 0; f < 5; ++f) {
        const float t = (float)f / 4.0f;
        const float x0 = 0.80f + 0.035f * (float)f;
        const float x1 = 1.10f + 0.075f * (float)f;
        const float zLead0 = 0.23f - 0.045f * (float)f;
        const float zLead1 = 0.13f - 0.080f * (float)f;
        const float zTrail0 = -0.52f + 0.045f * (float)f;
        const float zTrail1 = -0.42f + 0.072f * (float)f;
        const Color feather = MixColor(darkTip, s.featherHighlight, 0.08f + 0.11f * (float)f);
        AddWingPanel(mb, x0, x1, zLead0, zLead1, zTrail0, zTrail1,
                     0.035f - 0.003f * (float)f, 0.026f - 0.003f * (float)f,
                     -0.017f, -0.013f - 0.001f * (float)f,
                     MixColor(feather, s.tail, 0.10f * (1.0f - t)));
    }
    // Shoulder cap blends the moving wing into the body silhouette.
    mb.AddEllipsoid({ 0.05f, 0.025f, 0.015f }, { 0.22f, 0.060f, 0.26f }, 5, 10, covert);
}

// ------------------------------------------------------------
// First-person shotgun, particles, feather and ripple meshes
// ------------------------------------------------------------
void BuildGunMesh(MeshBuilder& mb) {
    const Color wood = Colors::kGunWood;
    const Color woodDark = Colors::kGunWoodDark;
    const Color metal = Colors::kGunMetal;
    const Color metalDark = Colors::kGunMetalDark;
    const Color gold = Colors::kGunGold;

    // Stock and butt pad.
    mb.AddBoxBounds(-0.080f, -0.100f, -0.22f, 0.080f, 0.065f, -0.165f, woodDark);
    mb.AddBoxBounds(-0.075f, -0.092f, -0.165f, 0.075f, 0.058f, 0.23f, wood);
    mb.AddBoxBounds(-0.062f, -0.105f, -0.10f, 0.062f, -0.085f, 0.18f, woodDark);

    // Receiver and top rib.
    mb.AddBoxBounds(-0.060f, -0.045f, 0.20f, 0.060f, 0.085f, 0.50f, metal);
    mb.AddBoxBounds(-0.024f, 0.085f, 0.22f, 0.024f, 0.100f, 0.47f, metalDark);
    mb.AddBoxBounds(-0.063f, 0.036f, 0.435f, 0.063f, 0.058f, 0.470f, gold);
    mb.AddBoxBounds(-0.062f, 0.000f, 0.275f, -0.060f, 0.040f, 0.410f, gold);
    mb.AddBoxBounds( 0.060f, 0.000f, 0.275f,  0.062f, 0.040f, 0.410f, gold);
    mb.AddBoxBounds(-0.036f, -0.066f, 0.255f, 0.036f, -0.045f, 0.420f, metalDark);

    // Wooden fore-end / pump.
    mb.AddBoxBounds(-0.075f, -0.075f, 0.56f, 0.075f, 0.010f, 0.83f, wood);
    for (int i = 0; i < 4; ++i) {
        const float z = 0.59f + (float)i * 0.06f;
        mb.AddBoxBounds(-0.078f, -0.078f, z, 0.078f, -0.058f, z + 0.022f, woodDark);
    }

    // Twin barrels and muzzle rings.
    for (int side = -1; side <= 1; side += 2) {
        const float bx = (float)side * 0.031f;
        mb.AddTubeZ(bx, 0.055f, 0.47f, 0.93f, 0.031f, 0.031f, 8, metal, metalDark, false);
        mb.AddTubeZ(bx, 0.055f, 0.895f, 0.96f, 0.038f, 0.038f, 8, metalDark, metalDark, true);
        mb.AddTubeZ(bx, 0.055f, 0.875f, 0.895f, 0.040f, 0.040f, 8, gold, gold, false);
    }

    // Ventilated top rib.
    for (int i = 0; i < 7; ++i) {
        const float z = 0.535f + (float)i * 0.048f;
        mb.AddBoxBounds(-0.020f, 0.087f, z, 0.020f, 0.099f, z + 0.030f,
                        (i % 2 == 0) ? metalDark : metal);
    }
    // Scrollwork plates and selector details on both receiver flanks.
    for (int side = -1; side <= 1; side += 2) {
        const float x0 = (side < 0) ? -0.064f : 0.060f;
        const float x1 = x0 + 0.004f;
        mb.AddBoxBounds(x0, 0.005f, 0.285f, x1, 0.075f, 0.435f, gold);
        mb.AddBoxBounds(x0, 0.022f, 0.305f, x1 + (float)side * 0.002f, 0.060f, 0.415f, woodDark);
        for (int i = 0; i < 4; ++i) {
            const float z = 0.320f + (float)i * 0.026f;
            mb.AddBoxBounds(x0, 0.029f, z, x1 + (float)side * 0.003f, 0.054f, z + 0.012f, gold);
        }
    }
    // Grip checkering, fore-end groove and polished butt pad.
    for (int i = 0; i < 8; ++i) {
        const float z = -0.145f + (float)i * 0.042f;
        mb.AddBoxBounds(-0.078f, 0.059f, z, 0.078f, 0.064f, z + 0.020f, woodDark);
        mb.AddBoxBounds(0.068f, -0.094f, -0.075f + (float)i * 0.031f,
                        0.077f, -0.058f, -0.060f + (float)i * 0.031f, woodDark);
        mb.AddBoxBounds(-0.077f, -0.094f, -0.075f + (float)i * 0.031f,
                        -0.068f, -0.058f, -0.060f + (float)i * 0.031f, woodDark);
    }
    mb.AddBoxBounds(-0.082f, -0.104f, -0.240f, 0.082f, 0.070f, -0.220f, metalDark);
    // Front bead sight.
    mb.AddBoxBounds(-0.010f, 0.088f, 0.875f, 0.010f, 0.104f, 0.900f, gold);
    mb.AddEllipsoid({ 0.0f, 0.111f, 0.888f }, { 0.018f, 0.018f, 0.018f }, 5, 8, gold);
    mb.AddBoxBounds(-0.050f, 0.085f, 0.500f, 0.050f, 0.100f, 0.540f, metalDark);
}

void BuildFeatherMesh(MeshBuilder& mb) {
    const Color white = Colors::kWhite;
    const Vec3 center{ 0.0f, 0.0f, 0.0f };
    const Vec3 pts[6] = {
        {  0.00f,  0.62f, 0.0f },
        {  0.26f,  0.17f, 0.0f },
        {  0.18f, -0.28f, 0.0f },
        {  0.00f, -0.64f, 0.0f },
        { -0.18f, -0.28f, 0.0f },
        { -0.26f,  0.17f, 0.0f }
    };
    for (int i = 0; i < 6; ++i) {
        mb.AddTriangle(center, pts[(i + 1) % 6], pts[i], white);
    }
    // Thin quill down the middle.
    mb.AddBoxBounds(-0.028f, -0.58f, -0.012f, 0.028f, 0.58f, 0.012f, white);
}

void BuildParticleMesh(MeshBuilder& mb) {
    mb.AddEllipsoid({ 0.0f, 0.0f, 0.0f }, { 0.42f, 0.56f, 0.42f }, 3, 5, Colors::kWhite);
}

void BuildRippleMesh(MeshBuilder& mb) {
    constexpr int segs = 40;
    const Color white = Colors::kWhite;
    for (int i = 0; i < segs; ++i) {
        const float a0 = kTwoPi * (float)i / (float)segs;
        const float a1 = kTwoPi * (float)(i + 1) / (float)segs;
        const Vec3 in0{ std::cos(a0) * 0.86f, 0.0f, std::sin(a0) * 0.86f };
        const Vec3 in1{ std::cos(a1) * 0.86f, 0.0f, std::sin(a1) * 0.86f };
        const Vec3 out0{ std::cos(a0), 0.0f, std::sin(a0) };
        const Vec3 out1{ std::cos(a1), 0.0f, std::sin(a1) };
        mb.AddQuad(in0, in1, out1, out0, white);
    }
}

struct RippleSite {
    float x, z;
};
constexpr RippleSite kRippleSites[] = {
    {  -7.5f,  -8.5f },
    {   6.5f, -15.0f },
    { -15.0f, -19.0f },
    {  12.0f,  -5.5f },
    {   2.5f, -24.0f }
};

} // namespace

// ------------------------------------------------------------
// World queries shared with the simulation
// ------------------------------------------------------------
namespace game {

bool IsOverWater(float x, float z) {
    return PondDistance(x, z) < 1.0f;
}

float TerrainHeight(float x, float z) {
    const float d = PondDistance(x, z);
    if (d < 1.0f) {
        // Pond bed: smooth bowl safely below the water plane.
        const float k = 1.0f - Clamp(d, 0.0f, 1.0f);
        return World::kWaterLevel - 0.055f - 0.35f * k - 0.58f * k * k;
    }
    const float rise = SmoothStep(0.0f, 1.0f, Clamp((d - 1.0f) / 0.70f, 0.0f, 1.0f));
    float h = World::kWaterLevel + 0.025f + rise * 0.30f;
    const float farRise = SmoothStep(1.40f, 3.00f, d);
    if (farRise > 0.0f) {
        const float waves = 0.60f + 0.25f * std::sin(x * 0.09f + 0.7f)
                                 + 0.15f * std::sin(z * 0.11f - 0.4f);
        h += farRise * 4.5f * waves;
    }
    h += 0.08f * std::sin(x * 0.16f) * std::cos(z * 0.13f) * SmoothStep(1.0f, 1.4f, d);
    return h;
}

} // namespace game

// ------------------------------------------------------------
// Scene mesh creation
// ------------------------------------------------------------
void HuntersAndDucks::BuildSceneMeshes(Renderer& renderer) {
    if (m_sceneBuilt) return;

    // Static architecture and landscape stay procedural: one immutable GPU
    // mesh per layer means the whole lakeshore costs just a few draw calls.
    MeshBuilder terrain;  BuildTerrainMesh(terrain);  m_terrainMesh = terrain.Commit(renderer);
    MeshBuilder water;    BuildWaterMesh(water);      m_waterMesh = water.Commit(renderer);
    MeshBuilder dock;     BuildDockMesh(dock);        m_dockMesh = dock.Commit(renderer);
    // Three flora builds let the live WORLD DETAIL option change density
    // without rebuilding GPU buffers. Ultra also thickens reeds and sedges.
    MeshBuilder plantsLight; BuildPlantsMesh(plantsLight, 0.72f);
    m_plantsMeshLight = plantsLight.Commit(renderer);
    MeshBuilder plants;      BuildPlantsMesh(plants, 1.00f);
    m_plantsMesh = plants.Commit(renderer);
    MeshBuilder plantsUltra; BuildPlantsMesh(plantsUltra, 1.28f);
    m_plantsMeshUltra = plantsUltra.Commit(renderer);
    MeshBuilder lantern;  BuildLanternMesh(lantern);  m_lanternMesh = lantern.Commit(renderer);
    MeshBuilder lanternGlass; BuildLanternGlassMesh(lanternGlass);
    m_lanternGlassMesh = lanternGlass.Commit(renderer);
    MeshBuilder clouds;   BuildCloudsMesh(clouds);    m_cloudsMesh = clouds.Commit(renderer);
    MeshBuilder backdrop; BuildBackdropMesh(backdrop); m_backdropMesh = backdrop.Commit(renderer);
    MeshBuilder ripple;   BuildRippleMesh(ripple);    m_rippleMesh = ripple.Commit(renderer);
    MeshBuilder feather;  BuildFeatherMesh(feather);  m_featherMesh = feather.Commit(renderer);
    MeshBuilder particle; BuildParticleMesh(particle); m_particleMesh = particle.Commit(renderer);

    // Authored hero models are streamed from assets/models/*.lmesh. If a file
    // is absent or invalid, the identical in-code builder keeps the game fully
    // playable and the menu reports the fallback.
    m_modelsLoaded = 0;
    m_gunMesh = game::assets::CreateMeshFromFile(renderer, "assets/models/shotgun.lmesh");
    if (m_gunMesh != Renderer::InvalidMesh) {
        ++m_modelsLoaded;
    } else {
        MeshBuilder gun; BuildGunMesh(gun); m_gunMesh = gun.Commit(renderer);
    }

    static constexpr const char* kBodyFiles[game::kDuckTypeCount] = {
        "assets/models/mallard_body.lmesh", "assets/models/teal_body.lmesh",
        "assets/models/golden_body.lmesh"
    };
    static constexpr const char* kWingFiles[game::kDuckTypeCount] = {
        "assets/models/mallard_wing.lmesh", "assets/models/teal_wing.lmesh",
        "assets/models/golden_wing.lmesh"
    };
    for (int i = 0; i < game::kDuckTypeCount; ++i) {
        m_duckBodyMesh[i] = game::assets::CreateMeshFromFile(renderer, kBodyFiles[i]);
        if (m_duckBodyMesh[i] != Renderer::InvalidMesh) {
            ++m_modelsLoaded;
        } else {
            MeshBuilder body; BuildDuckBodyMesh(body, game::kDuckTypes[i]);
            m_duckBodyMesh[i] = body.Commit(renderer);
        }
        m_duckWingMesh[i] = game::assets::CreateMeshFromFile(renderer, kWingFiles[i]);
        if (m_duckWingMesh[i] != Renderer::InvalidMesh) {
            ++m_modelsLoaded;
        } else {
            MeshBuilder wing; BuildDuckWingMesh(wing, game::kDuckTypes[i]);
            m_duckWingMesh[i] = wing.Commit(renderer);
        }
    }
    m_sceneBuilt = true;
}

// ------------------------------------------------------------
// Camera helpers
// ------------------------------------------------------------
lightfeather::Vec3 HuntersAndDucks::AimDirection() const {
    const lightfeather::Mat4 rot = lightfeather::RotationY(m_yaw) *
                            lightfeather::RotationX(m_pitch + m_recoil);
    return lightfeather::Normalize(lightfeather::TransformDir(rot, lightfeather::Vec3{ 0.0f, 0.0f, 1.0f }));
}

lightfeather::Mat4 HuntersAndDucks::CameraWorldMatrix() const {
    return lightfeather::Translation(game::World::kCameraPos) *
           lightfeather::RotationY(m_yaw) *
           lightfeather::RotationX(m_pitch + m_recoil);
}

lightfeather::Mat4 HuntersAndDucks::GunLocalMatrix() const {
    const float kick = m_gunRecoil;
    const float bobX = std::sin(m_sceneTime * 1.30f) * 0.006f;
    const float bobY = std::cos(m_sceneTime * 1.70f) * 0.005f;
    // Reload dips and rolls the gun toward the hunter, then pumps the fore-end.
    float reloadDip = 0.0f;
    if (m_reloading) {
        const float p = Clamp(1.0f - m_reloadTimer / game::Rules::kShellReloadTime, 0.0f, 1.0f);
        reloadDip = std::sin(p * kPi);
        reloadDip *= reloadDip;
    }
    const float pumpP = (m_pumpTimer > 0.0f)
        ? std::sin((1.0f - m_pumpTimer / 0.27f) * kPi) : 0.0f;
    const lightfeather::Vec3 pos{ 0.30f + bobX + 0.060f * reloadDip,
                           -0.27f + bobY + 0.020f * kick - 0.155f * reloadDip,
                           0.52f - game::Rules::kRecoilGunKick * kick - 0.060f * pumpP};
    return lightfeather::Translation(pos) *
           lightfeather::RotationY(-0.045f + 0.20f * reloadDip) *
           lightfeather::RotationX(0.020f + game::Rules::kRecoilGunKick * kick
                                   - 0.09f * pumpP - 0.32f * reloadDip) *
           lightfeather::RotationZ(-0.030f + game::Rules::kRecoilGunTilt * kick
                                   + 0.42f * reloadDip);
}

lightfeather::Mat4 HuntersAndDucks::GunWorldMatrix() const {
    return CameraWorldMatrix() * GunLocalMatrix();
}

// ------------------------------------------------------------
// 3D render pass
// ------------------------------------------------------------
void HuntersAndDucks::SceneCamera(Vec3& eye, Vec3& forward) const {
    namespace w = game::World;
    const bool firstPerson = (m_screen == Screen::Playing ||
                              m_screen == Screen::Paused ||
                              m_screen == Screen::GameOver ||
                              m_screen == Screen::Victory);
    if (firstPerson) {
        eye = w::kCameraPos;
        forward = AimDirection();
    } else {
        // Slow cinematic drift over the dock for splash, menu and options.
        const float t = m_sceneTime;
        eye = { std::sin(t * w::kCinematicOrbitSpeed) * w::kCinematicOrbitX,
                w::kCinematicY,
                w::kCinematicZ + std::cos(t * w::kCinematicOrbitSpeed * 0.7f) * 0.7f };
        const float yaw = w::kBaseYaw +
                          std::sin(t * w::kCinematicYawSpeed) * w::kCinematicYawSway;
        const float pitch = 0.012f + 0.010f * std::sin(t * 0.06f);
        forward = Normalize(TransformDir(RotationY(yaw) * RotationX(pitch),
                                         Vec3{ 0.0f, 0.0f, 1.0f }));
    }
}

void HuntersAndDucks::RenderScene3D(Renderer& renderer) {
    if (!renderer.IsReady() || !m_sceneBuilt) {
        return;
    }
    using namespace lightfeather;
    namespace w = game::World;

    const bool firstPerson = (m_screen == Screen::Playing ||
                              m_screen == Screen::Paused ||
                              m_screen == Screen::GameOver ||
                              m_screen == Screen::Victory);

    Vec3 eye;
    Vec3 forward;
    SceneCamera(eye, forward);

    const float aspect = (m_height > 0) ? (float)m_width / (float)m_height : 1.0f;
    Render3DParams params;
    params.view = LookAtLH(eye, eye + forward, Vec3{ 0.0f, 1.0f, 0.0f });
    const float fovRadians = m_fieldOfView * (kPi / 180.0f);
    params.projection = PerspectiveFovLH(fovRadians, aspect,
                                         game::Rules::kNearPlane, game::Rules::kFarPlane);
    params.nearPlane = game::Rules::kNearPlane;
    params.farPlane = game::Rules::kFarPlane;
    params.cameraPos = eye;
    params.lightDir = w::kLightDir;
    params.lightColor = game::Colors::kSunLight;
    params.ambientColor = game::Colors::kAmbient;
    params.fogColor = game::Colors::kFog;
    params.fogStart = w::kFogStart;
    params.fogEnd = w::kFogEnd;
    params.fogAmount = w::kFogAmount;
    // Warm golden-hour environment used by reflective materials.
    params.reflectionSkyColor = Color{ 0.86f, 0.69f, 0.47f, 1.0f };
    params.reflectionGroundColor = Color{ 0.10f, 0.24f, 0.25f, 1.0f };
    // Warm practical light from the dock lantern. It complements the low sun
    // and gives close timber, reeds and water a soft amber kick.
    params.pointLightCount = 1;
    params.pointLights[0].position = Vec3{ -2.02f, 1.52f, 5.62f };
    params.pointLights[0].color = Color{ 1.00f, 0.58f, 0.25f, 1.0f };
    params.pointLights[0].intensity = 1.15f;
    params.pointLights[0].range = 10.0f;
    m_lastViewProj = params.projection * params.view;

    // Directional shadow pass: render casters into a depth map from the sun.
    const Vec3 shadowFocus = firstPerson ? Vec3{ eye.x * 0.25f, 0.0f, eye.z - 18.0f }
                                         : Vec3{ 0.0f, 0.5f, -14.0f };
    const Vec3 lightDirN = Normalize(w::kLightDir);
    const Mat4 lightView = LookAtLH(shadowFocus + lightDirN * w::kShadowDistance, shadowFocus, Vec3{ 0.0f, 1.0f, 0.0f });
    const Mat4 lightProj = OrthographicOffCenterLH(-w::kShadowExtentX, w::kShadowExtentX,
                                                   -w::kShadowExtentZ, w::kShadowExtentZ,
                                                   w::kShadowNear, w::kShadowFar);
    const Mat4 lightVP = lightProj * lightView;

    // Cache duck transforms once per frame (used by shadow pass and main pass).
    struct DuckDraw {
        int type = 0;
        Mat4 body;
        Mat4 wingRight;
        Mat4 wingLeft;
    };
    DuckDraw duckDraws[game::Rules::kMaxDucks];
    int duckDrawCount = 0;
    for (const auto& d : m_ducks) {
        if (!d.active) continue;
        DuckDraw& dd = duckDraws[duckDrawCount++];
        dd.type = (d.type >= 0 && d.type < game::kDuckTypeCount) ? d.type : 0;
        const Mat4 scaleM = Scaling(d.scale, d.scale, d.scale);
        if (!d.hit) {
            Vec3 baseDir = d.end - d.spawn;
            const float baseLen = Length(baseDir);
            Vec3 fwd = baseLen > 0.001f ? baseDir * (1.0f / baseLen) : Vec3{ 0.0f, 0.0f, -1.0f };
            fwd.y += std::cos(d.t * kPi) * d.arc * kPi / (std::max)(baseLen, 1.0f);
            fwd = Normalize(fwd);
            dd.body = Translation(d.pos) * BasisFromForward(fwd, Vec3{ 0.0f, 1.0f, 0.0f }) *
                      RotationX(d.pitch * 0.55f) * RotationZ(d.bank) * scaleM;
        } else {
            dd.body = Translation(d.pos) * RotationY(d.bankPhase + d.phase) * RotationX(d.spinAngle) * RotationZ(d.spinAngle * 0.6f) * scaleM;
        }
        const float hingeX = game::Rules::kDuckWingHingeX;
        const float hingeY = game::Rules::kDuckWingHingeY;
        const float hingeZ = game::Rules::kDuckWingHingeZ;
        const float sweep = 0.045f + d.glide * 0.11f;
        const float wingRoll = -0.045f * d.glide;
        dd.wingRight = Translation(Vec3{ hingeX, hingeY, hingeZ }) *
                       RotationX(wingRoll) * RotationY(sweep) * RotationZ(d.wingAngle);
        dd.wingLeft = Translation(Vec3{ -hingeX, hingeY, hingeZ }) *
                      RotationX(wingRoll) * RotationY(-sweep) * RotationZ(-d.wingAngle) *
                      Scaling(-1.0f, 1.0f, 1.0f);
    }

    // Reflection quality drives geometry-backed environment reflections in the
    // renderer: glossy water, damp dock timber, polished metal and feather sheen.
    int reflectionLevel = 0;
    switch (m_reflectionQuality) {
    case ReflectionQuality::Off:    reflectionLevel = 0; break;
    case ReflectionQuality::Low:    reflectionLevel = 1; break;
    case ReflectionQuality::Medium: reflectionLevel = 2; break;
    case ReflectionQuality::High:   reflectionLevel = 3; break;
    }
    const float waterReflectivity = reflectionLevel == 0 ? 0.0f
        : (reflectionLevel == 1 ? 0.22f : (reflectionLevel == 2 ? 0.42f : 0.62f));
    const float waterRoughness = reflectionLevel == 0 ? 1.0f
        : (reflectionLevel == 1 ? 0.34f : (reflectionLevel == 2 ? 0.22f : 0.13f));
    const float dockReflectivity = reflectionLevel == 0 ? 0.0f
        : (reflectionLevel == 1 ? 0.028f : (reflectionLevel == 2 ? 0.062f : 0.105f));
    const float dockRoughness = reflectionLevel == 0 ? 1.0f
        : (reflectionLevel == 1 ? 0.66f : (reflectionLevel == 2 ? 0.50f : 0.40f));
    const float gunReflectivity = reflectionLevel == 0 ? 0.0f
        : (reflectionLevel == 1 ? 0.075f : (reflectionLevel == 2 ? 0.150f : 0.250f));
    const float gunRoughness = reflectionLevel == 0 ? 1.0f
        : (reflectionLevel == 1 ? 0.36f : (reflectionLevel == 2 ? 0.24f : 0.17f));
    const float featherReflectivity = reflectionLevel == 0 ? 0.0f
        : (reflectionLevel == 1 ? 0.025f : (reflectionLevel == 2 ? 0.060f : 0.100f));
    const float featherRoughness = reflectionLevel == 0 ? 1.0f
        : (reflectionLevel == 1 ? 0.48f : (reflectionLevel == 2 ? 0.38f : 0.30f));

    // Batch ducks by species and part (body / right wing / left wing) so each
    // group renders with one instanced draw call instead of one per duck.
    auto drawDucksInstanced = [&]() {
        static const Color kWhite{ 1.0f, 1.0f, 1.0f, 1.0f };
        for (int part = 0; part < 3; ++part) {
            for (int t = 0; t < game::kDuckTypeCount; ++t) {
                m_instWorlds.clear();
                m_instTints.clear();
                for (int i = 0; i < duckDrawCount; ++i) {
                    const DuckDraw& dd = duckDraws[i];
                    if (dd.type != t) continue;
                    const Mat4 world = (part == 0) ? dd.body
                        : (part == 1) ? dd.body * dd.wingRight
                                      : dd.body * dd.wingLeft;
                    m_instWorlds.push_back(world);
                    m_instTints.push_back(kWhite);
                }
                if (m_instWorlds.empty()) continue;
                const Renderer::MeshId mesh = (part == 0) ? m_duckBodyMesh[t] : m_duckWingMesh[t];
                renderer.DrawMeshInstanced(mesh, m_instWorlds.data(), m_instTints.data(),
                                           (int)m_instWorlds.size(),
                                           MaterialParams{ 0.24f, 38.0f, 0.025f, 0.0f,
                                                           featherReflectivity, featherRoughness });
            }
        }
    };

    const Mat4 gunWorld = firstPerson ? GunWorldMatrix() : Mat4{};
    const Renderer::MeshId activePlants = (m_effectsQuality == EffectsQuality::Performance)
        ? m_plantsMeshLight
        : (m_effectsQuality == EffectsQuality::Balanced) ? m_plantsMesh
        : (m_effectsQuality == EffectsQuality::High) ? m_plantsMesh
        : m_plantsMeshUltra;
    // Shadow quality is independent of world detail. The renderer rebuilds its
    // shadow target only when this resolution integer changes.
    const int shadowResolution = ShadowResolution();
    if (shadowResolution > 0 && renderer.BeginShadowPass(lightVP, shadowResolution)) {
        renderer.DrawMesh(m_terrainMesh, Mat4{});
        renderer.DrawMesh(m_dockMesh, Mat4{});
        renderer.DrawMesh(activePlants, Mat4{});
        drawDucksInstanced();
        // The view-attached shotgun receives almost no visible world shadow;
        // skipping it saves a full shadow draw every frame.
        renderer.EndShadowPass();
        params.shadowsEnabled = true;
        params.lightViewProj = lightVP;
        params.shadowMapSize = static_cast<float>(shadowResolution);
        params.shadowStrength = 0.56f;
        params.shadowBias = 0.0009f;
        params.shadowNormalBias = 0.010f;
    }

    renderer.Begin3D(params);

    // Distant sun, mountains, then the playable lakeshore.
    renderer.DrawMesh(m_backdropMesh, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.0f, 1.0f, 0.56f, 0.0f, 0.0f, 0.90f });
    renderer.DrawMesh(m_terrainMesh, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.025f, 12.0f, 0.0f, 0.0f, 0.0f, 0.86f });
    renderer.DrawMesh(m_waterMesh, Mat4{}, Color{ 1.0f, 1.0f, 1.0f, 0.94f },
                      MaterialParams{ 0.80f, 168.0f, 0.0f, 0.0f,
                                      waterReflectivity, waterRoughness });
    renderer.DrawMesh(m_dockMesh, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.11f, 24.0f, 0.0f, 0.0f,
                                      dockReflectivity, dockRoughness });
    renderer.DrawMesh(activePlants, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.04f, 16.0f, 0.0f, 0.0f, 0.02f, 0.72f });
    renderer.DrawMesh(m_lanternMesh, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.44f, 42.0f, 0.0f, 0.0f, 0.08f, 0.28f });
    renderer.DrawMesh(m_lanternGlassMesh, Mat4{}, Color{ 1, 1, 1, 1 },
                      MaterialParams{ 0.30f, 30.0f, 0.70f, 0.0f, 0.04f, 0.34f });
    renderer.DrawMesh(m_cloudsMesh,
                      Translation(Vec3{ std::sin(m_sceneTime * 0.02f) * 2.5f, 0.0f, 0.0f }),
                      Color{ 1, 1, 1, 1 }, MaterialParams{ 0.0f, 1.0f, 0.35f, 0.0f, 0.0f, 0.90f });

    // Expanding rings on the pond.
    for (int i = 0; i < (int)(sizeof(kRippleSites) / sizeof(kRippleSites[0])); ++i) {
        const float phase = std::fmod(m_sceneTime * 0.16f + (float)i * 0.23f, 1.0f);
        const float radius = 1.15f + phase * 5.5f;
        const float alpha = (1.0f - phase) * (1.0f - phase) * 0.34f;
        const Color tint = { game::Colors::kWaterShimmer.r, game::Colors::kWaterShimmer.g,
                             game::Colors::kWaterShimmer.b, alpha };
        const Mat4 world = Translation(Vec3{ kRippleSites[i].x,
                                             w::kWaterLevel + 0.009f,
                                             kRippleSites[i].z }) *
                           Scaling(radius, 1.0f, radius * 0.72f);
        renderer.DrawMesh(m_rippleMesh, world, tint);
    }

    // Animated ducks.
    drawDucksInstanced();

    // Feathers, smoke, sparkles and water droplets (camera-facing). Each mesh
    // type is submitted as one instanced batch instead of one draw per particle.
    auto drawParticleBatch = [&](bool feathers) {
        m_instWorlds.clear();
        m_instTints.clear();
        for (const auto& p : m_particles) {
            if (p.life <= 0.0f) continue;
            if ((p.shape == ParticleShape::Feather) != feathers) continue;
            const float invMax = 1.0f / (std::max)(p.maxLife, 0.001f);
            const float lifeT = Clamp(p.life * invMax, 0.0f, 1.0f);
            float fade = Clamp(lifeT / 0.42f, 0.0f, 1.0f);
            if (p.shape == ParticleShape::Flash) fade = Clamp(lifeT * 1.25f, 0.0f, 1.0f);
            Color c = p.color;
            c.a *= fade;
            Vec3 toCam = eye - p.pos;
            if (Length(toCam) < 0.0001f) toCam = forward;
            else toCam = Normalize(toCam);
            const Mat4 facing = BasisFromForward(toCam, Vec3{ 0.0f, 1.0f, 0.0f });
            if (feathers) {
                m_instWorlds.push_back(Translation(p.pos) * facing * RotationZ(p.rotation) *
                                       Scaling(p.size * 1.3f, p.size * 2.0f, p.size * 1.3f));
            } else {
                float s = p.size * 1.9f;
                if (p.shape == ParticleShape::Smoke) s = p.size * 1.25f * (1.0f + (1.0f - lifeT) * 0.8f);
                else if (p.shape == ParticleShape::Flash) s = p.size * 1.25f;
                m_instWorlds.push_back(Translation(p.pos) * facing * RotationZ(p.rotation) *
                                       Scaling(s, s, s));
            }
            m_instTints.push_back(c);
        }
        if (!m_instWorlds.empty()) {
            renderer.DrawMeshInstanced(feathers ? m_featherMesh : m_particleMesh,
                                       m_instWorlds.data(), m_instTints.data(),
                                       (int)m_instWorlds.size());
        }
    };
    drawParticleBatch(true);
    drawParticleBatch(false);

    // First-person shotgun only while a hunt is on screen.
    if (firstPerson) {
        renderer.DrawMesh(m_gunMesh, gunWorld, Color{ 1, 1, 1, 1 },
                          MaterialParams{ 0.50f, 68.0f, 0.015f, 0.0f,
                                          gunReflectivity, gunRoughness });
    }

    renderer.End3D();
}

