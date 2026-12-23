#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#undef WIN32_LEAN_AND_MEAN
#undef NOMINMAX

#include "fixtures.h"
#include "engine_render.h"
#include "engine_scene.h"
#include "editor_sprite.h"
#include "llc_engine_animation.h"
#include "terrain_mesh.h"
#include "llc_ro_gnd.h"
#include "llc_ro_rsm.h"
#include "llc_ro_rsw.h"
#include "llc_img_color.h"
#include "llc_bmp.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <limits>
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

    struct App {
        llc::SGNDFileContents gnd{};
        llc::aobj<llc::img8bgra> terrainTextures{};
        llc::SRSMFileContents rsm{};
        llc::SRSWFileContents rsw{};
        std::unique_ptr<EngineScene> engineScene;
        SelectionMarker sprite{};
        EngineRenderer renderer;
        RenderMode renderMode = RenderMode::Software;
        bool rendererInitialized = false;
        bool strictD3D = false;
        bool captureOnce = false;
        bool renderFailed = false;
        unsigned sceneGeneration = 0;
        unsigned renderedGeneration = 0;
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
        std::filesystem::path captureBothBase;
        unsigned captureBothStage = 0;
        bool capturedInitial = false;
        int capturedEditCount = 0;
        float yaw = 0.78f;
        float zoom = 1.0f;
        double rsmFrame = 0;
        bool playRsm = false;
        std::chrono::steady_clock::time_point lastSpriteTick{};
        bool orbiting = false;
        int orbitStart = 0;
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

    std::string fixedName(const char * data, std::size_t capacity) {
        const auto end = static_cast<const char *>(std::memchr(data, 0, capacity));
        return {data, end ? end : data + capacity};
    }

    llc::view<const llc::img8bgra> textureView(const llc::aobj<llc::img8bgra> & textures) {
        return {textures.begin(), textures.size()};
    }

    bool loadTerrainTextures(const llc::SGNDFileContents & gnd,
                             const std::filesystem::path & gndFolder,
                             llc::aobj<llc::img8bgra> & textures) {
        if(textures.resize(gnd.TextureNames.size()) < 0) return false;
        for(llc::u2_t i = 0; i < gnd.TextureNames.size(); ++i) {
            const auto & storedName = gnd.TextureNames[i];
            if(!storedName.size()) continue;
            const std::string name = fixedName(storedName.begin(), storedName.size());
            if(name.empty()) continue;
            // The extracted GRF filenames preserve each GND name byte as a Unicode code point.
            std::wstring wideName;
            wideName.reserve(name.size());
            for(const unsigned char byte : name)
                wideName.push_back(static_cast<wchar_t>(byte));
            const auto texturePath = gndFolder / "texture" / std::filesystem::path(wideName);
            std::vector<std::uint8_t> bytes;
            if(!readBytes(texturePath, bytes) || bytes.empty()) continue;
            const llc::vcu0_t source{bytes.data(), static_cast<llc::u2_t>(bytes.size())};
            if(llc::bmpFileLoad(source, textures[i]) < 0)
                textures[i] = llc::img8bgra{};
        }
        return true;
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

    bool buildCandidateScene(const llc::SGNDFileContents & gnd,
                             const llc::SRSMFileContents * rsm,
                             int selectedX, int selectedZ, float yaw, float zoom,
                             double rsmFrame, std::unique_ptr<EngineScene> & next,
                             SelectionMarker & nextSprite,
                             llc::view<const llc::img8bgra> terrainTextures) {
        auto candidate = std::make_unique<EngineScene>();
        if(buildEngineScene(*candidate, gnd, rsm, selectedX, selectedZ, terrainTextures) < 0
        || orbitCamera(*candidate, yaw, zoom) < 0
        || attachSelectionSprite(*candidate, gnd, selectedX, selectedZ,
                                 nextSprite) < 0) return false;
        if(rsm && candidate->ModelAnimationSupported) {
            const llc::vceid mapped{candidate->ModelEntitiesByNode.data(),
                static_cast<llc::u2_t>(candidate->ModelEntitiesByNode.size())};
            if(llc::rsmAnimationApply(candidate->Engine, *rsm, mapped,
                rsmFrame, candidate->ModelScale) < 0) return false;
        }
        next = std::move(candidate);
        return true;
    }

    void commitEngineScene(App & app, std::unique_ptr<EngineScene> next,
                           SelectionMarker nextSprite) {
        app.engineScene = std::move(next);
        app.sprite = std::move(nextSprite);
        ++app.sceneGeneration;
    }

    bool rebuildEngineScene(App & app) {
        if(!app.hasGnd) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        if(!buildCandidateScene(app.gnd, app.hasRsm ? &app.rsm : nullptr,
            app.selectedX, app.selectedZ, app.yaw, app.zoom, app.rsmFrame,
            next, nextSprite, textureView(app.terrainTextures))) return false;
        commitEngineScene(app, std::move(next), std::move(nextSprite));
        return true;
    }

    bool applyRsmFrame(App & app, double frame) {
        if(!app.hasRsm || !app.engineScene || !app.engineScene->ModelAnimationSupported
        || !std::isfinite(frame)) return false;
        const llc::vceid mapped{app.engineScene->ModelEntitiesByNode.data(),
            static_cast<llc::u2_t>(app.engineScene->ModelEntitiesByNode.size())};
        if(llc::rsmAnimationApply(app.engineScene->Engine, app.rsm, mapped,
            frame, app.engineScene->ModelScale) < 0) return false;
        app.rsmFrame = frame;
        app.playRsm = false;
        app.status = "RSM raw frame " + std::to_string(static_cast<long long>(frame))
            + ". [ and ] step through source keys.";
        return true;
    }

    bool stepRsmFrame(App & app, llc::s1_t direction) {
        if(!app.hasRsm) return false;
        llc::f3_t next = app.rsmFrame;
        return llc::rsmAnimationStepKey(app.rsm, app.rsmFrame, direction, next) >= 0
            && applyRsmFrame(app, next);
    }

    bool hasRsmKeys(const App & app) {
        for(const auto & node : app.rsm.Nodes)
            if(node.PositionKeyframes.size() || node.RotationKeyframes.size()) return true;
        return false;
    }

    bool focusModelCamera(App & app) {
        if(!app.engineScene) return false;
        llc::SCamera * camera = activeCamera(*app.engineScene);
        if(!camera) return false;
        camera->Target = {app.engineScene->Width * .5f,
                          app.engineScene->Floor + 1.1f,
                          app.engineScene->Depth * .5f};
        camera->Position = {camera->Target.x + std::sin(app.yaw) * 2.5f,
                            camera->Target.y + 1.2f,
                            camera->Target.z - std::cos(app.yaw) * 2.5f};
        camera->Up = {0, 1, 0};
        camera->Front = (camera->Target - camera->Position).Normalized();
        camera->Right = camera->Up.Cross(camera->Front).Normalized();
        camera->NearFar = {.01f, 1000.0f};
        return app.engineScene->Engine.SetPosition(app.engineScene->CameraEntity,
            camera->Position) >= 0 && app.engineScene->Engine.Update(0) >= 0;
    }

    std::pair<int, int> selectedTile(const llc::SGNDFileContents & gnd) {
        const auto width = gnd.Metrics.Size.x, depth = gnd.Metrics.Size.y;
        const unsigned visibleWidth = std::min<unsigned>(width, 64);
        const unsigned visibleDepth = std::min<unsigned>(depth, 64);
        const unsigned startX = (width - visibleWidth) / 2;
        const unsigned startZ = (depth - visibleDepth) / 2;
        int selectedX = static_cast<int>(startX + std::min(visibleWidth - 1, 2U));
        int selectedZ = static_cast<int>(startZ + std::min(visibleDepth - 1, 3U));
        const auto hasTop = [&](unsigned x, unsigned z) {
            return gnd.lstTileGeometryData[z * width + x].SkinMapping.SkinIndexTop != -1;
        };
        if(!hasTop(static_cast<unsigned>(selectedX), static_cast<unsigned>(selectedZ))) {
            selectedX = -1;
            selectedZ = -1;
            for(unsigned z = startZ; z < startZ + visibleDepth && selectedX < 0; ++z)
                for(unsigned x = startX; x < startX + visibleWidth; ++x)
                    if(hasTop(x, z)) {
                        selectedX = static_cast<int>(x);
                        selectedZ = static_cast<int>(z);
                        break;
                    }
        }
        return {selectedX, selectedZ};
    }

    void commitGnd(App & app, llc::SGNDFileContents && parsed, std::string label) {
        const auto [selectedX, selectedZ] = selectedTile(parsed);
        replaceParsed(app.gnd, std::move(parsed));
        app.hasGnd = true;
        app.gndName = std::move(label);
        app.selectedX = selectedX;
        app.selectedZ = selectedZ;
        app.edits = 0;
        app.status = "GND loaded. Select a tile, then use Raise or Lower.";
    }

    void commitRsm(App & app, llc::SRSMFileContents && parsed, std::string label) {
        replaceParsed(app.rsm, std::move(parsed));
        app.hasRsm = true;
        app.rsmFrame = 0;
        app.playRsm = hasRsmKeys(app);
        app.rsmName = std::move(label);
        app.status = "RSM loaded. Orbit the viewport with the right mouse button.";
    }

    bool loadGnd(App & app, const std::vector<std::uint8_t> & bytes, std::string label,
                 const std::filesystem::path & gndFolder) {
        llc::SGNDFileContents parsed{};
        if(!parseGnd(bytes, parsed)) return false;
        llc::aobj<llc::img8bgra> textures{};
        if(!loadTerrainTextures(parsed, gndFolder, textures)) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        const auto [selectedX, selectedZ] = selectedTile(parsed);
        if(!buildCandidateScene(parsed, app.hasRsm ? &app.rsm : nullptr,
            selectedX, selectedZ, app.yaw, app.zoom, app.rsmFrame,
            next, nextSprite, textureView(textures))) return false;
        commitGnd(app, std::move(parsed), std::move(label));
        replaceParsed(app.terrainTextures, std::move(textures));
        commitEngineScene(app, std::move(next), std::move(nextSprite));
        return true;
    }

    bool loadRsm(App & app, const std::vector<std::uint8_t> & bytes, std::string label) {
        llc::SRSMFileContents parsed{};
        if(!parseRsm(bytes, parsed)) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        if(!app.hasGnd || !buildCandidateScene(app.gnd, &parsed,
            app.selectedX, app.selectedZ, app.yaw, app.zoom, 0,
            next, nextSprite, textureView(app.terrainTextures))) return false;
        commitRsm(app, std::move(parsed), std::move(label));
        commitEngineScene(app, std::move(next), std::move(nextSprite));
        return true;
    }

    bool loadDemo(App & app) {
        const auto gnd = makeGndFixture(), rsm = makeRsmFixture();
        llc::SGNDFileContents parsedGnd{};
        llc::SRSMFileContents parsedRsm{};
        if(!parseGnd(gnd, parsedGnd) || !parseRsm(rsm, parsedRsm)) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        const auto [selectedX, selectedZ] = selectedTile(parsedGnd);
        if(!buildCandidateScene(parsedGnd, &parsedRsm,
            selectedX, selectedZ, app.yaw, app.zoom, 0,
            next, nextSprite, {})) return false;
        commitGnd(app, std::move(parsedGnd), "Generated terrain");
        app.terrainTextures.clear();
        commitRsm(app, std::move(parsedRsm), "Generated pyramid");
        commitEngineScene(app, std::move(next), std::move(nextSprite));
        return true;
    }

    bool loadGndFile(App & app, const std::filesystem::path & path) {
        std::vector<std::uint8_t> bytes;
        return readBytes(path, bytes) && loadGnd(app, bytes, path.filename().string(), path.parent_path());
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
        llc::aobj<llc::img8bgra> textures{};
        if(!loadTerrainTextures(parsedGnd, base, textures)) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        const auto [selectedX, selectedZ] = selectedTile(parsedGnd);
        if(!buildCandidateScene(parsedGnd, modelLoaded ? &parsedRsm : nullptr,
            selectedX, selectedZ, app.yaw, app.zoom, 0,
            next, nextSprite, textureView(textures))) return false;
        replaceParsed(app.rsw, std::move(parsedRsw));
        commitGnd(app, std::move(parsedGnd), gndName);
        replaceParsed(app.terrainTextures, std::move(textures));
        if(modelLoaded) commitRsm(app, std::move(parsedRsm), modelName);
        else {
            llc::SRSMFileContents empty{};
            replaceParsed(app.rsm, std::move(empty));
            app.hasRsm = false;
            app.rsmName = "No model in RSW";
            app.rsmFrame = 0;
            app.playRsm = false;
        }
        app.status = modelLoaded ? "RSW scene and first model loaded from " + path.filename().string()
                                 : "RSW terrain loaded; no model was listed.";
        commitEngineScene(app, std::move(next), std::move(nextSprite));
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
        label(dc, rect(17, 411, 173, 438), "C / D       GDI / D3D", textMuted);
        label(dc, rect(17, 447, 173, 473), app.renderMode == RenderMode::Direct3D ? "D3D engine" : "GDI engine", accent);
        label(dc, rect(17, 478, 173, 505), "[ / ]       RSM keys", textMuted);
        label(dc, rect(17, 505, 173, 532), "Sprite atlas  4 frames", textMuted);
        label(dc, rect(17, 532, 173, 559), "Space       Play/Pause", textMuted);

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
        label(dc, rect(right, 517, width - 18, 544), "RSM raw frame", textMuted);
        label(dc, rect(right, 545, width - 18, 572),
            std::to_string(static_cast<long long>(app.rsmFrame)), textMain);
        label(dc, rect(15, height - 43, width - 20, height - 4), app.status, textMuted);
    }

    bool saveBmp(int width, int height, const llc::bgra * pixels, const std::filesystem::path & path) {
        if(width <= 0 || height <= 0 || width > 8192 || height > 8192) return false;
        if(!pixels) return false;
        const DWORD pixelBytes = static_cast<DWORD>(static_cast<std::uint64_t>(width) * height * 4);
        BITMAPFILEHEADER file{};
        file.bfType = 0x4D42;
        file.bfOffBits = sizeof(file) + sizeof(BITMAPINFOHEADER);
        file.bfSize = file.bfOffBits + pixelBytes;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        info.bmiHeader.biSizeImage = pixelBytes;
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if(out) {
            out.write(reinterpret_cast<const char *>(&file), sizeof(file));
            out.write(reinterpret_cast<const char *>(&info.bmiHeader), sizeof(info.bmiHeader));
            out.write(reinterpret_cast<const char *>(pixels), pixelBytes);
        }
        return static_cast<bool>(out);
    }

    bool rayTriangle(const llc::n3f2_t & origin, const llc::n3f2_t & direction,
                     const llc::n3f2_t & a, const llc::n3f2_t & b,
                     const llc::n3f2_t & c, float & distance) {
        const llc::n3f2_t e1 = b - a, e2 = c - a;
        const llc::n3f2_t p = direction.Cross(e2);
        const double determinant = e1.Dot(p);
        if(std::abs(determinant) < 1e-7) return false;
        const double inverse = 1.0 / determinant;
        const llc::n3f2_t t = origin - a;
        const double u = t.Dot(p) * inverse;
        if(u < 0 || u > 1) return false;
        const llc::n3f2_t q = t.Cross(e1);
        const double v = direction.Dot(q) * inverse;
        if(v < 0 || u + v > 1) return false;
        const double hit = e2.Dot(q) * inverse;
        if(hit <= 0 || hit >= distance) return false;
        distance = static_cast<float>(hit);
        return true;
    }

    bool selectTile(App & app, POINT point) {
        if(!app.hasGnd || !app.engineScene || !inside(app.viewport, point)) return false;
        const llc::SCamera * camera = activeCamera(*app.engineScene);
        if(!camera) return false;
        const float width = static_cast<float>(app.viewport.right - app.viewport.left);
        const float height = static_cast<float>(app.viewport.bottom - app.viewport.top);
        const float halfField = static_cast<float>(llc::math_pi) * 0.125f;
        const float spread = std::tan(halfField);
        const float nx = (2.0f * (point.x - app.viewport.left + .5f) / width - 1.0f) * width / height * spread;
        const float ny = (1.0f - 2.0f * (point.y - app.viewport.top + .5f) / height) * spread;
        const llc::n3f2_t forward = (camera->Target - camera->Position).Normalized();
        const llc::n3f2_t right = camera->Up.Cross(forward).Normalized();
        const llc::n3f2_t up = forward.Cross(right).Normalized();
        const llc::n3f2_t ray = (forward + right * nx + up * ny).Normalized();
        float closest = std::numeric_limits<float>::max();
        int selectedX = -1, selectedZ = -1;
        const unsigned mapWidth = app.gnd.Metrics.Size.x, mapDepth = app.gnd.Metrics.Size.y;
        const float scale = app.gnd.Metrics.TileScale;
        for(unsigned z = 0; z < mapDepth; ++z)
            for(unsigned x = 0; x < mapWidth; ++x) {
                const auto & tile = app.gnd.lstTileGeometryData[z * mapWidth + x];
                if(tile.SkinMapping.SkinIndexTop == -1) continue;
                const llc::n3f2_t nw{static_cast<float>(x), tile.fHeight[0] / scale, static_cast<float>(z)};
                const llc::n3f2_t ne{static_cast<float>(x + 1), tile.fHeight[1] / scale, static_cast<float>(z)};
                const llc::n3f2_t sw{static_cast<float>(x), tile.fHeight[2] / scale, static_cast<float>(z + 1)};
                const llc::n3f2_t se{static_cast<float>(x + 1), tile.fHeight[3] / scale, static_cast<float>(z + 1)};
                if(rayTriangle(camera->Position, ray, nw, ne, sw, closest)
                || rayTriangle(camera->Position, ray, ne, se, sw, closest)) {
                    selectedX = static_cast<int>(x);
                    selectedZ = static_cast<int>(z);
                }
            }
        if(selectedX < 0) return false;
        std::unique_ptr<EngineScene> next;
        SelectionMarker nextSprite{};
        if(!buildCandidateScene(app.gnd, app.hasRsm ? &app.rsm : nullptr,
            selectedX, selectedZ, app.yaw, app.zoom, app.rsmFrame,
            next, nextSprite, textureView(app.terrainTextures))) return false;
        app.selectedX = selectedX;
        app.selectedZ = selectedZ;
        app.status = "Selected tile (" + std::to_string(selectedX) + ", " + std::to_string(selectedZ) + ").";
        commitEngineScene(app, std::move(next), std::move(nextSprite));
        return true;
    }

    void adjustTile(App & app, float delta) {
        if(!app.hasGnd || app.selectedX < 0 || app.selectedZ < 0) return;
        const unsigned x = static_cast<unsigned>(app.selectedX), z = static_cast<unsigned>(app.selectedZ);
        if(x >= app.gnd.Metrics.Size.x || z >= app.gnd.Metrics.Size.y) return;
        struct HeightBackup { std::size_t Index; std::array<float, 4> Heights; };
        std::array<HeightBackup, 9> backup{};
        unsigned backupCount = 0;
        for(int tileZ = static_cast<int>(z) - 1; tileZ <= static_cast<int>(z) + 1; ++tileZ)
            for(int tileX = static_cast<int>(x) - 1; tileX <= static_cast<int>(x) + 1; ++tileX) {
                if(tileX < 0 || tileZ < 0
                || tileX >= static_cast<int>(app.gnd.Metrics.Size.x)
                || tileZ >= static_cast<int>(app.gnd.Metrics.Size.y)) continue;
                const std::size_t index = static_cast<std::size_t>(tileZ) * app.gnd.Metrics.Size.x + tileX;
                const auto & tile = app.gnd.lstTileGeometryData[index];
                backup[backupCount++] = {index, {tile.fHeight[0], tile.fHeight[1],
                                                   tile.fHeight[2], tile.fHeight[3]}};
            }
        if(!sculptConnectedTile(app.gnd, x, z, delta)) return;
        if(!rebuildEngineScene(app)) {
            for(unsigned i = 0; i < backupCount; ++i) {
                auto & tile = app.gnd.lstTileGeometryData[backup[i].Index];
                std::copy(backup[i].Heights.begin(), backup[i].Heights.end(), tile.fHeight);
            }
            app.status = "Tile edit was not applied because engine geometry rebuild failed.";
            return;
        }
        ++app.edits;
        app.status = std::string(delta > 0 ? "Raised" : "Lowered") + " tile ("
            + std::to_string(x) + ", " + std::to_string(z) + ") by 0.5 world units.";
        if(!app.exportOnEdit.empty() && !exportObj(app, app.exportOnEdit))
            app.status = "Tile changed, but automatic OBJ export failed.";
    }

    bool renderFrame(HWND window, HDC target, App & app, bool printClient = false) {
        RECT area{};
        GetClientRect(window, &area);
        const int width = std::max(1L, area.right), height = std::max(1L, area.bottom);
        if(width > 8192 || height > 8192 || !app.engineScene) return false;
        if(!app.rendererInitialized) {
            if(app.renderer.initialize(window, {static_cast<llc::u1_t>(width),
                                                static_cast<llc::u1_t>(height)}) < 0) return false;
            app.rendererInitialized = true;
        }
        if(app.renderer.resize({static_cast<llc::u1_t>(width),
                                static_cast<llc::u1_t>(height)}) < 0) return false;
        const RenderMode mode = printClient ? RenderMode::Software : app.renderMode;
        if(app.renderer.setMode(mode, *app.engineScene) < 0) return false;
        if(app.renderedGeneration != app.sceneGeneration) {
            if(app.renderer.refreshScene(*app.engineScene) < 0) return false;
            app.renderedGeneration = app.sceneGeneration;
        }

        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = width;
        bitmapInfo.bmiHeader.biHeight = -height;
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        HDC memory = CreateCompatibleDC(target);
        if(!memory) return false;
        void * raw = nullptr;
        HBITMAP bitmap = CreateDIBSection(memory, &bitmapInfo, DIB_RGB_COLORS, &raw, nullptr, 0);
        if(!bitmap || !raw) {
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
        const llc::rect2s1_t viewport{{static_cast<llc::s1_t>(app.viewport.left),
                                        static_cast<llc::s1_t>(app.viewport.top)},
                                       {static_cast<llc::s1_t>(app.viewport.right - app.viewport.left),
                                        static_cast<llc::s1_t>(app.viewport.bottom - app.viewport.top)}};
        const llc::SCamera * camera = activeCamera(*app.engineScene);
        bool okay = camera && app.renderer.renderScene(*app.engineScene, viewport,
            {0.10f, 0.13f, 0.17f, 1.0f}, camera->Position) >= 0;
        if(okay && mode == RenderMode::Software) {
            const auto & cpu = app.renderer.cpuTarget().Color;
            BITMAPINFO sceneInfo{};
            sceneInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            sceneInfo.bmiHeader.biWidth = viewport.Size.x;
            sceneInfo.bmiHeader.biHeight = -viewport.Size.y;
            sceneInfo.bmiHeader.biPlanes = 1;
            sceneInfo.bmiHeader.biBitCount = 32;
            sceneInfo.bmiHeader.biCompression = BI_RGB;
            StretchDIBits(memory, viewport.Offset.x, viewport.Offset.y,
                viewport.Size.x, viewport.Size.y, 0, 0, viewport.Size.x,
                viewport.Size.y, cpu.begin(), &sceneInfo, DIB_RGB_COLORS, SRCCOPY);
        }
        if(okay) GdiFlush();
        const auto * pixels = static_cast<const llc::bgra *>(raw);
        llc::img<llc::bgra> gpuCapture{};
        const bool capture = !printClient && ((!app.captureInitial.empty() && !app.capturedInitial)
            || (!app.captureOnEdit.empty() && app.edits > app.capturedEditCount));
        if(okay && mode == RenderMode::Direct3D) {
            llc::img<llc::bgra> * gui = app.renderer.guiSurface();
            if(!gui || gui->metrics().x != static_cast<unsigned>(width)
            || gui->metrics().y != static_cast<unsigned>(height)) okay = false;
            else {
                for(int y = 0; y < height; ++y)
                    for(int x = 0; x < width; ++x) {
                        llc::bgra value = pixels[static_cast<std::size_t>(y) * width + x];
                        value.a = x > app.viewport.left && x < app.viewport.right - 1
                            && y > app.viewport.top && y < app.viewport.bottom - 1 ? 0 : 255;
                        (*gui)[y][x] = value;
                    }
                okay = app.renderer.presentD3D(capture ? &gpuCapture : nullptr) >= 0;
            }
        }
        else if(okay) {
            if(app.renderer.hasD3D() && !printClient) {
                llc::img<llc::bgra> * gui = app.renderer.guiSurface();
                if(!gui || gui->metrics().x != static_cast<unsigned>(width)
                || gui->metrics().y != static_cast<unsigned>(height)) okay = false;
                else {
                    for(int y = 0; y < height; ++y)
                        std::memcpy((*gui)[y].begin(), pixels + static_cast<std::size_t>(y) * width,
                                    static_cast<std::size_t>(width) * sizeof(llc::bgra));
                    for(auto & pixel : gui->Texels) pixel.a = 255;
                    okay = app.renderer.presentD3D() >= 0;
                }
            }
            else BitBlt(target, 0, 0, width, height, memory, 0, 0, SRCCOPY);
        }
        if(okay && capture) {
            if(mode == RenderMode::Direct3D && (gpuCapture.metrics().x != static_cast<unsigned>(width)
            || gpuCapture.metrics().y != static_cast<unsigned>(height))) okay = false;
        }
        if(okay && capture) {
            const llc::bgra * output = mode == RenderMode::Direct3D ? gpuCapture.begin() : pixels;
            if(!app.captureInitial.empty() && !app.capturedInitial)
                app.capturedInitial = saveBmp(width, height, output, app.captureInitial);
            if(!app.captureOnEdit.empty() && app.edits > app.capturedEditCount
            && saveBmp(width, height, output, app.captureOnEdit))
                app.capturedEditCount = app.edits;
        }
        SelectObject(memory, oldFont);
        SelectObject(memory, oldBitmap);
        DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(memory);
        if(okay && app.captureOnce && app.capturedInitial) PostQuitMessage(0);
        if(okay && app.capturedInitial && !app.captureBothBase.empty()) {
            if(app.captureBothStage == 0) {
                app.captureBothStage = 1;
                app.captureInitial = app.captureBothBase;
                app.captureInitial += L"_d3d.bmp";
                app.capturedInitial = false;
                app.renderMode = RenderMode::Direct3D;
                app.strictD3D = true;
                InvalidateRect(window, nullptr, FALSE);
            }
            else PostQuitMessage(0);
        }
        return okay;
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
        case WM_CREATE:
            app->lastSpriteTick = std::chrono::steady_clock::now();
            SetTimer(window, 1, 250, nullptr);
            return 0;
        case WM_PRINTCLIENT: {
            renderFrame(window, reinterpret_cast<HDC>(wParam), *app, true);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC target = BeginPaint(window, &paint);
            if(!renderFrame(window, target, *app)) {
                app->renderFailed = true;
                if(app->strictD3D) PostQuitMessage(17);
            }
            EndPaint(window, &paint);
            return 0;
        }
        case WM_SIZE:
            if(app->rendererInitialized && LOWORD(lParam) && HIWORD(lParam)
            && app->renderer.resize({LOWORD(lParam), HIWORD(lParam)}) < 0) {
                app->status = "Could not resize the engine viewport.";
                if(app->strictD3D) PostQuitMessage(17);
            }
            InvalidateRect(window, nullptr, FALSE);
            return 0;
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
                selectTile(*app, point);
            }
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        case WM_KEYDOWN:
            if(wParam == 'E' || wParam == VK_UP) adjustTile(*app, +0.5f);
            else if(wParam == 'Q' || wParam == VK_DOWN) adjustTile(*app, -0.5f);
            else if(wParam == 'R') loadDemo(*app);
            else if(wParam == 'C') { app->renderMode = RenderMode::Software; app->status = "GDI engine renderer."; }
            else if(wParam == 'D') { app->renderMode = RenderMode::Direct3D; app->status = "D3D engine renderer."; }
            else if(wParam == VK_OEM_4 && !stepRsmFrame(*app, -1))
                app->status = "No previous RSM keyframe is available for this model.";
            else if(wParam == VK_OEM_6 && !stepRsmFrame(*app, +1))
                app->status = "No next RSM keyframe is available for this model.";
            else if(wParam == VK_SPACE && app->engineScene
            && app->engineScene->ModelAnimationSupported && hasRsmKeys(*app)) {
                app->playRsm = !app->playRsm;
                app->status = app->playRsm ? "RSM animation playing." : "RSM animation paused.";
                app->lastSpriteTick = std::chrono::steady_clock::now();
            }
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
                if(app->engineScene) orbitCamera(*app->engineScene, app->yaw, app->zoom);
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEWHEEL:
            app->zoom = std::clamp(app->zoom + (GET_WHEEL_DELTA_WPARAM(wParam) > 0 ? 0.1f : -0.1f), 0.4f, 2.5f);
            if(app->engineScene) orbitCamera(*app->engineScene, app->yaw, app->zoom);
            InvalidateRect(window, nullptr, FALSE); return 0;
        case WM_TIMER:
            if(wParam == 1 && app->engineScene && app->captureBothBase.empty()) {
                const auto now = std::chrono::steady_clock::now();
                const double elapsed = std::chrono::duration<double>(now - app->lastSpriteTick).count();
                app->lastSpriteTick = now;
                bool changed = false;
                if(app->sprite.ready()
                && selectionSpriteAdvance(*app->engineScene->Engine.Scene,
                    app->sprite, elapsed) >= 0) changed = true;
                if(app->playRsm && app->hasRsm && app->engineScene->ModelAnimationSupported) {
                    llc::SRSMAnimationState state{};
                    state.Frame = app->rsmFrame;
                    const llc::vceid mapped{app->engineScene->ModelEntitiesByNode.data(),
                        static_cast<llc::u2_t>(app->engineScene->ModelEntitiesByNode.size())};
                    if(llc::rsmAnimationUpdate(app->engineScene->Engine, app->rsm, mapped,
                        state, elapsed, app->engineScene->ModelScale) >= 0) {
                        app->rsmFrame = state.Frame;
                        changed = true;
                    }
                }
                if(changed) InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_DESTROY: KillTimer(window, 1); PostQuitMessage(0); return 0;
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
    bool requestedFrame = false;
    bool cameraOverride = false;
    bool focusModel = false;
    bool isolateAnimation = false;
    double rawFrame = 0;
    int spriteFrame = -1;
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
            else if(arg == L"--capture-once") app.captureOnce = true;
            else if(arg == L"--capture-both" && i + 1 < argc) app.captureBothBase = argv[++i];
            else if(arg == L"--rsm-frame" && i + 1 < argc) {
                const wchar_t * value = argv[++i];
                wchar_t * end = nullptr;
                rawFrame = std::wcstod(value, &end);
                if(end == value || *end != L'\0' || !std::isfinite(rawFrame) || rawFrame < 0)
                    return 20;
                requestedFrame = true;
            }
            else if(arg == L"--sprite-frame" && i + 1 < argc) {
                const wchar_t * value = argv[++i];
                wchar_t * end = nullptr;
                const unsigned long frame = std::wcstoul(value, &end, 10);
                if(end == value || *end != L'\0' || frame >= 4) return 21;
                spriteFrame = static_cast<int>(frame);
            }
            else if(arg == L"--camera-yaw" && i + 1 < argc) {
                const wchar_t * value = argv[++i];
                wchar_t * end = nullptr;
                const double yaw = std::wcstod(value, &end);
                if(end == value || *end != L'\0' || !std::isfinite(yaw)
                || std::abs(yaw) > 1000) return 22;
                app.yaw = static_cast<float>(yaw);
                cameraOverride = true;
            }
            else if(arg == L"--camera-zoom" && i + 1 < argc) {
                const wchar_t * value = argv[++i];
                wchar_t * end = nullptr;
                const double zoom = std::wcstod(value, &end);
                if(end == value || *end != L'\0' || !std::isfinite(zoom)
                || zoom < .4 || zoom > 2.5) return 22;
                app.zoom = static_cast<float>(zoom);
                cameraOverride = true;
            }
            else if(arg == L"--isolate-animation") isolateAnimation = true;
            else if(arg == L"--focus-model") focusModel = true;
            else if(arg == L"--renderer" && i + 1 < argc) {
                const std::wstring backend = argv[++i];
                if(backend == L"d3d") { app.renderMode = maya_tile_map::RenderMode::Direct3D; app.strictD3D = true; }
                else if(backend == L"gdi") app.renderMode = maya_tile_map::RenderMode::Software;
                else return 18;
            }
        }
        LocalFree(argv);
    }
    if(!app.captureBothBase.empty()) {
        app.captureInitial = app.captureBothBase;
        app.captureInitial += L"_gdi.bmp";
        app.renderMode = maya_tile_map::RenderMode::Software;
        app.captureOnce = false;
    }
    if(requestedFrame && !maya_tile_map::applyRsmFrame(app, rawFrame)) return 20;
    if(cameraOverride && (!app.engineScene
    || maya_tile_map::orbitCamera(*app.engineScene, app.yaw, app.zoom) < 0)) return 22;
    if(focusModel && !maya_tile_map::focusModelCamera(app)) return 22;
    if(isolateAnimation) {
        if(!app.hasRsm || !app.engineScene || !app.engineScene->ModelAnimationSupported) return 23;
        bool visibleAnimatedMesh = false;
        for(const auto & batch : app.engineScene->ModelBatches) {
            const int nodeIndex = batch.RSMNodeIndex;
            if(nodeIndex < 0 || static_cast<unsigned>(nodeIndex) >= app.rsm.Nodes.size()) return 23;
            const auto & node = app.rsm.Nodes[nodeIndex];
            if(node.PositionKeyframes.size() || node.RotationKeyframes.size())
                visibleAnimatedMesh = true;
            else if(app.engineScene->Engine.SetHidden(batch.Entity, true) < 0) return 23;
        }
        if(!visibleAnimatedMesh) return 23;
    }
    if(spriteFrame >= 0 && (!app.engineScene || !app.sprite.ready()
    || selectionSpriteSetFrame(*app.engineScene->Engine.Scene,
        app.sprite, static_cast<llc::u2_t>(spriteFrame)) < 0)) return 21;
    if(verify) {
        if(!app.hasGnd || !app.hasRsm || app.gnd.lstTileGeometryData.size() != 100
        || !app.rsm.Nodes.size() || app.rsm.Nodes[0].Vertices.size() != 5
        || app.rsm.Nodes[0].Faces.size() != 6) return 6;
        const auto & pyramid = app.rsm.Nodes[0];
        llc::n3f2_t pyramidCenter{};
        for(const auto & vertex : pyramid.Vertices) pyramidCenter = pyramidCenter + vertex;
        pyramidCenter = pyramidCenter * (1.0f / pyramid.Vertices.size());
        for(const auto & face : pyramid.Faces) {
            for(const auto index : face.Vertices)
                if(index < 0 || static_cast<unsigned>(index) >= pyramid.Vertices.size()) return 24;
            const auto & a = pyramid.Vertices[face.Vertices[0]];
            const auto & b = pyramid.Vertices[face.Vertices[1]];
            const auto & c = pyramid.Vertices[face.Vertices[2]];
            const auto faceCenter = (a + b + c) * (1.0f / 3.0f);
            if((b - a).Cross(c - a).Dot(faceCenter - pyramidCenter) <= 0) return 24;
        }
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
        app.viewport = maya_tile_map::rect(190, 67, 1000, 700);
        const unsigned previousGeneration = app.sceneGeneration;
        if(!maya_tile_map::selectTile(app, {595, 383}) || app.selectedX < 0
        || app.selectedZ < 0 || app.sceneGeneration <= previousGeneration) return 19;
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
    return app.renderFailed ? 17 : static_cast<int>(message.wParam);
}
