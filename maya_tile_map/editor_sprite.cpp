#include "editor_sprite.h"

#include "llc_engine_shader.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace maya_tile_map {
llc::err_t attachSelectionSprite(EngineScene & scene, const llc::SGNDFileContents & terrain,
                                 int selectedX, int selectedZ, llc::SEngineSprite & sprite) {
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

    sprite.RenderNode = static_cast<llc::u2_t>(node);
    sprite.FrameSize = {32, 32};
    sprite.FrameColumns = 2;
    sprite.FrameOffset = 0;
    sprite.FrameCount = 4;
    sprite.FrameRate = 3;
    sprite.Alpha = true;
    return llc::spritePrepareFrames(*engine.Scene, sprite);
}
}
