#include "editor_sprite.h"

#include "llc_engine_shader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace maya_tile_map {
namespace {
llc::err_t prepareMarkerFrames(llc::SEngineScene & scene, llc::u2_t nodeIndex,
                                SelectionMarker & marker) {
    if(!scene.Graphics || nodeIndex >= scene.RenderNodes.size()) return -1;
    const auto & node = scene.RenderNodes[nodeIndex];
    auto & graphics = *scene.Graphics;
    if(node.Mesh >= graphics.Meshes.size() || !graphics.Meshes[node.Mesh]
    || graphics.Meshes[node.Mesh]->GeometryBuffers.size() < 4) return -1;
    const llc::u2_t sourceUV = graphics.Meshes[node.Mesh]->GeometryBuffers[3];
    if(sourceUV >= graphics.Buffers.size() || !graphics.Buffers[sourceUV]
    || graphics.Buffers[sourceUV]->Data.size() != 4 * sizeof(llc::n2f2_t)) return -1;
    const auto & uv = *graphics.Buffers[sourceUV];

    std::array<llc::u2_t, 4> frameMeshes{};
    for(llc::u2_t frame = 0; frame < frameMeshes.size(); ++frame) {
        const llc::err_t meshIndex = graphics.Meshes.Clone(node.Mesh);
        if(meshIndex < 0) return meshIndex;
        const llc::err_t uvIndex = graphics.Buffers.Clone(sourceUV);
        if(uvIndex < 0) return uvIndex;
        auto & frameUV = *graphics.Buffers[static_cast<llc::u2_t>(uvIndex)];
        for(llc::u2_t i = 0; i < 4; ++i) {
            llc::n2f2_t coord{};
            std::memcpy(&coord, &uv.Data[i * sizeof(coord)], sizeof(coord));
            coord = {(frame % 2) * .5f + coord.x * .5f,
                     (frame / 2) * .5f + coord.y * .5f};
            std::memcpy(&frameUV.Data[i * sizeof(coord)], &coord, sizeof(coord));
        }
        graphics.Meshes[static_cast<llc::u2_t>(meshIndex)]->GeometryBuffers[3] =
            static_cast<llc::u2_t>(uvIndex);
        frameMeshes[frame] = static_cast<llc::u2_t>(meshIndex);
    }
    marker.FrameMeshes = frameMeshes;
    marker.RenderNode = nodeIndex;
    return selectionSpriteSetFrame(scene, marker, 0);
}
}

llc::err_t selectionSpriteSetFrame(llc::SEngineScene & scene, SelectionMarker & marker,
                                   llc::u2_t frame) {
    if(!marker.ready() || frame >= marker.FrameMeshes.size()
    || marker.RenderNode >= scene.RenderNodes.size() || !scene.Graphics
    || marker.FrameMeshes[frame] >= scene.Graphics->Meshes.size()) return -1;
    scene.RenderNodes[marker.RenderNode].Mesh = marker.FrameMeshes[frame];
    marker.CurrentFrame = frame;
    return 0;
}

llc::err_t selectionSpriteAdvance(llc::SEngineScene & scene, SelectionMarker & marker,
                                  double elapsedSeconds) {
    if(!marker.ready() || !std::isfinite(elapsedSeconds) || elapsedSeconds < 0
    || !std::isfinite(marker.Elapsed) || marker.Elapsed < 0) return -1;
    constexpr double framePeriod = 1.0 / 3.0;
    const double total = marker.Elapsed + elapsedSeconds;
    if(!std::isfinite(total)) return -1;
    const double steps = std::floor(total / framePeriod);
    marker.Elapsed = std::fmod(total, framePeriod);
    if(steps < 1) return 0;
    const auto advance = static_cast<llc::u2_t>(std::fmod(steps, 4.0));
    return selectionSpriteSetFrame(scene, marker, (marker.CurrentFrame + advance) % 4);
}

llc::err_t attachSelectionSprite(EngineScene & scene, const llc::SGNDFileContents & terrain,
                                 int selectedX, int selectedZ, SelectionMarker & marker) {
    if(selectedX < 0 || selectedZ < 0
    || selectedX >= static_cast<int>(terrain.Metrics.Size.x)
    || selectedZ >= static_cast<int>(terrain.Metrics.Size.y)) return 0;
    const auto & tile = terrain.lstTileGeometryData[
        static_cast<unsigned>(selectedZ) * terrain.Metrics.Size.x + static_cast<unsigned>(selectedX)];
    if(tile.SkinMapping.SkinIndexTop == -1) return 0;

    llc::SGeometryBuffers geometry{};
    const llc::n3f2_t positions[] = {
        {-.38f, 0, -.38f}, {.38f, 0, -.38f},
        {-.38f, 0, .38f}, {.38f, 0, .38f}
    };
    const llc::n2f2_t uvs[] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for(unsigned i = 0; i < 4; ++i)
        if(geometry.Positions.push_back(positions[i]) < 0
        || geometry.Normals.push_back({0, -1, 0}) < 0
        || geometry.TextureCoords.push_back(uvs[i]) < 0) return -1;
    if(geometry.PositionIndices.append({0, 2, 1, 1, 2, 3}) < 0) return -1;

    llc::SEngine & engine = scene.Engine;
    const llc::label name{"selected_tile_sprite"};
    const llc::err_t node = engine.Scene->CreateRenderNode(geometry, name, true);
    if(node < 0) return node;
    const llc::err_t entity = engine.Entities.Create();
    if(entity < 0) return entity;
    engine.Entities.Names[entity] = name;
    engine.Entities[entity].RenderNode = static_cast<llc::u2_t>(node);
    const llc::err_t body = engine.Integrator.Create();
    if(body < 0) return body;
    engine.Entities[entity].RigidBody = static_cast<llc::u2_t>(body);
    const float height = tile.fHeight[0] / terrain.Metrics.TileScale + .42f;
    if(engine.SetPhysicsActive(entity, false) < 0
    || engine.SetPosition(entity, {selectedX + .5f, height, selectedZ + .5f}) < 0
    || engine.SetShader(entity, llc::psHidden, "psHidden") < 0
    || engine.Update(0) < 0) return -1;

    const auto & renderNode = engine.Scene->RenderNodes[node];
    auto & skin = *engine.Scene->Graphics->Skins[renderNode.Skin];
    if(!skin.Textures.size()) return -1;
    auto & surface = *engine.Scene->Graphics->Surfaces[skin.Textures[0]];
    surface.Desc.Dimensions = {64, 64};
    if(surface.Data.resize(64 * 64 * sizeof(llc::bgra)) < 0) return -1;
    auto * pixels = reinterpret_cast<llc::bgra *>(surface.Data.begin());
    std::fill_n(pixels, 64 * 64, llc::bgra{0, 0, 0, 0});
    constexpr std::array<llc::bgra, 4> colors = {
        llc::bgra{72, 181, 255, 238}, llc::bgra{232, 198, 76, 238},
        llc::bgra{226, 113, 225, 238}, llc::bgra{109, 230, 131, 238}
    };
    for(unsigned frame = 0; frame < colors.size(); ++frame)
        for(int y = 0; y < 32; ++y)
            for(int x = 0; x < 32; ++x) {
                const int radius = std::abs(x - 15) + std::abs(y - 15);
                if(radius > 12) continue;
                llc::bgra color = radius < 4 ? llc::bgra{255, 255, 255, 246} : colors[frame];
                const unsigned atlasX = (frame % 2) * 32 + static_cast<unsigned>(x);
                const unsigned atlasY = (frame / 2) * 32 + static_cast<unsigned>(y);
                pixels[atlasY * 64 + atlasX] = color;
            }

    skin.Material.Color.Diffuse.a = .999f;
    return prepareMarkerFrames(*engine.Scene, static_cast<llc::u2_t>(node), marker);
}
}
