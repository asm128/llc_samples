#include "llc_side.h"
#include "llc_side_viewport.h"

#include "llc_file.h"
#include "llc_gui_composite.h"
#include "llc_label.h"
#include "llc_path.h"

stxp ::llc::u0_t SIDE_THEME_COUNT = 3;
stxp ::llc::u0_t SIDE_PALETTE_SHADE_COUNT = 16;

sttc ::llc::SColorBGRA sideThemeColor(::llc::u0_t theme) nxpt {
	stxp ::llc::SColorBGRA colors[] = {{248, 208, 72}, {32, 176, 248}, {232, 232, 232}};
	rtrn colors[theme % ::llc::size(colors)];
}

sttc ::llc::SColorBGRA sideShade(::llc::SColorBGRA color, ::llc::u0_t shade) nxpt {
	shade = ::llc::min(shade, (::llc::u0_t)(SIDE_PALETTE_SHADE_COUNT - 1));
	rtrn color * ((SIDE_PALETTE_SHADE_COUNT - (::llc::f2_t)shade) / SIDE_PALETTE_SHADE_COUNT);
}

sttc ::llc::SColorBGRA sideTextColor(::llc::SColorBGRA background) nxpt {
	cnst ::llc::u2_t luminance = (::llc::u2_t)background.r * 299 + (::llc::u2_t)background.g * 587 + (::llc::u2_t)background.b * 114;
	rtrn ::sideShade({255, 255, 255}, luminance > 150000 ? 15 : 1);
}

sttc ::llc::err_t sideResourcesCreate(::llc::SGUI & gui) {
	if_true_fe(0 == gui.Colors.create());
	if_fail_fe(gui.Colors->Palettes.resize(SIDE_THEME_COUNT * ::llc::GUI_CONTROL_PALETTE_COUNT));
	for(::llc::u0_t iTheme = 0; iTheme < SIDE_THEME_COUNT; ++iTheme)
	for(::llc::u0_t iState = 0; iState < ::llc::GUI_CONTROL_PALETTE_COUNT; ++iState) {
		::llc::astatic<::llc::bgra, ::llc::UI_CONTROL_AREA_COUNT> & palette = gui.Colors->Palettes[iTheme * ::llc::GUI_CONTROL_PALETTE_COUNT + iState];
		cnst ::llc::SColorBGRA tone = ::sideThemeColor(iTheme);
		cnst ::llc::u0_t shade = iState == ::llc::GUI_CONTROL_PALETTE_DISABLED ? 5 : iState == ::llc::GUI_CONTROL_PALETTE_HOVER ? 11 : 8;
		cnst ::llc::SColorBGRA base = ::sideShade(tone, shade);
		cnst ::llc::SColorBGRA border = ::sideShade(tone, shade > 2 ? shade - 2 : 0);
		for(::llc::u2_t iArea = 0; iArea < palette.size(); ++iArea)
			palette[iArea] = base;
		palette[::llc::UI_CONTROL_AREA_BACKGROUND] = ::sideShade(tone, (::llc::u0_t)::llc::min((::llc::u0_t)15, (::llc::u0_t)(shade + 5)));
		palette[::llc::UI_CONTROL_AREA_CLIENT] = base;
		palette[::llc::UI_CONTROL_AREA_BORDER_LEFT] = border;
		palette[::llc::UI_CONTROL_AREA_BORDER_TOP] = border;
		palette[::llc::UI_CONTROL_AREA_BORDER_RIGHT] = border;
		palette[::llc::UI_CONTROL_AREA_BORDER_BOTTOM] = border;
		palette[::llc::UI_CONTROL_AREA_TEXT_BACKGROUND] = ::sideShade(tone, (::llc::u0_t)::llc::min((::llc::u0_t)15, (::llc::u0_t)(shade + 2)));
		palette[::llc::UI_CONTROL_AREA_TEXT_FACE] = ::sideTextColor(base);
	}
	::llc::SRasterFontManager fonts = {};
	if_fail_fe(::llc::rasterFontDefaults(fonts));
	gui.Fonts = fonts.Fonts;
	rtrn 0;
}

void sideThemeApply(::llc::SGUI & gui, ::llc::cid_t idControl, ::llc::u0_t theme) nxpt {
	if(::llc::controlInvalid(gui, idControl))
		rtrn;
	::llc::SControlDraw & draw = gui.Controls.Draw[idControl];
	draw.UseNewPalettes = true;
	for(::llc::u0_t iState = 0; iState < ::llc::GUI_CONTROL_PALETTE_COUNT; ++iState)
		draw.Palettes[iState] = (::llc::s1_t)((theme % SIDE_THEME_COUNT) * ::llc::GUI_CONTROL_PALETTE_COUNT + iState);
}

sttc bool sideFolderHasParent(cnst ::llc::SPathTree & paths) {
	::llc::vcst_t parent = {};
	rtrn 0 <= ::llc::pathDirectory(paths.Root, parent) && parent.size() && parent != paths.Root;
}

sttc ::llc::err_t sideListCreate(SSideApp & app, ::llc::cid_t client, SFileControlList & list, ::llc::u0_t theme) {
	::llc::aobj<::llc::vcst_t> labels = {};
	if_fail_fe(labels.resize(SIDE_ROW_CAPACITY));
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Border = {1, 1, 1, 1};
	row.Margin = {2, 1, 2, 1};
	list.IdRoot = client;
	if_fail_fe(::llc::guiCreateControlList(app.GUI, ::llc::DIRECTION_DOWN, {labels.begin(), labels.size()}, client, row, ::llc::ALIGN_CENTER_LEFT, list.IdControls));
	for(::llc::u2_t i = 0; i < list.IdControls.size(); ++i) {
		app.GUI.Controls.Text[list.IdControls[i]].FontSelected = 7;
		sideThemeApply(app.GUI, list.IdControls[i], theme);
	}
	rtrn 0;
}

sttc ::llc::err_t sideScrollCreate(SSideApp & app, ::llc::SSlider & slider, ::llc::cid_t idViewport, bool vertical) {
	const ::llc::cid_t client = ::llc::viewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_true_fe(client < 0);
	if_fail_fe(::llc::sliderCreate(slider, app.GUI, client, vertical ? ::llc::rect2s1_t{{0, 0}, {12, 0}} : ::llc::rect2s1_t{{0, 0}, {0, 12}}, vertical, 0));
	::llc::SControlPlacement & placement = app.GUI.Controls.Placement[slider.IdRoot];
	placement.Area.Offset = {};
	placement.Align = vertical ? ::llc::ALIGN_TOP_RIGHT : ::llc::ALIGN_BOTTOM_LEFT;
	if(vertical)
		app.GUI.Controls.Constraints[slider.IdRoot].AttachSizeToControl = {-1, slider.IdRoot};
	else
		app.GUI.Controls.Constraints[slider.IdRoot].AttachSizeToControl.x = slider.IdRoot;
	app.GUI.Controls.SetHidden(slider.IdRoot, true);
	sideThemeApply(app.GUI, slider.IdRoot, 2);
	sideThemeApply(app.GUI, slider.IdThumb, 2);
	rtrn 0;
}

sttc ::llc::err_t sideDirectoryRefresh(SSideApp & app, SPathList & directory) {
	const bool hasParent = ::sideFolderHasParent(directory.PathContents);
	const ::llc::u2_t itemCount = (::llc::u2_t)(directory.PathContents.Name.size() + (hasParent ? 1 : 0));
	const ::llc::cid_t client = ::llc::viewportControl(app.GUI, directory.IdViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	const ::llc::u2_t rowHeight = directory.Files.IdControls.size() ? (::llc::u2_t)::llc::max((::llc::s1_t)1, app.GUI.Controls.Placement[directory.Files.IdControls[0]].Area.Size.y) : 1;
	const ::llc::s3_t visibleCount = ::llc::max((::llc::s3_t)1, (::llc::s3_t)app.GUI.Controls.Area[client].Client.Global.Size.y / (::llc::s3_t)rowHeight);
	const ::llc::s3_t maxOffset = ::llc::max((::llc::s3_t)0, (::llc::s3_t)itemCount - visibleCount);
	const ::llc::u0_t directoryIndex = (::llc::u0_t)(&directory - app.Directories.begin());
	app.DirectoryScrollY[directoryIndex].ValueLimits = {0, ::llc::max((::llc::s3_t)1, maxOffset)};
	if_fail_fe(::llc::sliderSetValue(app.DirectoryScrollY[directoryIndex], app.GUI, maxOffset ? app.DirectoryScrollY[directoryIndex].ValueCurrent : 0));
	const bool showScroll = maxOffset != 0;
	app.GUI.Controls.SetHidden(app.DirectoryScrollY[directoryIndex].IdRoot, !showScroll);
	const ::llc::u2_t firstVisible = (::llc::u2_t)(maxOffset ? app.DirectoryScrollY[directoryIndex].ValueCurrent : 0);
	for(::llc::u2_t i = 0; i < directory.Files.IdControls.size(); ++i) {
		const ::llc::u2_t item = firstVisible + i;
		const bool visible = i < (::llc::u2_t)visibleCount && item < itemCount;
		const ::llc::cid_t id = directory.Files.IdControls[i];
		app.GUI.Controls.SetHidden(id, !visible);
		if(!visible)
			continue;
		::llc::vcst_t text = hasParent && item == 0 ? ::llc::vcst_t{".."} : directory.PathContents.Name[item - (hasParent ? 1 : 0)];
		if_fail_fe(::llc::controlTextSet(app.GUI, id, text));
		sideThemeApply(app.GUI, id, hasParent && item == 0 ? 2 : directory.PathContents.Info[item - (hasParent ? 1 : 0)].Folder ? 1 : 0);
	}
	rtrn 0;
}

sttc ::llc::err_t sideDirectoryLoad(SSideApp & app, SPathList & directory, ::llc::vcst_t path) {
	if_fail_fe(::llc::pathAbsolute(path, directory.PathContents.Root));
	if_fail_fe(::llc::pathList(directory.PathContents, directory.PathContents.Root, [] (bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	const ::llc::cid_t title = ::llc::viewportControl(app.GUI, directory.IdViewport, ::llc::VIEWPORT_CONTROL_TITLE);
	::llc::vcst_t folderName = {};
	if_fail_fe(::llc::pathFilename(directory.PathContents.Root, folderName));
	if_fail_fe(::llc::controlTextSet(app.GUI, title, folderName.size() ? folderName : ::llc::vcst_t{"ROOT"}));
	rtrn ::sideDirectoryRefresh(app, directory);
}

sttc ::llc::err_t sideEditorRefresh(SSideApp & app, ::llc::u0_t index) {
	SFileEditor & editor = app.Editors[index];
	const ::llc::cid_t client = ::llc::viewportControl(app.GUI, editor.IdViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	const ::llc::u2_t rowHeight = editor.Lines.IdControls.size() ? (::llc::u2_t)::llc::max((::llc::s1_t)1, app.GUI.Controls.Placement[editor.Lines.IdControls[0]].Area.Size.y) : 1;
	const ::llc::u0_t charWidth = ::llc::max((::llc::u0_t)1, (::llc::u0_t)app.GUI.Fonts[app.GUI.SelectedFont]->CharSize.x);
	const ::llc::s3_t visibleCount = ::llc::max((::llc::s3_t)1, (::llc::s3_t)app.GUI.Controls.Area[client].Client.Global.Size.y / rowHeight);
	const ::llc::s3_t visibleColumns = ::llc::max((::llc::s3_t)1, (::llc::s3_t)app.GUI.Controls.Area[client].Client.Global.Size.x / charWidth);
	const ::llc::s3_t maxOffsetY = ::llc::max((::llc::s3_t)0, (::llc::s3_t)editor.FileLines.size() - visibleCount);
	const ::llc::s3_t maxOffsetX = ::llc::max((::llc::s3_t)0, (::llc::s3_t)editor.FileLineWidthMax - visibleColumns);
	app.EditorScrollY[index].ValueLimits = {0, ::llc::max((::llc::s3_t)1, maxOffsetY)};
	app.EditorScrollX[index].ValueLimits = {0, ::llc::max((::llc::s3_t)1, maxOffsetX)};
	if_fail_fe(::llc::sliderSetValue(app.EditorScrollY[index], app.GUI, maxOffsetY ? app.EditorScrollY[index].ValueCurrent : 0));
	if_fail_fe(::llc::sliderSetValue(app.EditorScrollX[index], app.GUI, maxOffsetX ? app.EditorScrollX[index].ValueCurrent : 0));
	app.GUI.Controls.SetHidden(app.EditorScrollY[index].IdRoot, maxOffsetY == 0);
	app.GUI.Controls.SetHidden(app.EditorScrollX[index].IdRoot, maxOffsetX == 0);
	const ::llc::u2_t firstLine = (::llc::u2_t)(maxOffsetY ? app.EditorScrollY[index].ValueCurrent : 0);
	const ::llc::u2_t firstColumn = (::llc::u2_t)(maxOffsetX ? app.EditorScrollX[index].ValueCurrent : 0);
	for(::llc::u2_t i = 0; i < editor.Lines.IdControls.size(); ++i) {
		const ::llc::cid_t id = editor.Lines.IdControls[i];
		const ::llc::u2_t line = firstLine + i;
		const bool visible = i < (::llc::u2_t)visibleCount && line < editor.FileLines.size();
		app.GUI.Controls.SetHidden(id, !visible);
		::llc::vcst_t text = {};
		if(visible) {
			text = editor.FileLines[line];
			if(firstColumn < text.size()) {
				if_fail_fe(text.slice(text, firstColumn));
			}
			else {
				text = {};
			}
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), ::llc::guiViewportTextColumns(app.GUI, id))));
			if(app.GUI.Controls.Text[id].Text != text)
				if_fail_fe(::llc::controlTextSet(app.GUI, id, text));
		}
		::llc::apod<::llc::STextState> & states = app.GUI.Controls.TextState[id];
		if_fail_fe(states.resize(app.GUI.Controls.Text[id].Text.size(), ::llc::STextState{}));
		const ::llc::u2_t lineOffset = visible ? ::fileViewerLineOffset(editor, line) + firstColumn : 0;
		for(::llc::u2_t iCharacter = 0; iCharacter < states.size(); ++iCharacter) {
			bool selected = false;
			for(::llc::u2_t iSelection = 0; iSelection < editor.TextSelections.size(); ++iSelection) {
				cnst ::llc::rangeu2_t selection = editor.TextSelections[iSelection];
				if(selection.Count && lineOffset + iCharacter >= selection.Offset && lineOffset + iCharacter < selection.Offset + selection.Count) {
					selected = true;
					break;
				}
			}
			states[iCharacter].Flag = ::llc::setSelected(states[iCharacter].Flag, states[iCharacter].Mask, selected);
			states[iCharacter].Flag = ::llc::setSwapColors(states[iCharacter].Flag, states[iCharacter].Mask, selected);
		}
	}
	app.GUI.Controls.SetHidden(editor.IdCursor, true);
	if(editor.Cursor.y >= firstLine && editor.Cursor.y < firstLine + visibleCount && editor.Cursor.x >= firstColumn && editor.Cursor.x <= firstColumn + visibleColumns) {
		for(::llc::u2_t i = 0; i < editor.Lines.IdControls.size(); ++i) {
			if(i + firstLine != editor.Cursor.y)
				continue;
			app.GUI.Controls.Placement[editor.IdCursor].Area.Offset = app.GUI.Controls.Placement[editor.Lines.IdControls[i]].Area.Offset + ::llc::n2s1_t{(::llc::s1_t)((editor.Cursor.x - firstColumn) * charWidth), 0};
			app.GUI.Controls.Placement[editor.IdCursor].Area.Size = {(::llc::s1_t)charWidth, (::llc::s1_t)rowHeight};
			app.GUI.Controls.SetHidden(editor.IdCursor, false);
			if_fail_fe(::llc::controlMetricsInvalidate(app.GUI, editor.IdCursor));
			break;
		}
	}
	rtrn 0;
}

sttc ::llc::err_t sideEditorOpen(SSideApp & app, ::llc::u0_t index, ::llc::vcst_t path) {
	SFileEditor & editor = app.Editors[index];
	if_fail_fe(::llc::fileToMemory(path, editor.FileText, 1024 * 1024));
	editor.FilePath = path;
	editor.Cursor = {};
	editor.TextSelections.clear();
	editor.SelectionAnchor = editor.SelectionActive = (::llc::u2_t)-1;
	if_fail_fe(::fileViewerTextViewsRebuild(editor));
	::llc::vcst_t filename = {};
	if_fail_fe(::llc::pathFilename(editor.FilePath, filename));
	if_fail_fe(::llc::controlTextSet(app.GUI, ::llc::viewportControl(app.GUI, editor.IdViewport, ::llc::VIEWPORT_CONTROL_TITLE), filename));
	return ::sideEditorRefresh(app, index);
}

sttc ::llc::err_t sideLayout(SSideApp & app) {
	const ::llc::n2s1_t size = app.Framework.RootWindow.Size.s1();
	const ::llc::s1_t barHeight = 28, margin = 4, gap = 4;
	const ::llc::s1_t contentHeight = ::llc::max((::llc::s1_t)1, (::llc::s1_t)(size.y - barHeight - margin * 2));
	const ::llc::s1_t directoryWidth = ::llc::min((::llc::s1_t)360, ::llc::max((::llc::s1_t)220, (::llc::s1_t)((size.x - margin * 2 - gap) / 4)));
	const ::llc::s1_t directoryHeight = app.DirectoryCount ? (::llc::s1_t)::llc::max((::llc::s1_t)1, (::llc::s1_t)(contentHeight / (::llc::s1_t)app.DirectoryCount)) : contentHeight;
	const ::llc::s1_t editorAreaWidth = ::llc::max((::llc::s1_t)160, (::llc::s1_t)(size.x - margin * 2 - directoryWidth - gap));
	const ::llc::s1_t editorWidth = app.EditorCount ? (::llc::s1_t)::llc::max((::llc::s1_t)120, (::llc::s1_t)(editorAreaWidth / (::llc::s1_t)app.EditorCount)) : editorAreaWidth;
	for(::llc::u0_t i = 0; i < app.DirectoryCount; ++i)
		if_fail_fe(::sideViewportAreaSet(app, app.Directories[i].IdViewport, {{margin, (::llc::s1_t)(barHeight + margin + i * directoryHeight)}, {directoryWidth, directoryHeight - gap}}));
	for(::llc::u0_t i = 0; i < app.EditorCount; ++i) {
		const ::llc::s1_t x = margin + directoryWidth + gap + (::llc::s1_t)i * editorWidth;
		if_fail_fe(::sideViewportAreaSet(app, app.Editors[i].IdViewport, {{x, barHeight + margin}, {editorWidth - gap, contentHeight}}));
	}
	app.LastWindowSize = app.Framework.RootWindow.Size;
	rtrn 0;
}

sttc ::llc::err_t sideTabCreate(SSideApp & app, ::llc::acid & tabs, ::llc::vcst_t labelText, ::llc::u0_t index, ::llc::u0_t theme) {
	::llc::SControlPlacement placement = {};
	placement.Area = {{(::llc::s1_t)(index * 28), 2}, {24, 24}};
	placement.Border = {1, 1, 1, 1};
	placement.Margin = {};
	::llc::vcst_t labels[] = {labelText};
	if_fail_fe(::llc::guiCreateControlList(app.GUI, ::llc::DIRECTION_RIGHT, {labels, 1}, app.MenuBar, placement, ::llc::ALIGN_CENTER, tabs));
	const ::llc::cid_t idTab = tabs[tabs.size() - 1];
	app.GUI.Controls.Text[idTab].FontSelected = 7;
	sideThemeApply(app.GUI, idTab, theme);
	rtrn 0;
}

sttc ::llc::err_t sideDirectoryCreate(SSideApp & app, ::llc::vcst_t path) {
	if_true_fe(app.DirectoryCount >= SIDE_MAX_DIRECTORIES);
	const ::llc::u0_t index = app.DirectoryCount;
	SPathList & directory = app.Directories[index];
	if_fail_fe(::sideViewportCreate(app, directory.IdViewport, "FILES", {{0, 0}, {320, 320}}, index % SIDE_THEME_COUNT));
	const ::llc::cid_t client = ::llc::viewportControl(app.GUI, directory.IdViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_fail_fe(::sideListCreate(app, client, directory.Files, 1));
	if_fail_fe(::sideScrollCreate(app, app.DirectoryScrollY[index], directory.IdViewport, true));
	if_fail_fe(::sideTabCreate(app, app.DirectoryTabs, ::llc::label(::llc::str(index + 1)), index, 1));
	if_fail_fe(::sideDirectoryLoad(app, directory, path));
	++app.DirectoryCount;
	if_fail_fe(::sideLayout(app));
	rtrn 0;
}

sttc ::llc::err_t sideEditorCreate(SSideApp & app) {
	if_true_fe(app.EditorCount >= SIDE_MAX_EDITORS);
	const ::llc::u0_t index = app.EditorCount;
	SFileEditor & editor = app.Editors[index];
	if_fail_fe(::sideViewportCreate(app, editor.IdViewport, "SELECT A FILE", {{0, 0}, {320, 320}}, index % SIDE_THEME_COUNT));
	const ::llc::cid_t client = ::llc::viewportControl(app.GUI, editor.IdViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_fail_fe(::sideListCreate(app, client, editor.Lines, index % SIDE_THEME_COUNT));
	if_fail_fe(::sideScrollCreate(app, app.EditorScrollY[index], editor.IdViewport, true));
	if_fail_fe(::sideScrollCreate(app, app.EditorScrollX[index], editor.IdViewport, false));
	if_fail_fe(::llc::virtualKeyboardSetup437(app.GUI, app.Keyboards[index]));
	if_fail_fe(::llc::controlSetParent(app.GUI, app.Keyboards[index].IdRoot, app.Desktop));
	app.GUI.Controls.SetHidden(app.Keyboards[index].IdRoot, true);
	editor.IdCursor = ::llc::controlCreateChild(app.GUI, client);
	if_true_fe(editor.IdCursor < 0);
	app.GUI.Controls.Placement[editor.IdCursor].Area.Size = {10, 21};
	app.GUI.Controls.Text[editor.IdCursor].Text = "|";
	app.GUI.Controls.Text[editor.IdCursor].FontSelected = 7;
	sideThemeApply(app.GUI, editor.IdCursor, 1);
	app.GUI.Controls.SetDisabled(editor.IdCursor, true);
	app.GUI.Controls.SetHidden(editor.IdCursor, true);
	if_fail_fe(::sideTabCreate(app, app.EditorTabs, ::llc::label(::llc::str(index + 1)), index, index % SIDE_THEME_COUNT));
	++app.EditorCount;
	if_fail_fe(::sideLayout(app));
	rtrn ::sideEditorRefresh(app, index);
}

sttc ::llc::err_t sideSelectionUpdate(SSideApp & app) {
	for(::llc::u0_t iDirectory = 0; iDirectory < app.DirectoryCount; ++iDirectory) {
		SPathList & directory = app.Directories[iDirectory];
		for(::llc::u2_t iFile = 0; iFile < directory.Files.IdControls.size(); ++iFile) {
			const ::llc::cid_t id = directory.Files.IdControls[iFile];
			if(!app.GUI.Controls.IsAction(id))
				continue;
			const ::llc::u2_t firstVisible = (::llc::u2_t)app.DirectoryScrollY[iDirectory].ValueCurrent;
			const bool hasParent = ::sideFolderHasParent(directory.PathContents);
			const ::llc::u2_t item = firstVisible + iFile;
			if(hasParent && item == 0) {
				::llc::vcst_t parent = {};
				if_fail_fe(::llc::pathDirectory(directory.PathContents.Root, parent));
				if_fail_fe(::sideDirectoryLoad(app, directory, parent));
				continue;
			}
			const ::llc::u2_t pathIndex = item - (hasParent ? 1 : 0);
			if(pathIndex >= directory.PathContents.Name.size())
				continue;
			::llc::string path = {};
			if_fail_fe(::llc::pathNameCompose(directory.PathContents.Root, directory.PathContents.Name[pathIndex], path));
			if(directory.PathContents.Info[pathIndex].Folder) {
				if_fail_fe(::sideDirectoryLoad(app, directory, path));
			}
			else {
				if_fail_fe(::sideEditorOpen(app, app.ActiveEditor, path));
			}
		}
	}
	for(::llc::u0_t iEditor = 0; iEditor < app.EditorCount; ++iEditor)
		if(app.GUI.Controls.IsAction(app.EditorTabs[iEditor]))
			app.ActiveEditor = iEditor;
	for(::llc::u0_t iDirectory = 0; iDirectory < app.DirectoryCount; ++iDirectory)
		if(app.GUI.Controls.IsAction(app.DirectoryTabs[iDirectory]))
			app.ActiveDirectory = iDirectory;
	return 0;
}

::llc::err_t setup(SSideApp & app) {
	app.Framework.RootWindow.Size = {1280, 720};
	if_null_fe(app.Framework.RootWindow.BackBuffer.create());
	if_fail_fe(app.Framework.RootWindow.BackBuffer->resize(app.Framework.RootWindow.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(app.Framework.RootWindow, app.Framework.RuntimeValues.PlatformDetail, app.Framework.RootWindow.Input));
	app.GUI.SelectedFont = 7;
	app.GUI.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	if_fail_fe(::sideResourcesCreate(app.GUI));
	app.Desktop = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Desktop < 0);
	app.GUI.Controls.Placement[app.Desktop].Margin = ::llc::controlNCRect(app.GUI.Controls.Placement[app.Desktop]);
	app.GUI.Controls.Placement[app.Desktop].Border = {};
	app.GUI.Controls.States[app.Desktop].Mask = ::llc::bit_clear(app.GUI.Controls.States[app.Desktop].Mask, ::llc::GUI_CONTROL_FLAG_DrawClient);
	app.GUI.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	sideThemeApply(app.GUI, app.Desktop, 2);
	app.MenuBar = ::llc::controlCreateChild(app.GUI, app.Desktop);
	if_true_fe(app.MenuBar < 0);
	app.GUI.Controls.Placement[app.MenuBar].Area = {{0, 0}, {0, 28}};
	app.GUI.Controls.Placement[app.MenuBar].Border = {};
	app.GUI.Controls.Placement[app.MenuBar].Margin = {};
	app.GUI.Controls.Constraints[app.MenuBar].AttachSizeToControl.x = app.Desktop;
	sideThemeApply(app.GUI, app.MenuBar, 2);
	::llc::SControlPlacement actionsPlacement = {};
	actionsPlacement.Area = {{0, 2}, {24, 24}};
	actionsPlacement.Align = ::llc::ALIGN_TOP_RIGHT;
	actionsPlacement.Border = {1, 1, 1, 1};
	::llc::vcst_t actions[] = {"+", "D+", "X"};
	::llc::acid actionIds = {};
	if_fail_fe(::llc::guiCreateControlList(app.GUI, ::llc::DIRECTION_RIGHT, {actions, 3}, app.MenuBar, actionsPlacement, ::llc::ALIGN_CENTER, actionIds));
	app.AddEditor = actionIds[0];
	app.AddDirectory = actionIds[1];
	app.Exit = actionIds[2];
	sideThemeApply(app.GUI, app.AddEditor, 0);
	sideThemeApply(app.GUI, app.AddDirectory, 1);
	sideThemeApply(app.GUI, app.Exit, 2);
	if_fail_fe(::llc::pathAbsolute(".", app.RootPath));
	if_fail_fe(::sideDirectoryCreate(app, app.RootPath));
	if_fail_fe(::sideEditorCreate(app));
	if_fail_fe(::sideLayout(app));
	if_fail_fe(::llc::guiUpdateMetrics(app.GUI, app.Framework.RootWindow.Size, true));
	if_fail_fe(::sideDirectoryRefresh(app, app.Directories[0]));
	if_fail_fe(::sideEditorRefresh(app, 0));
	rtrn 0;
}

::llc::err_t update(SSideApp & app, bool systemRequestedExit) {
	if(systemRequestedExit || app.Framework.RootWindow.Closed)
		rtrn 1;
	if_fail_fe(::llc::updateFramework(app.Framework));
	if(app.GUI.Controls.IsAction(app.Exit))
		rtrn 1;
	if(app.GUI.Controls.IsAction(app.AddEditor))
		if_fail_fe(::sideEditorCreate(app));
	if(app.GUI.Controls.IsAction(app.AddDirectory))
		if_fail_fe(::sideDirectoryCreate(app, app.RootPath));
	if(app.LastWindowSize != app.Framework.RootWindow.Size)
		if_fail_fe(::sideLayout(app));
	if(app.Framework.RootWindow.Input.get_ref()) {
		for(::llc::u0_t i = 0; i < app.DirectoryCount; ++i)
			if_fail_fe(::sideViewportUpdate(app, app.Directories[i].IdViewport));
		for(::llc::u0_t i = 0; i < app.EditorCount; ++i)
			if_fail_fe(::sideViewportUpdate(app, app.Editors[i].IdViewport));
		if_fail_fe(::llc::sliderUpdate(app.DirectoryScrollY[app.ActiveDirectory], app.GUI, *app.Framework.RootWindow.Input));
		if_fail_fe(::llc::sliderUpdate(app.EditorScrollX[app.ActiveEditor], app.GUI, *app.Framework.RootWindow.Input));
		if_fail_fe(::llc::sliderUpdate(app.EditorScrollY[app.ActiveEditor], app.GUI, *app.Framework.RootWindow.Input));
		if_fail_fe(::fileViewerEditorInput(app.GUI, app.Keyboards[app.ActiveEditor], app.Editors[app.ActiveEditor], app.Framework.RootWindow.EventQueue, *app.Framework.RootWindow.Input));
	}
	if_fail_fe(::sideSelectionUpdate(app));
	for(::llc::u0_t i = 0; i < app.DirectoryCount; ++i)
		if_fail_fe(::sideDirectoryRefresh(app, app.Directories[i]));
	for(::llc::u0_t i = 0; i < app.EditorCount; ++i)
		if_fail_fe(::sideEditorRefresh(app, i));
	if_fail_fe(::llc::guiUpdateMetrics(app.GUI, app.Framework.RootWindow.Size, false));
	++app.FrameIndex;
	rtrn 0;
}

::llc::err_t draw(SSideApp & app) {
	if(app.Framework.RootWindow.NoDraw)
		rtrn 0;
	if_fail_fe(app.Framework.RootWindow.BackBuffer->resize(app.Framework.RootWindow.Size.u2()));
	if_fail_fe(app.Framework.RootWindow.BackBuffer->Color.View.fill(::llc::SColorBGRA{16, 14, 12}));
	rtrn ::llc::guiDraw(app.GUI, app.Framework.RootWindow.BackBuffer->Color.View);
}

::llc::err_t cleanup(SSideApp & app) {
	return ::llc::mainWindowDestroy(app.Framework.RootWindow);
}
