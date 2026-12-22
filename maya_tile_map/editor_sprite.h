#pragma once

#include "engine_scene.h"

#include <array>

namespace maya_tile_map {
    struct SelectionMarker {
        llc::u2_t RenderNode = static_cast<llc::u2_t>(-1);
        std::array<llc::u2_t, 4> FrameMeshes{};
        llc::u2_t CurrentFrame = 0;
        double Elapsed = 0;

        bool ready() const { return RenderNode != static_cast<llc::u2_t>(-1); }
    };

    // A small atlas marker for the selected GND tile, attached to the engine scene.
    llc::err_t attachSelectionSprite(EngineScene & scene, const llc::SGNDFileContents & terrain,
                                     int selectedX, int selectedZ, SelectionMarker & marker);
    llc::err_t selectionSpriteSetFrame(llc::SEngineScene & scene, SelectionMarker & marker,
                                       llc::u2_t frame);
    llc::err_t selectionSpriteAdvance(llc::SEngineScene & scene, SelectionMarker & marker,
                                      double elapsedSeconds);
}
