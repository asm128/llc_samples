#include "tiled_terrain_editor.h"

#include "llc_app_impl.h"
#include "llc_bitmap_file.h"
#include "llc_engine_shader.h"
#include "llc_file.h"
#include "llc_grid_scale.h"
#include "llc_gui_composite.h"
#include "llc_gui_control_list.h"
#include "llc_json_expression.h"
#include "llc_label.h"
#include "llc_path.h"
#include "llc_runtime.h"
#include "llc_string_compose.h"

stxp ::llc::bgra GND_EDITOR_BACKGROUND = {16, 14, 12, 255};

enum GND_EDITOR_ACTION : ::llc::u0_t
	{ GND_EDITOR_ACTION_TILE_PREVIOUS
	, GND_EDITOR_ACTION_TILE_NEXT
	, GND_EDITOR_ACTION_CORNER_PREVIOUS
	, GND_EDITOR_ACTION_CORNER_NEXT
	, GND_EDITOR_ACTION_HEIGHT_LOWER
	, GND_EDITOR_ACTION_HEIGHT_RAISE
	};

sttc ::llc::err_t statusWrite(::gme::SApplication & app, ::llc::vcst_t message) {
	info_printf("%.*s", LLC_VIEW_ARGS(message));
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	editorGUI.FolderStatusText = message;
	rtrn ::llc::controlTextSet(*app.Framework.GUI, editorGUI.FolderStatus, editorGUI.FolderStatusText);
}

sttc ::llc::err_t selectionStatusUpdate(::gme::SApplication & app) {
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	::llc::astsc_t<160> text = {};
	::llc::err_t length = 0;
	if(scene.GND.Tiles.size()) {
		cnst ::llc::u2_t x = editor.SelectedTile % scene.GND.Dimensions.x;
		cnst ::llc::u2_t y = editor.SelectedTile / scene.GND.Dimensions.x;
		cnst ::llc::SROGNDTile & tile = scene.GND.Tiles[editor.SelectedTile];
		length = ::llc::sprintf_s(text.Storage, "TILE %u,%u  CORNER %u  HEIGHT %.3f", x, y, editor.SelectedCorner, tile.Height[editor.SelectedCorner]);
		if_fail_fe(length);
	}
	else {
		length = ::llc::sprintf_s(text.Storage, "%s", "NO GND LOADED");
		if_fail_fe(length);
	}
	editor.GUI.SelectionText = ::llc::vcst_t{text.Storage, (::llc::u2_t)length};
	rtrn ::llc::controlTextSet(*app.Framework.GUI, editor.GUI.SelectionStatus, editor.GUI.SelectionText);
}

sttc ::llc::err_t minimapUpdate(::gme::SApplication & app) {
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	cnst ::llc::cid_t target = ::llc::viewportControl(*app.Framework.GUI, editor.GUI.Viewports[::gme::GUI_VIEWPORT_GND], ::llc::VIEWPORT_CONTROL_TARGET);
	if(0 == scene.GND.Tiles.size()) {
		editor.Minimap = ::llc::img8bgra{};
		app.Framework.GUI->Controls.Images[target].Image = {};
		rtrn 0;
	}
	::llc::minmaxf2_t heights = {};
	heights.From(-scene.GND.Tiles[0].Height[0]);
	if_fail_fe(scene.GND.Tiles.for_each([&](cnst ::llc::SROGNDTile & tile) -> ::llc::err_t {
		heights.Min = ::llc::min(heights.Min, ::llc::min(-tile.Height[0], ::llc::min(-tile.Height[1], ::llc::min(-tile.Height[2], -tile.Height[3]))));
		heights.Max = ::llc::max(heights.Max, ::llc::max(-tile.Height[0], ::llc::max(-tile.Height[1], ::llc::max(-tile.Height[2], -tile.Height[3]))));
		rtrn 0;
	}));
	if_fail_fe(editor.MinimapSource.resize(scene.GND.Dimensions));
	cnst ::llc::f2_t range = heights.Length();
	if_fail_fe(editor.MinimapSource.Texels.enumerate([&](::llc::u2_t iTile, ::llc::bgra & pixel) -> ::llc::err_t {
		cnst ::llc::SROGNDTile & tile = scene.GND.Tiles[iTile];
		cnst ::llc::f2_t average = -(tile.Height[0] + tile.Height[1] + tile.Height[2] + tile.Height[3]) * .25f;
		cnst ::llc::f2_t ratio = range ? ::llc::clamped((average - heights.Min) / range, 0.f, 1.f) : .5f;
		pixel = iTile == editor.SelectedTile ? ::llc::YELLOW : ::llc::WHITE * ratio;
		rtrn 0;
	}));
	if_fail_fe(editor.Minimap.resize(scene.GND.Dimensions * 4U));
	if_fail_fe(::llc::grid_scale(editor.Minimap.View, editor.MinimapSource.View));
	app.Framework.GUI->Controls.Images[target].Image = editor.Minimap.View;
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

sttc ::llc::err_t terrainEngineBuild(cnst ::llc::SModelGeometryGND & model, cnst ::llc::view<cnst ::llc::img8bgra> textures, ::llc::pobj<::gme::SEntityManager> & output) {
	::llc::pobj<::gme::SEntityManager> entities = {};
	if_null_fe(entities.create());
	if_fail_fe(::llc::rasterFontDefaults(entities->Scene->Graphics->Fonts));
	if_fail_fe(model.Nodes.enumerate([&](::llc::u2_t iNode, cnst ::llc::SGeometryBuffers & geometry) -> ::llc::err_t {
		if(0 == geometry.Positions.size())
			rtrn 0;
		::llc::err_t iRenderNode = {};
		if_fail_fe(iRenderNode = entities->Scene->CreateRenderNode(geometry, "GND", true));
		::llc::SRenderNode & renderNode = entities->Scene->RenderNodes[(::llc::u2_t)iRenderNode];
		entities->Scene->RenderNodes.BaseTransforms[(::llc::u2_t)iRenderNode].Model.Scale(::llc::n3f2_t{1, -1, -1}, true);
		entities->Scene->Graphics->Shaders[renderNode.Shader].create(::llc::psTerrestrial);
		entities->Scene->Graphics->Shaders.Names[renderNode.Shader] = "psTerrestrial";
		if(textures.size()) {
			cnst ::llc::img8bgra & texture = textures[iNode % textures.size()];
			if(texture.size()) {
				::llc::SSkin & skin = *entities->Scene->Graphics->Skins[renderNode.Skin];
				::llc::SSurface & surface = *entities->Scene->Graphics->Surfaces[skin.Textures[0]];
				surface.Desc.ColorType = ::llc::COLOR_TYPE_BGRA;
				surface.Desc.BitDepth = 8;
				surface.Desc.Dimensions = texture.metrics().u1();
				if_fail_fe(surface.Data.resize(texture.byte_count()));
				memcpy(surface.Data.begin(), texture.begin(), surface.Data.size());
			}
		}
		rtrn 0;
	}));
	if_fail_fe(entities->Update(0));
	output = entities;
	rtrn 0;
}

sttc ::llc::err_t terrainModelBuild(cnst ::llc::SROGND & gnd, cnst ::llc::view<cnst ::llc::img8bgra> textures, ::llc::SModelGeometryGND & model, ::llc::pobj<::gme::SEntityManager> & entities) {
	if_fail_fe(::llc::gndGenerateModel(gnd, model));
	rtrn ::terrainEngineBuild(model, textures, entities);
}

sttc ::llc::err_t gndLoad(::gme::SApplication & app, ::llc::vcst_t requestedPath) {
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	::llc::string path = {};
	if_fail_fe(::llc::pathAbsolute(requestedPath, path));
	::llc::au0_t bytes = {};
	if_fail_fe(::llc::fileToMemory(path, bytes));
	::llc::SROGND gnd = {};
	if_fail_fe(::llc::roGNDLoad(gnd, bytes));
	::llc::aobj<::llc::img8bgra> textures = {};
	::llc::u2_t textureCount = 0;
	if_fail_fe(::textureLoad(path, gnd, textures, textureCount));
	::llc::SModelGeometryGND model = {};
	::llc::pobj<::gme::SEntityManager> entities = {};
	if_fail_fe(::terrainModelBuild(gnd, textures, model, entities));
#if defined(LLC_WINDOWS)
	if(editor.D3D) {
		editor.D3D->ReleaseDeviceResources();
		editor.D3D->EngineGraphics = entities->Scene->Graphics;
		if_fail_fe(editor.D3D->CreateDeviceResources(*entities->Scene->Graphics));
		if_fail_fe(editor.D3D->SetWindowSize(app.Framework.RootWindow.Size));
	}
#endif

	scene.GND = gnd;
	scene.GNDModel = model;
	editor.ScenePath = path;
	scene.Textures = textures;
	scene.EntityManager = entities;
	editor.SelectedTile = 0;
	editor.SelectedCorner = 0;
	cnst ::llc::f2_t mapExtent = ::llc::max((::llc::f2_t)scene.GND.Dimensions.x, (::llc::f2_t)scene.GND.Dimensions.y);
	scene.Camera.Target = {scene.GND.Dimensions.x * .5f, 0, scene.GND.Dimensions.y * -.5f};
	scene.Camera.Position = {scene.Camera.Target.x, ::llc::max(8.f, mapExtent * .75f), ::llc::max(8.f, mapExtent * .35f)};
	scene.NearFar = {.01f, ::llc::max(100.f, mapExtent * 4)};
	scene.LightPosition = {scene.Camera.Target.x - mapExtent * .25f, ::llc::max(20.f, mapExtent), scene.Camera.Target.z + mapExtent * .25f};
	if_fail_fe(::minimapUpdate(app));
	if_fail_fe(::selectionStatusUpdate(app));
	::llc::string message = {};
	if_fail_fe(::llc::append_strings(message, "Loaded GND ", ::llc::str(scene.GND.Dimensions.x), "x", ::llc::str(scene.GND.Dimensions.y), " | textures ", ::llc::str(textureCount), "/", ::llc::str(scene.Textures.size()), " | ", editor.ScenePath));
	rtrn ::statusWrite(app, message);
}

sttc ::llc::err_t modelLoad(::gme::SApplication & app, ::llc::vcst_t requestedPath) {
	::llc::string path = {};
	if_fail_fe(::llc::pathAbsolute(requestedPath, path));
	::llc::pobj<::gme::SEntityManager> entities = {};
	if_null_fe(entities.create());
	cnst ::llc::err_t entity = entities->CreateEntityFromFile(path);
	if_fail_fe(entity);
	if_fail_fe(entities->GetChildren(entity).for_each([&](::llc::eid_t child) -> ::llc::err_t {
		rtrn entities->SetShader(child, ::llc::psTerrestrial, "psTerrestrial");
	}));
	if_fail_fe(entities->Update(0));
	::gme::SSceneEditor & editor = app.SceneEditor;
#if defined(LLC_WINDOWS)
	if(editor.D3D) {
		editor.D3D->ReleaseDeviceResources();
		editor.D3D->EngineGraphics = entities->Scene->Graphics;
		if_fail_fe(editor.D3D->CreateDeviceResources(*entities->Scene->Graphics));
		if_fail_fe(editor.D3D->SetWindowSize(app.Framework.RootWindow.Size));
	}
#endif
	::gme::SScene & scene = editor.Scene;
	scene.EntityManager = entities;
	scene.GND = {};
	scene.GNDModel = {};
	scene.Textures = {};
	editor.ScenePath = path;
	editor.SelectedTile = 0;
	editor.SelectedCorner = 0;
	scene.Camera = {{200, 75, 200}, {0, 0, 0}};
	scene.NearFar = {.01f, 1000.f};
	scene.LightPosition = {200, 200, 200};
	if_fail_fe(::minimapUpdate(app));
	if_fail_fe(::selectionStatusUpdate(app));
	::llc::string message = {};
	if_fail_fe(::llc::append_strings(message, "Loaded model | ", editor.ScenePath));
	rtrn ::statusWrite(app, message);
}

sttc ::llc::err_t sceneLoad(::gme::SApplication & app, ::llc::vcst_t path) {
	if(path.size() < 4)
		rtrn ::statusWrite(app, "Choose a GND, STL or OBJ file.");
	::llc::vcst_t suffix = {};
	if_fail_fe(path.slice(suffix, path.size() - 4));
	::llc::string extension = suffix;
	::llc::tolower(extension);
	::llc::err_t result = 0;
	if(extension == ".gnd")
		result = ::gndLoad(app, path);
	else if(extension == ".stl" || extension == ".obj")
		result = ::modelLoad(app, path);
	else
		rtrn ::statusWrite(app, "Choose a GND, STL or OBJ file.");
	if_fail_fe(result);
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	::llc::vcst_t fileName = {};
	if_fail_fe(::llc::pathFilename(app.SceneEditor.ScenePath, fileName));
	editorGUI.SceneTitle = fileName;
	cnst ::llc::cid_t scene = app.SceneEditor.GUI.Viewports[::gme::GUI_VIEWPORT_Scene];
	rtrn ::llc::controlTextSet(*app.Framework.GUI, ::llc::viewportControl(*app.Framework.GUI, scene, ::llc::VIEWPORT_CONTROL_TITLE), editorGUI.SceneTitle);
}

sttc ::llc::err_t heightChange(::gme::SApplication & app, ::llc::f2_t delta) {
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	if(0 == scene.GND.Tiles.size())
		rtrn ::statusWrite(app, "Load a GND before editing.");
	::llc::SROGND updated = scene.GND;
	updated.Tiles[editor.SelectedTile].Height[editor.SelectedCorner] += delta;
	::llc::SModelGeometryGND model = {};
	::llc::pobj<::gme::SEntityManager> entities = {};
	if_fail_fe(::terrainModelBuild(updated, scene.Textures, model, entities));
#if defined(LLC_WINDOWS)
	if(editor.D3D) {
		editor.D3D->ReleaseDeviceResources();
		editor.D3D->EngineGraphics = entities->Scene->Graphics;
		if_fail_fe(editor.D3D->CreateDeviceResources(*entities->Scene->Graphics));
		if_fail_fe(editor.D3D->SetWindowSize(app.Framework.RootWindow.Size));
	}
#endif
	scene.GND = updated;
	scene.GNDModel = model;
	scene.EntityManager = entities;
	if_fail_fe(::minimapUpdate(app));
	if_fail_fe(::selectionStatusUpdate(app));
	::llc::string message = {};
	if_fail_fe(::llc::append_strings(message, "Edited tile ", ::llc::str(editor.SelectedTile), " corner ", ::llc::str(editor.SelectedCorner), " by ", ::llc::str(delta), "."));
	rtrn ::statusWrite(app, message);
}

sttc ::llc::err_t editorControlsUpdate(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	rtrn editor.GUI.EditorControls.enumerate([&](::llc::u2_t iControl, ::llc::cid_t & id) -> ::llc::err_t {
		if(false == gui.Controls.IsAction(id))
			rtrn 0;
		switch((GND_EDITOR_ACTION)iControl) {
		default: rtrn 0;
		case GND_EDITOR_ACTION_TILE_PREVIOUS: if(editor.SelectedTile) --editor.SelectedTile; break;
		case GND_EDITOR_ACTION_TILE_NEXT: if(editor.SelectedTile + 1 < scene.GND.Tiles.size()) ++editor.SelectedTile; break;
		case GND_EDITOR_ACTION_CORNER_PREVIOUS: editor.SelectedCorner = (::llc::u0_t)((editor.SelectedCorner + 3) % 4); break;
		case GND_EDITOR_ACTION_CORNER_NEXT: editor.SelectedCorner = (::llc::u0_t)((editor.SelectedCorner + 1) % 4); break;
		case GND_EDITOR_ACTION_HEIGHT_LOWER: rtrn ::heightChange(app, -.5f);
		case GND_EDITOR_ACTION_HEIGHT_RAISE: rtrn ::heightChange(app, .5f);
		}
		if_fail_fe(::minimapUpdate(app));
		rtrn ::selectionStatusUpdate(app);
	});
}

sttc ::llc::err_t viewportCreate(::llc::SGUI & gui, ::gme::SSceneEditorGUI & editorGUI, ::llc::u0_t index, ::llc::vcst_t title) {
	::llc::cid_t & viewport = editorGUI.Viewports[index];
	if_fail_fe(viewport = ::llc::viewportCreate(gui, editorGUI.Parent));
	gui.Controls.Placement[viewport].Border = {};
	gui.Controls.Placement[viewport].Margin.Left = 0;
	gui.Controls.Placement[viewport].Margin.Right = 12;
	gui.Controls.Placement[viewport].Margin.Bottom = 12;
	gui.Controls.Draw[viewport].NoBorder = true;
	cnst ::llc::cid_t titleControl = ::llc::viewportControl(gui, viewport, ::llc::VIEWPORT_CONTROL_TITLE);
	cnst ::llc::cid_t closeControl = ::llc::viewportControl(gui, viewport, ::llc::VIEWPORT_CONTROL_CLOSE);
	cnst ::llc::cid_t target = ::llc::viewportControl(gui, viewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_fail_fe(::llc::controlTextSet(gui, titleControl, title));
	gui.Controls.Text[titleControl].Align = ::llc::ALIGN_CENTER_LEFT;
	gui.Controls.Placement[titleControl].Border = {0, 0, 0, 1};
	gui.Controls.Placement[titleControl].Margin = {};
	gui.Controls.Draw[target].NoBorder = true;
	gui.Controls.Images[target].ImageAlign = ::llc::ALIGN_CENTER;
	if_fail_fe(gui.Controls.Children[viewport].enumerate([&gui](::llc::u2_t iControl, ::llc::cid_t & id) -> ::llc::err_t {
		if(iControl < ::llc::VIEWPORT_CONTROL_TITLE) {
			gui.Controls.Draw[id].NoBorder = true;
			gui.Controls.Draw[id].NoClient = true;
		}
		rtrn 0;
	}));
	gui.Controls.SetHidden(closeControl, true);
	gui.Controls.Placement[titleControl].Area.Offset.x = 0;
	gui.Controls.Constraints[titleControl].DockToControl.Right = ::llc::CID_INVALID;
	rtrn ::llc::controlMetricsInvalidate(gui, viewport);
}

sttc ::llc::err_t folderRowsRefresh(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	rtrn editorGUI.FolderControls.enumerate([&](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst ::llc::u2_t entry = i ? editorGUI.FolderOffset + i - 1 : 0;
		cnst bool visible = i < editorGUI.FolderVisibleRows && (0 == i || entry < editorGUI.FolderEntries.Name.size());
		gui.Controls.SetHidden(id, !visible);
		if(!visible)
			rtrn 0;
		::llc::vcst_t label = i ? (::llc::vcst_t)editorGUI.FolderEntries.Name[entry] : ::llc::vcst_t{".."};
		cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns(gui, id);
		if_fail_fe(label.slice(label, 0, ::llc::min(label.size(), columns)));
		rtrn ::llc::controlTextSet(gui, id, label);
	});
}

sttc ::llc::err_t folderOpen(::gme::SApplication & app, ::llc::vcst_t path) {
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	::llc::string absolute = {};
	if_fail_fe(::llc::pathAbsolute(path, absolute));
	editorGUI.FolderPath = absolute;
	if_fail_fe(::llc::pathList(editorGUI.FolderEntries, editorGUI.FolderPath, [](bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	editorGUI.FolderOffset = 0;
	::llc::vcst_t folderName = {};
	if_fail_fe(::llc::pathFilename(editorGUI.FolderPath, folderName));
	cnst ::llc::cid_t viewport = editorGUI.Viewports[::gme::GUI_VIEWPORT_Folder];
	if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, ::llc::viewportControl(*app.Framework.GUI, viewport, ::llc::VIEWPORT_CONTROL_TITLE), folderName.size() ? folderName : ::llc::vcst_t{"ROOT"}));
	if_fail_fe(::folderRowsRefresh(app));
	rtrn ::statusWrite(app, editorGUI.FolderPath);
}

sttc ::llc::err_t folderSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	cnst ::llc::cid_t target = ::llc::viewportControl(gui, editorGUI.Viewports[::gme::GUI_VIEWPORT_Folder], ::llc::VIEWPORT_CONTROL_TARGET);
	::llc::vcst_t labels[100] = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Margin = {3, 1, 3, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, target, row, ::llc::ALIGN_CENTER_LEFT, editorGUI.FolderControls));
	if_fail_fe(editorGUI.FolderControls.for_each([&](::llc::cid_t & id) -> ::llc::err_t {
		gui.Controls.Text[id].FontSelected = 7;
		rtrn 0;
	}));
	if_fail_fe(editorGUI.FolderStatus = ::llc::controlCreateChild(gui, target));
	gui.Controls.Placement[editorGUI.FolderStatus].Area = {{4, 4}, {800, 24}};
	gui.Controls.Placement[editorGUI.FolderStatus].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Text[editorGUI.FolderStatus].Align = ::llc::ALIGN_CENTER_LEFT;
	gui.Controls.Text[editorGUI.FolderStatus].FontSelected = 7;
	::llc::string initialFolder = {};
	if_fail_fe(::llc::pathAbsolute(".", initialFolder));
	rtrn ::folderOpen(app, initialFolder);
}

sttc ::llc::err_t editorSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	cnst ::llc::cid_t target = ::llc::viewportControl(gui, editorGUI.Viewports[::gme::GUI_VIEWPORT_GND], ::llc::VIEWPORT_CONTROL_TARGET);
	stxp ::llc::vcst_t labels[] = {"PREVIOUS TILE", "NEXT TILE", "PREVIOUS CORNER", "NEXT CORNER", "LOWER 0.5", "RAISE 0.5"};
	::llc::SControlPlacement row = {};
	row.Area = {{4, 4}, {176, 26}};
	row.Border = {1, 1, 1, 1};
	row.Margin = {1, 1, 1, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, target, row, ::llc::ALIGN_CENTER, editorGUI.EditorControls));
	if_fail_fe(editorGUI.EditorControls.for_each([&](::llc::cid_t & id) -> ::llc::err_t {
		gui.Controls.Constraints[id].AttachSizeToControl.x = ::llc::CID_INVALID;
		rtrn ::llc::controlMetricsInvalidate(gui, id);
	}));
	if_fail_fe(editorGUI.SelectionStatus = ::llc::controlCreateChild(gui, target));
	gui.Controls.Placement[editorGUI.SelectionStatus].Area = {{4, 4}, {420, 26}};
	gui.Controls.Placement[editorGUI.SelectionStatus].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Text[editorGUI.SelectionStatus].Align = ::llc::ALIGN_CENTER_LEFT;
	rtrn ::selectionStatusUpdate(app);
}

sttc ::llc::err_t networkSetup(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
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
	cnst ::llc::cid_t target = ::llc::viewportControl(gui, editorGUI.Viewports[::gme::GUI_VIEWPORT_Network], ::llc::VIEWPORT_CONTROL_TARGET);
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

::llc::err_t gme::sceneEditorGUISetup(::gme::SApplication & app, ::llc::cid_t parent) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	editorGUI.Parent = parent;
	cnst ::llc::u2_t firstEditorControl = gui.Controls.Draw.size();
	gui.SelectedFont = 8;
	::llc::pobj<::llc::SGUIColors> colors;
	if_null_fe(colors.create(*gui.Colors));
	if_null_fe(colors->Palette.create(*gui.Colors->Palette));
	if_null_fe(colors->ControlThemes.create(*gui.Colors->ControlThemes));
	stxp ::llc::bgra websiteColors[] =
		{ {0x12, 0x0E, 0x0B, 0xFF} // #0b0e12 background
		, {0x21, 0x18, 0x12, 0xFF} // #121821 panel
		, {0x3D, 0x31, 0x26, 0xFF} // #26313d line
		, {0xF2, 0xED, 0xE8, 0xFF} // #e8edf2 text
		, {0xB3, 0xA5, 0x98, 0xFF} // #98a5b3 muted
		, {0x95, 0xD0, 0x61, 0xFF} // #61d095 accent
		, {0x41, 0xB3, 0xE3, 0xFF} // #e3b341 evidence
		, {0x19, 0x1D, 0x0E, 0xA8} // rgba(14, 29, 25, .66) profile panel
		};
	cnst ::llc::u2_t websiteColorBase = colors->Palette->size();
	if_fail_fe((::llc::view<cnst ::llc::bgra>{websiteColors}).for_each([&colors](cnst ::llc::bgra & color) -> ::llc::err_t {
		rtrn colors->Palette->push_back(color);
	}));
	::llc::SControlTheme websiteTheme = (*colors->ControlThemes)[gui.ThemeDefault];
	::llc::view<::llc::astu2_t<::llc::UI_CONTROL_AREA_COUNT>> websiteCombos = {websiteTheme.ColorCombos.begin(), websiteTheme.ColorCombos.size()};
	if_fail_fe(websiteCombos.enumerate([websiteColorBase](::llc::u2_t iState, ::llc::astu2_t<::llc::UI_CONTROL_AREA_COUNT> & combo) -> ::llc::err_t {
		::llc::u2_t background = websiteColorBase + 7;
		::llc::u2_t border = websiteColorBase + 2;
		::llc::u2_t text = websiteColorBase + 3;
		if(iState == ::llc::GUI_CONTROL_PALETTE_DISABLED || iState == ::llc::GUI_CONTROL_PALETTE_SELECTED_DISABLED) {
			background = websiteColorBase;
			text = websiteColorBase + 4;
		}
		else if(iState == ::llc::GUI_CONTROL_PALETTE_HOVER || iState == ::llc::GUI_CONTROL_PALETTE_SELECTED_HOVER) {
			background = websiteColorBase + 1;
			border = websiteColorBase + 5;
		}
		else if(iState == ::llc::GUI_CONTROL_PALETTE_PRESSED || iState == ::llc::GUI_CONTROL_PALETTE_SELECTED_PRESSED) {
			background = websiteColorBase + 5;
			border = websiteColorBase + 5;
			text = websiteColorBase;
		}
		else if(iState == ::llc::GUI_CONTROL_PALETTE_SELECTED) {
			border = websiteColorBase + 5;
			text = websiteColorBase + 5;
		}
		else if(iState == ::llc::GUI_CONTROL_PALETTE_ACTION) {
			border = websiteColorBase + 6;
			text = websiteColorBase + 6;
		}
		combo[::llc::UI_CONTROL_AREA_BACKGROUND] = background;
		combo[::llc::UI_CONTROL_AREA_CLIENT] = background;
		combo[::llc::UI_CONTROL_AREA_BORDER_LEFT] = border;
		combo[::llc::UI_CONTROL_AREA_BORDER_TOP] = border;
		combo[::llc::UI_CONTROL_AREA_BORDER_RIGHT] = border;
		combo[::llc::UI_CONTROL_AREA_BORDER_BOTTOM] = border;
		combo[::llc::UI_CONTROL_AREA_TEXT_BACKGROUND] = websiteColorBase;
		combo[::llc::UI_CONTROL_AREA_TEXT_FACE] = text;
		rtrn 0;
	}));
	cnst ::llc::err_t websiteThemeIndex = colors->ControlThemes->push_back(websiteTheme);
	if_fail_fe(websiteThemeIndex);
	cnst ::llc::err_t transparent = colors->Palette->push_back({0, 0, 0, 0});
	if_fail_fe(transparent);
	::llc::SControlTheme terrainClientTheme = websiteTheme;
	::llc::view<::llc::astu2_t<::llc::UI_CONTROL_AREA_COUNT>> colorCombos = {terrainClientTheme.ColorCombos.begin(), terrainClientTheme.ColorCombos.size()};
	if_fail_fe(colorCombos.for_each([transparent](::llc::astu2_t<::llc::UI_CONTROL_AREA_COUNT> & combo) -> ::llc::err_t {
		combo[::llc::UI_CONTROL_AREA_BACKGROUND] = (::llc::u2_t)transparent;
		combo[::llc::UI_CONTROL_AREA_CLIENT] = (::llc::u2_t)transparent;
		rtrn 0;
	}));
	cnst ::llc::err_t terrainClientThemeIndex = colors->ControlThemes->push_back(terrainClientTheme);
	if_fail_fe(terrainClientThemeIndex);
	gui.Colors = colors;
	if_fail_fe(::viewportCreate(gui, editorGUI, ::gme::GUI_VIEWPORT_Scene, "SCENE"));
	if_fail_fe(::viewportCreate(gui, editorGUI, ::gme::GUI_VIEWPORT_GND, "GND / TILE HEIGHT"));
	if_fail_fe(::viewportCreate(gui, editorGUI, ::gme::GUI_VIEWPORT_Folder, "FOLDER"));
	if_fail_fe(::viewportCreate(gui, editorGUI, ::gme::GUI_VIEWPORT_Network, "REMOTE CLIENT / SERVER"));
	if_fail_fe(::editorSetup(app));
	if_fail_fe(::folderSetup(app));
	if_fail_fe(::networkSetup(app));
	cnst ::llc::cid_t scene = editorGUI.Viewports[::gme::GUI_VIEWPORT_Scene];
	::llc::view<::llc::SControlDraw> editorDraws = {gui.Controls.Draw.begin() + firstEditorControl, gui.Controls.Draw.size() - firstEditorControl};
	if_fail_fe(editorDraws.for_each([websiteThemeIndex](::llc::SControlDraw & draw) -> ::llc::err_t {
		draw.ColorTheme = (::llc::s1_t)(websiteThemeIndex + 1);
		draw.ColorMode = ::llc::GUI_COLOR_MODE_Flat;
		rtrn 0;
	}));
	gui.Controls.Draw[::llc::viewportControl(gui, scene, ::llc::VIEWPORT_CONTROL_TARGET)].ColorTheme = (::llc::s1_t)(terrainClientThemeIndex + 1);
	rtrn 0;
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

sttc ::llc::err_t folderUpdate(::gme::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	cnst ::llc::cid_t folderClient = ::llc::viewportControl(gui, editorGUI.Viewports[::gme::GUI_VIEWPORT_Folder], ::llc::VIEWPORT_CONTROL_TARGET);
	cnst ::llc::s1_t rowHeight = gui.Controls.Area[editorGUI.FolderControls[0]].Total.Global.Size.y;
	if(rowHeight > 0) {
		cnst ::llc::s2_t clientHeight = ::llc::max((::llc::s2_t)rowHeight * 2, (::llc::s2_t)gui.Controls.Area[folderClient].Client.Global.Size.y - 28);
		cnst ::llc::u2_t rows = (::llc::u2_t)::llc::max(2, ::llc::min((::llc::s2_t)editorGUI.FolderControls.size(), clientHeight / rowHeight));
		if(rows != editorGUI.FolderVisibleRows) {
			editorGUI.FolderVisibleRows = rows;
			cnst ::llc::u2_t entriesVisible = rows - 1;
			editorGUI.FolderOffset = ::llc::min(editorGUI.FolderOffset, editorGUI.FolderEntries.Name.size() > entriesVisible ? editorGUI.FolderEntries.Name.size() - entriesVisible : 0);
			if_fail_fe(::folderRowsRefresh(app));
		}
	}
	cnst ::llc::s2_t wheel = app.Framework.RootWindow.Input->MouseCurrent.Deltas.z;
	if(wheel && ::llc::in_range(gui.CursorPos.s1(), gui.Controls.Area[folderClient].Total.Global)) {
		cnst ::llc::u2_t entriesVisible = editorGUI.FolderVisibleRows - 1;
		cnst ::llc::u2_t maxOffset = editorGUI.FolderEntries.Name.size() > entriesVisible ? editorGUI.FolderEntries.Name.size() - entriesVisible : 0;
		editorGUI.FolderOffset = wheel > 0 ? (editorGUI.FolderOffset > 5 ? editorGUI.FolderOffset - 5 : 0) : ::llc::min(maxOffset, editorGUI.FolderOffset + 5);
		if_fail_fe(::folderRowsRefresh(app));
	}
	rtrn editorGUI.FolderControls.enumerate([&](::llc::u2_t i, ::llc::cid_t & row) -> ::llc::err_t {
		if(gui.Controls.IsHidden(row) || false == gui.Controls.IsAction(row))
			rtrn 0;
		if(0 == i) {
			::llc::string path = {}, parent = {};
			if_fail_fe(::llc::pathNameCompose(editorGUI.FolderPath, "..", path));
			if_fail_fe(::llc::pathAbsolute(path, parent));
			rtrn ::folderOpen(app, parent);
		}
		cnst ::llc::u2_t entry = editorGUI.FolderOffset + i - 1;
		if_true_fe(entry >= editorGUI.FolderEntries.Name.size());
		::llc::string path = {};
		if_fail_fe(::llc::pathNameCompose(editorGUI.FolderPath, editorGUI.FolderEntries.Name[entry], path));
		if(editorGUI.FolderEntries.Info[entry].Folder)
			rtrn ::folderOpen(app, path);
		if(::llc::failed(::sceneLoad(app, path)))
			rtrn ::statusWrite(app, "Load failed. The current scene was preserved.");
		rtrn 0;
	});
}

sttc ::llc::err_t sceneEditorDrawFrame(::gme::SApplication & app);

::llc::err_t setup(::gme::SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	app.Framework.Settings.GUIZoom = false;
	window.Size = {1440, 900};
	if_null_fe(window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(app.GUIRoot = ::llc::createScreenLayout(*app.Framework.GUI));
	if_fail_fe(::gme::sceneEditorGUISetup(app, app.GUIRoot));
	::gme::SSceneEditorGUI & editorGUI = app.SceneEditor.GUI;
	cnst ::llc::rect2s1_t initialAreas[] =
		{ {{16, 16}, {880, 560}}
		, {{912, 16}, {496, 360}}
		, {{16, 592}, {880, 280}}
		, {{912, 392}, {496, 480}}
		};
	if_fail_fe((::llc::view<cnst ::llc::rect2s1_t>{initialAreas}).enumerate([&](::llc::u2_t iViewport, cnst ::llc::rect2s1_t & area) -> ::llc::err_t {
		app.Framework.GUI->Controls.Placement[editorGUI.Viewports[iViewport]].Area = area;
		rtrn ::llc::controlMetricsInvalidate(*app.Framework.GUI, editorGUI.Viewports[iViewport]);
	}));
	if_fail_fe(::llc::guiUpdateMetrics(*app.Framework.GUI, window.Size, true));
	if(1 < app.Framework.RuntimeValues.EntryPointArgs.Positionals.size()) {
		::llc::string startupPath = {};
		if_fail_fe(::llc::pathAbsolute(app.Framework.RuntimeValues.EntryPointArgs.Positionals[1], startupPath));
		::llc::vcst_t startupFolder = {};
		if_fail_fe(::llc::pathDirectory(startupPath, startupFolder));
		if_fail_fe(::folderOpen(app, startupFolder));
		if(::llc::failed(::sceneLoad(app, startupPath)))
			if_fail_fe(::statusWrite(app, "Startup scene load failed."));
	}
#if defined(LLC_WINDOWS)
	::gme::SSceneEditor & editor = app.SceneEditor;
	cnst HRESULT result = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if(result != RPC_E_CHANGED_MODE) {
		if_true_fef(FAILED(result), "CoInitializeEx failed: 0x%08X.", (::llc::u2_t)result);
		editor.COMInitialized = true;
	}
	if_fail_fe(editor.D3D->Initialize(window.PlatformDetail.WindowHandle, editor.Scene.EntityManager->Scene->Graphics));
	if_fail_fe(editor.D3D->CreateDeviceResources(*editor.Scene.EntityManager->Scene->Graphics));
	if_fail_fe(editor.D3D->SetWindowSize(window.Size));
	window.BackBuffer = {};
#endif
	rtrn 0;
}

::llc::err_t cleanup(::gme::SApplication & app) {
	::std::lock_guard lock(app.Lock);
#if defined(LLC_WINDOWS)
	::gme::SSceneEditor & editor = app.SceneEditor;
	if(editor.D3D) {
		if(editor.D3D->DeviceResources && editor.D3D->DeviceResources->m_swapChain)
			if_fail_e(editor.D3D->Shutdown());
		editor.D3D = {};
	}
	if(editor.COMInitialized) {
		::CoUninitialize();
		editor.COMInitialized = false;
	}
#endif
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
	if_fail_fe(::editorControlsUpdate(app));
	if_fail_fe(::folderUpdate(app));
	if_fail_w(::llc::clientUpdate(app.Client, *app.Framework.GUI));
	if_fail_w(::llc::serverUpdate(app.Server, *app.Framework.GUI));
	if(app.SceneEditor.Scene.EntityManager)
		if_fail_fe(app.SceneEditor.Scene.EntityManager->Update(app.Framework.FrameInfo.Seconds.LastFrame));
	if_fail_fe(::llc::guiUpdateMetrics(*app.Framework.GUI, app.Framework.RootWindow.Size, false));
#if defined(LLC_WINDOWS) && defined(LLC_AVOID_LOCAL_APPLICATION_MODEL_EXECUTABLE_RUNTIME)
	if(app.SceneEditor.D3D)
		rtrn ::sceneEditorDrawFrame(app);
#endif
	::llc::sleep(1);
	rtrn 0;
}

sttc ::llc::err_t sceneEditorDrawD3D(::gme::SApplication & app) {
#if defined(LLC_WINDOWS)
	::gme::SSceneEditor & editor = app.SceneEditor;
	::gme::SScene & scene = editor.Scene;
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, gui.LastSize != app.Framework.RootWindow.Size || gui.LastZoom != gui.Zoom));
	::llc::SD3DApplication & d3d = *editor.D3D;
	auto & resources = *d3d.DeviceResources;
	auto context = resources.GetD3DDeviceContext();
	ID3D11RenderTargetView * renderTarget = resources.GetBackBufferRenderTargetView();
	context->OMSetRenderTargets(1, &renderTarget, resources.GetDepthStencilView());
	cnst ::llc::rgbaf clear = GND_EDITOR_BACKGROUND;
	context->ClearRenderTargetView(renderTarget, &clear.r);
	cnst ::llc::cid_t target = ::llc::viewportControl(gui, app.SceneEditor.GUI.Viewports[::gme::GUI_VIEWPORT_Scene], ::llc::VIEWPORT_CONTROL_TARGET);
	gui.Controls.Images[target].Image = {};
	if(scene.EntityManager && false == ::llc::controlHidden(gui, target)) {
		cnst ::llc::rect2s1_t area = gui.Controls.Area[target].Client.Global;
		if(area.Size.x > 0 && area.Size.y > 0) {
			cnst D3D11_VIEWPORT viewport = {(float)area.Offset.x, (float)area.Offset.y, (float)area.Size.x, (float)area.Size.y, 0, 1};
			cnst D3D11_RECT rect = {area.Offset.x, area.Offset.y, area.Offset.x + area.Size.x, area.Offset.y + area.Size.y};
			context->ClearView(renderTarget, &clear.r, &rect, 1);
			context->ClearDepthStencilView(resources.GetDepthStencilView(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
			context->RSSetViewports(1, &viewport);
			if_fail_fe(::llc::d3dDrawEngineScene(d3d.Scene, *scene.EntityManager->Scene, area.Size.u1(), scene.LightPosition, scene.Camera.Position, scene.Camera.Target, scene.NearFar));
		}
	}
	if_fail_fe(d3d.GUIStuff.RenderTarget.View.fill(GND_EDITOR_BACKGROUND));
	if_fail_fe(::llc::guiDraw(gui, d3d.GUIStuff.RenderTarget.View));
	cnst D3D11_VIEWPORT screen = resources.GetScreenViewport();
	context->RSSetViewports(1, &screen);
	rtrn ::llc::d3dGUIDraw(resources, d3d.GUIStuff);
#else
	(void)app;
	rtrn 0;
#endif
}

sttc ::llc::err_t sceneEditorDrawFrame(::gme::SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw || 0 == window.Size.x || 0 == window.Size.y) {
		::llc::sleep(8);
		rtrn 0;
	}
#if defined(LLC_WINDOWS)
	if(app.SceneEditor.D3D) {
		::llc::SD3DApplication & d3d = *app.SceneEditor.D3D;
		if(d3d.GUIStuff.RenderTarget.metrics() != window.Size.u2())
			if_fail_fe(d3d.SetWindowSize(window.Size));
		d3d.Scene.ConstantBufferScene.Time = (::llc::f2_t)app.Framework.FrameInfo.Seconds.Total;
		if_fail_fe(::sceneEditorDrawD3D(app));
		rtrn d3d.DeviceResources->Present();
	}
#endif
	if_null_fe(window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill(GND_EDITOR_BACKGROUND));
	if_fail_fe(::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View));
	window.Repaint = true;
	rtrn 0;
}

::llc::err_t draw(::gme::SApplication & app) {
	::std::unique_lock lock(app.Lock);
#if defined(LLC_WINDOWS) && defined(LLC_AVOID_LOCAL_APPLICATION_MODEL_EXECUTABLE_RUNTIME)
	if(app.SceneEditor.D3D) {
		lock.unlock();
		::llc::sleep(1);
		rtrn 0;
	}
#endif
	rtrn ::sceneEditorDrawFrame(app);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(::gme::SApplication, "LLC GND terrain editor")
