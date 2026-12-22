#pragma once

#include "engine_scene.h"
#include "llc_engine_sprite.h"

namespace maya_tile_map {
    // A small atlas marker for the selected GND tile, attached to the engine scene.
    llc::err_t attachSelectionSprite(EngineScene & scene, const llc::SGNDFileContents & terrain,
                                     int selectedX, int selectedZ, llc::SEngineSprite & sprite);
}
