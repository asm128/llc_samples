#pragma once

#include "llc_file.h"
#include <climits>
#include <cstdlib>
#include <cwchar>
#include <string_view>
#if defined(LLC_WINDOWS)
#include <shellapi.h>
#endif

namespace maya_tile_map {
    enum ControlId : llc::u0_t {
        Viewport, TopBar, LeftPanel, RightPanel, BottomBar,
        Title, Subtitle, OpenGnd, OpenRsm, OpenRsw, Demo, Toggle,
        SceneTitle, TerrainLabel, TerrainName, ModelLabel, ModelName,
        ViewportTitle, OrbitHint, ZoomHint, SelectHint, SculptHint, ModeHint,
        ModeValue, KeysHint, SpriteHint, PlayHint,
        InspectorTitle, SelectedLabel, SelectedValue, HeightLabel, HeightValue,
        Raise, Lower, EditsLabel, EditsValue, Export, FrameLabel, FrameValue,
        Status, Performance, ControlCount
    };

    enum class FileAction : llc::u0_t { None, Gnd, Rsm, Rsw, Export };
}

struct SApplication {
    llc::SFramework Framework;
    maya_tile_map::App Editor;
    llc::astcid<maya_tile_map::ControlCount> Controls = {};
    llc::SInputBox FileInput = {};
    maya_tile_map::FileAction PendingFile = maya_tile_map::FileAction::None;
    llc::astsc_t<64> SelectedText = {}, HeightText = {}, EditsText = {}, FrameText = {};
    llc::astsc_t<64> PerformanceText = {};
    bool ExitAfterSetup = false;
    bool WindowCreated = false;
    bool VerifyFixture = false;
    bool ExportOnly = false;
    bool FocusModel = false;
    bool IsolateAnimation = false;
    bool CameraOverride = false;
    bool RequestedFrame = false;
    maya_tile_map::RenderMode InitialMode = maya_tile_map::RenderMode::Software;
    double InitialFrame = 0;
    int InitialSpriteFrame = -1;
    std::filesystem::path ExportPath;

    SApplication(llc::SRuntimeValues & runtime) : Framework(runtime, {}) {}
};

static llc::bgra uiColor(llc::u0_t r, llc::u0_t g, llc::u0_t b) { return {b, g, r, 255}; }

static llc::err_t uiTheme(llc::SGUI & gui, llc::u0_t slot, llc::bgra background,
                          llc::bgra border, llc::bgra text, llc::bgra hover) {
    auto & colors = *gui.Colors->Palette;
    const llc::u2_t backgroundId = colors.push_back(background);
    const llc::u2_t borderId = colors.push_back(border);
    const llc::u2_t textId = colors.push_back(text);
    const llc::u2_t hoverId = colors.push_back(hover);
    llc::SControlTheme & theme = (*gui.Colors->ControlThemes)[slot];
    for(llc::u2_t state = 0; state < llc::GUI_CONTROL_PALETTE_COUNT; ++state) {
        auto & areas = theme.ColorCombos[state];
        const llc::u2_t fill = state == llc::GUI_CONTROL_PALETTE_HOVER
            || state == llc::GUI_CONTROL_PALETTE_PRESSED ? hoverId : backgroundId;
        for(llc::u2_t area = 0; area < llc::UI_CONTROL_AREA_COUNT; ++area) areas[area] = fill;
        areas[llc::UI_CONTROL_AREA_BORDER_LEFT] = borderId;
        areas[llc::UI_CONTROL_AREA_BORDER_TOP] = borderId;
        areas[llc::UI_CONTROL_AREA_BORDER_RIGHT] = borderId;
        areas[llc::UI_CONTROL_AREA_BORDER_BOTTOM] = borderId;
        areas[llc::UI_CONTROL_AREA_TEXT_FACE] = textId;
    }
    return 0;
}

static llc::err_t uiControl(SApplication & app, maya_tile_map::ControlId slot,
                           llc::cid_t parent, llc::rect2s1_t area, llc::vcst_t value,
                           llc::u0_t theme, bool interactive = false, bool label = false,
                           llc::ALIGN alignment = llc::ALIGN_CENTER_LEFT, llc::s1_t font = 9) {
    llc::SGUI & gui = *app.Framework.GUI;
    const llc::cid_t id = parent == llc::CID_INVALID ? llc::controlCreate(gui)
                                                  : llc::controlCreateChild(gui, parent);
    if(id < 0) return id;
    app.Controls[slot] = id;
    gui.Controls.Placement[id].Area = area;
    gui.Controls.Placement[id].Margin = {};
    gui.Controls.Placement[id].Border = label ? llc::rectu1_t{} : llc::rectu1_t{1, 1, 1, 1};
    gui.Controls.Draw[id].ColorTheme = static_cast<llc::s1_t>(theme + 1);
    gui.Controls.Draw[id].ColorMode = llc::GUI_COLOR_MODE_Flat;
    gui.Controls.Draw[id].NoClient = label;
    gui.Controls.Draw[id].NoBorder = label;
    gui.Controls.Text[id].Align = alignment;
    if(!interactive) {
        gui.Controls.States[id].Mask = llc::bit_clear(gui.Controls.States[id].Mask, llc::GUI_CONTROL_FLAG_Hovered);
        gui.Controls.States[id].Mask = llc::bit_clear(gui.Controls.States[id].Mask, llc::GUI_CONTROL_FLAG_Pressed);
        gui.Controls.States[id].Mask = llc::bit_clear(gui.Controls.States[id].Mask, llc::GUI_CONTROL_FLAG_Action);
    }
    if_fail_fe(llc::controlFontSet(gui, id, font));
    return llc::controlTextSet(gui, id, value);
}

static llc::err_t uiSetup(SApplication & app) {
    using namespace maya_tile_map;
    llc::SGUI & gui = *app.Framework.GUI;
    gui.SelectedFont = 9;
    gui.ColorModeDefault = llc::GUI_COLOR_MODE_Flat;
    app.Framework.Settings.GUIZoom = false;
    if_fail_fe(uiControl(app, Viewport, llc::CID_INVALID, {{190, 67}, {810, 633}}, {}, 0));
    gui.Controls.Draw[app.Controls[Viewport]].NoClient = true;
    if_fail_fe(uiTheme(gui, 0, uiColor(26, 30, 38), uiColor(67, 75, 89), uiColor(226, 233, 239), uiColor(26, 30, 38)));
    if_fail_fe(uiTheme(gui, 1, uiColor(37, 42, 51), uiColor(37, 42, 51), uiColor(226, 233, 239), uiColor(37, 42, 51)));
    if_fail_fe(uiTheme(gui, 2, uiColor(37, 42, 51), uiColor(37, 42, 51), uiColor(149, 160, 174), uiColor(37, 42, 51)));
    if_fail_fe(uiTheme(gui, 3, uiColor(37, 42, 51), uiColor(37, 42, 51), uiColor(248, 178, 78), uiColor(37, 42, 51)));
    if_fail_fe(uiTheme(gui, 4, uiColor(53, 60, 71), uiColor(67, 75, 89), uiColor(226, 233, 239), uiColor(69, 77, 91)));
    if_fail_fe(uiTheme(gui, 5, uiColor(111, 79, 45), uiColor(248, 178, 78), uiColor(255, 229, 185), uiColor(132, 96, 56)));
    if_fail_fe(uiTheme(gui, 6, uiColor(30, 35, 44), uiColor(30, 35, 44), uiColor(149, 160, 174), uiColor(30, 35, 44)));
    if_fail_fe(uiControl(app, TopBar, llc::CID_INVALID, {{0, 0}, {1280, 58}}, {}, 1));
    if_fail_fe(uiControl(app, LeftPanel, llc::CID_INVALID, {{0, 58}, {179, 695}}, {}, 1));
    if_fail_fe(uiControl(app, RightPanel, llc::CID_INVALID, {{1020, 58}, {260, 695}}, {}, 1));
    if_fail_fe(uiControl(app, BottomBar, llc::CID_INVALID, {{0, 753}, {1280, 47}}, {}, 6));
    const llc::cid_t top = app.Controls[TopBar], left = app.Controls[LeftPanel];
    const llc::cid_t right = app.Controls[RightPanel], bottom = app.Controls[BottomBar];
    if_fail_fe(uiControl(app, Title, top, {{19, 8}, {180, 24}}, "MAYA  /  TILE MAP", 3, false, true));
    if_fail_fe(uiControl(app, Subtitle, top, {{15, 32}, {188, 19}}, "GND + RSM scene editor", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, OpenGnd, top, {{204, 12}, {106, 34}}, "Open GND", 4, true, false, llc::ALIGN_CENTER));
    if_fail_fe(uiControl(app, OpenRsm, top, {{319, 12}, {106, 34}}, "Open RSM", 4, true, false, llc::ALIGN_CENTER));
    if_fail_fe(uiControl(app, OpenRsw, top, {{434, 12}, {106, 34}}, "Open RSW", 4, true, false, llc::ALIGN_CENTER));
    if_fail_fe(uiControl(app, Demo, top, {{549, 12}, {104, 34}}, "Demo scene", 5, true, false, llc::ALIGN_CENTER));
    if_fail_fe(uiControl(app, Toggle, top, {{662, 12}, {150, 34}}, "Switch to D3D", 4, true, false, llc::ALIGN_CENTER));
    if_fail_fe(uiControl(app, SceneTitle, left, {{17, 24}, {155, 25}}, "SCENE", 3, false, true));
    if_fail_fe(uiControl(app, TerrainLabel, left, {{17, 61}, {155, 22}}, "Terrain", 2, false, true));
    if_fail_fe(uiControl(app, TerrainName, left, {{17, 85}, {155, 26}}, {}, 1, false, true));
    if_fail_fe(uiControl(app, ModelLabel, left, {{17, 131}, {155, 22}}, "Model", 2, false, true));
    if_fail_fe(uiControl(app, ModelName, left, {{17, 155}, {155, 26}}, {}, 1, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, ViewportTitle, left, {{17, 214}, {155, 23}}, "VIEWPORT", 3, false, true));
    if_fail_fe(uiControl(app, OrbitHint, left, {{17, 245}, {156, 27}}, "Right drag  Orbit", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, ZoomHint, left, {{17, 272}, {156, 27}}, "Mouse wheel Zoom", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, SelectHint, left, {{17, 299}, {156, 27}}, "Click tile  Select", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, SculptHint, left, {{17, 326}, {156, 27}}, "E / Q       Sculpt", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, ModeHint, left, {{17, 353}, {156, 27}}, "C / D    CPU / D3D", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, ModeValue, left, {{17, 389}, {156, 26}}, {}, 3, false, true));
    if_fail_fe(uiControl(app, KeysHint, left, {{17, 420}, {156, 27}}, "[ / ]   RSM keys", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, SpriteHint, left, {{17, 447}, {156, 27}}, "Sprite atlas 4 frames", 2, false, true, llc::ALIGN_CENTER_LEFT, 3));
    if_fail_fe(uiControl(app, PlayHint, left, {{17, 474}, {156, 27}}, "Space  Play/Pause", 2, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, InspectorTitle, right, {{13, 21}, {231, 29}}, "TILE INSPECTOR", 3, false, true));
    if_fail_fe(uiControl(app, SelectedLabel, right, {{13, 64}, {231, 27}}, "Selected tile", 2, false, true));
    if_fail_fe(uiControl(app, SelectedValue, right, {{13, 93}, {231, 31}}, {}, 1, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, HeightLabel, right, {{13, 132}, {231, 27}}, "Height (world units)", 2, false, true));
    if_fail_fe(uiControl(app, HeightValue, right, {{13, 160}, {231, 31}}, {}, 1, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, Raise, right, {{13, 211}, {229, 37}}, "Raise tile  +0.5 world", 5, true, false, llc::ALIGN_CENTER, 7));
    if_fail_fe(uiControl(app, Lower, right, {{13, 259}, {229, 37}}, "Lower tile  -0.5 world", 4, true, false, llc::ALIGN_CENTER, 7));
    if_fail_fe(uiControl(app, EditsLabel, right, {{13, 321}, {229, 27}}, "Edits in session", 2, false, true));
    if_fail_fe(uiControl(app, EditsValue, right, {{13, 347}, {229, 26}}, {}, 1, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, Export, right, {{13, 398}, {229, 38}}, "Export edited OBJ", 4, true, false, llc::ALIGN_CENTER, 7));
    if_fail_fe(uiControl(app, FrameLabel, right, {{13, 459}, {229, 27}}, "RSM raw frame", 2, false, true));
    if_fail_fe(uiControl(app, FrameValue, right, {{13, 487}, {229, 27}}, {}, 1, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, Status, bottom, {{15, 4}, {1245, 39}}, {}, 6, false, true, llc::ALIGN_CENTER_LEFT, 7));
    if_fail_fe(uiControl(app, Performance, bottom, {{1065, 4}, {195, 39}}, {}, 6, false, true, llc::ALIGN_CENTER_RIGHT, 7));
    app.FileInput.MaxLength = 1024;
    if_fail_fe(llc::inputBoxCreate(app.FileInput, gui));
    gui.Controls.Placement[app.FileInput.IdRoot].Area = {{204, 50}, {570, 24}};
    gui.Controls.Placement[app.FileInput.IdText].Area = {{0, 0}, {570, 24}};
    gui.Controls.Draw[app.FileInput.IdText].ColorTheme = 5;
    gui.Controls.Draw[app.FileInput.IdText].ColorMode = llc::GUI_COLOR_MODE_Flat;
    gui.Controls.Text[app.FileInput.IdText].Align = llc::ALIGN_CENTER_LEFT;
    if_fail_fe(llc::controlFontSet(gui, app.FileInput.IdText, 9));
    gui.Controls.SetHidden(app.FileInput.VirtualKeyboard.IdRoot, true);
    gui.Controls.SetHidden(app.FileInput.IdRoot, true);
#if !defined(LLC_WINDOWS)
    gui.Controls.SetDisabled(app.Controls[Toggle], true);
#endif
    return llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, true);
}

static llc::err_t uiLayout(SApplication & app) {
    using namespace maya_tile_map;
    llc::SWindow & window = app.Framework.RootWindow;
    llc::SGUI & gui = *app.Framework.GUI;
    const llc::s1_t width = static_cast<llc::s1_t>(window.Size.x);
    const llc::s1_t height = static_cast<llc::s1_t>(window.Size.y);
    const llc::s1_t viewX = std::min<llc::s1_t>(190, width - 1);
    const llc::s1_t viewY = std::min<llc::s1_t>(67, height - 1);
    const llc::rect2s1_t viewport{{viewX, viewY},
        {std::max<llc::s1_t>(1, width - 274 - viewX),
         std::max<llc::s1_t>(1, height - 57 - viewY)}};
    if(app.Editor.viewport == viewport && gui.LastSize == window.Size) return 0;
    app.Editor.viewport = viewport;
    gui.Controls.Placement[app.Controls[Viewport]].Area = viewport;
    gui.Controls.Placement[app.Controls[TopBar]].Area.Size.x = width;
    gui.Controls.Placement[app.Controls[LeftPanel]].Area.Size.y = std::max<llc::s1_t>(1, height - 105);
    gui.Controls.Placement[app.Controls[RightPanel]].Area = {{static_cast<llc::s1_t>(width - 260), 58},
        {260, std::max<llc::s1_t>(1, height - 105)}};
    gui.Controls.Placement[app.Controls[BottomBar]].Area = {{0, std::max<llc::s1_t>(0, height - 47)}, {width, 47}};
    gui.Controls.Placement[app.Controls[Status]].Area.Size.x = std::max<llc::s1_t>(1, width - 245);
    gui.Controls.Placement[app.Controls[Performance]].Area.Offset.x = std::max<llc::s1_t>(0, width - 215);
    return llc::guiUpdateMetrics(gui, window.Size, true);
}

static llc::err_t uiText(SApplication & app) {
    using namespace maya_tile_map;
    llc::SGUI & gui = *app.Framework.GUI;
    App & editor = app.Editor;
    if_fail_fe(llc::controlTextSet(gui, app.Controls[TerrainName], {editor.gndName.data(), static_cast<llc::u2_t>(editor.gndName.size())}));
    if_fail_fe(llc::controlTextSet(gui, app.Controls[ModelName], {editor.rsmName.data(), static_cast<llc::u2_t>(editor.rsmName.size())}));
    if_fail_fe(llc::controlTextSet(gui, app.Controls[Status], {editor.status.data(), static_cast<llc::u2_t>(editor.status.size())}));
    const llc::SFrameInfo & frame = app.Framework.FrameInfo;
    llc::err_t length = llc::sprintf_s(app.PerformanceText.Storage, "FPS %u | %.2f ms",
        frame.FrameMeter.FramesPerSecond, frame.Seconds.LastFrame * 1000);
    if_fail_fe(length);
    if_fail_fe(llc::controlTextSet(gui, app.Controls[Performance], {app.PerformanceText.Storage, static_cast<llc::u2_t>(length)}));
    if_fail_fe(llc::controlTextSet(gui, app.Controls[ModeValue], editor.renderMode == RenderMode::Direct3D ? "D3D engine" : "CPU engine"));
#if defined(LLC_WINDOWS)
    if_fail_fe(llc::controlTextSet(gui, app.Controls[Toggle], editor.renderMode == RenderMode::Direct3D ? "Switch to CPU" : "Switch to D3D"));
#else
    if_fail_fe(llc::controlTextSet(gui, app.Controls[Toggle], "CPU renderer"));
    gui.Controls.SetDisabled(app.Controls[Toggle], true);
#endif
    length = llc::sprintf_s(app.SelectedText.Storage, "%d , %d", editor.selectedX, editor.selectedZ);
    if_fail_fe(length);
    if_fail_fe(llc::controlTextSet(gui, app.Controls[SelectedValue], {app.SelectedText.Storage, static_cast<llc::u2_t>(length)}));
    float height = 0;
    if(editor.hasGnd && editor.selectedX >= 0 && editor.selectedZ >= 0
    && static_cast<unsigned>(editor.selectedX) < editor.gnd.Metrics.Size.x
    && static_cast<unsigned>(editor.selectedZ) < editor.gnd.Metrics.Size.y)
        height = worldHeight(editor, editor.gnd.lstTileGeometryData[static_cast<unsigned>(editor.selectedZ) * editor.gnd.Metrics.Size.x
            + static_cast<unsigned>(editor.selectedX)].fHeight[0]);
    length = llc::sprintf_s(app.HeightText.Storage, "%.2f", height);
    if_fail_fe(length);
    if_fail_fe(llc::controlTextSet(gui, app.Controls[HeightValue], {app.HeightText.Storage, static_cast<llc::u2_t>(length)}));
    length = llc::sprintf_s(app.EditsText.Storage, "%d", editor.edits);
    if_fail_fe(length);
    if_fail_fe(llc::controlTextSet(gui, app.Controls[EditsValue], {app.EditsText.Storage, static_cast<llc::u2_t>(length)}));
    length = llc::sprintf_s(app.FrameText.Storage, "%.0f", editor.rsmFrame);
    if_fail_fe(length);
    return llc::controlTextSet(gui, app.Controls[FrameValue], {app.FrameText.Storage, static_cast<llc::u2_t>(length)});
}

static llc::err_t rendererSet(SApplication & app, maya_tile_map::RenderMode mode) {
    maya_tile_map::App & editor = app.Editor;
    llc::SWindow & window = app.Framework.RootWindow;
    if(mode == editor.renderMode) return 0;
#if defined(LLC_WINDOWS)
    if(mode == maya_tile_map::RenderMode::Software) {
        if_fail_fe(editor.renderer.shutdown());
        editor.rendererInitialized = false;
        if_null_ve(-1, window.BackBuffer.create());
        if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
        editor.status = "CPU engine renderer.";
    }
    else {
        if(!editor.engineScene) return -1;
        if(!editor.rendererInitialized) {
            if_fail_fe(editor.renderer.initialize(window.PlatformDetail.WindowHandle, window.Size));
            editor.rendererInitialized = true;
        }
        if_fail_fe(editor.renderer.setMode(mode, *editor.engineScene));
        if_fail_fe(editor.renderer.refreshScene(*editor.engineScene));
        editor.renderedGeneration = editor.sceneGeneration;
        window.BackBuffer = {};
        editor.status = "D3D engine renderer.";
    }
#else
    if(mode == maya_tile_map::RenderMode::Direct3D) {
        editor.status = "D3D is available on Windows; CPU renderer remains active.";
        return -1;
    }
#endif
    editor.renderMode = mode;
    return 0;
}

static llc::err_t filePrompt(SApplication & app, maya_tile_map::FileAction action) {
    app.PendingFile = action;
    llc::SGUI & gui = *app.Framework.GUI;
    if_fail_fe(app.FileInput.SetText(gui, action == maya_tile_map::FileAction::Export
        ? llc::vcst_t{"edited_terrain.obj"} : llc::vcst_t{""}));
    if_fail_fe(app.FileInput.Edit(gui, true));
    gui.Controls.SetHidden(app.FileInput.VirtualKeyboard.IdRoot, true);
    return 0;
}

static llc::err_t fileSubmit(SApplication & app) {
    maya_tile_map::App & editor = app.Editor;
    const llc::string & entered = app.FileInput.Text;
    const std::filesystem::path path = entered.size()
        ? std::filesystem::path(std::u8string(entered.begin(), entered.end())) : std::filesystem::path{};
    const bool loaded = path.empty() ? false
        : app.PendingFile == maya_tile_map::FileAction::Gnd ? maya_tile_map::loadGndFile(editor, path)
        : app.PendingFile == maya_tile_map::FileAction::Rsm ? maya_tile_map::loadRsmFile(editor, path)
        : app.PendingFile == maya_tile_map::FileAction::Rsw ? maya_tile_map::loadRswFile(editor, path)
        : maya_tile_map::exportObj(editor, path);
    if(!loaded) editor.status = "Could not open or export the selected path.";
    else if(app.PendingFile == maya_tile_map::FileAction::Export)
        editor.status = "Exported edited terrain OBJ.";
    app.PendingFile = maya_tile_map::FileAction::None;
    return app.FileInput.Edit(*app.Framework.GUI, false) < 0 ? -1 : 0;
}

static llc::err_t uiActions(SApplication & app) {
    using namespace maya_tile_map;
    llc::SGUI & gui = *app.Framework.GUI;
    App & editor = app.Editor;
    if(gui.Controls.IsAction(app.Controls[OpenGnd])) {
        gui.Controls.SetAction(app.Controls[OpenGnd], false);
        if_fail_fe(filePrompt(app, FileAction::Gnd));
    }
    if(gui.Controls.IsAction(app.Controls[OpenRsm])) {
        gui.Controls.SetAction(app.Controls[OpenRsm], false);
        if_fail_fe(filePrompt(app, FileAction::Rsm));
    }
    if(gui.Controls.IsAction(app.Controls[OpenRsw])) {
        gui.Controls.SetAction(app.Controls[OpenRsw], false);
        if_fail_fe(filePrompt(app, FileAction::Rsw));
    }
    if(gui.Controls.IsAction(app.Controls[Export])) {
        gui.Controls.SetAction(app.Controls[Export], false);
        if_fail_fe(filePrompt(app, FileAction::Export));
    }
    if(gui.Controls.IsAction(app.Controls[Demo])) {
        gui.Controls.SetAction(app.Controls[Demo], false);
        if(!loadDemo(editor)) editor.status = "Could not load the built-in GND/RSM scene.";
    }
    if(gui.Controls.IsAction(app.Controls[Raise])) {
        gui.Controls.SetAction(app.Controls[Raise], false);
        adjustTile(editor, +0.5f);
    }
    if(gui.Controls.IsAction(app.Controls[Lower])) {
        gui.Controls.SetAction(app.Controls[Lower], false);
        adjustTile(editor, -0.5f);
    }
    if(gui.Controls.IsAction(app.Controls[Toggle])) {
        gui.Controls.SetAction(app.Controls[Toggle], false);
        if(rendererSet(app, editor.renderMode == RenderMode::Software ? RenderMode::Direct3D : RenderMode::Software) < 0)
            editor.status = "Could not switch renderer.";
    }
    return 0;
}

static llc::err_t cameraInputUpdate(maya_tile_map::App & editor,
                                    llc::n2s1_t mousePosition, llc::n3s1_t mouseDeltas,
                                    llc::vcu0_t buttonStates) {
    if(!editor.engineScene || !maya_tile_map::inside(editor.viewport, mousePosition)) return 0;
    if(buttonStates[1] && mouseDeltas.x) {
        editor.yaw += static_cast<float>(mouseDeltas.x) * 0.01f;
        if_fail_fe(maya_tile_map::orbitCamera(*editor.engineScene, editor.yaw, editor.zoom));
    }
    if(mouseDeltas.z) {
        editor.zoom = std::clamp(editor.zoom + (mouseDeltas.z > 0 ? 0.1f : -0.1f), 0.4f, 2.5f);
        if_fail_fe(maya_tile_map::orbitCamera(*editor.engineScene, editor.yaw, editor.zoom));
    }
    return 0;
}

static llc::err_t uiUpdate(SApplication & app) {
    using namespace maya_tile_map;
    llc::SWindow & window = app.Framework.RootWindow;
    llc::SInput & input = *window.Input;
    App & editor = app.Editor;
    if(app.FileInput.Editing) {
        const llc::err_t result = app.FileInput.Update(*app.Framework.GUI,
            app.FileInput.VirtualKeyboard, window.EventQueue, {});
        if(result < 0) return result;
        if(result == INT_MAX) if_fail_fe(fileSubmit(app));
        return 0;
    }
    if(input.KeyDown(llc::SYSTEM_KEY_Escape)) return llc::APPLICATION_STATE_EXIT;
    if_fail_fe(uiActions(app));
    if(input.KeyDown('E') || input.KeyDown(llc::SYSTEM_KEY_Up)) adjustTile(editor, +0.5f);
    if(input.KeyDown('Q') || input.KeyDown(llc::SYSTEM_KEY_Down)) adjustTile(editor, -0.5f);
    if(input.KeyDown('R') && !loadDemo(editor)) editor.status = "Could not load the built-in GND/RSM scene.";
    if(input.KeyDown('C') && rendererSet(app, RenderMode::Software) < 0) editor.status = "Could not switch to CPU renderer.";
    if(input.KeyDown('D') && rendererSet(app, RenderMode::Direct3D) < 0) editor.status = "Could not switch to D3D renderer.";
    if(input.KeyDown(llc::SYSTEM_KEY_OEM_4) && !stepRsmFrame(editor, -1))
        editor.status = "No previous RSM keyframe is available for this model.";
    if(input.KeyDown(llc::SYSTEM_KEY_OEM_6) && !stepRsmFrame(editor, +1))
        editor.status = "No next RSM keyframe is available for this model.";
    if(input.KeyDown(llc::SYSTEM_KEY_Space) && editor.engineScene
    && editor.engineScene->ModelAnimationSupported && hasRsmKeys(editor)) {
        editor.playRsm = !editor.playRsm;
        editor.status = editor.playRsm ? "RSM animation playing." : "RSM animation paused.";
        editor.lastSpriteTick = std::chrono::steady_clock::now();
    }
    if(input.ButtonDown(0) && inside(editor.viewport, input.MouseCurrent.Position))
        selectTile(editor, input.MouseCurrent.Position);
    if_fail_fe(cameraInputUpdate(editor, input.MouseCurrent.Position,
        input.MouseCurrent.Deltas.s1(), input.MouseCurrent.ButtonState));
    if(editor.engineScene && editor.captureBothBase.empty()) {
        const auto now = std::chrono::steady_clock::now();
        const double elapsed = std::chrono::duration<double>(now - editor.lastSpriteTick).count();
        if(elapsed >= .25) {
            editor.lastSpriteTick = now;
            if(editor.sprite.ready())
                if_fail_fe(selectionSpriteAdvance(*editor.engineScene->Engine.Scene, editor.sprite, elapsed));
            if(editor.playRsm && editor.hasRsm && editor.engineScene->ModelAnimationSupported) {
                llc::SRSMAnimationState state{};
                state.Frame = editor.rsmFrame;
                const llc::vceid mapped{editor.engineScene->ModelEntitiesByNode.data(),
                    static_cast<llc::u2_t>(editor.engineScene->ModelEntitiesByNode.size())};
                if_fail_fe(llc::rsmAnimationUpdate(editor.engineScene->Engine, editor.rsm, mapped,
                    state, elapsed, editor.engineScene->ModelScale));
                editor.rsmFrame = state.Frame;
            }
        }
    }
    return 0;
}

static llc::err_t uiDraw(SApplication & app) {
    using namespace maya_tile_map;
    llc::SWindow & window = app.Framework.RootWindow;
    if(window.NoDraw || !window.Size.x || !window.Size.y) return 0;
    App & editor = app.Editor;
    if(!editor.engineScene) return -1;
    if_fail_fe(uiLayout(app));
    if_fail_fe(uiText(app));
    llc::SGUI & gui = *app.Framework.GUI;
    const llc::SCamera * camera = activeCamera(*editor.engineScene);
    if(!camera) return -1;
    const llc::rgbaf clear{0.10f, 0.13f, 0.17f, 1.0f};
    llc::img<llc::bgra> captured;
    const bool capture = (!editor.captureInitial.empty() && !editor.capturedInitial)
        || (!editor.captureOnEdit.empty() && editor.edits > editor.capturedEditCount);
    if(editor.renderMode == RenderMode::Direct3D) {
#if defined(LLC_WINDOWS)
        if(!editor.rendererInitialized) {
            if_fail_fe(editor.renderer.initialize(window.PlatformDetail.WindowHandle, window.Size));
            editor.rendererInitialized = true;
        }
        if_fail_fe(editor.renderer.resize(window.Size));
        if_fail_fe(editor.renderer.setMode(RenderMode::Direct3D, *editor.engineScene));
        if(editor.renderedGeneration != editor.sceneGeneration) {
            if_fail_fe(editor.renderer.refreshScene(*editor.engineScene));
            editor.renderedGeneration = editor.sceneGeneration;
        }
        if_fail_fe(editor.renderer.renderScene(*editor.engineScene, editor.viewport, clear, camera->Position));
        gui.Controls.Views[app.Controls[Viewport]] = {};
        llc::img<llc::bgra> * overlay = editor.renderer.guiSurface();
        if(!overlay) return -1;
        if_fail_fe(overlay->View.fill({0, 0, 0, 0}));
        if_fail_fe(llc::guiDraw(gui, overlay->View));
        if_fail_fe(editor.renderer.presentD3D(capture ? &captured : nullptr));
#else
        return -1;
#endif
    }
    else {
        if_null_ve(-1, window.BackBuffer.create());
        if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
        if_fail_fe(editor.cpuScene.resize(editor.viewport.Size.u2(), uiColor(26, 33, 43), 0xFFFFFFFFu));
        if_fail_fe(llc::drawScene(editor.cpuScene.Color.View, editor.cpuScene.DepthStencil.View,
            editor.engineScene->Engine.Scene->RenderCache, *editor.engineScene->Engine.Scene,
            camera->Position, camera->Target, camera->Up, camera->NearFar, camera->Position, 0, false));
        gui.Controls.Views[app.Controls[Viewport]] = editor.cpuScene.Color.View;
        if_fail_fe(window.BackBuffer->Color.View.fill(uiColor(26, 30, 38)));
        if_fail_fe(llc::guiDraw(gui, window.BackBuffer->Color.View));
    }
    if(capture) {
        const llc::bgra * pixels = editor.renderMode == RenderMode::Direct3D
            ? captured.begin() : window.BackBuffer->Color.begin();
        if(!editor.captureInitial.empty() && !editor.capturedInitial)
            editor.capturedInitial = saveBmp(window.Size.x, window.Size.y, pixels, editor.captureInitial);
        if(!editor.captureOnEdit.empty() && editor.edits > editor.capturedEditCount
        && saveBmp(window.Size.x, window.Size.y, pixels, editor.captureOnEdit))
            editor.capturedEditCount = editor.edits;
        if(!editor.captureInitial.empty() && !editor.capturedInitial) return -1;
    }
    if(editor.capturedInitial && !editor.captureBothBase.empty()) {
        if(editor.captureBothStage == 0) {
            editor.captureBothStage = 1;
            editor.captureInitial = editor.captureBothBase;
            editor.captureInitial += "_d3d.bmp";
            editor.capturedInitial = false;
            if_fail_fe(rendererSet(app, RenderMode::Direct3D));
        }
        else app.ExitAfterSetup = true;
    }
    else if(editor.captureOnce && editor.capturedInitial) app.ExitAfterSetup = true;
    return 0;
}

static std::filesystem::path optionPath(llc::vcst_t value, const wchar_t * wideKey = nullptr,
                                        llc::u2_t occurrence = 0) {
#if defined(LLC_WINDOWS)
    if(wideKey) {
        int argc = 0;
        wchar_t ** argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
        if(argv) {
            const size_t keyLength = std::wcslen(wideKey);
            for(int i = 1; i < argc; ++i) {
                const std::wstring_view argument(argv[i]);
                if(argument == wideKey && i + 1 < argc) {
                    if(occurrence--) continue;
                    const std::filesystem::path path(argv[i + 1]);
                    ::LocalFree(argv);
                    return path;
                }
                if(argument.size() > keyLength && argument.substr(0, keyLength) == wideKey
                && argument[keyLength] == L'=') {
                    if(occurrence--) continue;
                    const std::filesystem::path path(argv[i] + keyLength + 1);
                    ::LocalFree(argv);
                    return path;
                }
            }
            ::LocalFree(argv);
        }
    }
#endif
    if(!value.size()) return {};
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

static bool optionDouble(llc::vcst_t value, double & output) {
    if(!value.size()) return false;
    const std::string text(value.begin(), value.size());
    char * end = nullptr;
    output = std::strtod(text.c_str(), &end);
    return end != text.c_str() && *end == 0 && std::isfinite(output);
}

static llc::err_t verifyFixture(maya_tile_map::App & editor) {
    using namespace maya_tile_map;
    if(!editor.hasGnd || !editor.hasRsm || editor.gnd.lstTileGeometryData.size() != 100
    || !editor.rsm.Nodes.size() || editor.rsm.Nodes[0].Vertices.size() != 5
    || editor.rsm.Nodes[0].Faces.size() != 6) return -6;
    const auto & pyramid = editor.rsm.Nodes[0];
    llc::n3f2_t pyramidCenter{};
    for(const auto & vertex : pyramid.Vertices) pyramidCenter = pyramidCenter + vertex;
    pyramidCenter = pyramidCenter * (1.0f / pyramid.Vertices.size());
    for(const auto & face : pyramid.Faces) {
        for(const auto index : face.Vertices)
            if(index < 0 || static_cast<unsigned>(index) >= pyramid.Vertices.size()) return -24;
        const auto & a = pyramid.Vertices[face.Vertices[0]];
        const auto & b = pyramid.Vertices[face.Vertices[1]];
        const auto & c = pyramid.Vertices[face.Vertices[2]];
        const auto faceCenter = (a + b + c) * (1.0f / 3.0f);
        if((b - a).Cross(c - a).Dot(faceCenter - pyramidCenter) <= 0) return -24;
    }
    const auto & beforeNeighbor = editor.gnd.lstTileGeometryData[3 * 10 + 3];
    const float beforeNorth = beforeNeighbor.fHeight[0];
    const float beforeSouth = beforeNeighbor.fHeight[2];
    adjustTile(editor, +0.5f);
    if(editor.edits != 1) return -7;
    const auto & neighbor = editor.gnd.lstTileGeometryData[3 * 10 + 3];
    if(std::abs(neighbor.fHeight[0] - beforeNorth - 5.0f) > 0.001f
    || std::abs(neighbor.fHeight[2] - beforeSouth - 5.0f) > 0.001f) return -11;
    editor.gnd.lstTileGeometryData[2 * 10 + 2].SkinMapping.SkinIndexFront = 0;
    editor.gnd.lstTileGeometryData[3 * 10 + 2].SkinMapping.SkinIndexFront = 0;
    editor.gnd.lstTileGeometryData[4 * 10 + 2].SkinMapping.SkinIndexFront = 0;
    const float beforeIsolatedNorth = neighbor.fHeight[0], beforeIsolatedSouth = neighbor.fHeight[2];
    if(!sculptConnectedTile(editor.gnd, 2, 3, +0.5f)) return -12;
    if(neighbor.fHeight[0] != beforeIsolatedNorth || neighbor.fHeight[2] != beforeIsolatedSouth) return -13;
    editor.gnd.lstTileGeometryData[2 * 10 + 2].SkinMapping.SkinIndexFront = -1;
    editor.gnd.lstTileGeometryData[3 * 10 + 2].SkinMapping.SkinIndexFront = -1;
    editor.gnd.lstTileGeometryData[4 * 10 + 2].SkinMapping.SkinIndexFront = -1;
    editor.gnd.lstTileGeometryData[3 * 10 + 3].SkinMapping.SkinIndexTop = -1;
    if(!sculptConnectedTile(editor.gnd, 2, 3, +0.5f)) return -14;
    const auto & selected = editor.gnd.lstTileGeometryData[3 * 10 + 2];
    if(std::abs(neighbor.fHeight[0] - selected.fHeight[1]) > 0.001f
    || std::abs(neighbor.fHeight[2] - selected.fHeight[3]) > 0.001f) return -15;
    editor.viewport = {{190, 67}, {810, 633}};
    const unsigned previousGeneration = editor.sceneGeneration;
    if(!selectTile(editor, {595, 383}) || editor.selectedX < 0 || editor.selectedZ < 0
    || editor.sceneGeneration <= previousGeneration) return -19;
    return 0;
}

static llc::err_t optionsApply(SApplication & app) {
    using namespace maya_tile_map;
    App & editor = app.Editor;
    const llc::SCommandLineArgs & args = app.Framework.RuntimeValues.EntryPointArgs;
    for(llc::u2_t iOption = 0; iOption < args.Options.size(); ++iOption) {
        const auto & option = args.Options[iOption];
        const llc::vcst_t key = option.Key, value = option.Val;
        llc::u2_t occurrence = 0;
        for(llc::u2_t previous = 0; previous < iOption; ++previous)
            if(args.Options[previous].Key == key) ++occurrence;
        if(key == "verify-fixture") app.VerifyFixture = true;
        else if(key == "export-only") app.ExportOnly = true;
        else if(key == "capture-once") editor.captureOnce = true;
        else if(key == "focus-model") app.FocusModel = true;
        else if(key == "isolate-animation") app.IsolateAnimation = true;
        else if(key == "gnd") { if(!value.size() || !loadGndFile(editor, optionPath(value, L"--gnd", occurrence))) return -3; }
        else if(key == "rsm") { if(!value.size() || !loadRsmFile(editor, optionPath(value, L"--rsm", occurrence))) return -4; }
        else if(key == "rsw") { if(!value.size() || !loadRswFile(editor, optionPath(value, L"--rsw", occurrence))) return -5; }
        else if(key == "export-obj") app.ExportPath = optionPath(value, L"--export-obj", occurrence);
        else if(key == "export-on-edit") editor.exportOnEdit = optionPath(value, L"--export-on-edit", occurrence);
        else if(key == "capture-initial") editor.captureInitial = optionPath(value, L"--capture-initial", occurrence);
        else if(key == "capture-on-edit") editor.captureOnEdit = optionPath(value, L"--capture-on-edit", occurrence);
        else if(key == "capture-both") editor.captureBothBase = optionPath(value, L"--capture-both", occurrence);
        else if(key == "renderer") {
            if(value == "d3d") app.InitialMode = RenderMode::Direct3D;
            else if(value == "gdi" || value == "cpu" || value == "software") app.InitialMode = RenderMode::Software;
            else return -18;
        }
        else if(key == "rsm-frame") {
            if(!optionDouble(value, app.InitialFrame) || app.InitialFrame < 0) return -20;
            app.RequestedFrame = true;
        }
        else if(key == "sprite-frame") {
            double frame = 0;
            if(!optionDouble(value, frame) || frame < 0 || frame >= 4 || std::floor(frame) != frame) return -21;
            app.InitialSpriteFrame = static_cast<int>(frame);
        }
        else if(key == "camera-yaw") {
            double yaw = 0;
            if(value.size()) {
                if(!optionDouble(value, yaw)) return -22;
            }
            else {
                if(iOption + 1 >= args.Options.size()
                || args.Options[iOption + 1].Val.size()
                || !optionDouble(args.Options[iOption + 1].Key, yaw)) return -22;
                yaw = -yaw;
                ++iOption;
            }
            if(std::abs(yaw) > 1000) return -22;
            editor.yaw = static_cast<float>(yaw);
            app.CameraOverride = true;
        }
        else if(key == "camera-zoom") {
            double zoom = 0;
            if(!optionDouble(value, zoom) || zoom < .4 || zoom > 2.5) return -22;
            editor.zoom = static_cast<float>(zoom);
            app.CameraOverride = true;
        }
    }
    if(!editor.captureBothBase.empty()) {
        editor.captureInitial = editor.captureBothBase;
        editor.captureInitial += "_gdi.bmp";
        editor.captureOnce = false;
        app.InitialMode = RenderMode::Software;
    }
    if(app.RequestedFrame && !applyRsmFrame(editor, app.InitialFrame)) return -20;
    if(app.CameraOverride && (!editor.engineScene || orbitCamera(*editor.engineScene, editor.yaw, editor.zoom) < 0)) return -22;
    if(app.FocusModel && !focusModelCamera(editor)) return -22;
    if(app.IsolateAnimation) {
        if(!editor.hasRsm || !editor.engineScene || !editor.engineScene->ModelAnimationSupported) return -23;
        bool visibleAnimatedMesh = false;
        for(const auto & batch : editor.engineScene->ModelBatches) {
            const int nodeIndex = batch.RSMNodeIndex;
            if(nodeIndex < 0 || static_cast<unsigned>(nodeIndex) >= editor.rsm.Nodes.size()) return -23;
            const auto & node = editor.rsm.Nodes[nodeIndex];
            if(node.PositionKeyframes.size() || node.RotationKeyframes.size()) visibleAnimatedMesh = true;
            else if(editor.engineScene->Engine.SetHidden(batch.Entity, true) < 0) return -23;
        }
        if(!visibleAnimatedMesh) return -23;
    }
    if(app.InitialSpriteFrame >= 0 && (!editor.engineScene || !editor.sprite.ready()
    || selectionSpriteSetFrame(*editor.engineScene->Engine.Scene, editor.sprite,
        static_cast<llc::u2_t>(app.InitialSpriteFrame)) < 0)) return -21;
    if(app.ExportOnly && app.ExportPath.empty()) return -16;
    return 0;
}

llc::err_t setup(SApplication & app) {
    using namespace maya_tile_map;
    if(!loadDemo(app.Editor)) return -2;
    if_fail_fe(optionsApply(app));
    if(app.VerifyFixture) if_fail_fe(verifyFixture(app.Editor));
    if(!app.ExportPath.empty() && !exportObj(app.Editor, app.ExportPath)) return -10;
    if(app.VerifyFixture || app.ExportOnly) {
        app.ExitAfterSetup = true;
        return 0;
    }
    llc::SWindow & window = app.Framework.RootWindow;
    window.Size = {1280, 800};
    if_null_ve(-1, window.BackBuffer.create());
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
    app.WindowCreated = true;
    app.Editor.lastSpriteTick = std::chrono::steady_clock::now();
    if_fail_fe(uiSetup(app));
    if_fail_fe(uiLayout(app));
    if(app.InitialMode == RenderMode::Direct3D) if_fail_fe(rendererSet(app, RenderMode::Direct3D));
    return 0;
}

llc::err_t cleanup(SApplication & app) {
#if defined(LLC_WINDOWS)
    if_fail_fe(app.Editor.renderer.shutdown());
#endif
    return app.WindowCreated ? llc::mainWindowDestroy(app.Framework.RootWindow) : 0;
}

llc::err_t update(SApplication & app, bool systemRequestedExit) {
    if(systemRequestedExit || app.ExitAfterSetup) return llc::APPLICATION_STATE_EXIT;
    const llc::err_t inputResult = uiUpdate(app);
    if(inputResult) return inputResult;
    const llc::err_t updated = llc::updateFramework(app.Framework);
    if(updated) return updated;
    llc::sleep(1);
    return 0;
}

llc::err_t draw(SApplication & app) { return uiDraw(app); }

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "Maya Tile Map | GND + RSM")
