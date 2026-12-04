#include "tiled_terrain_editor.h"

#include "llc_app_impl.h"
#include "llc_bitmap_file.h"
#include "llc_engine_shader.h"
#include "llc_file.h"
#include "llc_grid_scale.h"
#include "llc_gui_control_list.h"
#include "llc_json_expression.h"
#include "llc_label.h"
#include "llc_path.h"
#include "llc_runtime.h"
#include "llc_string_compose.h"

#include <limits.h>

stxp ::llc::bgra GND_EDITOR_BACKGROUND = {18, 20, 24, 255};
stxp ::llc::u0_t GND_EDITOR_CONSOLE_ROWS = 6;

enum GND_EDITOR_ACTION : ::llc::u0_t
	{ GND_EDITOR_ACTION_TILE_PREVIOUS
	, GND_EDITOR_ACTION_TILE_NEXT
	, GND_EDITOR_ACTION_CORNER_PREVIOUS
	, GND_EDITOR_ACTION_CORNER_NEXT
	, GND_EDITOR_ACTION_HEIGHT_LOWER
	, GND_EDITOR_ACTION_HEIGHT_RAISE
	};

sttc ::llc::err_t consoleRowsRefresh(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_CONSOLE].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	cnst ::llc::s1_t rowHeight = app.ConsoleControls.size() ? ::llc::max((::llc::s1_t)1, gui.Controls.Placement[app.ConsoleControls[0]].Area.Size.y) : 1;
	::llc::n2s1_t clientSize = gui.Controls.Area[target].Client.Global.Size;
	if(0 == clientSize.y)
		clientSize = gui.Controls.Placement[target].Area.Size;
	cnst ::llc::u2_t visibleCount = (::llc::u2_t)::llc::min((::llc::s3_t)app.ConsoleControls.size(), ::llc::max((::llc::s3_t)1, (::llc::s3_t)(clientSize.y - 28) / rowHeight));
	cnst ::llc::u2_t first = app.ConsoleLines.size() > visibleCount ? app.ConsoleLines.size() - visibleCount : 0;
	rtrn app.ConsoleControls.enumerate([&](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst bool visible = i < visibleCount && first + i < app.ConsoleLines.size();
		::llc::vcst_t text = {};
		if(visible) {
			text = app.ConsoleLines[first + i];
			cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns(gui, id);
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), columns)));
		}
		if_fail_fe(::llc::controlTextSet(gui, id, text));
		gui.Controls.SetHidden(id, !visible);
		rtrn 0;
	});
}

sttc ::llc::err_t consoleWrite(::gme::SApplication & app, ::llc::vcst_t message) {
	::llc::string & line = app.ConsoleLines[app.ConsoleLines.push_back({})];
	if_fail_fe(::llc::append_strings(line, message));
	if(app.ConsoleLines.size() > 64)
		if_fail_fe(app.ConsoleLines.remove(0));
	rtrn ::consoleRowsRefresh(app);
}

sttc ::llc::err_t selectionStatusUpdate(::gme::SApplication & app) {
	::llc::astsc_t<160> text = {};
	::llc::err_t length = 0;
	if(app.GND.Tiles.size()) {
		cnst ::llc::u2_t x = app.SelectedTile % app.GND.Dimensions.x;
		cnst ::llc::u2_t y = app.SelectedTile / app.GND.Dimensions.x;
		cnst ::llc::SROGNDTile & tile = app.GND.Tiles[app.SelectedTile];
		length = ::llc::sprintf_s(text.Storage, "TILE %u,%u  CORNER %u  HEIGHT %.3f", x, y, app.SelectedCorner, tile.Height[app.SelectedCorner]);
		if_fail_fe(length);
	}
	else {
		length = ::llc::sprintf_s(text.Storage, "%s", "NO GND LOADED");
		if_fail_fe(length);
	}
	app.SelectionText = ::llc::vcst_t{text.Storage, (::llc::u2_t)length};
	rtrn ::llc::controlTextSet(*app.Framework.GUI, app.SelectionStatus, app.SelectionText);
}

sttc ::llc::err_t minimapUpdate(::gme::SApplication & app) {
	if(0 == app.GND.Tiles.size()) {
		app.Minimap = ::llc::img8bgra{};
		rtrn 0;
	}
	::llc::minmaxf2_t heights = {};
	heights.From(-app.GND.Tiles[0].Height[0]);
	if_fail_fe(app.GND.Tiles.for_each([&](cnst ::llc::SROGNDTile & tile) -> ::llc::err_t {
		heights.Min = ::llc::min(heights.Min, ::llc::min(-tile.Height[0], ::llc::min(-tile.Height[1], ::llc::min(-tile.Height[2], -tile.Height[3]))));
		heights.Max = ::llc::max(heights.Max, ::llc::max(-tile.Height[0], ::llc::max(-tile.Height[1], ::llc::max(-tile.Height[2], -tile.Height[3]))));
		rtrn 0;
	}));
	if_fail_fe(app.MinimapSource.resize(app.GND.Dimensions));
	cnst ::llc::f2_t range = heights.Length();
	if_fail_fe(app.MinimapSource.Texels.enumerate([&](::llc::u2_t iTile, ::llc::bgra & pixel) -> ::llc::err_t {
		cnst ::llc::SROGNDTile & tile = app.GND.Tiles[iTile];
		cnst ::llc::f2_t average = -(tile.Height[0] + tile.Height[1] + tile.Height[2] + tile.Height[3]) * .25f;
		cnst ::llc::f2_t ratio = range ? ::llc::clamped((average - heights.Min) / range, 0.f, 1.f) : .5f;
		pixel = iTile == app.SelectedTile ? ::llc::YELLOW : ::llc::WHITE * ratio;
		rtrn 0;
	}));
	if_fail_fe(app.Minimap.resize(app.GND.Dimensions * 4U));
	if_fail_fe(::llc::grid_scale(app.Minimap.View, app.MinimapSource.View));
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_MINIMAP].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	app.Framework.GUI->Controls.Images[target].Image = app.Minimap.View;
	app.Framework.GUI->Controls.Images[target].ImageAlign = ::llc::ALIGN_CENTER_RIGHT;
	rtrn 0;
}

sttc ::llc::err_t textureLoad(::llc::vcst_t gndPath, cnst ::llc::SROGND & gnd, ::llc::aobj<::llc::img8bgra> & textures, ::llc::u2_t & loaded) {
	loaded = 0;
	if_fail_fe(textures.resize(gnd.TextureNames.size()));
	::llc::vcst_t directory = {};
	if_fail_fe(::llc::pathDirectory(gndPath, directory));
	::llc::string textureDirectory = {};
	if_fail_fe(::llc::pathNameCompose(directory, "texture", textureDirectory));
	rtrn textures.enumerate([&](::llc::u2_t iTexture, ::llc::img8bgra & texture) -> ::llc::err_t {
		::llc::string texturePath = {};
		::llc::vcst_t textureName = {gnd.TextureNames[iTexture].begin(), gnd.TextureNames[iTexture].size()};
		cnst ::llc::s2_t terminator = textureName.find((::llc::sc_t)0);
		if(0 <= terminator)
			if_fail_fe(textureName.slice(textureName, 0, (::llc::u2_t)terminator));
		if_fail_fe(::llc::pathNameCompose(textureDirectory, textureName, texturePath));
		::llc::au0_t textureBytes = {};
		if(::llc::failed(::llc::fileToMemory(texturePath, textureBytes))
		|| ::llc::failed(::llc::bmpFileLoad(textureBytes, texture))) {
			warning_printf("Texture not loaded: %.*s.", LLC_VIEW_ARGS(texturePath));
			rtrn 0;
		}
		++loaded;
		rtrn 0;
	});
}

sttc ::llc::err_t terrainEngineBuild(cnst ::llc::SModelGND & model, cnst ::llc::view<cnst ::llc::img8bgra> textures, ::llc::pobj<::llc::SEngine> & output) {
	::llc::pobj<::llc::SEngine> engine = {};
	if_null_fe(engine.create());
	if_fail_fe(::llc::rasterFontDefaults(engine->Scene->Graphics->Fonts));
	if_fail_fe(model.Nodes.enumerate([&](::llc::u2_t iNode, cnst ::llc::SGeometryBuffers & geometry) -> ::llc::err_t {
		if(0 == geometry.Positions.size())
			rtrn 0;
		::llc::err_t iRenderNode = {};
		if_fail_fe(iRenderNode = engine->Scene->CreateRenderNode(geometry, "GND", true));
		::llc::SRenderNode & renderNode = engine->Scene->RenderNodes[(::llc::u2_t)iRenderNode];
		engine->Scene->RenderNodes.BaseTransforms[(::llc::u2_t)iRenderNode].Model.Scale(::llc::n3f2_t{1, -1, -1}, true);
		engine->Scene->Graphics->Shaders[renderNode.Shader].create(::llc::psSolid);
		engine->Scene->Graphics->Shaders.Names[renderNode.Shader] = "psSolid";
		if(textures.size()) {
			cnst ::llc::img8bgra & texture = textures[iNode % textures.size()];
			if(texture.size()) {
				::llc::SSkin & skin = *engine->Scene->Graphics->Skins[renderNode.Skin];
				::llc::SSurface & surface = *engine->Scene->Graphics->Surfaces[skin.Textures[0]];
				surface.Desc.ColorType = ::llc::COLOR_TYPE_BGRA;
				surface.Desc.BitDepth = 8;
				surface.Desc.Dimensions = texture.metrics().u1();
				if_fail_fe(surface.Data.resize(texture.byte_count()));
				memcpy(surface.Data.begin(), texture.begin(), surface.Data.size());
			}
		}
		rtrn 0;
	}));
	if_fail_fe(engine->Update(0));
	output = engine;
	rtrn 0;
}

sttc ::llc::err_t terrainModelBuild(cnst ::llc::SROGND & gnd, cnst ::llc::view<cnst ::llc::img8bgra> textures, ::llc::SModelGND & model, ::llc::pobj<::llc::SEngine> & engine) {
	if_fail_fe(::llc::gndGenerateModel(gnd, model));
	rtrn ::terrainEngineBuild(model, textures, engine);
}

sttc ::llc::err_t gndLoad(::gme::SApplication & app, ::llc::vcst_t requestedPath) {
	::llc::string path = {};
	if_fail_fe(::llc::pathAbsolute(requestedPath, path));
	::llc::au0_t bytes = {};
	if_fail_fe(::llc::fileToMemory(path, bytes));
	::llc::SROGND gnd = {};
	if_fail_fe(::llc::roGNDLoad(gnd, bytes));
	::llc::aobj<::llc::img8bgra> textures = {};
	::llc::u2_t textureCount = 0;
	if_fail_fe(::textureLoad(path, gnd, textures, textureCount));
	::llc::SModelGND model = {};
	::llc::pobj<::llc::SEngine> engine = {};
	if_fail_fe(::terrainModelBuild(gnd, textures, model, engine));

	app.GND = gnd;
	app.GNDModel = model;
	app.GNDPath = path;
	app.Textures = textures;
	app.Engine = engine;
	app.SelectedTile = 0;
	app.SelectedCorner = 0;
	cnst ::llc::f2_t mapExtent = ::llc::max((::llc::f2_t)app.GND.Dimensions.x, (::llc::f2_t)app.GND.Dimensions.y);
	app.Camera.Target = {app.GND.Dimensions.x * .5f, 0, app.GND.Dimensions.y * -.5f};
	app.Camera.Position = {app.Camera.Target.x, ::llc::max(8.f, mapExtent * .75f), ::llc::max(8.f, mapExtent * .35f)};
	app.NearFar = {.01f, ::llc::max(100.f, mapExtent * 4)};
	app.LightPosition = {app.Camera.Target.x - mapExtent * .25f, ::llc::max(20.f, mapExtent), app.Camera.Target.z + mapExtent * .25f};
	if_fail_fe(::minimapUpdate(app));
	if_fail_fe(::selectionStatusUpdate(app));
	::llc::string message = {};
	if_fail_fe(::llc::append_strings(message, "Loaded ", ::llc::str(app.GND.Dimensions.x), "x", ::llc::str(app.GND.Dimensions.y), " | textures ", ::llc::str(textureCount), "/", ::llc::str(app.Textures.size()), " | ", app.GNDPath));
	rtrn ::consoleWrite(app, message);
}

sttc ::llc::err_t heightChange(::gme::SApplication & app, ::llc::f2_t delta) {
	if(0 == app.GND.Tiles.size())
		rtrn ::consoleWrite(app, "Load a GND before editing.");
	::llc::SROGND updated = app.GND;
	updated.Tiles[app.SelectedTile].Height[app.SelectedCorner] += delta;
	::llc::SModelGND model = {};
	::llc::pobj<::llc::SEngine> engine = {};
	if_fail_fe(::terrainModelBuild(updated, app.Textures, model, engine));
	app.GND = updated;
	app.GNDModel = model;
	app.Engine = engine;
	if_fail_fe(::minimapUpdate(app));
	if_fail_fe(::selectionStatusUpdate(app));
	::llc::string message = {};
	if_fail_fe(::llc::append_strings(message, "Edited tile ", ::llc::str(app.SelectedTile), " corner ", ::llc::str(app.SelectedCorner), " by ", ::llc::str(delta), "."));
	rtrn ::consoleWrite(app, message);
}

sttc ::llc::err_t editorControlsUpdate(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	rtrn app.EditorControls.enumerate([&](::llc::u2_t iControl, ::llc::cid_t & id) -> ::llc::err_t {
		if(false == gui.Controls.IsAction(id))
			rtrn 0;
		switch((GND_EDITOR_ACTION)iControl) {
		default: rtrn 0;
		case GND_EDITOR_ACTION_TILE_PREVIOUS: if(app.SelectedTile) --app.SelectedTile; break;
		case GND_EDITOR_ACTION_TILE_NEXT: if(app.SelectedTile + 1 < app.GND.Tiles.size()) ++app.SelectedTile; break;
		case GND_EDITOR_ACTION_CORNER_PREVIOUS: app.SelectedCorner = (::llc::u0_t)((app.SelectedCorner + 3) % 4); break;
		case GND_EDITOR_ACTION_CORNER_NEXT: app.SelectedCorner = (::llc::u0_t)((app.SelectedCorner + 1) % 4); break;
		case GND_EDITOR_ACTION_HEIGHT_LOWER: rtrn ::heightChange(app, -.5f);
		case GND_EDITOR_ACTION_HEIGHT_RAISE: rtrn ::heightChange(app, .5f);
		}
		if_fail_fe(::minimapUpdate(app));
		rtrn ::selectionStatusUpdate(app);
	});
}

sttc ::llc::err_t viewportCreate(::gme::SApplication & app, ::llc::u0_t index, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::llc::SViewport & viewport = app.Viewports[index];
	if_fail_fe(::llc::guiCreateViewport(gui, viewport, app.Desktop, app.ViewportActions[index], true));
	gui.Controls.Placement[viewport.IdControl].Area = area;
	gui.Controls.Placement[viewport.IdControl].Border = {3, 3, 3, 3};
	cnst ::llc::cid_t titleControl = viewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE];
	cnst ::llc::cid_t target = viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	if_fail_fe(::llc::controlTextSet(gui, titleControl, title));
	if_fail_fe(::llc::controlTextSet(gui, app.ViewportActions[index][::llc::GUI_VIEWPORT_ACTION_WRAP], "_"));
	gui.Controls.Placement[target].Area.Size = area.Size - ::llc::n2s1_t{8, 32};
	gui.Controls.Images[target].ImageAlign = ::llc::ALIGN_CENTER;
	viewport.UnfoldedSize = area.Size;
	rtrn ::llc::controlMetricsInvalidate(gui, viewport.IdControl);
}

sttc ::llc::err_t consoleSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_CONSOLE].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	::llc::astatic<::llc::vcst_t, GND_EDITOR_CONSOLE_ROWS> labels = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 20};
	row.Margin = {3, 1, 3, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, target, row, ::llc::ALIGN_CENTER_LEFT, app.ConsoleControls));
	if_fail_fe(app.ConsoleControls.for_each([&](::llc::cid_t & id) -> ::llc::err_t {
		gui.Controls.Text[id].FontSelected = 7;
		gui.Controls.States[id].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
		rtrn 0;
	}));
	if_fail_fe(::llc::inputBoxCreate(app.PathInput, gui, target));
	app.PathInput.MaxLength = 2048;
	gui.Controls.Placement[app.PathInput.IdRoot].Area = {{4, 4}, {600, 24}};
	gui.Controls.Placement[app.PathInput.IdRoot].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Placement[app.PathInput.IdText].Area = {{}, {600, 22}};
	gui.Controls.SetHidden(app.PathInput.VirtualKeyboard.IdRoot, true);
	if_fail_fe(app.PathInput.Edit(gui, true));
	if_fail_fe(::consoleWrite(app, "Enter a .gnd path and press Enter. Changes remain in memory; no writer was found in the recovered code."));
	rtrn ::consoleWrite(app, "Viewport movement and all eight resize grips are owned by SGUI control locks.");
}

sttc ::llc::err_t editorSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_MINIMAP].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	stxp ::llc::vcst_t labels[] = {"PREVIOUS TILE", "NEXT TILE", "PREVIOUS CORNER", "NEXT CORNER", "LOWER 0.5", "RAISE 0.5"};
	::llc::SControlPlacement row = {};
	row.Area = {{4, 4}, {176, 26}};
	row.Border = {1, 1, 1, 1};
	row.Margin = {1, 1, 1, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, target, row, ::llc::ALIGN_CENTER, app.EditorControls));
	if_fail_fe(app.SelectionStatus = ::llc::controlCreateChild(gui, target));
	gui.Controls.Placement[app.SelectionStatus].Area = {{4, 4}, {420, 26}};
	gui.Controls.Placement[app.SelectionStatus].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Text[app.SelectionStatus].Align = ::llc::ALIGN_CENTER_LEFT;
	rtrn ::selectionStatusUpdate(app);
}

sttc ::llc::err_t networkSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(::llc::tcpipInitialize());
	app.NetworkInitialized = true;
	if(app.Framework.JSONConfig.Reader.size()) {
		::llc::s2_t node = ::llc::jsonExpressionResolve("application.test_udp_client", app.Framework.JSONConfig.Reader, 0);
		if(0 <= node) if_fail_w(::llc::loadClientConfig(app.Framework.JSONConfig.Reader, node, app.Client));
		node = ::llc::jsonExpressionResolve("application.test_udp_server", app.Framework.JSONConfig.Reader, 0);
		if(0 <= node) if_fail_w(::llc::loadServerConfig(app.Framework.JSONConfig.Reader, node, app.Server));
	}
	if_fail_fe(::llc::setupGUI(app.Client.UI, gui));
	if_fail_fe(::llc::setupGUI(app.Server.UI, gui));
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_NETWORK].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	if_fail_fe(::llc::controlSetParent(gui, app.Client.UI.Root, target));
	if_fail_fe(::llc::controlSetParent(gui, app.Server.UI.Root, target));
	gui.Controls.Constraints[app.Client.UI.Root] = {};
	gui.Controls.Constraints[app.Server.UI.Root] = {};
	gui.Controls.Placement[app.Client.UI.Root].Area = {{4, 4}, {224, 340}};
	gui.Controls.Placement[app.Server.UI.Root].Area = {{232, 4}, {224, 340}};
	gui.Controls.SetHidden(app.Client.UI.Input[::llc::UI_CLIENT_INPUT_Exit], true);
	gui.Controls.SetHidden(app.Server.UI.Input[::llc::UI_SERVER_INPUT_Exit], true);
	rtrn ::llc::controlMetricsInvalidate(gui, target);
}

sttc ::llc::err_t guiSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 8;
	if_fail_fe(app.Desktop = ::llc::createScreenLayout(gui));
	if_fail_fe(app.Help = ::llc::controlCreateChild(gui, app.Desktop));
	gui.Controls.Placement[app.Help].Area = {{24, 12}, {1360, 30}};
	gui.Controls.Text[app.Help].Align = ::llc::ALIGN_CENTER_LEFT;
	if_fail_fe(::llc::controlTextSet(gui, app.Help, "GND: ENTER PATH IN CONSOLE | EDIT: SELECT TILE/CORNER THEN RAISE/LOWER | VIEWPORTS: DRAG TITLE, RESIZE ANY EDGE, '_' FOLDS"));
	if_fail_fe(::viewportCreate(app, ::gme::GND_EDITOR_VIEWPORT_TERRAIN, "GND TERRAIN", {{24, 50}, {860, 600}}));
	if_fail_fe(::viewportCreate(app, ::gme::GND_EDITOR_VIEWPORT_MINIMAP, "MINIMAP / TILE HEIGHT", {{910, 50}, {480, 360}}));
	if_fail_fe(::viewportCreate(app, ::gme::GND_EDITOR_VIEWPORT_CONSOLE, "GND CONSOLE", {{24, 680}, {860, 190}}));
	if_fail_fe(::viewportCreate(app, ::gme::GND_EDITOR_VIEWPORT_NETWORK, "REMOTE CLIENT / SERVER", {{910, 440}, {480, 430}}));
	if_fail_fe(::editorSetup(app));
	if_fail_fe(::consoleSetup(app));
	if_fail_fe(::networkSetup(app));
	if_fail_fe(::llc::viewportActivate(gui, app.Desktop, app.Viewports, ::gme::GND_EDITOR_VIEWPORT_TERRAIN));
	rtrn ::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, true);
}

sttc ::llc::err_t processNetworkEvent(::gme::SApplication & app, cnst ::llc::SEventSystem & systemEvent) {
	if(systemEvent.Type != ::llc::SYSTEM_EVENT_GUI)
		rtrn 0;
	rtrn ::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(systemEvent, [&](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & controlEvent) -> ::llc::err_t {
		cnst ::llc::err_t clientResult = ::llc::processGUIEvent(app.Client, *app.Framework.GUI, controlEvent);
		if_fail_fe(clientResult);
		cnst ::llc::err_t serverResult = ::llc::processGUIEvent(app.Server, *app.Framework.GUI, controlEvent);
		if_fail_fe(serverResult);
		rtrn one_if(clientResult || serverResult);
	});
}

sttc ::llc::err_t viewportsUpdate(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::SInput & input = *app.Framework.RootWindow.Input;
	rtrn (::llc::view<::llc::SViewport>{app.Viewports.begin(), app.Viewports.size()}).enumerate([&](::llc::u2_t iViewport, ::llc::SViewport & viewport) -> ::llc::err_t {
		if(::llc::controlHidden(gui, viewport.IdControl))
			rtrn 0;
		if(::llc::viewportIsPressed(gui, viewport))
			if_fail_fe(::llc::viewportActivate(gui, app.Desktop, app.Viewports, (::llc::u0_t)iViewport));
		if(gui.Controls.IsAction(viewport.IdControls[::llc::VIEWPORT_CONTROL_CLOSE])) {
			gui.Controls.SetHidden(viewport.IdControl, true);
			rtrn 0;
		}
		if(gui.Controls.IsAction(app.ViewportActions[iViewport][::llc::GUI_VIEWPORT_ACTION_WRAP]))
			if_fail_fe(::llc::viewportFold(gui, viewport));
		rtrn ::llc::viewportUpdate(gui, input, viewport);
	});
}

sttc ::llc::err_t pathInputUpdate(::gme::SApplication & app) {
	::llc::acid processableControls = {};
	if_fail_fe(::llc::guiGetProcessableControls(*app.Framework.GUI, processableControls));
	cnst ::llc::err_t inputResult = app.PathInput.Update(*app.Framework.GUI, app.PathInput.VirtualKeyboard, app.Framework.RootWindow.EventQueue, processableControls);
	if_fail_fe(inputResult);
	if(INT_MAX == inputResult && app.PathInput.Text.size()) {
		::llc::string requested = app.PathInput.Text;
		if_fail_fe(app.PathInput.SetText(*app.Framework.GUI, {}));
		if(::llc::failed(::gndLoad(app, requested)))
			if_fail_fe(::consoleWrite(app, "GND load failed. See the diagnostic log for the owning loader error."));
	}
	if(false == app.PathInput.Editing) {
		if_fail_fe(app.PathInput.Edit(*app.Framework.GUI, true));
		app.Framework.GUI->Controls.SetHidden(app.PathInput.VirtualKeyboard.IdRoot, true);
	}
	rtrn 0;
}

::llc::err_t setup(::gme::SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1440, 900};
	if_null_fe(window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::guiSetup(app));
	if(1 < app.Framework.RuntimeValues.EntryPointArgs.Positionals.size())
		if(::llc::failed(::gndLoad(app, app.Framework.RuntimeValues.EntryPointArgs.Positionals[1])))
			if_fail_fe(::consoleWrite(app, "Startup GND load failed."));
	rtrn 0;
}

::llc::err_t cleanup(::gme::SApplication & app) {
	::std::lock_guard lock(app.Lock);
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED)
		if_fail_w(::llc::clientDisconnect(app.Client.SocketClient));
	if(app.Server.SocketServer.Listen)
		if_fail_w(::llc::serverStop(app.Server.SocketServer));
	if(app.NetworkInitialized)
		if_fail_w(::llc::tcpipShutdown());
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(::gme::SApplication & app, bool systemRequestedExit) {
	::std::lock_guard lock(app.Lock);
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t frameworkResult = ::llc::updateFramework(app.Framework);
	if(frameworkResult)
		rtrn frameworkResult;
	if(app.Framework.RootWindow.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	bool networkExit = false;
	if_fail_fe(app.Framework.GUI->Controls.EventQueue.for_each([&](cnst ::llc::pobj<::llc::SEventSystem> & event) -> ::llc::err_t {
		cnst ::llc::err_t result = ::processNetworkEvent(app, *event);
		if_fail_fe(result);
		networkExit |= 0 != result;
		rtrn 0;
	}));
	if(networkExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::viewportsUpdate(app));
	if_fail_fe(::editorControlsUpdate(app));
	if_fail_fe(::pathInputUpdate(app));
	if_fail_w(::llc::clientUpdate(app.Client, *app.Framework.GUI));
	if_fail_w(::llc::serverUpdate(app.Server, *app.Framework.GUI));
	if(app.Engine)
		if_fail_fe(app.Engine->Update(app.Framework.FrameInfo.Seconds.LastFrame));
	if_fail_fe(::consoleRowsRefresh(app));
	if_fail_fe(::llc::guiUpdateMetrics(*app.Framework.GUI, app.Framework.RootWindow.Size, false));
	::llc::sleep(1);
	rtrn 0;
}

sttc ::llc::err_t terrainDraw(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::cid_t target = app.Viewports[::gme::GND_EDITOR_VIEWPORT_TERRAIN].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	if(0 == app.GND.Tiles.size() || ::llc::controlHidden(gui, target)) {
		gui.Controls.Images[target].Image = {};
		rtrn 0;
	}
	cnst ::llc::n2s1_t size = gui.Controls.Area[target].Client.Global.Size;
	if(size.x <= 0 || size.y <= 0)
		rtrn 0;
	if_fail_fe(app.TerrainTarget.resize(size.u2(), GND_EDITOR_BACKGROUND, (::llc::u2_t)-1));
	if_fail_fe(::llc::drawScene(app.TerrainTarget.Color.View, app.TerrainTarget.DepthStencil.View, app.Engine->Scene->RenderCache, *app.Engine->Scene, app.Camera.Position, app.Camera.Target, {0, 1, 0}, app.NearFar, app.LightPosition));
	gui.Controls.Images[target].Image = app.TerrainTarget.Color.View;
	rtrn 0;
}

::llc::err_t draw(::gme::SApplication & app) {
	::std::lock_guard lock(app.Lock);
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw || 0 == window.Size.x || 0 == window.Size.y)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill(GND_EDITOR_BACKGROUND));
	if_fail_fe(::terrainDraw(app));
	if_fail_fe(::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View));
	window.Repaint = true;
	rtrn 0;
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(::gme::SApplication, "LLC GND terrain editor")
