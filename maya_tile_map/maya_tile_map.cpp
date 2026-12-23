#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_runtime.h"
#include "llc_gui_inputbox.h"
#include "llc_system_key.h"

#include "fixtures.h"
#if defined(LLC_WINDOWS)
#include "engine_render.h"
#endif
#include "engine_scene.h"
#include "editor_sprite.h"
#include "llc_engine_animation.h"
#include "terrain_mesh.h"
#include "llc_ro_gnd.h"
#include "llc_ro_rsm.h"
#include "llc_ro_rsw.h"
#include "llc_img_color.h"
#include "llc_bmp.h"
#include "llc_encoding.h"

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
#if !defined(LLC_WINDOWS)
    enum class RenderMode { Software, Direct3D };
#endif
namespace {
    struct App {
        llc::SGNDFileContents gnd{};
        llc::aobj<llc::img8bgra> terrainTextures{};
        llc::SRSMFileContents rsm{};
        llc::SRSWFileContents rsw{};
        std::unique_ptr<EngineScene> engineScene;
        SelectionMarker sprite{};
#if defined(LLC_WINDOWS)
        EngineRenderer renderer;
#endif
        llc::SWindow::TOffscreen cpuScene{};
        RenderMode renderMode = RenderMode::Software;
        bool rendererInitialized = false;
        bool captureOnce = false;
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
        llc::rect2s1_t viewport = {{190, 67}, {810, 633}};
    };

    bool inside(llc::rect2s1_t bounds, llc::n2s1_t point) { return llc::in_range(point, bounds); }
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

    std::filesystem::path legacyNamePath(const std::string & name) {
        std::u8string utf8Name;
        for(const unsigned char byte : name) {
            if(byte == '\\') { utf8Name.push_back(u8'/'); continue; }
            char encoded[4] = {};
            llc::vstr_t encodedView{encoded, static_cast<llc::u2_t>(sizeof(encoded))};
            if(llc::utf8FromCodePoint(byte, encodedView) < 0) return {};
            for(llc::u2_t i = 0; i < encodedView.size(); ++i)
                utf8Name.push_back(static_cast<char8_t>(encodedView[i]));
        }
        return std::filesystem::path(utf8Name);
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
            // Extracted GRF filenames preserve each stored byte as a Unicode code point.
            const auto texturePath = gndFolder / "texture" / legacyNamePath(name);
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
        if(gndName.empty() || !readBytes(base / legacyNamePath(gndName), bytes) || !parseGnd(bytes, parsedGnd)) return false;
        llc::SRSMFileContents parsedRsm{};
        bool modelLoaded = false;
        std::string modelName;
        if(parsedRsw.RSWModels.size()) {
            modelName = fixedName(parsedRsw.RSWModels[0].Filename, sizeof(parsedRsw.RSWModels[0].Filename));
            if(!modelName.empty()) {
                const auto modelPath = base / "model" / legacyNamePath(modelName);
                if(readBytes(modelPath, bytes)) {
                    llc::SRSMFileContents candidate{};
                    if(parseRsm(bytes, candidate)) {
                        replaceParsed(parsedRsm, std::move(candidate));
                        modelLoaded = true;
                    }
                }
                if(!modelLoaded && readBytes(base / legacyNamePath(modelName), bytes)) {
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

    bool exportObj(const App & app, const std::filesystem::path & path) {
        if(!app.hasGnd) return false;
        return exportTerrainObj(app.gnd, app.selectedX, app.selectedZ, app.edits, path);
    }

    bool saveBmp(int width, int height, const llc::bgra * pixels, const std::filesystem::path & path) {
        if(width <= 0 || height <= 0 || !pixels) return false;
        llc::au0_t bytes;
        if(llc::bmpFileWrite({pixels, {static_cast<llc::u2_t>(width), static_cast<llc::u2_t>(height)}}, bytes) < 0) return false;
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if(output) output.write(reinterpret_cast<const char *>(bytes.begin()), bytes.size());
        return static_cast<bool>(output);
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

    bool selectTile(App & app, llc::n2s1_t point) {
        if(!app.hasGnd || !app.engineScene || !inside(app.viewport, point)) return false;
        const llc::SCamera * camera = activeCamera(*app.engineScene);
        if(!camera) return false;
        const float width = static_cast<float>(app.viewport.Size.x);
        const float height = static_cast<float>(app.viewport.Size.y);
        const float halfField = static_cast<float>(llc::math_pi) * 0.125f;
        const float spread = std::tan(halfField);
        const float nx = (2.0f * (point.x - app.viewport.Offset.x + .5f) / width - 1.0f) * width / height * spread;
        const float ny = (1.0f - 2.0f * (point.y - app.viewport.Offset.y + .5f) / height) * spread;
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


}
}
#include "maya_tile_map_gui.h"
