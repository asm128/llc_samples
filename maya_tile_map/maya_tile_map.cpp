#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#undef WIN32_LEAN_AND_MEAN
#undef NOMINMAX

#include "fixtures.h"
#include "terrain_mesh.h"
#include "llc_ro_gnd.h"
#include "llc_ro_rsm.h"
#include "llc_ro_rsw.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace maya_tile_map {
namespace {
    constexpr COLORREF background = RGB(26, 30, 38);
    constexpr COLORREF panel = RGB(37, 42, 51);
    constexpr COLORREF panelBorder = RGB(67, 75, 89);
    constexpr COLORREF textMain = RGB(226, 233, 239);
    constexpr COLORREF textMuted = RGB(149, 160, 174);
    constexpr COLORREF accent = RGB(248, 178, 78);

    struct TileShape {
        std::array<POINT, 4> corners{};
        unsigned x = 0;
        unsigned z = 0;
    };

    struct App {
        llc::SGNDFileContents gnd{};
        llc::SRSMFileContents rsm{};
        llc::SRSWFileContents rsw{};
        bool hasGnd = false;
        bool hasRsm = false;
        std::string gndName = "Generated terrain";
        std::string rsmName = "Generated pyramid";
        std::string status = "Click a tile to select it. E/Q raises or lowers it. Right-drag orbits.";
        int selectedX = 2;
        int selectedZ = 3;
        int edits = 0;
        std::filesystem::path exportOnEdit;
        std::filesystem::path captureInitial;
        std::filesystem::path captureOnEdit;
        bool capturedInitial = false;
        int capturedEditCount = 0;
        float yaw = 0.78f;
        float zoom = 1.0f;
        bool orbiting = false;
        int orbitStart = 0;
        std::vector<TileShape> tiles;
        RECT viewport{};
        RECT openGnd{};
        RECT openRsm{};
        RECT openRsw{};
        RECT demo{};
        RECT raise{};
        RECT lower{};
        RECT exportObj{};
    };

    RECT rect(int left, int top, int right, int bottom) { return {left, top, right, bottom}; }
    bool inside(RECT bounds, POINT point) { return PtInRect(&bounds, point) != 0; }
    float worldHeight(const App & app, float raw) { return raw / app.gnd.Metrics.TileScale; }

    bool readBytes(const std::filesystem::path & path, std::vector<std::uint8_t> & out) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if(!file) return false;
        const auto count = file.tellg();
        if(count < 0 || count > 128 * 1024 * 1024) return false;
        out.resize(static_cast<std::size_t>(count));
        file.seekg(0);
        if(!out.empty()) file.read(reinterpret_cast<char *>(out.data()), count);
        return static_cast<bool>(file);
    }

    template<typename T> void replaceParsed(T & target, T && parsed) noexcept {
        static_assert(std::is_nothrow_move_constructible_v<T>);
        std::destroy_at(&target);
        std::construct_at(&target, std::move(parsed));
    }

    bool parseGnd(const std::vector<std::uint8_t> & bytes, llc::SGNDFileContents & parsed) {
        if(bytes.empty() || bytes.size() > UINT32_MAX) return false;
        llc::vu0_t input{const_cast<llc::u0_t *>(bytes.data()), static_cast<llc::u2_t>(bytes.size())};
        if(llc::gndFileLoad(parsed, input) < 0) return false;
        const auto width = parsed.Metrics.Size.x, depth = parsed.Metrics.Size.y;
        const float tileScale = parsed.Metrics.TileScale;
        if(!width || !depth || width > 512 || depth > 512
        || parsed.lstTileGeometryData.size() != width * depth
        || !std::isfinite(tileScale) || tileScale <= 0 || tileScale > 1000) return false;
        for(const auto & tile : parsed.lstTileGeometryData)
            for(float height : tile.fHeight)
                if(!std::isfinite(height) || std::abs(height / tileScale) > 1000) return false;
        return true;
    }

    bool parseRsm(const std::vector<std::uint8_t> & bytes, llc::SRSMFileContents & parsed) {
        if(bytes.empty() || bytes.size() > UINT32_MAX) return false;
        llc::vu0_t input{const_cast<llc::u0_t *>(bytes.data()), static_cast<llc::u2_t>(bytes.size())};
        if(llc::rsmFileLoad(parsed, input) < 0) return false;
        for(const auto & node : parsed.Nodes)
            for(const auto & v : node.Vertices)
                if(!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)
                || std::abs(v.x) > 100000 || std::abs(v.y) > 100000 || std::abs(v.z) > 100000)
                    return false;
        return true;
    }

    void commitGnd(App & app, llc::SGNDFileContents && parsed, std::string label) {
        const auto width = parsed.Metrics.Size.x, depth = parsed.Metrics.Size.y;
        replaceParsed(app.gnd, std::move(parsed));
        app.hasGnd = true;
        app.gndName = std::move(label);
        const unsigned visibleWidth = std::min<unsigned>(width, 64);
        const unsigned visibleDepth = std::min<unsigned>(depth, 64);
        const unsigned startX = (width - visibleWidth) / 2;
        const unsigned startZ = (depth - visibleDepth) / 2;
        app.selectedX = static_cast<int>(startX + std::min(visibleWidth - 1, 2U));
        app.selectedZ = static_cast<int>(startZ + std::min(visibleDepth - 1, 3U));
        const auto hasTop = [&](unsigned x, unsigned z) {
            return app.gnd.lstTileGeometryData[z * width + x].SkinMapping.SkinIndexTop != -1;
        };
        if(!hasTop(static_cast<unsigned>(app.selectedX), static_cast<unsigned>(app.selectedZ))) {
            app.selectedX = -1;
            app.selectedZ = -1;
            for(unsigned z = startZ; z < startZ + visibleDepth && app.selectedX < 0; ++z)
                for(unsigned x = startX; x < startX + visibleWidth; ++x)
                    if(hasTop(x, z)) {
                        app.selectedX = static_cast<int>(x);
                        app.selectedZ = static_cast<int>(z);
                        break;
                    }
        }
        app.edits = 0;
        app.status = "GND loaded. Select a tile, then use Raise or Lower.";
    }

    void commitRsm(App & app, llc::SRSMFileContents && parsed, std::string label) {
        replaceParsed(app.rsm, std::move(parsed));
        app.hasRsm = true;
        app.rsmName = std::move(label);
        app.status = "RSM loaded. Orbit the viewport with the right mouse button.";
    }

    bool loadGnd(App & app, const std::vector<std::uint8_t> & bytes, std::string label) {
        llc::SGNDFileContents parsed{};
        if(!parseGnd(bytes, parsed)) return false;
        commitGnd(app, std::move(parsed), std::move(label));
        return true;
    }

    bool loadRsm(App & app, const std::vector<std::uint8_t> & bytes, std::string label) {
        llc::SRSMFileContents parsed{};
        if(!parseRsm(bytes, parsed)) return false;
        commitRsm(app, std::move(parsed), std::move(label));
        return true;
    }

    bool loadDemo(App & app) {
        const auto gnd = makeGndFixture(), rsm = makeRsmFixture();
        llc::SGNDFileContents parsedGnd{};
        llc::SRSMFileContents parsedRsm{};
        if(!parseGnd(gnd, parsedGnd) || !parseRsm(rsm, parsedRsm)) return false;
        commitGnd(app, std::move(parsedGnd), "Generated terrain");
        commitRsm(app, std::move(parsedRsm), "Generated pyramid");
        return true;
    }

    std::string fixedName(const char * data, std::size_t capacity) {
        const auto end = static_cast<const char *>(std::memchr(data, 0, capacity));
        return {data, end ? end : data + capacity};
    }

    bool loadGndFile(App & app, const std::filesystem::path & path) {
        std::vector<std::uint8_t> bytes;
        return readBytes(path, bytes) && loadGnd(app, bytes, path.filename().string());
    }
    bool loadRsmFile(App & app, const std::filesystem::path & path) {
        std::vector<std::uint8_t> bytes;
        return readBytes(path, bytes) && loadRsm(app, bytes, path.filename().string());
    }
    bool loadRswFile(App & app, const std::filesystem::path & path) {
        std::vector<std::uint8_t> bytes;
        if(!readBytes(path, bytes) || bytes.empty() || bytes.size() > UINT32_MAX) return false;
        llc::vcu0_t input{bytes.data(), static_cast<llc::u2_t>(bytes.size())};
        llc::SRSWFileContents parsedRsw{};
        if(llc::rswFileLoad(parsedRsw, input) < 0) return false;
        const std::filesystem::path base = path.parent_path();
        const std::string gndName = fixedName(parsedRsw.GNDFilename, sizeof(parsedRsw.GNDFilename));
        llc::SGNDFileContents parsedGnd{};
        if(gndName.empty() || !readBytes(base / gndName, bytes) || !parseGnd(bytes, parsedGnd)) return false;
        llc::SRSMFileContents parsedRsm{};
        bool modelLoaded = false;
        std::string modelName;
        if(parsedRsw.RSWModels.size()) {
            modelName = fixedName(parsedRsw.RSWModels[0].Filename, sizeof(parsedRsw.RSWModels[0].Filename));
            if(!modelName.empty()) {
                const auto modelPath = base / "model" / modelName;
                if(readBytes(modelPath, bytes)) {
                    llc::SRSMFileContents candidate{};
                    if(parseRsm(bytes, candidate)) {
                        replaceParsed(parsedRsm, std::move(candidate));
                        modelLoaded = true;
                    }
                }
                if(!modelLoaded && readBytes(base / modelName, bytes)) {
                    llc::SRSMFileContents candidate{};
                    if(parseRsm(bytes, candidate)) {
                        replaceParsed(parsedRsm, std::move(candidate));
                        modelLoaded = true;
                    }
                }
                if(!modelLoaded) return false;
            }
        }
        replaceParsed(app.rsw, std::move(parsedRsw));
        commitGnd(app, std::move(parsedGnd), gndName);
        if(modelLoaded) commitRsm(app, std::move(parsedRsm), modelName);
        else {
            llc::SRSMFileContents empty{};
            replaceParsed(app.rsm, std::move(empty));
            app.hasRsm = false;
            app.rsmName = "No model in RSW";
        }
        app.status = modelLoaded ? "RSW scene and first model loaded from " + path.filename().string()
                                 : "RSW terrain loaded; no model was listed.";
        return true;
    }

    std::filesystem::path chooseFile(HWND window, const char * filter) {
        char path[MAX_PATH] = {};
        OPENFILENAMEA dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = window;
        dialog.lpstrFilter = filter;
        dialog.lpstrFile = path;
        dialog.nMaxFile = MAX_PATH;
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        return GetOpenFileNameA(&dialog) ? std::filesystem::path(path) : std::filesystem::path{};
    }

    std::filesystem::path chooseExport(HWND window) {
        char path[MAX_PATH] = "edited_terrain.obj";
        OPENFILENAMEA dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = window;
        dialog.lpstrFilter = "Wavefront OBJ (*.obj)\0*.obj\0All files\0*.*\0\0";
        dialog.lpstrFile = path;
        dialog.nMaxFile = MAX_PATH;
        dialog.lpstrDefExt = "obj";
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        return GetSaveFileNameA(&dialog) ? std::filesystem::path(path) : std::filesystem::path{};
    }

    bool exportObj(const App & app, const std::filesystem::path & path) {
        if(!app.hasGnd) return false;
        return exportTerrainObj(app.gnd, app.selectedX, app.selectedZ, app.edits, path);
    }

    void fill(HDC dc, RECT bounds, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(dc, &bounds, brush);
        DeleteObject(brush);
    }
    void outline(HDC dc, RECT bounds, COLORREF color) {
        HPEN pen = CreatePen(PS_SOLID, 1, color);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
        SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
    }
    void label(HDC dc, RECT bounds, const std::string & value, COLORREF color, UINT alignment = DT_LEFT) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color);
        DrawTextA(dc, value.c_str(), -1, &bounds, alignment | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }
    void button(HDC dc, RECT bounds, const char * title, bool strong = false) {
        fill(dc, bounds, strong ? RGB(111, 79, 45) : RGB(53, 60, 71));
        outline(dc, bounds, strong ? accent : panelBorder);
        label(dc, bounds, title, strong ? RGB(255, 229, 185) : textMain, DT_CENTER);
    }
    void polygon(HDC dc, const POINT * points, int count, COLORREF fillColor, COLORREF strokeColor, int width = 1) {
        HBRUSH brush = CreateSolidBrush(fillColor);
        HPEN pen = CreatePen(PS_SOLID, width, strokeColor);
        HGDIOBJ oldBrush = SelectObject(dc, brush), oldPen = SelectObject(dc, pen);
        Polygon(dc, points, count);
        SelectObject(dc, oldBrush); SelectObject(dc, oldPen);
        DeleteObject(brush); DeleteObject(pen);
    }

    POINT project(const App & app, float x, float y, float z, float scale) {
        const float width = static_cast<float>(app.gnd.Metrics.Size.x);
        const float depth = static_cast<float>(app.gnd.Metrics.Size.y);
        x -= width * 0.5f; z -= depth * 0.5f;
        const float c = std::cos(app.yaw), s = std::sin(app.yaw);
        const float horizontal = x * c - z * s;
        const float distance = x * s + z * c;
        const float cx = (app.viewport.left + app.viewport.right) * 0.5f;
        const float cy = (app.viewport.top + app.viewport.bottom) * 0.54f;
        const float px = std::clamp(cx + horizontal * scale * 1.28f, -32000.0f, 32000.0f);
        const float py = std::clamp(cy + distance * scale * 0.63f - y * scale * 1.17f, -32000.0f, 32000.0f);
        return {static_cast<LONG>(std::lround(px)), static_cast<LONG>(std::lround(py))};
    }

    float terrainScale(const App & app) {
        const unsigned width = std::min<unsigned>(app.gnd.Metrics.Size.x, 64);
        const unsigned depth = std::min<unsigned>(app.gnd.Metrics.Size.y, 64);
        const float available = static_cast<float>(std::min(app.viewport.right - app.viewport.left,
                                                            app.viewport.bottom - app.viewport.top));
        return std::clamp(available / static_cast<float>(std::max(width, depth) * 2 + 5),
                          4.0f, 42.0f) * app.zoom;
    }

    void drawTerrain(HDC dc, App & app) {
        app.tiles.clear();
        if(!app.hasGnd) return;
        const unsigned width = std::min<unsigned>(app.gnd.Metrics.Size.x, 64);
        const unsigned depth = std::min<unsigned>(app.gnd.Metrics.Size.y, 64);
        const unsigned startX = (app.gnd.Metrics.Size.x - width) / 2;
        const unsigned startZ = (app.gnd.Metrics.Size.y - depth) / 2;
        const float scale = terrainScale(app);
        for(unsigned z = startZ; z < startZ + depth; ++z) {
            for(unsigned x = startX; x < startX + width; ++x) {
                const auto & tile = app.gnd.lstTileGeometryData[z * app.gnd.Metrics.Size.x + x];
                const float h0 = worldHeight(app, tile.fHeight[0]), h1 = worldHeight(app, tile.fHeight[1]);
                const float h2 = worldHeight(app, tile.fHeight[2]), h3 = worldHeight(app, tile.fHeight[3]);
                const POINT nw = project(app, static_cast<float>(x), h0, static_cast<float>(z), scale);
                const POINT ne = project(app, static_cast<float>(x + 1), h1, static_cast<float>(z), scale);
                const POINT sw = project(app, static_cast<float>(x), h2, static_cast<float>(z + 1), scale);
                const POINT se = project(app, static_cast<float>(x + 1), h3, static_cast<float>(z + 1), scale);
                const float height = (h0 + h1 + h2 + h3) * 0.25f;
                const int tint = std::clamp(static_cast<int>(height * 13.0f), -20, 40);
                const COLORREF top = RGB(68 + tint / 3, 112 + tint, 104 + tint / 2);
                if(tile.SkinMapping.SkinIndexRight != -1) {
                    const auto * next = z + 1 < app.gnd.Metrics.Size.y
                        ? &app.gnd.lstTileGeometryData[(z + 1) * app.gnd.Metrics.Size.x + x] : nullptr;
                    const POINT south[] = {sw, se,
                        project(app, static_cast<float>(x + 1), next ? worldHeight(app, next->fHeight[1]) : 0.0f, static_cast<float>(z + 1), scale),
                        project(app, static_cast<float>(x), next ? worldHeight(app, next->fHeight[0]) : 0.0f, static_cast<float>(z + 1), scale)};
                    polygon(dc, south, 4, RGB(48 + tint / 3, 75 + tint / 2, 72 + tint / 2), RGB(32, 64, 64));
                }
                if(tile.SkinMapping.SkinIndexFront != -1) {
                    const auto * next = x + 1 < app.gnd.Metrics.Size.x
                        ? &app.gnd.lstTileGeometryData[z * app.gnd.Metrics.Size.x + x + 1] : nullptr;
                    const POINT east[] = {ne, se,
                        project(app, static_cast<float>(x + 1), next ? worldHeight(app, next->fHeight[2]) : 0.0f, static_cast<float>(z + 1), scale),
                        project(app, static_cast<float>(x + 1), next ? worldHeight(app, next->fHeight[0]) : 0.0f, static_cast<float>(z), scale)};
                    polygon(dc, east, 4, RGB(37 + tint / 3, 66 + tint / 2, 67 + tint / 2), RGB(32, 64, 64));
                }
                if(tile.SkinMapping.SkinIndexTop != -1) {
                    const POINT topPoints[] = {nw, ne, se, sw};
                    polygon(dc, topPoints, 4, top, RGB(50, 89, 89));
                    app.tiles.push_back({{nw, ne, se, sw}, x, z});
                }
            }
        }
        if(app.selectedX >= 0 && app.selectedZ >= 0) {
            for(const auto & tile : app.tiles) {
                if(static_cast<int>(tile.x) != app.selectedX || static_cast<int>(tile.z) != app.selectedZ) continue;
                HPEN pen = CreatePen(PS_SOLID, 3, accent);
                HGDIOBJ oldPen = SelectObject(dc, pen);
                HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                Polygon(dc, tile.corners.data(), 4);
                SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
                break;
            }
        }
    }

    void drawModel(HDC dc, const App & app) {
        if(!app.hasGnd || !app.hasRsm || !app.rsm.Nodes.size()) return;
        const auto & node = app.rsm.Nodes[0];
        if(!node.Vertices.size() || !node.Faces.size()) return;
        const float scale = terrainScale(app);
        const float centerX = static_cast<float>(app.gnd.Metrics.Size.x) * 0.5f;
        const float centerZ = static_cast<float>(app.gnd.Metrics.Size.y) * 0.5f;
        const unsigned centerTile = std::min<unsigned>(app.gnd.lstTileGeometryData.size() - 1,
            static_cast<unsigned>(centerZ) * app.gnd.Metrics.Size.x + static_cast<unsigned>(centerX));
        const float floorHeight = worldHeight(app, app.gnd.lstTileGeometryData[centerTile].fHeight[0]) + 0.1f;
        float minX = node.Vertices[0].x, minY = node.Vertices[0].y, minZ = node.Vertices[0].z;
        float maxX = minX, maxY = minY, maxZ = minZ;
        for(const auto & v : node.Vertices) {
            minX = std::min(minX, v.x); minY = std::min(minY, v.y); minZ = std::min(minZ, v.z);
            maxX = std::max(maxX, v.x); maxY = std::max(maxY, v.y); maxZ = std::max(maxZ, v.z);
        }
        const float span = std::max({maxX - minX, maxY - minY, maxZ - minZ, 0.001f});
        const float normalize = 2.4f / span;
        const float baseX = (minX + maxX) * 0.5f, baseZ = (minZ + maxZ) * 0.5f;
        for(unsigned i = 0; i < node.Faces.size(); ++i) {
            const auto & face = node.Faces[i];
            POINT points[3]{};
            bool valid = true;
            for(unsigned corner = 0; corner < 3; ++corner) {
                const int index = face.Vertices[corner];
                if(index < 0 || static_cast<unsigned>(index) >= node.Vertices.size()) { valid = false; break; }
                const auto & v = node.Vertices[index];
                points[corner] = project(app, centerX + (v.x - baseX) * normalize,
                    floorHeight + (v.y - minY) * normalize, centerZ + (v.z - baseZ) * normalize, scale);
            }
            if(valid) polygon(dc, points, 3,
                (i % 2) ? RGB(147, 110, 180) : RGB(113, 84, 154), RGB(222, 192, 241), 2);
        }
        const POINT tag = project(app, centerX, floorHeight + 2.7f, centerZ, scale);
        label(dc, rect(tag.x - 78, tag.y - 24, tag.x + 78, tag.y - 2), "RSM model", RGB(233, 206, 245), DT_CENTER);
    }

    void drawApp(HDC dc, App & app, int width, int height) {
        fill(dc, rect(0, 0, width, height), background);
        app.viewport = rect(190, 67, std::max(191, width - 274), std::max(68, height - 57));
        fill(dc, rect(0, 0, width, 58), panel);
        fill(dc, rect(0, 58, 179, height - 47), panel);
        fill(dc, rect(width - 260, 58, width, height - 47), panel);
        fill(dc, rect(0, height - 47, width, height), RGB(30, 35, 44));
        outline(dc, app.viewport, panelBorder);
        label(dc, rect(19, 8, 194, 32), "MAYA  /  TILE MAP", RGB(240, 206, 148));
        label(dc, rect(19, 32, 188, 51), "GND + RSM scene editor", textMuted);

        app.openGnd = rect(204, 12, 310, 46);
        app.openRsm = rect(319, 12, 425, 46);
        app.openRsw = rect(434, 12, 540, 46);
        app.demo = rect(549, 12, 653, 46);
        button(dc, app.openGnd, "Open GND"); button(dc, app.openRsm, "Open RSM");
        button(dc, app.openRsw, "Open RSW"); button(dc, app.demo, "Demo scene", true);

        label(dc, rect(17, 82, 170, 107), "SCENE", accent);
        label(dc, rect(17, 119, 170, 141), "Terrain", textMuted);
        label(dc, rect(17, 143, 172, 169), app.gndName, textMain);
        label(dc, rect(17, 189, 170, 211), "Model", textMuted);
        label(dc, rect(17, 213, 172, 239), app.rsmName, textMain);
        label(dc, rect(17, 272, 172, 295), "VIEWPORT", accent);
        label(dc, rect(17, 303, 173, 330), "Right drag   Orbit", textMuted);
        label(dc, rect(17, 330, 173, 357), "Mouse wheel  Zoom", textMuted);
        label(dc, rect(17, 357, 173, 384), "Click tile   Select", textMuted);
        label(dc, rect(17, 384, 173, 411), "E / Q       Sculpt", textMuted);

        if(app.hasGnd) { drawTerrain(dc, app); drawModel(dc, app); }
        else label(dc, app.viewport, "Open a GND file or load the demo scene", textMuted, DT_CENTER);

        const int right = width - 247;
        label(dc, rect(right, 79, width - 16, 108), "TILE INSPECTOR", accent);
        label(dc, rect(right, 122, width - 16, 149), "Selected tile", textMuted);
        label(dc, rect(right, 151, width - 16, 182),
            std::to_string(app.selectedX) + " , " + std::to_string(app.selectedZ), textMain);
        float tileHeight = 0;
        if(app.hasGnd && app.selectedX >= 0 && app.selectedZ >= 0
        && static_cast<unsigned>(app.selectedX) < app.gnd.Metrics.Size.x
        && static_cast<unsigned>(app.selectedZ) < app.gnd.Metrics.Size.y)
            tileHeight = worldHeight(app, app.gnd.lstTileGeometryData[static_cast<unsigned>(app.selectedZ) * app.gnd.Metrics.Size.x
                                                    + static_cast<unsigned>(app.selectedX)].fHeight[0]);
        label(dc, rect(right, 190, width - 16, 217), "Height (world units)", textMuted);
        const auto formattedHeight = std::to_string(tileHeight);
        label(dc, rect(right, 218, width - 16, 249), formattedHeight.substr(0, formattedHeight.find('.') + 3), textMain);
        app.raise = rect(right, 269, width - 18, 306);
        app.lower = rect(right, 317, width - 18, 354);
        button(dc, app.raise, "Raise tile  +0.5 world", true);
        button(dc, app.lower, "Lower tile  -0.5 world");
        label(dc, rect(right, 379, width - 18, 406), "Edits in session", textMuted);
        label(dc, rect(right, 405, width - 18, 431), std::to_string(app.edits), textMain);
        app.exportObj = rect(right, 456, width - 18, 494);
        button(dc, app.exportObj, "Export edited OBJ");
        label(dc, rect(15, height - 43, width - 20, height - 4), app.status, textMuted);
    }

    bool captureAppFrame(HDC target, App & app, int width, int height, const std::filesystem::path & path) {
        if(width <= 0 || height <= 0 || width > 8192 || height > 8192) return false;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        HDC memory = CreateCompatibleDC(target);
        if(!memory) return false;
        void * pixels = nullptr;
        HBITMAP bitmap = CreateDIBSection(memory, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if(!bitmap || !pixels) {
            if(bitmap) DeleteObject(bitmap);
            DeleteDC(memory);
            return false;
        }
        HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
        HFONT font = CreateFontA(17, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
        HGDIOBJ oldFont = SelectObject(memory, font);
        drawApp(memory, app, width, height);
        GdiFlush();
        const DWORD pixelBytes = static_cast<DWORD>(static_cast<std::uint64_t>(width) * height * 4);
        BITMAPFILEHEADER file{};
        file.bfType = 0x4D42;
        file.bfOffBits = sizeof(file) + sizeof(BITMAPINFOHEADER);
        file.bfSize = file.bfOffBits + pixelBytes;
        info.bmiHeader.biSizeImage = pixelBytes;
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if(out) {
            out.write(reinterpret_cast<const char *>(&file), sizeof(file));
            out.write(reinterpret_cast<const char *>(&info.bmiHeader), sizeof(info.bmiHeader));
            out.write(reinterpret_cast<const char *>(pixels), pixelBytes);
        }
        const bool saved = static_cast<bool>(out);
        SelectObject(memory, oldFont);
        SelectObject(memory, oldBitmap);
        if(font) DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(memory);
        return saved;
    }

    bool pointInTile(const TileShape & tile, POINT point) {
        HRGN region = CreatePolygonRgn(tile.corners.data(), 4, WINDING);
        const bool result = PtInRegion(region, point.x, point.y) != 0;
        DeleteObject(region);
        return result;
    }

    void adjustTile(App & app, float delta) {
        if(!app.hasGnd || app.selectedX < 0 || app.selectedZ < 0) return;
        const unsigned x = static_cast<unsigned>(app.selectedX), z = static_cast<unsigned>(app.selectedZ);
        if(x >= app.gnd.Metrics.Size.x || z >= app.gnd.Metrics.Size.y) return;
        if(!sculptConnectedTile(app.gnd, x, z, delta)) return;
        ++app.edits;
        app.status = std::string(delta > 0 ? "Raised" : "Lowered") + " tile ("
            + std::to_string(x) + ", " + std::to_string(z) + ") by 0.5 world units.";
        if(!app.exportOnEdit.empty() && !exportObj(app, app.exportOnEdit))
            app.status = "Tile changed, but automatic OBJ export failed.";
    }

    LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if(message == WM_NCCREATE) {
            auto * create = reinterpret_cast<CREATESTRUCTA *>(lParam);
            SetWindowLongPtrA(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
            return TRUE;
        }
        auto * app = reinterpret_cast<App *>(GetWindowLongPtrA(window, GWLP_USERDATA));
        if(!app) return DefWindowProcA(window, message, wParam, lParam);
        switch(message) {
        case WM_PRINTCLIENT: {
            RECT area{}; GetClientRect(window, &area);
            drawApp(reinterpret_cast<HDC>(wParam), *app, std::max(1L, area.right), std::max(1L, area.bottom));
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC target = BeginPaint(window, &paint);
            RECT area{}; GetClientRect(window, &area);
            const int width = std::max(1L, area.right), height = std::max(1L, area.bottom);
            HDC memory = CreateCompatibleDC(target);
            HBITMAP bitmap = CreateCompatibleBitmap(target, width, height);
            HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
            HFONT font = CreateFontA(17, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
            HGDIOBJ oldFont = SelectObject(memory, font);
            drawApp(memory, *app, width, height);
            BitBlt(target, 0, 0, width, height, memory, 0, 0, SRCCOPY);
            if(!app->captureInitial.empty() && !app->capturedInitial)
                app->capturedInitial = captureAppFrame(target, *app, width, height, app->captureInitial);
            if(!app->captureOnEdit.empty() && app->edits > app->capturedEditCount
            && captureAppFrame(target, *app, width, height, app->captureOnEdit))
                app->capturedEditCount = app->edits;
            SelectObject(memory, oldFont); SelectObject(memory, oldBitmap);
            DeleteObject(font); DeleteObject(bitmap); DeleteDC(memory);
            EndPaint(window, &paint);
            return 0;
        }
        case WM_SIZE: InvalidateRect(window, nullptr, FALSE); return 0;
        case WM_LBUTTONDOWN: {
            const POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if(inside(app->openGnd, point) || inside(app->openRsm, point) || inside(app->openRsw, point)) {
                const bool isGnd = inside(app->openGnd, point), isRsm = inside(app->openRsm, point);
                const char * filter = isGnd ? "GND maps (*.gnd)\0*.gnd\0All files\0*.*\0\0"
                                    : isRsm ? "RSM models (*.rsm)\0*.rsm\0All files\0*.*\0\0"
                                            : "RSW scenes (*.rsw)\0*.rsw\0All files\0*.*\0\0";
                const auto path = chooseFile(window, filter);
                if(!path.empty()) {
                    const bool okay = isGnd ? loadGndFile(*app, path)
                                          : isRsm ? loadRsmFile(*app, path) : loadRswFile(*app, path);
                    if(!okay) app->status = "Could not load " + path.filename().string();
                }
            }
            else if(inside(app->demo, point)) {
                if(!loadDemo(*app)) app->status = "Could not load the built-in GND/RSM scene.";
            }
            else if(inside(app->raise, point)) adjustTile(*app, +0.5f);
            else if(inside(app->lower, point)) adjustTile(*app, -0.5f);
            else if(inside(app->exportObj, point)) {
                const auto path = chooseExport(window);
                if(!path.empty()) app->status = exportObj(*app, path)
                    ? "Exported edited terrain to " + path.filename().string()
                    : "Could not export terrain OBJ.";
            }
            else if(inside(app->viewport, point)) {
                for(auto it = app->tiles.rbegin(); it != app->tiles.rend(); ++it) {
                    if(!pointInTile(*it, point)) continue;
                    app->selectedX = static_cast<int>(it->x);
                    app->selectedZ = static_cast<int>(it->z);
                    app->status = "Selected tile (" + std::to_string(it->x) + ", " + std::to_string(it->z) + ").";
                    break;
                }
            }
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        case WM_KEYDOWN:
            if(wParam == 'E' || wParam == VK_UP) adjustTile(*app, +0.5f);
            else if(wParam == 'Q' || wParam == VK_DOWN) adjustTile(*app, -0.5f);
            else if(wParam == 'R') loadDemo(*app);
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        case WM_RBUTTONDOWN:
            app->orbiting = true; app->orbitStart = GET_X_LPARAM(lParam); SetCapture(window); return 0;
        case WM_RBUTTONUP:
            app->orbiting = false; ReleaseCapture(); return 0;
        case WM_MOUSEMOVE:
            if(app->orbiting) {
                const int x = GET_X_LPARAM(lParam);
                app->yaw += static_cast<float>(x - app->orbitStart) * 0.01f;
                app->orbitStart = x;
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEWHEEL:
            app->zoom = std::clamp(app->zoom + (GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 0.1f : -0.1f), 0.4f, 2.5f);
            InvalidateRect(window, nullptr, FALSE); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        return DefWindowProcA(window, message, wParam, lParam);
    }
}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    maya_tile_map::App app;
    if(!maya_tile_map::loadDemo(app)) {
        MessageBoxA(nullptr, "The generated GND/RSM fixture did not load.", "Maya Tile Map", MB_ICONERROR);
        return 2;
    }
    int argc = 0;
    LPWSTR * argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool verify = false;
    bool exportOnly = false;
    std::filesystem::path exportPath;
    if(argv) {
        for(int i = 1; i < argc; ++i) {
            const std::wstring arg = argv[i];
            if(arg == L"--verify-fixture") verify = true;
            else if(arg == L"--export-only") exportOnly = true;
            else if(arg == L"--gnd" && i + 1 < argc && !maya_tile_map::loadGndFile(app, argv[++i])) return 3;
            else if(arg == L"--rsm" && i + 1 < argc && !maya_tile_map::loadRsmFile(app, argv[++i])) return 4;
            else if(arg == L"--rsw" && i + 1 < argc && !maya_tile_map::loadRswFile(app, argv[++i])) return 5;
            else if(arg == L"--export-obj" && i + 1 < argc) exportPath = argv[++i];
            else if(arg == L"--export-on-edit" && i + 1 < argc) app.exportOnEdit = argv[++i];
            else if(arg == L"--capture-initial" && i + 1 < argc) app.captureInitial = argv[++i];
            else if(arg == L"--capture-on-edit" && i + 1 < argc) app.captureOnEdit = argv[++i];
        }
        LocalFree(argv);
    }
    if(verify) {
        if(!app.hasGnd || !app.hasRsm || app.gnd.lstTileGeometryData.size() != 100
        || !app.rsm.Nodes.size() || app.rsm.Nodes[0].Vertices.size() != 5
        || app.rsm.Nodes[0].Faces.size() != 6) return 6;
        const auto & beforeNeighbor = app.gnd.lstTileGeometryData[3 * 10 + 3];
        const float beforeNorth = beforeNeighbor.fHeight[0];
        const float beforeSouth = beforeNeighbor.fHeight[2];
        maya_tile_map::adjustTile(app, +0.5f);
        if(app.edits != 1) return 7;
        const auto & neighbor = app.gnd.lstTileGeometryData[3 * 10 + 3];
        if(std::abs(neighbor.fHeight[0] - beforeNorth - 5.0f) > 0.001f
        || std::abs(neighbor.fHeight[2] - beforeSouth - 5.0f) > 0.001f) return 11;
    }
    if(!exportPath.empty() && !maya_tile_map::exportObj(app, exportPath)) return 10;
    if(verify) {
        app.gnd.lstTileGeometryData[2 * 10 + 2].SkinMapping.SkinIndexFront = 0;
        app.gnd.lstTileGeometryData[3 * 10 + 2].SkinMapping.SkinIndexFront = 0;
        app.gnd.lstTileGeometryData[4 * 10 + 2].SkinMapping.SkinIndexFront = 0;
        const auto & neighbor = app.gnd.lstTileGeometryData[3 * 10 + 3];
        const float beforeNorth = neighbor.fHeight[0], beforeSouth = neighbor.fHeight[2];
        if(!maya_tile_map::sculptConnectedTile(app.gnd, 2, 3, +0.5f)) return 12;
        if(neighbor.fHeight[0] != beforeNorth || neighbor.fHeight[2] != beforeSouth) return 13;
        app.gnd.lstTileGeometryData[2 * 10 + 2].SkinMapping.SkinIndexFront = -1;
        app.gnd.lstTileGeometryData[3 * 10 + 2].SkinMapping.SkinIndexFront = -1;
        app.gnd.lstTileGeometryData[4 * 10 + 2].SkinMapping.SkinIndexFront = -1;
        app.gnd.lstTileGeometryData[3 * 10 + 3].SkinMapping.SkinIndexTop = -1;
        if(!maya_tile_map::sculptConnectedTile(app.gnd, 2, 3, +0.5f)) return 14;
        const auto & selected = app.gnd.lstTileGeometryData[3 * 10 + 2];
        if(std::abs(neighbor.fHeight[0] - selected.fHeight[1]) > 0.001f
        || std::abs(neighbor.fHeight[2] - selected.fHeight[3]) > 0.001f) return 15;
        return 0;
    }
    if(exportOnly) return exportPath.empty() ? 16 : 0;
    WNDCLASSEXA windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_DBLCLKS;
    windowClass.lpfnWndProc = maya_tile_map::windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.lpszClassName = "MayaTileMapWindow";
    if(!RegisterClassExA(&windowClass)) return 8;
    HWND window = CreateWindowExA(0, windowClass.lpszClassName, "Maya Tile Map | GND + RSM",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 800,
        nullptr, nullptr, instance, &app);
    if(!window) return 9;
    ShowWindow(window, show);
    UpdateWindow(window);
    MSG message{};
    while(GetMessageA(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return static_cast<int>(message.wParam);
}
