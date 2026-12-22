#include "terrain_mesh.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <numeric>
#include <tuple>
#include <vector>

namespace maya_tile_map {
namespace {
    constexpr unsigned chunkSize = 32;

    struct CornerRef {
        unsigned x, z, corner;
    };

    struct BatchKey {
        unsigned chunkZ, chunkX;
        int direction, texture;

        bool operator<(const BatchKey & other) const {
            return std::tie(chunkZ, chunkX, direction, texture)
                 < std::tie(other.chunkZ, other.chunkX, other.direction, other.texture);
        }
    };

    struct Face {
        std::array<unsigned, 3> positions{};
        std::array<unsigned, 3> texcoords{};
        int skin = -1;
    };

    const llc::STileGeometryGND & tileAt(const llc::SGNDFileContents & terrain, unsigned x, unsigned z) {
        return terrain.lstTileGeometryData[z * terrain.Metrics.Size.x + x];
    }

    bool connected(const llc::SGNDFileContents & terrain, CornerRef a, CornerRef b) {
        if(a.z == b.z && a.x + 1 == b.x)
            return tileAt(terrain, a.x, a.z).SkinMapping.SkinIndexFront == -1;
        if(a.z == b.z && b.x + 1 == a.x)
            return tileAt(terrain, b.x, b.z).SkinMapping.SkinIndexFront == -1;
        if(a.x == b.x && a.z + 1 == b.z)
            return tileAt(terrain, a.x, a.z).SkinMapping.SkinIndexRight == -1;
        if(a.x == b.x && b.z + 1 == a.z)
            return tileAt(terrain, b.x, b.z).SkinMapping.SkinIndexRight == -1;
        return false;
    }

    std::uint32_t bits(float value) {
        return std::bit_cast<std::uint32_t>(value == 0.0f ? 0.0f : value);
    }

    int skinFor(const llc::STileGeometryGND & tile, llc::TILE_FACE_FACING direction) {
        switch(direction) {
        case llc::TILE_FACE_FACING_TOP: return tile.SkinMapping.SkinIndexTop;
        case llc::TILE_FACE_FACING_FRONT:
        case llc::TILE_FACE_FACING_BACK: return tile.SkinMapping.SkinIndexFront;
        case llc::TILE_FACE_FACING_RIGHT:
        case llc::TILE_FACE_FACING_LEFT: return tile.SkinMapping.SkinIndexRight;
        default: return -1;
        }
    }

    const char * directionName(int direction) {
        switch(direction) {
        case llc::TILE_FACE_FACING_TOP: return "top";
        case llc::TILE_FACE_FACING_FRONT: return "front";
        case llc::TILE_FACE_FACING_BACK: return "back";
        case llc::TILE_FACE_FACING_RIGHT: return "right";
        case llc::TILE_FACE_FACING_LEFT: return "left";
        default: return "unknown";
        }
    }
}

bool sculptConnectedTile(llc::SGNDFileContents & terrain, unsigned x, unsigned z, float deltaWorld) {
    const unsigned width = terrain.Metrics.Size.x, depth = terrain.Metrics.Size.y;
    const float scale = terrain.Metrics.TileScale;
    if(x >= width || z >= depth || !std::isfinite(deltaWorld) || !std::isfinite(scale) || scale <= 0
    || terrain.lstTileGeometryData.size() != static_cast<std::uint64_t>(width) * depth
    || tileAt(terrain, x, z).SkinMapping.SkinIndexTop == -1) return false;

    for(unsigned corner = 0; corner < 4; ++corner) {
        const int worldX = static_cast<int>(x + (corner & 1));
        const int worldZ = static_cast<int>(z + (corner >> 1));
        std::array<CornerRef, 4> refs{};
        unsigned count = 0, start = 4;
        for(int tileZ = worldZ - 1; tileZ <= worldZ; ++tileZ)
            for(int tileX = worldX - 1; tileX <= worldX; ++tileX) {
                if(tileX < 0 || tileZ < 0 || tileX >= static_cast<int>(width)
                || tileZ >= static_cast<int>(depth)) continue;
                const CornerRef ref{static_cast<unsigned>(tileX), static_cast<unsigned>(tileZ),
                    static_cast<unsigned>((worldX - tileX) + 2 * (worldZ - tileZ))};
                if(ref.x == x && ref.z == z) start = count;
                refs[count++] = ref;
            }
        if(start == 4) return false;
        std::array<bool, 4> reached{};
        reached[start] = true;
        for(unsigned pass = 0; pass < count; ++pass)
            for(unsigned a = 0; a < count; ++a)
                for(unsigned b = 0; b < count; ++b)
                    if(reached[a] && !reached[b] && connected(terrain, refs[a], refs[b]))
                        reached[b] = true;
        const float oldHeight = tileAt(terrain, x, z).fHeight[corner];
        const float newHeight = std::clamp(oldHeight + deltaWorld * scale,
                                           -3.0f * scale, 8.0f * scale);
        for(unsigned i = 0; i < count; ++i)
            if(reached[i])
                terrain.lstTileGeometryData[refs[i].z * width + refs[i].x].fHeight[refs[i].corner] = newHeight;
    }
    return true;
}

bool exportTerrainObj(const llc::SGNDFileContents & terrain, int selectedX, int selectedZ,
                      int edits, const std::filesystem::path & path) {
    const unsigned width = terrain.Metrics.Size.x, depth = terrain.Metrics.Size.y;
    if(!width || !depth || terrain.lstTileGeometryData.size() != static_cast<std::uint64_t>(width) * depth)
        return false;

    llc::img<llc::STileMapping> mapping{};
    if(mapping.resize(terrain.Metrics.Size) < 0) return false;
    std::vector<llc::n3f2_t> positions;
    std::vector<llc::n2f2_t> texcoords;
    const std::size_t tileCount = static_cast<std::size_t>(width) * depth;
    std::vector<std::size_t> parent(tileCount * 4);
    std::iota(parent.begin(), parent.end(), 0);
    const auto root = [&](std::size_t index) {
        while(parent[index] != index) {
            parent[index] = parent[parent[index]];
            index = parent[index];
        }
        return index;
    };
    const auto join = [&](std::size_t a, std::size_t b) {
        a = root(a); b = root(b);
        if(a != b) parent[b] = a;
    };
    const auto cornerId = [width](unsigned x, unsigned z, unsigned corner) {
        return (static_cast<std::size_t>(z) * width + x) * 4 + corner;
    };
    for(unsigned z = 0; z < depth; ++z)
        for(unsigned x = 0; x < width; ++x) {
            const auto & tile = tileAt(terrain, x, z);
            if(x + 1 < width && tile.SkinMapping.SkinIndexFront == -1) {
                join(cornerId(x, z, 1), cornerId(x + 1, z, 0));
                join(cornerId(x, z, 3), cornerId(x + 1, z, 2));
            }
            if(z + 1 < depth && tile.SkinMapping.SkinIndexRight == -1) {
                join(cornerId(x, z, 2), cornerId(x, z + 1, 0));
                join(cornerId(x, z, 3), cornerId(x, z + 1, 1));
            }
        }
    for(std::size_t i = 0; i < parent.size(); ++i) parent[i] = root(i);
    std::map<std::array<std::uint64_t, 4>, unsigned> positionIds;
    std::map<BatchKey, std::vector<Face>> batches;
    constexpr llc::TILE_FACE_FACING directions[] = {
        llc::TILE_FACE_FACING_TOP, llc::TILE_FACE_FACING_FRONT,
        llc::TILE_FACE_FACING_RIGHT, llc::TILE_FACE_FACING_BACK,
        llc::TILE_FACE_FACING_LEFT
    };

    for(const auto direction : directions) {
        llc::SModelNodeGND node{};
        if(llc::gndGenerateFaceGeometry(terrain.lstTileTextureData, terrain.lstTileGeometryData,
            terrain.Metrics, direction, -1, node, mapping.View) < 0) return false;
        if(node.Vertices.size() % 4 || node.UVs.size() != node.Vertices.size()
        || node.VertexIndices.size() != node.Vertices.size() / 2) return false;
        for(unsigned base = 0; base < node.Vertices.size(); base += 4) {
            if(direction != llc::TILE_FACE_FACING_TOP
            && node.Vertices[base + 0].y == node.Vertices[base + 2].y
            && node.Vertices[base + 1].y == node.Vertices[base + 3].y) continue;
            const auto & first = node.Vertices[base];
            if(!std::isfinite(first.x) || !std::isfinite(first.z)) return false;
            int tileX = static_cast<int>(std::lround(first.x));
            int tileZ = static_cast<int>(std::lround(first.z));
            if(direction == llc::TILE_FACE_FACING_FRONT || direction == llc::TILE_FACE_FACING_BACK)
                --tileX;
            if(direction != llc::TILE_FACE_FACING_TOP) --tileZ;
            if(tileX < 0 || tileZ < 0 || tileX >= static_cast<int>(width)
            || tileZ >= static_cast<int>(depth)) return false;
            const int skin = skinFor(tileAt(terrain, static_cast<unsigned>(tileX),
                                            static_cast<unsigned>(tileZ)), direction);
            if(skin < 0 || static_cast<unsigned>(skin) >= terrain.lstTileTextureData.size()) return false;
            const int texture = terrain.lstTileTextureData[skin].TextureIndex;
            const BatchKey key{static_cast<unsigned>(tileZ) / chunkSize,
                               static_cast<unsigned>(tileX) / chunkSize,
                               direction, texture};
            auto & faces = batches[key];
            std::array<unsigned, 4> vertexIds{}, uvIds{};
            std::array<std::size_t, 4> components{};
            const unsigned x = static_cast<unsigned>(tileX), z = static_cast<unsigned>(tileZ);
            if(direction == llc::TILE_FACE_FACING_TOP)
                for(unsigned corner = 0; corner < 4; ++corner)
                    components[corner] = parent[cornerId(x, z, corner)];
            else if(direction == llc::TILE_FACE_FACING_FRONT
                 || direction == llc::TILE_FACE_FACING_BACK) {
                components[0] = parent[cornerId(x, z, 3)];
                components[1] = parent[cornerId(x, z, 1)];
                components[2] = x + 1 < width ? parent[cornerId(x + 1, z, 2)]
                    : parent.size() + (static_cast<std::size_t>(z) * width + x) * 4 + 2;
                components[3] = x + 1 < width ? parent[cornerId(x + 1, z, 0)]
                    : parent.size() + (static_cast<std::size_t>(z) * width + x) * 4 + 3;
            }
            else {
                components[0] = parent[cornerId(x, z, 2)];
                components[1] = parent[cornerId(x, z, 3)];
                components[2] = z + 1 < depth ? parent[cornerId(x, z + 1, 0)]
                    : parent.size() + (static_cast<std::size_t>(z) * width + x) * 4 + 2;
                components[3] = z + 1 < depth ? parent[cornerId(x, z + 1, 1)]
                    : parent.size() + (static_cast<std::size_t>(z) * width + x) * 4 + 3;
            }
            for(unsigned corner = 0; corner < 4; ++corner) {
                const auto & point = node.Vertices[base + corner];
                if(!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                    return false;
                const std::array<std::uint64_t, 4> positionKey{bits(point.x), bits(point.y),
                    bits(point.z), static_cast<std::uint64_t>(components[corner])};
                const auto [it, inserted] = positionIds.emplace(positionKey,
                    static_cast<unsigned>(positions.size() + 1));
                if(inserted) positions.push_back(point);
                vertexIds[corner] = it->second;
                texcoords.push_back(node.UVs[base + corner]);
                uvIds[corner] = static_cast<unsigned>(texcoords.size());
            }
            for(unsigned triangle = 0; triangle < 2; ++triangle) {
                const auto & src = node.VertexIndices[base / 2 + triangle];
                const std::array<unsigned, 3> indices{src.A, src.B, src.C};
                Face face{};
                face.skin = skin;
                for(unsigned i = 0; i < 3; ++i) {
                    if(indices[i] < base || indices[i] >= base + 4) return false;
                    const unsigned local = indices[i] - base;
                    face.positions[i] = vertexIds[local];
                    face.texcoords[i] = uvIds[local];
                }
                faces.push_back(face);
            }
        }
    }

    for(auto & [key, faces] : batches) {
        (void)key;
        std::stable_sort(faces.begin(), faces.end(), [](const Face & a, const Face & b) {
            return a.skin < b.skin;
        });
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if(!out) return false;
    out << "# Maya Tile Map terrain export\n"
        << "# selected_tile " << selectedX << ' ' << selectedZ << '\n'
        << "# edits_in_session " << edits << '\n'
        << "# chunk_size " << chunkSize << '\n'
        << "# batches " << batches.size() << '\n'
        << "o terrain\n";
    for(const auto & point : positions)
        out << "v " << point.x << ' ' << point.y << ' ' << point.z << '\n';
    for(const auto & uv : texcoords)
        out << "vt " << uv.x << ' ' << uv.y << '\n';
    for(const auto & [key, faces] : batches) {
        out << "g chunk_" << key.chunkX << '_' << key.chunkZ
            << '_' << directionName(key.direction) << "_texture_" << key.texture << '\n';
        out << "# texture_index " << key.texture << '\n';
        int currentSkin = -1;
        for(const auto & face : faces) {
            if(face.skin != currentSkin) {
                currentSkin = face.skin;
                out << "# skin_index " << currentSkin << '\n';
            }
            out << "f " << face.positions[0] << '/' << face.texcoords[0]
                << ' ' << face.positions[1] << '/' << face.texcoords[1]
                << ' ' << face.positions[2] << '/' << face.texcoords[2] << '\n';
        }
    }
    return static_cast<bool>(out);
}
}
