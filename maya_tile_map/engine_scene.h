#pragma once

#include "llc_engine.h"
#include "llc_img_color.h"
#include "llc_ro_gnd.h"
#include "llc_ro_rsm.h"

#include <cstdint>
#include <vector>

namespace maya_tile_map {
    struct EngineBatch {
        llc::label Name{};
        unsigned ChunkX = 0;
        unsigned ChunkZ = 0;
        int Direction = 0;
        int Texture = -1;
        int RSMNodeIndex = -1;
        // Contiguous source-skin runs inside this texture batch; one mesh draws all runs.
        unsigned SkinSubsets = 0;
        unsigned Triangles = 0;
        llc::eid_t Entity = llc::EID_INVALID;
        llc::u2_t RenderNode = static_cast<llc::u2_t>(-1);
    };

    // Build into a fresh instance, then replace the editor's previous scene on success.
    struct EngineScene {
        llc::SEngine Engine{};
        llc::eid_t CameraEntity = llc::EID_INVALID;
        llc::eid_t HighlightEntity = llc::EID_INVALID;
        llc::eid_t ModelRootEntity = llc::EID_INVALID;
        std::vector<llc::eid_t> ModelEntitiesByNode;
        float ModelScale = 1.0f;
        bool ModelAnimationSupported = false;
        std::vector<EngineBatch> TerrainBatches;
        std::vector<EngineBatch> ModelBatches;
        std::uint64_t TerrainTriangles = 0;
        std::uint64_t ModelTriangles = 0;
        unsigned Width = 0;
        unsigned Depth = 0;
        float Floor = 0;
    };

    llc::err_t buildEngineScene(EngineScene & output, const llc::SGNDFileContents & terrain,
                                const llc::SRSMFileContents * model = nullptr,
                                int selectedX = -1, int selectedZ = -1,
                                llc::view<const llc::img8bgra> terrainTextures = {});
    llc::SCamera * activeCamera(EngineScene & scene);
    const llc::SCamera * activeCamera(const EngineScene & scene);
    llc::err_t orbitCamera(EngineScene & scene, float yaw, float zoom);
}
