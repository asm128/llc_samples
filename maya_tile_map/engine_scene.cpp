#include "engine_scene.h"

#include "llc_engine_shader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace maya_tile_map {
namespace {
    constexpr unsigned chunkSize = 32;
    constexpr llc::TILE_FACE_FACING directions[] = {
        llc::TILE_FACE_FACING_TOP, llc::TILE_FACE_FACING_FRONT,
        llc::TILE_FACE_FACING_RIGHT, llc::TILE_FACE_FACING_BACK,
        llc::TILE_FACE_FACING_LEFT
    };

    struct BatchKey {
        unsigned ChunkZ, ChunkX;
        int Direction, Texture;

        bool operator<(const BatchKey & other) const {
            return std::tie(ChunkZ, ChunkX, Direction, Texture)
                 < std::tie(other.ChunkZ, other.ChunkX, other.Direction, other.Texture);
        }
    };

    struct QuadRef {
        std::size_t Node = 0;
        unsigned Base = 0;
        int Skin = -1;
    };

    const llc::STileGeometryGND & tileAt(const llc::SGNDFileContents & terrain,
                                        unsigned x, unsigned z) {
        return terrain.lstTileGeometryData[static_cast<std::size_t>(z) * terrain.Metrics.Size.x + x];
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
        case llc::TILE_FACE_FACING_RIGHT: return "right";
        case llc::TILE_FACE_FACING_BACK: return "back";
        case llc::TILE_FACE_FACING_LEFT: return "left";
        default: return "unknown";
        }
    }

    bool finite(const llc::n3f2_t & point) {
        return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
    }

    llc::n3f2_t safeNormal(llc::n3f2_t normal, int direction) {
        if(finite(normal) && normal.LengthSquared() > 0) return normal;
        switch(direction) {
        case llc::TILE_FACE_FACING_FRONT: return {1, 0, 0};
        case llc::TILE_FACE_FACING_BACK: return {-1, 0, 0};
        case llc::TILE_FACE_FACING_RIGHT: return {0, 0, 1};
        case llc::TILE_FACE_FACING_LEFT: return {0, 0, -1};
        default: return {0, -1, 0};
        }
    }

    llc::err_t appendQuad(llc::SGeometryBuffers & geometry, const llc::SModelNodeGND & node,
                          unsigned base, int direction, const llc::n3f2_t & origin) {
        if(base + 4 > node.Vertices.size() || base + 4 > node.Normals.size()
        || base + 4 > node.UVs.size() || base / 2 + 2 > node.VertexIndices.size()
        || geometry.Positions.size() > 0xFFFFU - 4) return -1;
        const llc::u2_t first = geometry.Positions.size();
        for(unsigned corner = 0; corner < 4; ++corner) {
            if(!finite(node.Vertices[base + corner])) return -1;
            if(geometry.Positions.push_back(node.Vertices[base + corner] - origin) < 0
            || geometry.Normals.push_back(safeNormal(node.Normals[base + corner], direction)) < 0
            || geometry.TextureCoords.push_back(node.UVs[base + corner]) < 0) return -1;
        }
        for(unsigned triangle = 0; triangle < 2; ++triangle) {
            const auto & source = node.VertexIndices[base / 2 + triangle];
            // Recovered GND faces point into the terrain. Engine rasterizers
            // display the outward winding, so reverse each generated triangle.
            const llc::u2_t indices[] = {source.A, source.C, source.B};
            for(llc::u2_t index : indices)
                if(index < base || index >= base + 4) return -1;
            const auto & a = node.Vertices[source.A];
            const auto & b = node.Vertices[source.B];
            const auto & c = node.Vertices[source.C];
            if((b - a).Cross(c - a).LengthSquared() == 0) continue;
            for(llc::u2_t index : indices) {
                if(geometry.PositionIndices.push_back(first + index - base) < 0) return -1;
            }
        }
        return 0;
    }

    llc::err_t appendModel(llc::SGeometryBuffers & geometry, const llc::SModelNodeRSM & node,
                           const llc::m4f2_t & world, const llc::n3f2_t & center,
                           float scale) {
        if(node.Vertices.size() != node.Normals.size()
        || node.Vertices.size() != node.UVs.size()
        || node.Vertices.size() > 0xFFFFU) return -1;
        for(unsigned i = 0; i < node.Vertices.size(); ++i) {
            if(!finite(node.Vertices[i])) return -1;
            const llc::n3f2_t transformed = world.Transform(node.Vertices[i]);
            if(!finite(transformed)
            || geometry.Positions.push_back((transformed - center) * scale) < 0
            || geometry.Normals.push_back({}) < 0
            || geometry.TextureCoords.push_back(node.UVs[i]) < 0) return -1;
        }
        for(const auto & triangle : node.VertexIndices) {
            const llc::u2_t indices[] = {triangle.A, triangle.B, triangle.C};
            for(llc::u2_t index : indices) {
                if(index >= node.Vertices.size() || geometry.PositionIndices.push_back(index) < 0)
                    return -1;
            }
            const llc::n3f2_t normal = safeNormal(
                (geometry.Positions[indices[1]] - geometry.Positions[indices[0]])
                .Cross(geometry.Positions[indices[2]] - geometry.Positions[indices[0]])
                .Normalized(), -1);
            for(llc::u2_t index : indices) geometry.Normals[index] = normal;
        }
        return 0;
    }

    std::string fixedName(const char (&name)[40]) {
        return {name, std::find(name, name + 40, '\0')};
    }

    llc::err_t buildModelTransforms(const llc::SRSMFileContents & model,
                                    std::vector<llc::m4f2_t> & world,
                                    std::vector<llc::m4f2_t> & meshLocal,
                                    std::vector<llc::quatf2_t> & orientations,
                                    std::vector<int> & parents) {
        const std::size_t count = model.Nodes.size();
        world.resize(count, llc::m4f2_t::GetIdentity());
        meshLocal.resize(count, llc::m4f2_t::GetIdentity());
        orientations.resize(count, {0, 0, 0, 1});
        std::vector<llc::m4f2_t> local(count, llc::m4f2_t::GetIdentity());
        std::vector<std::string> names(count);
        parents.assign(count, -1);
        for(std::size_t i = 0; i < count; ++i) names[i] = fixedName(model.Nodes[i].Name);
        const std::string rootName = fixedName(model.RootNodeName);
        for(std::size_t i = 0; i < count; ++i) {
            const auto & source = model.Nodes[i].Transform;
            if(!finite(source.Row0) || !finite(source.Row1) || !finite(source.Row2)
            || !finite(source.Offset) || !finite(source.Translation)
            || !finite(source.RotAxis) || !finite(source.Scale)
            || !std::isfinite(source.Rotation)) return -1;

            // Historical RSM renderers used this row-vector base pose order:
            // source 3x3, vertex offset, scale, rotation, translation, parent.
            llc::m4f2_t basis = llc::m4f2_t::GetIdentity();
            const llc::n3f2_t rows[] = {source.Row0, source.Row1, source.Row2};
            for(llc::u0_t row = 0; row < 3; ++row) {
                basis(row, 0) = rows[row].x;
                basis(row, 1) = rows[row].y;
                basis(row, 2) = rows[row].z;
            }
            llc::m4f2_t offset = llc::m4f2_t::GetIdentity();
            if(count > 1) offset.SetTranslation(source.Offset, false);
            llc::m4f2_t scale = llc::m4f2_t::GetIdentity();
            scale.Scale(source.Scale, false);
            llc::m4f2_t rotation = llc::m4f2_t::GetIdentity();
            if(model.Nodes[i].RotationKeyframes.size()) {
                const llc::quatf2_t orientation = model.Nodes[i].RotationKeyframes[0].Orientation;
                if(!std::isfinite(orientation.x) || !std::isfinite(orientation.y)
                || !std::isfinite(orientation.z) || !std::isfinite(orientation.w)
                || orientation.LengthSquared() == 0) return -1;
                orientations[i] = orientation.Normalized();
            }
            else if(source.Rotation != 0) {
                if(source.RotAxis.LengthSquared() == 0) return -1;
                const llc::n3f2_t axis = source.RotAxis.Normalized();
                orientations[i].CreateFromAxisAngle(axis, source.Rotation).Normalize();
            }
            rotation.SetOrientation(orientations[i]);
            llc::m4f2_t translation = llc::m4f2_t::GetIdentity();
            translation.SetTranslation(source.Translation, false);
            meshLocal[i] = basis * offset * scale;
            local[i] = meshLocal[i] * rotation * translation;

            if(names[i] == rootName) continue;
            const std::string parentName = fixedName(model.Nodes[i].ParentName);
            if(parentName.empty()) continue;
            const auto parent = std::find(names.begin(), names.end(), parentName);
            if(parent != names.end()) {
                const auto index = static_cast<std::size_t>(parent - names.begin());
                if(index == i) return -1;
                parents[i] = static_cast<int>(index);
            }
        }
        std::vector<unsigned char> state(count, 0);
        std::function<llc::err_t(std::size_t)> resolve = [&](std::size_t i) -> llc::err_t {
            if(state[i] == 2) return 0;
            if(state[i] == 1) return -1;
            state[i] = 1;
            const int parent = parents[i];
            if(parent >= 0) {
                if(resolve(static_cast<std::size_t>(parent)) < 0) return -1;
                world[i] = local[i] * world[parent];
            }
            else world[i] = local[i];
            state[i] = 2;
            return 0;
        };
        for(std::size_t i = 0; i < count; ++i)
            if(resolve(i) < 0) return -1;
        return 0;
    }

    llc::err_t addMeshEntity(EngineScene & output, const llc::SGeometryBuffers & geometry,
                             const llc::label & name, const llc::n3f2_t & position,
                             int texture, bool model, EngineBatch & record,
                             bool selected = false, const llc::img8bgra * image = nullptr,
                             llc::u2_t sharedSkin = static_cast<llc::u2_t>(-1)) {
        llc::SEngine & engine = output.Engine;
        const bool newSkin = sharedSkin == static_cast<llc::u2_t>(-1);
        const llc::err_t node = engine.Scene->CreateRenderNode(geometry, name, newSkin);
        if(node < 0) return node;
        const llc::err_t entity = engine.Entities.Create();
        if(entity < 0) return entity;
        engine.Entities.Names[entity] = name;
        llc::SEntity & item = engine.Entities[entity];
        item.RenderNode = static_cast<llc::u2_t>(node);
        const llc::err_t body = engine.Integrator.Create();
        if(body < 0) return body;
        item.RigidBody = static_cast<llc::u2_t>(body);
        if(engine.SetPhysicsActive(entity, false) < 0
        || engine.SetPosition(entity, position) < 0) return -1;
        // RSM faces use outward normals; psHidden's fixed downward light suits
        // the GND preview, while psCylinderIn uses the shared scene light.
        const llc::err_t shader = model
            ? engine.SetShader(entity, llc::psCylinderIn, "psCylinderIn")
            : engine.SetShader(entity, llc::psHidden, "psHidden");
        if(shader < 0) return shader;

        auto & renderNode = engine.Scene->RenderNodes[node];
        if(!newSkin) renderNode.Skin = sharedSkin;
        else {
            auto & skin = *engine.Scene->Graphics->Skins[renderNode.Skin];
            if(!skin.Textures.size()) return -1;
            auto & surface = *engine.Scene->Graphics->Surfaces[skin.Textures[0]];
            if(image && image->size()) {
                const llc::n2u2_t metrics = image->metrics();
                if(metrics.x > std::numeric_limits<llc::u1_t>::max()
                || metrics.y > std::numeric_limits<llc::u1_t>::max()
                || surface.Data.resize(image->byte_count()) < 0) return -1;
                surface.Desc.Dimensions = metrics.u1();
                surface.Desc.BitDepth = 8;
                std::memcpy(surface.Data.begin(), image->begin(), image->byte_count());
            }
            else {
                const std::size_t pixels = surface.Data.size() / sizeof(llc::bgra);
                if(!pixels || surface.Data.size() % sizeof(llc::bgra)) return -1;
                llc::bgra color{};
                if(selected) {
                    color.r = 255; color.g = 177; color.b = 62;
                }
                else if(model) {
                    color.r = 185; color.g = 135; color.b = 221;
                }
                else {
                    const unsigned id = static_cast<unsigned>(texture < 0 ? 0 : texture);
                    color.r = static_cast<llc::u0_t>(77 + id * 37 % 99);
                    color.g = static_cast<llc::u0_t>(129 + id * 29 % 89);
                    color.b = static_cast<llc::u0_t>(110 + id * 17 % 77);
                }
                color.a = selected ? 176 : 255;
                std::fill_n(reinterpret_cast<llc::bgra *>(surface.Data.begin()), pixels, color);
                if(model) skin.Material.Color.Diffuse = llc::rgbaf{
                    color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, 1.0f};
            }
            if(!model) skin.Material.Color.Diffuse = llc::rgbaf{1, 1, 1, selected ? .55f : 1.0f};
        }
        engine.Scene->RenderNodes.BaseTransforms[node].NodeSize = {
            model ? 3.0f : static_cast<float>(chunkSize),
            model ? 3.0f : 8.0f,
            model ? 3.0f : static_cast<float>(chunkSize)
        };

        record.Name = name;
        record.Entity = static_cast<llc::eid_t>(entity);
        record.RenderNode = static_cast<llc::u2_t>(node);
        record.Triangles = geometry.PositionIndices.size() / 3;
        return 0;
    }

    llc::err_t addPivotEntity(EngineScene & output, const llc::label & name,
                              const llc::n3f2_t & position,
                              const llc::quatf2_t & orientation,
                              llc::eid_t & id) {
        llc::SEngine & engine = output.Engine;
        const llc::err_t entity = engine.Entities.Create();
        if(entity < 0) return entity;
        engine.Entities.Names[entity] = name;
        const llc::err_t body = engine.Integrator.Create();
        if(body < 0) return body;
        engine.Entities[entity].RigidBody = static_cast<llc::u2_t>(body);
        // Empty render nodes keep the integrator's cached transform local.
        // Parent-only rigid bodies would accumulate parent transforms on Update.
        const llc::err_t node = engine.Scene->RenderNodes.Create();
        if(node < 0) return node;
        engine.Entities[entity].RenderNode = static_cast<llc::u2_t>(node);
        engine.Scene->RenderNodes.Flags[node].NoDraw = true;
        if(engine.SetPhysicsActive(entity, false) < 0
        || engine.SetPosition(entity, position) < 0
        || engine.SetOrientation(entity, orientation) < 0) return -1;
        id = static_cast<llc::eid_t>(entity);
        return 0;
    }

    llc::err_t addTerrain(EngineScene & output, const llc::SGNDFileContents & terrain,
                          llc::view<const llc::img8bgra> terrainTextures) {
        const unsigned textureCount = terrain.TextureNames.size();
        if(!textureCount) return 0;
        if(textureCount > std::numeric_limits<llc::u2_t>::max() / 6) return -1;
        llc::au2_t skinByTexture;
        if(skinByTexture.resize(textureCount) < 0) return -1;
        for(unsigned i = 0; i < textureCount; ++i)
            skinByTexture[i] = static_cast<llc::u2_t>(-1);
        llc::SModelGND generated{};
        if(generated.Nodes.resize(textureCount * 6) < 0
        || generated.TileMapping.resize(terrain.Metrics.Size) < 0) return -1;
        for(const llc::TILE_FACE_FACING direction : directions)
            for(unsigned texture = 0; texture < textureCount; ++texture) {
                const std::size_t index = static_cast<std::size_t>(direction) * textureCount + texture;
                if(llc::gndGenerateFaceGeometry(terrain.lstTileTextureData,
                    terrain.lstTileGeometryData, terrain.Metrics, direction,
                    static_cast<int>(texture), generated.Nodes[index], generated.TileMapping.View) < 0)
                    return -1;
            }

        // This LLC routine only reads tiles and skins; its historical signature uses mutable views.
        llc::grid<llc::STileGeometryGND> tiles{
            const_cast<llc::STileGeometryGND *>(terrain.lstTileGeometryData.begin()),
            terrain.Metrics.Size};
        llc::view<llc::STileSkinGND> skins{
            const_cast<llc::STileSkinGND *>(terrain.lstTileTextureData.begin()),
            terrain.lstTileTextureData.size()};
        llc::view<llc::SModelNodeGND> nodes{generated.Nodes.begin(), generated.Nodes.size()};
        if(llc::blendGNDNormals(tiles, skins, generated.TileMapping.View, nodes) < 0) return -1;

        std::map<BatchKey, std::vector<QuadRef>> batches;
        for(const llc::TILE_FACE_FACING direction : directions)
            for(unsigned texture = 0; texture < textureCount; ++texture) {
                const std::size_t nodeIndex = static_cast<std::size_t>(direction) * textureCount + texture;
                const llc::SModelNodeGND & node = generated.Nodes[nodeIndex];
                if(node.Vertices.size() % 4 || node.Normals.size() != node.Vertices.size()
                || node.UVs.size() != node.Vertices.size()
                || node.VertexIndices.size() != node.Vertices.size() / 2) return -1;
                for(unsigned base = 0; base < node.Vertices.size(); base += 4) {
                    if(direction != llc::TILE_FACE_FACING_TOP
                    && node.Vertices[base].y == node.Vertices[base + 2].y
                    && node.Vertices[base + 1].y == node.Vertices[base + 3].y) continue;
                    const llc::n3f2_t & first = node.Vertices[base];
                    if(!finite(first)) return -1;
                    int x = static_cast<int>(std::lround(first.x));
                    int z = static_cast<int>(std::lround(first.z));
                    if(direction == llc::TILE_FACE_FACING_FRONT
                    || direction == llc::TILE_FACE_FACING_BACK) --x;
                    if(direction != llc::TILE_FACE_FACING_TOP) --z;
                    if(x < 0 || z < 0 || x >= static_cast<int>(output.Width)
                    || z >= static_cast<int>(output.Depth)) return -1;
                    const int skin = skinFor(tileAt(terrain, static_cast<unsigned>(x),
                                                      static_cast<unsigned>(z)), direction);
                    if(skin < 0 || static_cast<unsigned>(skin) >= terrain.lstTileTextureData.size()
                    || terrain.lstTileTextureData[skin].TextureIndex != static_cast<int>(texture)) return -1;
                    const BatchKey key{static_cast<unsigned>(z) / chunkSize,
                                       static_cast<unsigned>(x) / chunkSize, direction,
                                       static_cast<int>(texture)};
                    batches[key].push_back({nodeIndex, base, skin});
                }
            }

        for(auto & [key, quads] : batches) {
            if(quads.empty()) continue;
            std::stable_sort(quads.begin(), quads.end(), [](const QuadRef & a, const QuadRef & b) {
                return a.Skin < b.Skin;
            });
            llc::SGeometryBuffers geometry{};
            const llc::n3f2_t origin{static_cast<float>(key.ChunkX * chunkSize), 0,
                                     static_cast<float>(key.ChunkZ * chunkSize)};
            EngineBatch record{};
            record.ChunkX = key.ChunkX;
            record.ChunkZ = key.ChunkZ;
            record.Direction = key.Direction;
            record.Texture = key.Texture;
            int previousSkin = -1;
            for(const QuadRef & quad : quads) {
                if(quad.Skin != previousSkin) {
                    ++record.SkinSubsets;
                    previousSkin = quad.Skin;
                }
                if(appendQuad(geometry, generated.Nodes[quad.Node], quad.Base,
                              key.Direction, origin) < 0) return -1;
            }
            const std::string text = "chunk_" + std::to_string(key.ChunkX) + '_'
                + std::to_string(key.ChunkZ) + '_' + directionName(key.Direction)
                + "_texture_" + std::to_string(key.Texture);
            const llc::label name{text.data(), static_cast<llc::u2_t>(text.size())};
            const llc::img8bgra * image = static_cast<unsigned>(key.Texture) < terrainTextures.size()
                ? &terrainTextures[key.Texture] : nullptr;
            const llc::u2_t sharedSkin = skinByTexture[key.Texture];
            if(addMeshEntity(output, geometry, name, origin, key.Texture, false, record,
                             false, image, sharedSkin) < 0)
                return -1;
            if(sharedSkin == static_cast<llc::u2_t>(-1))
                skinByTexture[key.Texture] = output.Engine.Scene->RenderNodes[record.RenderNode].Skin;
            output.TerrainTriangles += record.Triangles;
            output.TerrainBatches.push_back(record);
        }
        return 0;
    }

    llc::err_t addRsm(EngineScene & output, const llc::SRSMFileContents & model) {
        if(!model.Nodes.size() || !model.TextureNames.size()) return 0;
        std::vector<llc::m4f2_t> transforms;
        std::vector<llc::m4f2_t> meshLocal;
        std::vector<llc::quatf2_t> orientations;
        std::vector<int> parents;
        if(buildModelTransforms(model, transforms, meshLocal, orientations, parents) < 0)
            return -1;
        const std::uint64_t count = static_cast<std::uint64_t>(model.Nodes.size())
            * model.TextureNames.size();
        if(count > std::numeric_limits<llc::u2_t>::max()) return -1;
        llc::aobj<llc::SModelNodeRSM> generated{};
        if(generated.resize(static_cast<llc::u2_t>(count)) < 0) return -1;
        llc::view<llc::SModelNodeRSM> nodes{generated.begin(), generated.size()};
        if(llc::rsmGeometryGenerate(model, nodes) < 0) return -1;

        llc::n3f2_t minimum{}, maximum{};
        bool hasPoint = false;
        for(const auto & node : generated)
            for(const auto & point : node.Vertices) {
                if(!finite(point)) return -1;
                if(node.RSMNodeIndex < 0
                || static_cast<std::size_t>(node.RSMNodeIndex) >= transforms.size()) return -1;
                const llc::n3f2_t transformed = transforms[node.RSMNodeIndex].Transform(point);
                if(!finite(transformed)) return -1;
                if(!hasPoint) { minimum = maximum = transformed; hasPoint = true; }
                else {
                    minimum.x = std::min(minimum.x, transformed.x);
                    minimum.y = std::min(minimum.y, transformed.y);
                    minimum.z = std::min(minimum.z, transformed.z);
                    maximum.x = std::max(maximum.x, transformed.x);
                    maximum.y = std::max(maximum.y, transformed.y);
                    maximum.z = std::max(maximum.z, transformed.z);
                }
            }
        if(!hasPoint) return 0;
        const llc::n3f2_t center{(minimum.x + maximum.x) * .5f,
                                  minimum.y, (minimum.z + maximum.z) * .5f};
        const float span = std::max({maximum.x - minimum.x,
                                     maximum.y - minimum.y,
                                     maximum.z - minimum.z, .001f});
        const float scale = 2.4f / span;
        const llc::n3f2_t position{output.Width * .5f, output.Floor + .1f,
                                    output.Depth * .5f};
        output.ModelScale = scale;
        output.ModelEntitiesByNode.assign(model.Nodes.size(), llc::EID_INVALID);
        bool livePivots = true;
        for(int parent : parents)
            if(parent >= 0) {
                const llc::n3f2_t & parentScale = model.Nodes[parent].Transform.Scale;
                if(std::abs(parentScale.x - 1.0f) > .00001f
                || std::abs(parentScale.y - 1.0f) > .00001f
                || std::abs(parentScale.z - 1.0f) > .00001f) livePivots = false;
            }
        if(livePivots) {
            if(addPivotEntity(output, llc::label{"rsm_model_root"},
                position - center * scale, {0, 0, 0, 1}, output.ModelRootEntity) < 0)
                return -1;
            for(std::size_t i = 0; i < model.Nodes.size(); ++i) {
                const std::string text = "rsm_pivot_" + std::to_string(i);
                const llc::label name{text.data(), static_cast<llc::u2_t>(text.size())};
                if(addPivotEntity(output, name,
                    model.Nodes[i].Transform.Translation * scale, orientations[i],
                    output.ModelEntitiesByNode[i]) < 0) return -1;
            }
            for(std::size_t i = 0; i < model.Nodes.size(); ++i) {
                const llc::eid_t parent = parents[i] < 0 ? output.ModelRootEntity
                    : output.ModelEntitiesByNode[parents[i]];
                if(output.Engine.SetParent(output.ModelEntitiesByNode[i], parent) < 0)
                    return -1;
            }
            output.ModelAnimationSupported = true;
        }
        for(const auto & node : generated) {
            if(!node.VertexIndices.size()) continue;
            llc::SGeometryBuffers geometry{};
            const llc::m4f2_t & meshTransform = livePivots
                ? meshLocal[node.RSMNodeIndex] : transforms[node.RSMNodeIndex];
            if(appendModel(geometry, node, meshTransform,
                livePivots ? llc::n3f2_t{} : center, scale) < 0)
                return -1;
            const std::string text = "rsm_node_" + std::to_string(node.RSMNodeIndex)
                + "_texture_" + std::to_string(node.TextureIndex);
            const llc::label name{text.data(), static_cast<llc::u2_t>(text.size())};
            EngineBatch record{};
            record.Direction = -1;
            record.Texture = node.TextureIndex;
            record.RSMNodeIndex = node.RSMNodeIndex;
            record.SkinSubsets = 1;
            if(addMeshEntity(output, geometry, name,
                             livePivots ? llc::n3f2_t{} : position, node.TextureIndex,
                             true, record) < 0) return -1;
            if(livePivots && output.Engine.SetParent(record.Entity,
                output.ModelEntitiesByNode[node.RSMNodeIndex]) < 0) return -1;
            output.ModelTriangles += record.Triangles;
            output.ModelBatches.push_back(record);
        }
        return 0;
    }

    llc::err_t addHighlight(EngineScene & output, const llc::SGNDFileContents & terrain,
                            int selectedX, int selectedZ) {
        if(selectedX < 0 || selectedZ < 0
        || selectedX >= static_cast<int>(output.Width)
        || selectedZ >= static_cast<int>(output.Depth)) return 0;
        const auto & tile = tileAt(terrain, static_cast<unsigned>(selectedX),
                                   static_cast<unsigned>(selectedZ));
        if(tile.SkinMapping.SkinIndexTop == -1) return 0;
        const float scale = terrain.Metrics.TileScale;
        const llc::n3f2_t points[] = {
            {0, tile.fHeight[0] / scale + .025f, 0},
            {1, tile.fHeight[1] / scale + .025f, 0},
            {0, tile.fHeight[2] / scale + .025f, 1},
            {1, tile.fHeight[3] / scale + .025f, 1}
        };
        const llc::n3f2_t normal = safeNormal(
            (points[1] - points[0]).Cross(points[2] - points[0]).Normalize(),
            llc::TILE_FACE_FACING_TOP);
        const llc::n2f2_t uvs[] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
        llc::SGeometryBuffers geometry{};
        for(unsigned i = 0; i < 4; ++i)
            if(geometry.Positions.push_back(points[i]) < 0
            || geometry.Normals.push_back(normal) < 0
            || geometry.TextureCoords.push_back(uvs[i]) < 0) return -1;
        if(geometry.PositionIndices.append({0, 2, 1, 1, 2, 3}) < 0) return -1;
        const llc::label name{"selected_tile"};
        EngineBatch record{};
        record.Direction = llc::TILE_FACE_FACING_TOP;
        record.SkinSubsets = 1;
        if(addMeshEntity(output, geometry, name,
            {static_cast<float>(selectedX), 0, static_cast<float>(selectedZ)},
            -1, false, record, true) < 0) return -1;
        output.HighlightEntity = record.Entity;
        return 0;
    }
}

llc::SCamera * activeCamera(EngineScene & scene) {
    return const_cast<llc::SCamera *>(activeCamera(static_cast<const EngineScene &>(scene)));
}

const llc::SCamera * activeCamera(const EngineScene & scene) {
    if(scene.CameraEntity == llc::EID_INVALID || !scene.Engine.Scene
    || scene.CameraEntity >= scene.Engine.Entities.size()) return nullptr;
    const llc::u2_t node = scene.Engine.Entities[scene.CameraEntity].RenderNode;
    if(node >= scene.Engine.Scene->RenderNodes.Cameras.size()) return nullptr;
    const auto & cameras = scene.Engine.Scene->RenderNodes.Cameras[node];
    return cameras && cameras->size() ? &(*cameras)[0] : nullptr;
}

llc::err_t orbitCamera(EngineScene & scene, float yaw, float zoom) {
    llc::SCamera * camera = activeCamera(scene);
    if(!camera || !std::isfinite(yaw) || !std::isfinite(zoom)) return -1;
    const float distance = std::max(scene.Width, scene.Depth) * 1.7f
        / std::clamp(zoom, .4f, 2.5f);
    camera->Target = {scene.Width * .5f, scene.Floor, scene.Depth * .5f};
    camera->Position = {camera->Target.x + std::sin(yaw) * distance,
                        camera->Target.y + distance * .65f,
                        camera->Target.z - std::cos(yaw) * distance};
    camera->Up = {0, 1, 0};
    camera->Front = (camera->Target - camera->Position).Normalized();
    camera->Right = camera->Up.Cross(camera->Front).Normalized();
    camera->NearFar = {.01f, std::max(1000.0f, distance * 8)};
    camera->Zoom = zoom;
    if(scene.Engine.SetPosition(scene.CameraEntity, camera->Position) < 0
    || scene.Engine.Update(0) < 0) return -1;
    return 0;
}

llc::err_t buildEngineScene(EngineScene & output, const llc::SGNDFileContents & terrain,
                            const llc::SRSMFileContents * model,
                            int selectedX, int selectedZ,
                            llc::view<const llc::img8bgra> terrainTextures) {
    const unsigned width = terrain.Metrics.Size.x, depth = terrain.Metrics.Size.y;
    if(!width || !depth || terrain.lstTileGeometryData.size()
        != static_cast<std::uint64_t>(width) * depth
    || !std::isfinite(terrain.Metrics.TileScale)
    || terrain.Metrics.TileScale <= 0) return -1;
    output.Width = width;
    output.Depth = depth;
    const auto & centerTile = tileAt(terrain, width / 2, depth / 2);
    output.Floor = centerTile.fHeight[0] / terrain.Metrics.TileScale;
    if(addTerrain(output, terrain, terrainTextures) < 0) return -1;
    if(model && addRsm(output, *model) < 0) return -1;
    if(addHighlight(output, terrain, selectedX, selectedZ) < 0) return -1;
    const llc::err_t cameraEntity = output.Engine.CreateCamera();
    if(cameraEntity < 0) return cameraEntity;
    output.CameraEntity = static_cast<llc::eid_t>(cameraEntity);
    const llc::vceid children = output.Engine.GetChildren(output.CameraEntity);
    for(unsigned i = 0; i < children.size(); ++i)
        if(output.Engine.SetHidden(children[i], true) < 0) return -1;
    return orbitCamera(output, .78f, 1.0f);
}
}
