#pragma once

#include "llc_ro_gnd.h"

#include <filesystem>

namespace maya_tile_map {
    bool sculptConnectedTile(llc::SGNDFileContents & terrain, unsigned x, unsigned z, float deltaWorld);
    bool exportTerrainObj(const llc::SGNDFileContents & terrain, int selectedX, int selectedZ,
                          int edits, const std::filesystem::path & path);
}
