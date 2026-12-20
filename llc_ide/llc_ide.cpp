#include "llc_ide.h"
#include "llc_client_app.h"
#include "llc_file_event.h"
#include "llc_process_event.h"
#include "llc_server_app.h"
#include "../llc_file_selection.h"
#include "../llc_local_console.h"

#include "llc_apod_serialize.h"
#include "llc_app_impl.h"
#include "llc_encoding.h"
#include "llc_file.h"
#include "llc_io.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_gui_control_list.h"
#include "llc_json_expression.h"
#include "llc_path.h"
#include "llc_runtime.h"
#include "llc_event_ai.h"
#include "llc_system_key.h"
#include "llc_model.h"
#include "llc_qwen.h"
#if defined(_WIN32)
#include <psapi.h>
#elif defined(LLC_XCB) || defined(LLC_FRAMEBUFFER)
#include <sys/resource.h>
#include <sys/sysinfo.h>
#endif

stxp ::llc::u0_t SAMPLE_GUI_THEME_COUNT = 3;
stxp ::llc::u0_t PALETTE_SHADE_COUNT = 16;





sttc ::llc::SColorBGRA sampleGUIThemeColor(::llc::u0_t theme) nxpt {
	stxp ::llc::SColorBGRA colors[SAMPLE_GUI_THEME_COUNT] =
		{ {248, 208,  72}
		, { 32, 176, 248}
		, {232, 232, 232}
		};
	rtrn colors[theme % SAMPLE_GUI_THEME_COUNT];
}

sttc ::llc::SColorBGRA sampleGUIShade(::llc::SColorBGRA color, ::llc::u0_t shade) nxpt {
	shade = ::llc::min(shade, (::llc::u0_t)(PALETTE_SHADE_COUNT - 1));
	rtrn color * ((PALETTE_SHADE_COUNT - (::llc::f2_t)shade) / PALETTE_SHADE_COUNT);
}

sttc ::llc::SColorBGRA sampleGUIDesaturate(::llc::SColorBGRA color) nxpt {
	cnst ::llc::u0_t gray = (::llc::u0_t)(((::llc::u2_t)color.r + color.g + color.b) / 3);
	rtrn
		{ (::llc::u0_t)((color.b + (::llc::u1_t)gray * 2) / 3)
		, (::llc::u0_t)((color.g + (::llc::u1_t)gray * 2) / 3)
		, (::llc::u0_t)((color.r + (::llc::u1_t)gray * 2) / 3)
		};
}

sttc ::llc::u0_t sampleGUIStateShade(::llc::u0_t state) nxpt {
	stxp ::llc::u0_t shades[::llc::GUI_CONTROL_PALETTE_COUNT] = {8, 10, 5, 11, 4, 7, 2, 7, 1, 13};
	rtrn shades[state % ::llc::GUI_CONTROL_PALETTE_COUNT];
}

sttc ::llc::u0_t sampleGUIStateBorderOffset(::llc::u0_t state) nxpt {
	stxp ::llc::u0_t offsets[::llc::GUI_CONTROL_PALETTE_COUNT] = {5, 1, 7, 3, 0, 1, 7, 3, 5, 5};
	rtrn offsets[state % ::llc::GUI_CONTROL_PALETTE_COUNT];
}

sttc ::llc::SColorBGRA sampleGUITextColor(::llc::SColorBGRA background) nxpt {
	cnst ::llc::u2_t luminance = (::llc::u2_t)background.r * 299 + (::llc::u2_t)background.g * 587 + (::llc::u2_t)background.b * 114;
	rtrn ::sampleGUIShade({255, 255, 255}, luminance > 150000 ? 15 : 1);
}

sttc ::llc::err_t sampleGUIResourcesCreate(::llc::SGUI & gui) {
	if_true_fe(0 == gui.Colors.create());
	if_fail_fe(gui.Colors->Palettes.resize(SAMPLE_GUI_THEME_COUNT * ::llc::GUI_CONTROL_PALETTE_COUNT));
	for(::llc::u0_t iTheme = 0; iTheme < SAMPLE_GUI_THEME_COUNT; ++iTheme)
	for(::llc::u0_t iState = 0; iState < ::llc::GUI_CONTROL_PALETTE_COUNT; ++iState) {
		::llc::astatic<::llc::bgra, ::llc::UI_CONTROL_AREA_COUNT> & palette = gui.Colors->Palettes[iTheme * ::llc::GUI_CONTROL_PALETTE_COUNT + iState];
		::llc::SColorBGRA tone = ::sampleGUIThemeColor(iTheme);
		if(iState == ::llc::GUI_CONTROL_PALETTE_DISABLED || iState == ::llc::GUI_CONTROL_PALETTE_SELECTED_DISABLED)
			tone = ::sampleGUIDesaturate(tone);
		cnst ::llc::u0_t shade = ::sampleGUIStateShade(iState);
		cnst ::llc::SColorBGRA base = ::sampleGUIShade(tone, shade);
		cnst ::llc::u0_t borderOffset = ::sampleGUIStateBorderOffset(iState);
		cnst ::llc::u0_t borderShade = shade > 7
			? (::llc::u0_t)(shade > borderOffset ? shade - borderOffset : 0)
			: (::llc::u0_t)::llc::min((::llc::u2_t)shade + borderOffset, (::llc::u2_t)PALETTE_SHADE_COUNT - 1);
		cnst ::llc::SColorBGRA borderColor = ::sampleGUIShade(tone, borderShade);
		for(::llc::u2_t iArea = 0; iArea < palette.size(); ++iArea)
			palette[iArea] = ::sampleGUIShade(tone, (::llc::u0_t)::llc::min((::llc::u2_t)shade + 5, (::llc::u2_t)PALETTE_SHADE_COUNT - 1));
		palette[::llc::UI_CONTROL_AREA_BACKGROUND] = ::sampleGUIShade(tone, (::llc::u0_t)::llc::min((::llc::u2_t)shade + 6, (::llc::u2_t)PALETTE_SHADE_COUNT - 1));
		palette[::llc::UI_CONTROL_AREA_CLIENT] = base;
		palette[::llc::UI_CONTROL_AREA_BORDER_LEFT] = borderColor;
		palette[::llc::UI_CONTROL_AREA_BORDER_TOP] = borderColor;
		palette[::llc::UI_CONTROL_AREA_BORDER_RIGHT] = borderColor;
		palette[::llc::UI_CONTROL_AREA_BORDER_BOTTOM] = borderColor;
		palette[::llc::UI_CONTROL_AREA_TEXT_BACKGROUND] = ::sampleGUIShade(tone, (::llc::u0_t)::llc::min((::llc::u2_t)shade + 2, (::llc::u2_t)PALETTE_SHADE_COUNT - 1));
		palette[::llc::UI_CONTROL_AREA_TEXT_FACE] = ::sampleGUITextColor(base);
	}
	::llc::SRasterFontManager fonts = {};
	if_fail_fe(::llc::rasterFontDefaults(fonts));
	gui.Fonts = fonts.Fonts;
	rtrn 0;
}

sttc void sampleGUIControlThemeApply(::llc::SGUI & gui, ::llc::cid_t idControl, ::llc::u0_t theme) nxpt {
	if(::llc::controlInvalid(gui, idControl))
		rtrn;
	::llc::SControlDraw & draw = gui.Controls.Draw[idControl];
	draw.UseNewPalettes = true;
	for(::llc::u0_t iState = 0; iState < ::llc::GUI_CONTROL_PALETTE_COUNT; ++iState)
		draw.Palettes[iState] = (::llc::s1_t)((theme % SAMPLE_GUI_THEME_COUNT) * ::llc::GUI_CONTROL_PALETTE_COUNT + iState);
}

sttc ::llc::err_t sampleGUIViewportDoubleClick(cnst ::llc::TQueueSystemEvent & events, bool & doubleClick) {
	doubleClick = false;
	for(::llc::u2_t iEvent = 0; iEvent < events.size(); ++iEvent) {
		cnst ::llc::pobj<::llc::SEventSystem> & eventSystem = events[iEvent];
		if(0 == eventSystem.get_ref() || eventSystem->Type != ::llc::SYSTEM_EVENT_Mouse)
			continue;
		::llc::SEView<::llc::EVENT_MOUSE> eventMouse = {};
		if_fail_fe(eventSystem->ExtractChild(eventMouse));
		if(eventMouse.Type != ::llc::EVENT_MOUSE_DoubleClick)
			continue;
		::llc::vcu0_t input = eventMouse.Data;
		::llc::u0_t button = 0;
		if_fail_fe(::llc::loadPOD(input, button));
		if_true_fef(input.size(), "Unexpected mouse double-click payload tail:%u.", input.size());
		if(0 == button)
			doubleClick = true;
	}
	rtrn 0;
}

sttc bool sampleGUIViewportPressed(cnst SSampleGUIViewport & app, cnst ::llc::SViewport & viewport) nxpt {
	rtrn ::llc::viewportIsPressed(app.GUI, viewport);
}

sttc ::llc::err_t sampleGUIViewportActivate(SSampleGUIViewport & app, ::llc::u0_t iViewport) {
	rtrn ::llc::viewportActivate(app.GUI, app.Desktop, app.Viewports, iViewport);
}

sttc void sampleGUIViewportImageUpdate(::llc::img8bgra & image, ::llc::u0_t theme, ::llc::u2_t frameIndex) nxpt {
	cnst ::llc::SColorBGRA tone = ::sampleGUIThemeColor(theme);
	cnst ::llc::bgra background = ::sampleGUIShade(tone, 14);
	cnst ::llc::bgra grid = ::sampleGUIShade(tone, 9);
	cnst ::llc::bgra pulse = ::sampleGUIShade(tone, 2);
	for(::llc::u2_t y = 0; y < image.metrics().y; ++y)
	for(::llc::u2_t x = 0; x < image.metrics().x; ++x) {
		cnst bool onGrid = 0 == x % 32 || 0 == y % 24;
		cnst bool onPulse = ((x + y + frameIndex) % 160) < 3;
		image[y][x] = onPulse ? pulse : onGrid ? grid : background;
	}
}

sttc ::llc::err_t sampleGUIViewportCreate(SSampleGUIViewport & app, ::llc::u0_t iViewport, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area) {
	if_true_fe(iViewport >= app.Viewports.size());
	::llc::SViewport & viewport = app.Viewports[iViewport];
	if_fail_fe(::llc::guiCreateViewport(app.GUI, viewport, app.Desktop));
	const ::llc::GUI_VIEWPORT_ACTION layout[] = {::llc::GUI_VIEWPORT_ACTION_SELECT_ALL, ::llc::GUI_VIEWPORT_ACTION_SAVE, ::llc::GUI_VIEWPORT_ACTION_WRAP};
	const ::llc::u0_t offsets[] = {IDE_VIEWPORT_WRAP, IDE_VIEWPORT_SAVE, IDE_VIEWPORT_SELECT_ALL};
	const ::llc::vcst_t labels[] = {"W", "S", "A"};
	const bool visible[] = {1 == iViewport, 1 == iViewport, 1 == iViewport};
	const ::llc::cid_t close = viewport.IdControl + ::llc::VIEWPORT_CONTROL_CLOSE;
	::llc::cid_t right = close;
	::llc::s1_t buttonOffset = app.GUI.Controls.Placement[close].Area.Offset.x;
	const ::llc::s1_t buttonWidth = app.GUI.Controls.Placement[close].Area.Size.x;
	for(::llc::u0_t iAction = 0; iAction < ::llc::GUI_VIEWPORT_ACTION_COUNT; ++iAction) {
		const ::llc::cid_t id = ::llc::guiCloneControl(app.GUI, close, viewport.IdControl);
		if(id < 0 || id != viewport.IdControl + (::llc::cid_t)offsets[iAction])
			return -1;
		app.GUI.Controls.Text[id].Text = labels[iAction];
		app.GUI.Controls.SetHidden(id, !visible[iAction]);
	}
	for(::llc::u0_t iAction = 0; iAction < ::llc::GUI_VIEWPORT_ACTION_COUNT; ++iAction) {
		const ::llc::cid_t id = viewport.IdControl + ::llc::VIEWPORT_CONTROL_COUNT + (::llc::cid_t)layout[iAction];
		app.GUI.Controls.Constraints[id].DockToControl.Right = -1;
		if(visible[iAction]) {
			buttonOffset += buttonWidth;
			app.GUI.Controls.Placement[id].Area.Offset.x = buttonOffset;
			right = id;
		}
	}
	app.GUI.Controls.Constraints[viewport.IdControl + ::llc::VIEWPORT_CONTROL_TITLE].DockToControl.Right = right;
	::llc::SControlPlacement & root = app.GUI.Controls.Placement[viewport.IdControl];
	root.Area = area;
	root.Border = {3, 3, 3, 3};
	root.Margin = {1, 1, 1, 1};
	cnst ::llc::cid_t idTitle = viewport.IdControl + ::llc::VIEWPORT_CONTROL_TITLE;
	cnst ::llc::cid_t idClient = viewport.IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
	app.GUI.Controls.Text[idTitle].Text = title;
	app.GUI.Controls.Text[idTitle].FontSelected = 7;
	app.GUI.Controls.Placement[idTitle].Border = {2, 2, 2, 2};
	app.GUI.Controls.Placement[idClient].Area.Size = {(::llc::s1_t)(area.Size.x - 8), (::llc::s1_t)(area.Size.y - 32)};
	app.GUI.Controls.Placement[idClient].Border = {1, 1, 1, 1};
	::sampleGUIControlThemeApply(app.GUI, viewport.IdControl, iViewport);
	for(::llc::u0_t iControl = 0; iControl < ::llc::VIEWPORT_CONTROL_COUNT; ++iControl)
		::sampleGUIControlThemeApply(app.GUI, viewport.IdControl + (::llc::cid_t)iControl, iViewport);
	for(::llc::u0_t iControl = 0; iControl < ::llc::GUI_VIEWPORT_ACTION_COUNT; ++iControl)
		::sampleGUIControlThemeApply(app.GUI, viewport.IdControl + ::llc::VIEWPORT_CONTROL_COUNT + (::llc::cid_t)iControl, iViewport);
	viewport.UnfoldedSize = area.Size;
	rtrn ::llc::controlMetricsInvalidate(app.GUI, viewport.IdControl);
}



sttc ::llc::err_t sampleGUIViewportPerformanceUpdate(SSampleGUIViewport & app, double secondsLastFrame) {
	if(secondsLastFrame <= 0)
		rtrn 0;
	cnst ::llc::err_t textLength = ::llc::sprintf_s(app.PerformanceText.Storage, "FPS %.2f    Frame %.2f ms", 1.0 / secondsLastFrame, secondsLastFrame * 1000.0);
	if_fail_fe(textLength);
	if_fail_fe(::llc::controlTextSet(app.GUI, app.Performance, {app.PerformanceText.Storage, (::llc::u2_t)textLength}));
	if(4 == app.GUI.DiagnosticsControls.size()) {
		cnst ::llc::err_t diagnosticsRootLength = ::llc::sprintf_s(app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Root].Storage, "SGUI DIAGNOSTICS");
		cnst ::llc::err_t diagnosticsTitleLength = ::llc::sprintf_s(app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_TitleBar].Storage, "FONT %u THEME %u CONTROLS %u", app.GUI.SelectedFont, app.GUI.ThemeDefault, (::llc::u2_t)app.GUI.Controls.States.size());
		cnst ::llc::err_t diagnosticsResizeLength = ::llc::sprintf_s(app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Resize].Storage, "EVENTS IN %u PRE %u", app.GUI.DiagnosticsEventsEnter, app.GUI.DiagnosticsEventsBefore);
		cnst ::llc::err_t diagnosticsClientLength = ::llc::sprintf_s(app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Client].Storage, "ROOT TITLEBAR RESIZE CLIENT");
		if_fail_fe(diagnosticsRootLength);
		if_fail_fe(diagnosticsTitleLength);
		if_fail_fe(diagnosticsResizeLength);
		if_fail_fe(diagnosticsClientLength);
		if_fail_fe(::llc::controlTextSet(app.GUI, app.GUI.DiagnosticsControls[::llc::GUI_VIEWPORT_Root], {app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Root].Storage, (::llc::u2_t)diagnosticsRootLength}));
		if_fail_fe(::llc::controlTextSet(app.GUI, app.GUI.DiagnosticsControls[::llc::GUI_VIEWPORT_TitleBar], {app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_TitleBar].Storage, (::llc::u2_t)diagnosticsTitleLength}));
		if_fail_fe(::llc::controlTextSet(app.GUI, app.GUI.DiagnosticsControls[::llc::GUI_VIEWPORT_Resize], {app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Resize].Storage, (::llc::u2_t)diagnosticsResizeLength}));
		if_fail_fe(::llc::controlTextSet(app.GUI, app.GUI.DiagnosticsControls[::llc::GUI_VIEWPORT_Client], {app.GUI.DiagnosticsText[::llc::GUI_VIEWPORT_Client].Storage, (::llc::u2_t)diagnosticsClientLength}));
	}
	rtrn 0;
}

sttc ::llc::err_t desktopListCreate(SSampleGUIViewport & app, ::llc::u0_t iViewport, ::llc::acid & controls) {
	::llc::aobj<::llc::vcst_t> labels = {};
	if_fail_fe(labels.resize(app.DesktopRowCapacity));
	cnst ::llc::u2_t count = labels.size();
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Border = {1, 1, 1, 1};
	row.Margin = {3, 1, 3, 1};
	cnst ::llc::cid_t parent = app.Viewports[iViewport].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
	if_fail_fe(::llc::guiCreateControlList(app.GUI, ::llc::DIRECTION_DOWN, {labels.begin(), count}, parent, row, ::llc::ALIGN_CENTER_LEFT, controls));
	for(::llc::u2_t i = 0; i < controls.size(); ++i) {
		app.GUI.Controls.Text[controls[i]].FontSelected = 7;
		::sampleGUIControlThemeApply(app.GUI, controls[i], iViewport);
	}
	rtrn 0;
}

sttc ::llc::err_t desktopFolderRowsRefresh(SSampleGUIViewport & app) {
	for(::llc::u2_t i = 0; i < app.FolderControls.size(); ++i) {
		cnst ::llc::cid_t id = app.FolderControls[i];
		cnst ::llc::u2_t entry = i ? app.FolderOffset + i - 1 : 0;
		cnst bool visible = 0 == i || entry < app.FolderEntries.Name.size();
		app.GUI.Controls.SetHidden(id, !visible);
		if(i) {
			app.GUI.Controls.SetSelected(id, visible && app.FolderSelection[entry]);
			app.GUI.Controls.SetDisabled(app.FolderActions[i][1], visible && app.FolderEntries.Info[entry].Folder);
			if_fail_fe(::llc::controlTextSet(app.GUI, app.FolderActions[i][2], visible && app.FolderSelection[entry] ? ::llc::vcst_t{"x"} : ::llc::vcst_t{" "}));
			app.GUI.Controls.SetSelected(app.FolderActions[i][2], visible && app.FolderSelection[entry]);
		}
		if(!visible)
			continue;
		::llc::vcst_t label = 0 == i ? ::llc::vcst_t{".."} : app.FolderEntries.Name[entry];
		if_fail_fe(label.slice(label, 0, ::llc::min(label.size(), (::llc::u2_t)38)));
		app.GUI.Controls.Text[app.FolderControls[i]].Text = label;
		::sampleGUIControlThemeApply(app.GUI, id, 0 == i ? 2 : app.FolderEntries.Info[entry].Folder ? 1 : 0);
	}
	rtrn 0;
}

sttc ::llc::err_t desktopFileRowsRefresh(SSampleGUIViewport & app) {
	cnst bool editorText = app.OpenFile.size() && app.FileBytes.find((sc_t)'\0') < 0;
	for(::llc::u2_t i = 0; i < app.FileControls.size(); ++i) {
		cnst ::llc::cid_t id = app.FileControls[i];
		cnst ::llc::u2_t line = app.FileOffset + i;
		cnst bool visible = line < app.TextRows.size() || (0 == i && 0 == app.TextRows.size());
		app.GUI.Controls.SetHidden(id, !visible);
		if(visible) {
			::llc::vcst_t text = app.TextRows.size() ? app.TextRows[line].Text : ::llc::vcst_t{"Select a file"};
			if(!app.WordWrap && app.FileColumnOffset < text.size())
				if_fail_fe(text.slice(text, app.FileColumnOffset));
			if(!app.WordWrap && app.FileColumnOffset >= text.size())
				text = {};
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), ::llc::guiViewportTextColumns(app.GUI, id))));
			app.GUI.Controls.Text[id].Text = text;
		}
		::llc::u2_t lineBegin = 0;
		if(editorText && visible && line < app.TextRows.size()) {
			cnst ::llc::SGUIViewportTextRow & row = app.TextRows[line];
			lineBegin = ::fileViewerLineOffset(app.Editor, row.SourceLine) + row.SourceColumn + (app.WordWrap ? 0 : app.FileColumnOffset);
		}
		::llc::apod<::llc::STextState> & textStates = app.GUI.Controls.TextState[id];
		if_fail_fe(textStates.resize(app.GUI.Controls.Text[id].Text.size(), ::llc::STextState{}));
		for(::llc::u2_t iCharacter = 0; iCharacter < textStates.size(); ++iCharacter) {
			bool selected = false;
			for(::llc::u2_t iSelection = 0; iSelection < app.Editor.TextSelections.size(); ++iSelection) {
				cnst ::llc::rangeu2_t selection = app.Editor.TextSelections[iSelection];
				if(editorText && selection.Count && lineBegin + iCharacter >= selection.Offset && lineBegin + iCharacter < selection.Offset + selection.Count) {
					selected = true;
					break;
				}
			}
			textStates[iCharacter].Flag = ::llc::setSelected(textStates[iCharacter].Flag, textStates[iCharacter].Mask, selected);
			textStates[iCharacter].Flag = ::llc::setSwapColors(textStates[iCharacter].Flag, textStates[iCharacter].Mask, selected);
		}
	}
	app.GUI.Controls.SetHidden(app.Editor.IdCursor, true);
	if(editorText)
		for(::llc::u2_t i = 0; i < app.FileControls.size() && app.FileOffset + i < app.TextRows.size(); ++i) {
			cnst ::llc::SGUIViewportTextRow & row = app.TextRows[app.FileOffset + i];
			cnst ::llc::u2_t firstColumn = row.SourceColumn + (app.WordWrap ? 0 : app.FileColumnOffset);
			if(row.SourceLine != app.Editor.Cursor.y || app.Editor.Cursor.x < firstColumn || app.Editor.Cursor.x > firstColumn + app.GUI.Controls.Text[app.FileControls[i]].Text.size())
				continue;
			cnst ::llc::u0_t characterWidth = ::llc::max((::llc::u0_t)1, app.GUI.Fonts[7]->CharSize.x);
			app.GUI.Controls.Placement[app.Editor.IdCursor].Area.Offset = app.GUI.Controls.Placement[app.FileControls[i]].Area.Offset + ::llc::n2s1_t{(::llc::s1_t)((app.Editor.Cursor.x - firstColumn) * characterWidth), 0};
			app.GUI.Controls.SetHidden(app.Editor.IdCursor, false);
			if_fail_fe(::llc::controlMetricsInvalidate(app.GUI, app.Editor.IdCursor));
			break;
		}
	rtrn 0;
}

sttc ::llc::err_t desktopTextRowsRebuild(SSampleGUIViewport & app) {
	app.VisibleColumns = ::llc::guiViewportTextColumns(app.GUI, app.FileControls[0]);
	cnst bool editorText = app.OpenFile.size() && app.FileBytes.find((sc_t)'\0') < 0;
	if(editorText)
		if_fail_fe(::llc::guiViewportTextRowsBuild(app.Editor.FileLines, app.VisibleColumns, app.WordWrap, app.TextRows));
	if(!editorText)
		if_fail_fe(::llc::guiViewportTextRowsBuild(app.FileLines, app.VisibleColumns, app.WordWrap, app.TextRows));
	app.TextBytesBegin = app.Editor.FileText.begin();
	app.TextBytesSize = app.Editor.FileText.size();
	app.TextLineCount = app.Editor.FileLines.size();
	app.FileOffset = ::llc::min(app.FileOffset, app.TextRows.size() > app.VisibleRows[1] ? app.TextRows.size() - app.VisibleRows[1] : 0);
	rtrn ::desktopFileRowsRefresh(app);
}

sttc ::llc::err_t desktopFolderOpen(SSampleGUIViewport & app, ::llc::vcst_t path) {
	for(::llc::u2_t i = 0; i < app.FolderControls.size(); ++i)
		if_fail_fe(::llc::controlTextSet(app.GUI, app.FolderControls[i], {}));
	app.GUI.Controls.Text[app.Viewports[0].IdControl + ::llc::VIEWPORT_CONTROL_TITLE].Text = {};
	app.FolderPath = path;
	if_fail_fe(::llc::pathList(app.FolderEntries, app.FolderPath, [] (bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	if_fail_fe(app.FolderSelection.resize(app.FolderEntries.Name.size()));
	app.FolderSelection.fill(0);
	app.FolderOffset = 0;
	if_fail_fe(::desktopFolderRowsRefresh(app));
	::llc::vcst_t folderName = {};
	if_fail_fe(::llc::pathFilename(app.FolderPath, folderName));
	app.GUI.Controls.Text[app.Viewports[0].IdControl + ::llc::VIEWPORT_CONTROL_TITLE].Text = folderName.size() ? folderName : ::llc::vcst_t{"ROOT"};
	for(::llc::u2_t i = 0; i < app.FileControls.size(); ++i)
		if_fail_fe(::llc::controlTextSet(app.GUI, app.FileControls[i], {}));
	app.GUI.Controls.Text[app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TITLE].Text = "FILE CONTENT";
	if_fail_fe(app.TextRows.clear());
	if_fail_fe(app.FileLines.clear());
	if_fail_fe(app.FileBytes.clear());
	if_fail_fe(app.FileDisplay.clear());
	if_fail_fe(app.OpenFile.clear());
	app.Editor.TextSelections.clear();
	app.Editor.SelectionAnchor = app.Editor.SelectionActive = (::llc::u2_t)-1;
	app.FileOffset = 0;
	app.FileColumnOffset = 0;
	app.GUI.Controls.SetHidden(app.Input.IdRoot, true);
	app.GUI.Controls.SetHidden(app.Input.IdText, false);
	app.GUI.Controls.Placement[app.Input.IdRoot] = app.InputPlacement;
	app.GUI.Controls.SetHidden(app.Editor.IdKeyboard, true);
	app.GUI.Controls.SetHidden(app.Editor.IdCursor, true);
	app.GUI.Controls.SetDisabled(app.Viewports[1].IdControl + IDE_VIEWPORT_SAVE, true);
	app.GUI.Controls.SetDisabled(app.Viewports[1].IdControl + IDE_VIEWPORT_SELECT_ALL, true);
	rtrn ::desktopFileRowsRefresh(app);
}

sttc ::llc::err_t desktopEditorSelectionUpdate(SSampleGUIViewport & app) {
	SFileEditor & editor = app.Editor;
	cnst ::llc::SInput & input = *app.Window.Input;
	::llc::u2_t characterOffset = 0;
	cnst ::llc::cid_t client = app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
	cnst bool textPressed = 0 <= app.FileControls.find([&app](cnst ::llc::cid_t & id) { rtrn app.GUI.Controls.IsPressed(id); });
	cnst ::llc::err_t iControl = textPressed && ::llc::in_range(app.GUI.CursorPos.s1(), app.GUI.Controls.Area[client].Client.Global)
		? app.FileControls.find([&app](cnst ::llc::cid_t & id) { rtrn false == app.GUI.Controls.IsHidden(id) && ::llc::in_range(app.GUI.CursorPos.s1(), app.GUI.Controls.Area[id].Total.Global); })
		: -1;
	cnst ::llc::u2_t iRow = app.FileOffset + (::llc::u2_t)iControl;
	cnst bool overTextLine = 0 <= iControl && iRow < app.TextRows.size() && app.TextRows[iRow].SourceLine < editor.FileLines.size();
	if(overTextLine) {
		cnst ::llc::SGUIViewportTextRow & row = app.TextRows[iRow];
		cnst ::llc::u2_t iLine = row.SourceLine;
		cnst ::llc::u0_t characterWidth = ::llc::max((::llc::u0_t)1, app.GUI.Fonts[7]->CharSize.x);
		cnst ::llc::s2_t mouseOffsetX = (::llc::s2_t)input.MouseCurrent.Position.x - app.GUI.Controls.Area[app.FileControls[iControl]].Text.Offset.x;
		cnst ::llc::u2_t visibleColumn = 0 >= mouseOffsetX ? 0 : (::llc::u2_t)(mouseOffsetX / characterWidth);
		cnst ::llc::u2_t iColumn = ::llc::min(row.SourceColumn + (app.WordWrap ? 0 : app.FileColumnOffset) + visibleColumn, editor.FileLines[iLine].size());
		characterOffset = ::fileViewerLineOffset(editor, iLine) + iColumn;
		if(input.MouseCurrent.ButtonState[0])
			editor.Cursor = {iColumn, iLine};
	}
	rtrn ::fileViewerSelectionUpdate(editor.TextSelections, editor.SelectionAnchor, editor.SelectionActive, editor.CapsSelectionMode, input, characterOffset, overTextLine);
}
sttc ::llc::err_t desktopFileOpen(SSampleGUIViewport & app, ::llc::vcst_t path) {
	for(::llc::u2_t i = 0; i < app.FileControls.size(); ++i)
		if_fail_fe(::llc::controlTextSet(app.GUI, app.FileControls[i], {}));
	if_fail_fe(app.TextRows.clear());
	app.GUI.Controls.Text[app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TITLE].Text = "FILE CONTENT";
	if_fail_fe(app.Editor.FileLines.clear());
	if_fail_fe(app.FileLines.clear());
	if_fail_fe(app.FileBytes.clear());
	if_fail_fe(app.FileDisplay.clear());
	app.OpenFile = path;
	cnst ::llc::s3_t fileLength = ::llc::fileSize(app.OpenFile);
	if_true_fe(fileLength < 0);
	::llc::vcst_t fileName = {};
	if_fail_fe(::llc::pathFilename(app.OpenFile, fileName));
	cnst ::llc::err_t extensionAt = ::llc::rfind_string(".json", fileName);
	if(extensionAt >= 0 && (::llc::u2_t)extensionAt + 5 == fileName.size()) {
		if_fail_fe(app.JSONDocument.Reader.Reader.Tree.clear());
		if_fail_fe(app.JSONDocument.Reader.Reset());
		if_fail_fe(app.JSONDocument.Bytes.clear());
		app.JSONParseResult = ::llc::jsonFileRead(app.JSONDocument, path);
		if(fileLength && app.JSONDocument.Bytes.size() == 0)
			rtrn app.JSONParseResult;
		app.FileBytes = app.JSONDocument.Bytes;
	}
	else if(fileLength)
		if_fail_fe(::llc::fileToMemory(app.OpenFile, app.FileBytes, app.DesktopFileMaxBytes));
	app.Editor.TextSelections.clear();
	app.Editor.SelectionAnchor = app.Editor.SelectionActive = (::llc::u2_t)-1;
	app.Editor.Cursor = {};
	if(app.FileBytes.find((sc_t)'\0') < 0) {
		app.Editor.FilePath = app.OpenFile;
		app.Editor.FileText = app.FileBytes;
		if_fail_fe(::fileViewerTextViewsRebuild(app.Editor));
		app.GUI.Controls.SetHidden(app.Editor.IdKeyboard, false);
	}
	else {
		app.GUI.Controls.SetHidden(app.Editor.IdKeyboard, true);
		app.GUI.Controls.SetHidden(app.Editor.IdCursor, true);
	}
	app.GUI.Controls.SetDisabled(app.Viewports[1].IdControl + IDE_VIEWPORT_SAVE, app.FileBytes.find((sc_t)'\0') >= 0);
	app.GUI.Controls.SetDisabled(app.Viewports[1].IdControl + IDE_VIEWPORT_SELECT_ALL, app.FileBytes.find((sc_t)'\0') >= 0);
	::llc::vcst_t remaining = app.FileBytes;
	if(0 == fileLength)
		if_fail_fe(app.FileLines.push_back(::llc::vcst_t{"Empty file"}));
	if(remaining.find((sc_t)'\0') >= 0) {
		if_fail_fe(::llc::hexEncode(::llc::vcu0_t{(cnst ::llc::u0_t*)remaining.begin(), ::llc::min(remaining.size(), (::llc::u2_t)4096)}, app.FileDisplay));
		remaining = app.FileDisplay;
		if_fail_fe(app.FileLines.push_back(::llc::vcst_t{"Binary file: hex preview"}));
	}
	while(remaining.size()) {
		::llc::vcst_t line = {}, next = {};
		cnst ::llc::err_t found = ::llc::split('\n', remaining, line, next);
		if(line.size() && line[line.size() - 1] == '\r')
			if_fail_fe(line.slice(line, 0, line.size() - 1));
		if_fail_fe(app.FileLines.push_back(line));
		if(found < 0)
			break;
		remaining = next;
	}
	if(fileLength > app.DesktopFileMaxBytes)
		if_fail_fe(app.FileLines.push_back(::llc::vcst_t{"Preview limited by configured maximum"}));
	app.FileOffset = 0;
	app.FileColumnOffset = 0;
	app.GUI.Controls.Text[app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TITLE].Text = fileName;
	rtrn ::desktopTextRowsRebuild(app);
}

::llc::err_t sampleGUIViewportSetup(SSampleGUIViewport & app) {
	app.GUI.SelectedFont = 7;
	app.GUI.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	if_fail_fe(::sampleGUIResourcesCreate(app.GUI));
	app.Desktop = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Desktop < 0);
	app.GUI.Controls.Placement[app.Desktop].Margin = ::llc::controlNCRect(app.GUI.Controls.Placement[app.Desktop]);
	app.GUI.Controls.Placement[app.Desktop].Border = {};
	app.GUI.Controls.States[app.Desktop].Mask = ::llc::bit_clear(app.GUI.Controls.States[app.Desktop].Mask, ::llc::GUI_CONTROL_FLAG_DrawClient);
	app.GUI.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	::sampleGUIControlThemeApply(app.GUI, app.Desktop, 2);
	::llc::SControlPlacement diagnosticsRow = {};
	diagnosticsRow.Area = {{18, 0}, {360, 24}};
	diagnosticsRow.Border = {1, 1, 1, 1};
	diagnosticsRow.Margin = {1, 1, 1, 1};
	diagnosticsRow.Align = ::llc::ALIGN_BOTTOM_LEFT;
	if_fail_fe(::llc::guiCreateControlList<::llc::GUI_VIEWPORT>(app.GUI, ::llc::DIRECTION_UP, ::llc::CID_INVALID, diagnosticsRow, ::llc::ALIGN_CENTER_LEFT, app.GUI.DiagnosticsControls));
	app.Help = ::llc::controlCreateChild(app.GUI, app.Desktop);
	if_true_fe(app.Help < 0);
	app.GUI.Controls.Placement[app.Help].Area = {{18, 18}, {1040, 42}};
	app.GUI.Controls.Placement[app.Help].Border = {2, 2, 2, 2};
	app.GUI.Controls.Placement[app.Help].Margin = {1, 1, 1, 1};
	app.GUI.Controls.Text[app.Help].Text = "O OPEN | R RENAME | NAME / CHECKBOX SELECT | W WRAP | A SELECT ALL | S SAVE | SHIFT+WHEEL HORIZONTAL | DRAG TITLES";
	app.GUI.Controls.Text[app.Help].Align = ::llc::ALIGN_CENTER_LEFT;
	app.GUI.Controls.Text[app.Help].FontSelected = 7;
	::sampleGUIControlThemeApply(app.GUI, app.Help, 0);
	if_fail_fe(::sampleGUIViewportCreate(app, 0, "FOLDER", {{24, 92}, {350, 500}}));
	if_fail_fe(::sampleGUIViewportCreate(app, 1, "FILE CONTENT", {{386, 92}, {490, 500}}));
	if_fail_fe(::sampleGUIViewportCreate(app, 2, "MONO CPU SURFACE", {{890, 104}, {360, 230}}));
	if_fail_fe(::desktopListCreate(app, 0, app.FolderControls));
	if_fail_fe(app.FolderActions.resize(app.FolderControls.size()));
	if_fail_fe(app.FolderControls.enumerate([&app](::llc::u2_t i, ::llc::cid_t & row) {
		if(!i) rtrn 0;
		cnst ::llc::vcst_t labels[] = {"O", "R", " "};
		cnst ::llc::cid_t source = app.Viewports[0].IdControl + IDE_VIEWPORT_SAVE;
		cnst ::llc::s1_t width = app.GUI.Controls.Placement[source].Area.Size.x;
		app.GUI.Controls.Placement[row].Margin.Right += width * 3;
		if_fail_fe(::llc::view<const ::llc::vcst_t>{labels}.enumerate([&app, row, i, width, source](::llc::u2_t button, cnst ::llc::vcst_t & label) {
			cnst ::llc::cid_t id = ::llc::guiCloneControl(app.GUI, source, row);
			if_fail_fe(id);
			app.GUI.Controls.Constraints[id] = {};
			app.GUI.Controls.Placement[id].Align = ::llc::ALIGN_TOP_RIGHT;
			app.GUI.Controls.Placement[id].Area.Offset = {(::llc::s1_t)(-((::llc::s2_t)button + 1) * width), 0};
			app.GUI.Controls.SetHidden(id, false);
			app.GUI.Controls.SetDisabled(id, false);
			if_fail_fe(::llc::controlTextSet(app.GUI, id, label));
			rtrn app.FolderActions[i].push_back(id);
		}));
		rtrn 0;
	}));
	if_fail_fe(::llc::inputBoxCreate(app.Input, app.GUI));
	app.Input.MaxLength = 255;
	app.GUI.Controls.Placement[app.Input.IdRoot].Align = ::llc::ALIGN_CENTER_BOTTOM;
	app.InputPlacement = app.GUI.Controls.Placement[app.Input.IdRoot];
	if_fail_fe(app.GUI.Controls.Draw.enumerate([&app](::llc::u2_t i, ::llc::SControlDraw & draw) {
		if(!draw.UseNewPalettes) ::sampleGUIControlThemeApply(app.GUI, (::llc::cid_t)i, 2);
		rtrn 0;
	}));
	if_fail_fe(::desktopListCreate(app, 1, app.FileControls));
	app.Editor.Lines.IdControls = app.FileControls;
	app.Editor.Lines.IdRoot = app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
	app.Editor.Viewport.IdRoot = app.Viewports[1].IdControl;
	app.Editor.Viewport.IdClient = app.Editor.Lines.IdRoot;
	app.Editor.Viewport.IdTitle = app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TITLE;
	app.Editor.IdCursor = ::llc::controlCreateChild(app.GUI, app.Editor.Lines.IdRoot);
	if_true_fe(app.Editor.IdCursor < 0);
	app.GUI.Controls.Placement[app.Editor.IdCursor].Area.Size = {10, 21};
	app.GUI.Controls.Text[app.Editor.IdCursor].Text = "|";
	app.GUI.Controls.Text[app.Editor.IdCursor].FontSelected = 7;
	::sampleGUIControlThemeApply(app.GUI, app.Editor.IdCursor, 1);
	app.GUI.Controls.SetDisabled(app.Editor.IdCursor, true);
	app.GUI.Controls.SetHidden(app.Editor.IdCursor, true);
	::sampleGUIControlThemeApply(app.GUI, app.Input.VirtualKeyboard.IdRoot, 2);
	for(::llc::u2_t iCharacter = 0; iCharacter < app.Input.VirtualKeyboard.Characters.size(); ++iCharacter)
		::sampleGUIControlThemeApply(app.GUI, app.Input.VirtualKeyboard.Characters[iCharacter].IdControl, 2);
	for(::llc::u2_t iCommand = 0; iCommand < app.Input.VirtualKeyboard.Commands.size(); ++iCommand)
		::sampleGUIControlThemeApply(app.GUI, app.Input.VirtualKeyboard.Commands[iCommand].IdControl, 2);
	app.Editor.IdKeyboard = ::llc::controlCreateChild(app.GUI, app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TARGET);
	if_true_fe(app.Editor.IdKeyboard < 0);
	app.GUI.Controls.Placement[app.Editor.IdKeyboard].Area = {{18, 18}, {100, 24}};
	app.GUI.Controls.Placement[app.Editor.IdKeyboard].Align = ::llc::ALIGN_BOTTOM_RIGHT;
	app.GUI.Controls.Text[app.Editor.IdKeyboard].Text = "KEYBOARD";
	::sampleGUIControlThemeApply(app.GUI, app.Editor.IdKeyboard, 2);
	app.GUI.Controls.SetHidden(app.Editor.IdKeyboard, true);
	::llc::string initialFolder = {};
	if_fail_fe(::llc::pathAbsolute(".", initialFolder));
	if_fail_fe(::desktopFolderOpen(app, initialFolder));
	if_fail_fe(::sampleGUIViewportActivate(app, 2));
	app.Performance = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Performance < 0);
	app.GUI.Controls.Placement[app.Performance].Area = {{0, 14}, {360, 36}};
	app.GUI.Controls.Placement[app.Performance].Align = ::llc::ALIGN_CENTER_BOTTOM;
	app.GUI.Controls.Placement[app.Performance].Border = {1, 1, 1, 1};
	app.GUI.Controls.Placement[app.Performance].Margin = {1, 1, 1, 1};
	app.GUI.Controls.Text[app.Performance].Text = "FPS --    Frame -- ms";
	app.GUI.Controls.Text[app.Performance].FontSelected = 7;
	::sampleGUIControlThemeApply(app.GUI, app.Performance, 2);
	app.Exit = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Exit < 0);
	app.GUI.Controls.Placement[app.Exit].Area = {{18, 18}, {96, 36}};
	app.GUI.Controls.Placement[app.Exit].Align = ::llc::ALIGN_BOTTOM_RIGHT;
	app.GUI.Controls.Placement[app.Exit].Border = {2, 2, 2, 2};
	app.GUI.Controls.Placement[app.Exit].Margin = {1, 1, 1, 1};
	app.GUI.Controls.Text[app.Exit].Text = "EXIT";
	app.GUI.Controls.Text[app.Exit].FontSelected = 7;
	::sampleGUIControlThemeApply(app.GUI, app.Exit, 1);
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIViewportUpdate(SSampleGUIViewport & app, bool systemRequestedExit, double secondsLastFrame) {
	if(systemRequestedExit || app.Window.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.GUI.Controls.IsAction(app.Exit))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Input.Editing) {
		::llc::acid controls = {};
		if_fail_fe(::llc::guiGetProcessableControls(app.GUI, controls));
		cnst ::llc::err_t action = app.Input.Update(app.GUI, app.Input.VirtualKeyboard, app.Window.EventQueue, controls);
		if_fail_fe(action);
		if(action == INT_MAX) {
			cnst ::llc::vcst_t name = app.Input.Text;
			if(!name.size() || name == "." || name == ".." || name.find('/') >= 0 || name.find((sc_t)92) >= 0 || name.find(':') >= 0) {
				if_fail_fe(::llc::controlTextSet(app.GUI, app.Help, "RENAME: enter a filename, without a path"));
				rtrn 0;
			}
			::llc::string destination = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, name, destination));
			if(destination != app.RenamePath) {
				::llc::s3_t modified = {};
				if(0 == ::llc::fileLastWriteTime(destination, modified)) {
					if_fail_fe(::llc::controlTextSet(app.GUI, app.Help, "RENAME: destination exists or cannot be inspected"));
					rtrn 0;
				}
				if(::llc::failed(::llc::fileMove(app.RenamePath, destination))) {
					if_fail_fe(::llc::controlTextSet(app.GUI, app.Help, "RENAME FAILED: file left unchanged"));
					rtrn 0;
				}
				if(app.OpenFile == app.RenamePath) {
					app.OpenFile = destination;
					app.Editor.FilePath = destination;
					::llc::vcst_t title = {};
					if_fail_fe(::llc::pathFilename(app.OpenFile, title));
					if_fail_fe(::llc::controlTextSet(app.GUI, app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TITLE, title));
				}
				if_fail_fe(::llc::pathList(app.FolderEntries, app.FolderPath, [](bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
				app.FolderSelection.fill(0);
				if_fail_fe(::desktopFolderRowsRefresh(app));
			}
			app.Input.Edit(app.GUI, false);
		}
		rtrn 0;
	}
	if(app.Editor.CapsSelectionMode) {
		if_fail_fe(::llc::controlTextSet(app.GUI, app.Help, "CAPS SELECT: CLICK START AND END FOR EACH RANGE | CAPS RETURNS TO TYPING | ESC CLEARS"));
	}
	else {
		if_fail_fe(::llc::controlTextSet(app.GUI, app.Help, "O OPEN | R RENAME | NAME / CHECKBOX SELECT | W WRAP | A SELECT ALL | S SAVE | SHIFT+WHEEL HORIZONTAL | DRAG TITLES"));
	}
	if_fail_fe(::sampleGUIViewportPerformanceUpdate(app, secondsLastFrame));
	if_fail_fe((::llc::view<::llc::u2_t>{app.VisibleRows.Storage}).enumerate([&app](::llc::u2_t iViewport, ::llc::u2_t & visibleRows) {
		cnst ::llc::acid & controls = iViewport ? app.FileControls : app.FolderControls;
		cnst ::llc::cid_t client = app.Viewports[iViewport].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
		cnst ::llc::s1_t rowHeight = app.GUI.Controls.Area[controls[0]].Total.Global.Size.y;
		if(rowHeight <= 0) rtrn 0;
		cnst ::llc::u2_t rows = (::llc::u2_t)::llc::max(1, ::llc::min((::llc::s2_t)controls.size(), app.GUI.Controls.Area[client].Client.Global.Size.y / rowHeight));
		if(rows == visibleRows) rtrn 0;
		visibleRows = rows;
		if(0 == iViewport) {
			app.FolderOffset = ::llc::min(app.FolderOffset, app.FolderEntries.Name.size() > rows - 1 ? app.FolderEntries.Name.size() - (rows - 1) : 0);
			rtrn ::desktopFolderRowsRefresh(app);
		}
		app.FileOffset = ::llc::min(app.FileOffset, app.TextRows.size() > rows ? app.TextRows.size() - rows : 0);
		rtrn ::desktopFileRowsRefresh(app);
	}));
	bool doubleClick = false;
	if_fail_fe(::sampleGUIViewportDoubleClick(app.Window.EventQueue, doubleClick));
	::llc::u2_t hoveredViewport = app.Viewports.size();
	for(::llc::u0_t iViewport = 0; iViewport < app.Viewports.size(); ++iViewport) {
		::llc::SViewport & viewport = app.Viewports[iViewport];
		cnst ::llc::cid_t idTitle = viewport.IdControl + ::llc::VIEWPORT_CONTROL_TITLE;
		cnst ::llc::cid_t idClose = viewport.IdControl + ::llc::VIEWPORT_CONTROL_CLOSE;
		if(::sampleGUIViewportPressed(app, viewport))
			if_fail_fe(::sampleGUIViewportActivate(app, iViewport));
		if(app.GUI.Controls.IsAction(idClose))
			app.GUI.Controls.SetHidden(viewport.IdControl, true);
		if_fail_fe(::llc::viewportUpdate(app.GUI, *app.Window.Input, viewport));
		if(app.GUI.Controls.IsHovered(idTitle))
			hoveredViewport = iViewport;
	}
	if(doubleClick && hoveredViewport < app.Viewports.size())
		if_fail_fe(::llc::viewportFold(app.GUI, app.Viewports[hoveredViewport]));
	cnst ::llc::s2_t wheel = app.Window.Input->MouseCurrent.Deltas.z;
	if(wheel) {
		cnst ::llc::cid_t idFolder = app.Viewports[0].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
		cnst ::llc::cid_t idFile = app.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
		if(::llc::in_range(app.GUI.CursorPos.s1(), app.GUI.Controls.Area[idFolder].Total.Global)) {
			cnst ::llc::u2_t maxOffset = app.FolderEntries.Name.size() > app.VisibleRows[0] - 1 ? app.FolderEntries.Name.size() - (app.VisibleRows[0] - 1) : 0;
			app.FolderOffset = wheel > 0 ? (app.FolderOffset > 5 ? app.FolderOffset - 5 : 0) : ::llc::min(maxOffset, app.FolderOffset + 5);
			if_fail_fe(::desktopFolderRowsRefresh(app));
		}
		else if(::llc::in_range(app.GUI.CursorPos.s1(), app.GUI.Controls.Area[idFile].Total.Global)) {
			if(!app.WordWrap && app.Window.Input->KeyboardCurrent.KeyState[::llc::SYSTEM_KEY_Shift]) {
				::llc::u2_t maxWidth = app.Editor.FileLineWidthMax;
				if(app.FileBytes.find((sc_t)'\0') >= 0)
					for(::llc::u2_t i = 0; i < app.FileLines.size(); ++i)
						maxWidth = ::llc::max(maxWidth, app.FileLines[i].size());
				cnst ::llc::u2_t maxColumn = maxWidth > app.VisibleColumns ? maxWidth - app.VisibleColumns : 0;
				app.FileColumnOffset = wheel > 0 ? (app.FileColumnOffset > 8 ? app.FileColumnOffset - 8 : 0) : ::llc::min(maxColumn, app.FileColumnOffset + 8);
			}
			else {
				cnst ::llc::u2_t maxOffset = app.TextRows.size() > app.VisibleRows[1] ? app.TextRows.size() - app.VisibleRows[1] : 0;
				app.FileOffset = wheel > 0 ? (app.FileOffset > 15 ? app.FileOffset - 15 : 0) : ::llc::min(maxOffset, app.FileOffset + 15);
			}
			if_fail_fe(::desktopFileRowsRefresh(app));
		}
	}
	if_fail_fe(app.FolderControls.enumerate([&app](::llc::u2_t i, ::llc::cid_t & row) {
		if(app.GUI.Controls.IsHidden(row)) rtrn 0;
		cnst bool nameAction = app.GUI.Controls.IsAction(app.FolderControls[i]);
		if(!i) {
			if(nameAction) {
				::llc::string path = {}, parent = {};
				if_fail_fe(::llc::pathNameCompose(app.FolderPath, "..", path));
				if_fail_fe(::llc::pathAbsolute(path, parent));
				if_fail_fe(::desktopFolderOpen(app, parent));
			}
			rtrn 0;
		}
		cnst ::llc::u2_t entry = app.FolderOffset + i - 1;
		if(nameAction || app.GUI.Controls.IsAction(app.FolderActions[i][2])) {
			app.FolderSelection[entry] = !app.FolderSelection[entry];
			if_fail_fe(::desktopFolderRowsRefresh(app));
		}
		if(app.GUI.Controls.IsAction(app.FolderActions[i][0])) {
			::llc::string path = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[entry], path));
			if(app.FolderEntries.Info[entry].Folder) {
				if_fail_fe(::desktopFolderOpen(app, path));
			}
			else {
				if_fail_fe(::desktopFileOpen(app, path));
				if_fail_fe(::sampleGUIViewportActivate(app, 1));
			}
		}
		else if(app.GUI.Controls.IsAction(app.FolderActions[i][1])) {
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[entry], app.RenamePath));
			app.Input.MaxLength = 255;
			if_fail_fe(::llc::controlSetParent(app.GUI, app.Input.IdRoot, ::llc::CID_INVALID));
			app.GUI.Controls.Constraints[app.Input.IdRoot] = {};
			app.GUI.Controls.Constraints[app.Input.IdText] = {};
			app.GUI.Controls.Placement[app.Input.IdRoot] = app.InputPlacement;
			app.GUI.Controls.SetHidden(app.Input.IdText, false);
			app.GUI.Controls.SetHidden(app.Input.VirtualKeyboard.IdRoot, false);
			if_fail_fe(app.Input.SetText(app.GUI, app.FolderEntries.Name[entry]));
			app.Input.Edit(app.GUI, true);
		}
		rtrn 0;
	}));
	if(app.Input.Editing) rtrn 0;
	if(app.OpenFile.size() && app.FileBytes.find((sc_t)'\0') < 0) {
		cnst ::llc::n2u2_t cursorBefore = app.Editor.Cursor;
		if(app.GUI.Controls.IsAction(app.Editor.IdKeyboard)) {
			cnst bool showKeyboard = app.GUI.Controls.IsHidden(app.Input.IdRoot);
			if(showKeyboard) {
				if_fail_fe(::llc::controlSetParent(app.GUI, app.Input.IdRoot, ::llc::CID_INVALID));
				app.GUI.Controls.Constraints[app.Input.IdRoot] = {};
				app.GUI.Controls.Constraints[app.Input.IdText] = {};
				app.GUI.Controls.Placement[app.Input.IdRoot] = app.InputPlacement;
				app.GUI.Controls.SetHidden(app.Input.IdText, true);
				app.GUI.Controls.SetHidden(app.Input.VirtualKeyboard.IdRoot, false);
				app.GUI.Controls.SetHidden(app.Input.IdRoot, false);
			}
			else {
				app.GUI.Controls.SetHidden(app.Input.IdRoot, true);
				app.GUI.Controls.SetHidden(app.Input.IdText, false);
			}
		}
		if_fail_fe(::desktopEditorSelectionUpdate(app));
		if(app.GUI.Controls.IsSelected(app.Viewports[1].IdControl))
			if_fail_fe(::fileViewerEditorInput(app.GUI, app.Input.VirtualKeyboard, app.Editor, app.Window.EventQueue, *app.Window.Input));
		if(app.TextBytesBegin != app.Editor.FileText.begin() || app.TextBytesSize != app.Editor.FileText.size() || app.TextLineCount != app.Editor.FileLines.size())
			if_fail_fe(::desktopTextRowsRebuild(app));
		if(!app.WordWrap && cursorBefore != app.Editor.Cursor) {
			if(app.Editor.Cursor.x < app.FileColumnOffset)
				app.FileColumnOffset = app.Editor.Cursor.x;
			else if(app.Editor.Cursor.x >= app.FileColumnOffset + app.VisibleColumns)
				app.FileColumnOffset = app.Editor.Cursor.x - app.VisibleColumns + 1;
		}
		for(::llc::u2_t iRow = 0; cursorBefore != app.Editor.Cursor && iRow < app.TextRows.size(); ++iRow) {
			cnst ::llc::SGUIViewportTextRow & row = app.TextRows[iRow];
			if(row.SourceLine != app.Editor.Cursor.y || app.Editor.Cursor.x < row.SourceColumn || (app.WordWrap && app.Editor.Cursor.x > row.SourceColumn + row.Text.size()))
				continue;
			if(iRow < app.FileOffset)
				app.FileOffset = iRow;
			else if(iRow >= app.FileOffset + app.VisibleRows[1])
				app.FileOffset = iRow - app.VisibleRows[1] + 1;
			break;
		}
		if_fail_fe(::desktopFileRowsRefresh(app));
	}
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIViewportDraw(SSampleGUIViewport & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_VIEWPORT_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target) {
	if_fail_fe(target.fill(::llc::SColorBGRA{16, 14, 12}));
	for(::llc::u0_t iViewport = 2; iViewport < SAMPLE_GUI_VIEWPORT_COUNT; ++iViewport) {
		cnst ::llc::cid_t idClient = app.Viewports[iViewport].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
		cnst ::llc::n2u2_t imageSize = app.GUI.Controls.Placement[idClient].Area.Size.u2();
		if(clientImages[iViewport].metrics() != imageSize)
			if_fail_fe(clientImages[iViewport].resize(imageSize));
		::sampleGUIViewportImageUpdate(clientImages[iViewport], iViewport, frameIndex);
		app.GUI.Controls.Images[idClient].Image = clientImages[iViewport].View;
		app.GUI.Controls.Images[idClient].ImageAlign = ::llc::ALIGN_CENTER;
	}
	rtrn ::llc::guiDraw(app.GUI, target);
}

#define LLC_SAMPLE_GUI_VIEWPORT_TITLE "LLC IDE"

stxp ::llc::vcst_t IDE_REMOTE_HOSTS[] = {"192.168.1.4", "192.168.1.8"};
stxp ::llc::vcst_t IDE_ENDPOINT_LABELS[] = {"REMOTE HOST: ", "REMOTE PORT: ", "LISTEN PORT: ", "CLIENT ADAPTER: ", "SERVER ADAPTER: ", "CLIENT LOCAL IP: ", "SERVER LOCAL IP: "};

#if defined(_WIN32)
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_PROFILE = "application.llc_ide_win32";
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_JSON = R"LLC({
    "application": {
        "llc_ide": { "desktop_row_capacity": 100, "desktop_file_max_bytes": 1048576, "screenshot_path": "d:/enterprise/logs/screenshots" },
        "llc_ide_win32": {
            "test_udp_client": { "remote_ip": "192.168.1.5", "remote_port": "9865", "adapter": "0" },
            "test_udp_server": { "listen_port": "9989", "adapter": "0" },
            "default_model_path": "E:\\enterprise\\logs\\Storagesmith\\2026-12-11-melina-qwen-hermes\\staging\\model\\Qwen3.5-4B-Q4_K_M.gguf"
        }
    }
})LLC";
#elif defined(LLC_XCB)
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_PROFILE = "application.llc_ide_xcb";
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_JSON = R"LLC({
    "application": {
        "llc_ide": { "desktop_row_capacity": 100, "desktop_file_max_bytes": 1048576, "screenshot_path": "d:/enterprise/logs/screenshots" },
        "llc_ide_xcb": {
            "test_udp_client": { "remote_ip": "192.168.1.4", "remote_port": "9898", "adapter": "0" },
            "test_udp_server": { "listen_port": "9898", "adapter": "0" },
            "default_model_path": "/media/drives/sda3/models/Qwen3.5-4B-Q4_K_M.gguf"
        }
    }
})LLC";
#elif defined(LLC_FRAMEBUFFER) && defined(LLC_FRAMEBUFFER_QEMU)
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_PROFILE = "application.llc_ide_fb0_qemu";
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_JSON = R"LLC({
    "application": {
        "llc_ide": { "desktop_row_capacity": 100, "desktop_file_max_bytes": 1048576, "screenshot_path": "d:/enterprise/logs/screenshots" },
        "llc_ide_fb0_qemu": {
            "test_udp_client": { "remote_ip": "192.168.1.4", "remote_port": "9898", "adapter": "0" },
            "test_udp_server": { "listen_port": "9898", "adapter": "0" },
            "default_model_path": "/media/drives/sda3/models/Qwen3.5-4B-Q4_K_M.gguf"
        }
    }
})LLC";
#elif defined(LLC_FRAMEBUFFER)
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_PROFILE = "application.llc_ide_fb0";
stxp ::llc::vcst_t IDE_DEFAULT_CONFIG_JSON = R"LLC({
    "application": {
        "llc_ide": { "desktop_row_capacity": 100, "desktop_file_max_bytes": 1048576, "screenshot_path": "d:/enterprise/logs/screenshots" },
        "llc_ide_fb0": {
            "test_udp_client": { "remote_ip": "192.168.1.2", "remote_port": "29866", "adapter": "0" },
            "test_udp_server": { "listen_port": "9865", "adapter": "0" },
            "default_model_path": "/media/drives/sda3/models/Qwen3.5-4B-Q4_K_M.gguf"
        }
    }
})LLC";
#else
#error llc_ide requires a configured Windows, XCB, or framebuffer build profile.
#endif

enum QWEN_WORK_STAGE : ::llc::u1_t {
	QWEN_WORK_STAGE_INDEX = 1,
	QWEN_WORK_STAGE_WEIGHTS,
	QWEN_WORK_STAGE_CONFIG,
	QWEN_WORK_STAGE_TOKENIZER,
	QWEN_WORK_STAGE_STATE,
	QWEN_WORK_STAGE_WORKSPACE,
	QWEN_WORK_STAGE_TOKENIZE,
	QWEN_WORK_STAGE_GENERATE,
	QWEN_WORK_STAGE_DECODE,
	QWEN_WORK_STAGE_READY
};

stct SQwenIDEWorkerStatus {
	::llc::u1_t Stage = 0;
	::llc::err_t FailureCode = 0;
	::llc::u2_t LayerCount = 0, EmbeddingSize = 0, FeedForwardSize = 0, ContextSize = 0, CacheCapacity = 0, TensorCount = 0;
	::llc::u3_t BytesLoaded = 0, BytesTotal = 0, TokenCount = 0, Position = 0, ModelBytes = 0, StateBytes = 0, WorkspaceBytes = 0;
	::llc::u3_t ProcessPeakResidentBytes = 0, SystemTotalBytes = 0, SystemAvailableBytes = 0;
};

stct SQwenIDEModel {
	::llc::SModel<::llc::u0_t, ::llc::f2_t, ::llc::SGGUFModelTensorInfo> Model = {};
	::llc::SQwen35Config Config = {};
	::llc::SQwen35State State = {};
	::llc::SQwen35Workspace Workspace = {};
	::llc::SGGUFTokenizer Tokenizer = {};
	::llc::u3_t EndMessageToken = (::llc::u3_t)-1;
};

stct SQwenIDEWork {
	::llc::s2_t Status = 0;
	::llc::s2_t Client = -1;
	::llc::u1_t Stage = 0;
	::llc::u3_t BytesLoaded = 0, BytesTotal = 0, TokenCount = 0;
	::llc::EVENT_AI Response = ::llc::EVENT_AI_ChatResponse;
	::llc::err_t FailureCode = 0;
	::llc::pobj<SQwenIDEModel> Session = {};
	::llc::string Result = {};
	bool Loading = false;
};

stct SQwenIDEState {
	::llc::pobj<SQwenIDEWork> Work = {};
	::llc::EVENT_AI RequestType = ::llc::EVENT_AI_ModelStatus;
	::llc::err_t TransportHandle = -1;
	::llc::string ModelPath = {}, RequestError = {}, StatusText = {};
	::llc::au0_t WorkerOutput = {};
	SQwenIDEWorkerStatus WorkerStatus = {};
	bool RequestPending = false, StatusPending = false, StatusReceived = false, WorkerStatusReceived = false;
	bool Failed = false, ModelLoaded = false, RemoteBusy = false;
	::llc::err_t FailureCode = 0;
	::llc::u1_t FailureStage = 0;
	double RequestSeconds = -1, StatusUpdateSeconds = -1;
};

using FQwenIDEProgress = ::llc::function<::llc::err_t(const SQwenIDEWork &, const SQwenIDEModel *)>;

stct SIDEConsole : SLocalConsole {
	::llc::SViewport Viewport = {};
	::llc::cid_t QwenStatus = ::llc::CID_INVALID, QwenMetrics = ::llc::CID_INVALID, QwenMemory = ::llc::CID_INVALID, QwenSystemMemory = ::llc::CID_INVALID, QwenTransport = ::llc::CID_INVALID;
	::llc::cid_t Command = ::llc::CID_INVALID;
	::llc::string Title = {};
	::llc::string QwenStatusText = {}, QwenMetricsText = {}, QwenMemoryText = {}, QwenSystemMemoryText = {}, QwenTransportText = {};
	bool Active = false;
	bool RemoteMode = false;
	bool QwenMode = false;
	SIDEConsole() = default;
	SIDEConsole(::llc::SGUI & gui) : SLocalConsole(gui) {}
};

stct SApplication {
	::llc::apobj<SIDEConsole> Consoles = {};
::llc::apobj<SLocalConsole> RemoteConsoles = {};
	::llc::cid_t NewConsole = ::llc::CID_INVALID;
	::llc::cid_t NewRemoteConsole = ::llc::CID_INVALID;
	::llc::cid_t NewLocalQwenChat = ::llc::CID_INVALID;
	::llc::cid_t NewRemoteQwenChat = ::llc::CID_INVALID;
	::llc::cid_t LoadLocalQwenModel = ::llc::CID_INVALID;
	::llc::cid_t LoadRemoteQwenModel = ::llc::CID_INVALID;
	::llc::cid_t QwenOverviewDetail = ::llc::CID_INVALID;
	::llc::SClient Client = {};
	::llc::SServer Server = {};
	SQwenIDEState Qwen[2] = {};
	bool QwenWorkerMode = false;
	::llc::astatic<::llc::string, 7> Endpoints = {};
	::llc::astatic<::llc::string, 7> EndpointLabels = {};
	::llc::acid EndpointControls = {}, ConnectHosts = {};
	::llc::s2_t EndpointEditing = -1;
	SIDEConsole * InputConsole = nullptr;
	::llc::SFramework	Framework;
	SSampleGUIViewport	Sample;
	::llc::string		ScreenshotDirectory = {};
	::llc::vcst_t		QwenDefaultModelPath = {};
	::llc::string		ConfigWarning = {};
	::llc::img8bgra	ClientImages[SAMPLE_GUI_VIEWPORT_COUNT] = {};
	::llc::u2_t		FrameIndex = 0;
	double QwenStatusUpdateSeconds = -1;
	::llc::string QwenOverviewText = {};
	::llc::string QwenOverviewDetailText = {};

	SApplication(::llc::SRuntimeValues & runtimeValues)
		: Framework(runtimeValues, {}), Sample(Framework.RootWindow, *Framework.GUI) {
		if_fail_e(::llc::rasterFontDefaults(Sample.Engine.Scene->Graphics->Fonts));
	}
};

 tplt<tpnm _tChild>
sttc ::llc::err_t ideSystemEventBuild(::llc::SEventSystem & event, ::llc::SYSTEM_EVENT parentType, _tChild childType, ::llc::vcu0_t data) {
	event.Type = parentType;
	rtrn ::llc::eventWrapChild(event, childType, data);
}

tplt<tpnm _tChild>
sttc ::llc::err_t ideSystemEventSend(::llc::SSocketServer & server, ::llc::u2_t iClient, ::llc::SYSTEM_EVENT parentType, _tChild childType, ::llc::vcu0_t data) {
	if_true_fe(iClient >= server.Clients.size() || !server.Clients[iClient]);
	if_true_fe(server.Clients[iClient]->State != ::llc::CONNECTION_STATE_IDLE);
	::llc::SEventSystem event = {};
	if_fail_fe(::ideSystemEventBuild(event, parentType, childType, data));
	::llc::au0_t serialized;
	if_fail_fe(event.Save(serialized));
	::llc::SConnection & client = *server.Clients[iClient];
	rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
}

sttc ::llc::err_t ideConsoleEventSend(::llc::SSocketServer & server, ::llc::u2_t iClient, ::llc::EVENT_PROCESS type, ::llc::vcu0_t data) {
	if_true_fe(iClient >= server.Clients.size() || !server.Clients[iClient]);
	::llc::SEvent<::llc::EVENT_PROCESS> event;
	if_fail_fe(::llc::processEventSave(event, type, data));
	::llc::au0_t serialized;
	if_fail_fe(event.Save(serialized));
	::llc::SConnection & client = *server.Clients[iClient];
	rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
}

sttc ::llc::err_t ideAIEventSend(::llc::SSocketServer & server, ::llc::u2_t iClient, ::llc::EVENT_AI type, ::llc::vcu0_t data) {
	rtrn ::ideSystemEventSend(server, iClient, ::llc::SYSTEM_EVENT_AI, type, data);
}

sttc ::llc::err_t ideRemoteAIEventHandle(SApplication & app, ::llc::u2_t iClient, cnst ::llc::SEventAI & event);

sttc ::llc::err_t ideRemoteConsoleGet(SApplication & app, ::llc::u2_t iClient, ::llc::err_t & outputIndex) {
	::llc::err_t slot = app.RemoteConsoles.find([iClient](cnst ::llc::pobj<SLocalConsole> & console) { rtrn console->RemoteClient == (::llc::err_t)iClient; });
	if(slot < 0) {
		slot = app.RemoteConsoles.find([](cnst ::llc::pobj<SLocalConsole> & console) { rtrn console->RemoteClient < 0 && console->PendingConsole < 0; });
		if(slot < 0) {
			::llc::pobj<SLocalConsole> created = {};
			if_null_fe(created.create());
			if_fail_fe(app.RemoteConsoles.push_back(created));
			slot = app.RemoteConsoles.size() - 1;
		}
		SLocalConsole & console = *app.RemoteConsoles[slot];
		console.RemoteClient = iClient;
		console.RemoteOutputEnabled = true;
		if_fail_fe(::consoleBrokerSetup(console));
		if_fail_fe(::consoleBrokerStart(console));
	}
	outputIndex = slot;
	if(app.RemoteConsoles[slot]->PendingConsole < 0)
		if_fail_fe(::consoleBrokerStart(*app.RemoteConsoles[slot]));
	rtrn 0;
}

sttc ::llc::err_t receiveConsoleEvents(SApplication & app) {
	return ::llc::processEvents<::llc::SEvent<::llc::EVENT_PROCESS>, SApplication>(app.Server.QueueReceived, app,
		[](::llc::u2_t iClient, SApplication & app, cnst ::llc::SEvent<::llc::EVENT_PROCESS> & event) {
			if(event.Type != ::llc::EVENT_PROCESS_Input)
				return (::llc::err_t)0;
			::llc::err_t console = -1;
			if_fail_fe(::ideRemoteConsoleGet(app, iClient, console));
			return ::consoleBrokerRun(*app.RemoteConsoles[console], event.Data.as<const char>());
		});
}

sttc ::llc::err_t receiveAIEvents(SApplication & app) {
	return ::llc::processEvents<::llc::SEventSystem, SApplication>(app.Server.QueueReceived, app,
		[](::llc::u2_t iClient, SApplication & app, cnst ::llc::SEventSystem & event) -> ::llc::err_t {
			if(event.Type != ::llc::SYSTEM_EVENT_AI)
				return 0;
			::llc::SEventAI aiEvent = {};
			if_fail_fe(event.ExtractChild(aiEvent));
			return ::ideRemoteAIEventHandle(app, iClient, aiEvent);
		});
}

sttc ::llc::err_t ideRemoteConsolesUpdate(SApplication & app) {
	return app.RemoteConsoles.for_each([&app](::llc::pobj<SLocalConsole> & instance) -> ::llc::err_t {
		SLocalConsole & console = *instance;
		if(console.RemoteClient < 0)
			rtrn 0;
		cnst ::llc::u2_t iClient = (::llc::u2_t)console.RemoteClient;
		if(iClient >= app.Server.SocketServer.Clients.size() || !app.Server.SocketServer.Clients[iClient] || app.Server.SocketServer.Clients[iClient]->State == ::llc::CONNECTION_STATE_DISCONNECTED) {
			if_fail_fe(::consoleBrokerStop(console));
			console.RemoteClient = -1;
			if_fail_fe(console.RemoteOutput.clear());
			rtrn 0;
		}
		if_fail_fe(::consoleUpdate(console));
		if(console.RemoteOutput.size()) {
			if_fail_fe(::ideConsoleEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_PROCESS_Output, console.RemoteOutput.as<::llc::u0_c>()));
			if_fail_fe(console.RemoteOutput.clear());
		}
		rtrn 0;
	});
}

sttc ::llc::err_t ideClientConsoleSend(SApplication & app, SIDEConsole & console, ::llc::vcst_t command) {
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE)
		rtrn ::consoleWrite(console, "Not connected to the IDE host.");
	::llc::SEvent<::llc::EVENT_PROCESS> event;
	if_fail_fe(::llc::processEventSave(event, ::llc::EVENT_PROCESS_Input, command.as<::llc::u0_c>()));
	::llc::pobj<::llc::au0_t> payload = {};
	if_null_fe(payload.create());
	if_fail_fe(event.Save(*payload));
	if_fail_fe(app.Client.QueueToSend.push_back(payload));
	console.ConsoleLineOpen = false;
	::llc::string prompt = {};
	if_fail_fe(::llc::append_strings(prompt, "> ", command));
	if_fail_fe(::consoleWrite(console, prompt));
	rtrn ::consoleWrite(console, "Command queued for IDE host.");
}

sttc ::llc::err_t ideClientAIEventSend(SApplication & app, SIDEConsole * console, ::llc::EVENT_AI type, ::llc::vcu0_t data) {
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE)
		return console ? ::consoleWrite(*console, "Not connected to the Qwen host.") : -1;
	cnst bool statusRequest = type == ::llc::EVENT_AI_ModelStatus;
	if(statusRequest) {
		if(app.Qwen[1].RequestPending || app.Qwen[1].StatusPending)
			return 0;
	}
	else {
		if(app.Qwen[1].StatusPending)
			return console ? ::consoleWrite(*console, "Checking the Qwen host status.") : -1;
		if(app.Qwen[1].RequestPending)
			return console ? ::consoleWrite(*console, "Waiting for the previous Qwen host response.") : -1;
		if(!console)
			return -1;
	}
	::llc::SEventSystem event = {};
	if_fail_fe(::ideSystemEventBuild(event, ::llc::SYSTEM_EVENT_AI, type, data));
	::llc::pobj<::llc::au0_t> payload = {};
	if_null_fe(payload.create());
	if_fail_fe(event.Save(*payload));
	const ::llc::err_t sendHandle = ::llc::connectionPushData(app.Client.SocketClient.Connection, app.Client.SocketClient.Connection.Queue, *payload, true, true, 3);
	if_fail_fe(sendHandle);
	app.Qwen[1].TransportHandle = sendHandle;
	app.Qwen[1].RequestType = type;
	app.Qwen[1].RequestSeconds = app.Framework.FrameInfo.Seconds.Total;
	if(statusRequest) {
		app.Qwen[1].StatusPending = true;
		app.Qwen[1].StatusReceived = false;
		return 0;
	}
	app.Qwen[1].RequestPending = true;
	app.Qwen[1].StatusReceived = false;
	if(type == ::llc::EVENT_AI_ModelLoad) {
		app.Qwen[1].StatusText.clear();
		app.Qwen[1].WorkerStatus = {};
		app.Qwen[1].WorkerStatusReceived = false;
		app.Qwen[1].RequestError.clear();
		app.Qwen[1].Failed = false;
		app.Qwen[1].ModelLoaded = false;
		app.Qwen[1].RemoteBusy = false;
	}
	if(type == ::llc::EVENT_AI_ChatRequest) {
		::llc::string prompt = {};
		if_fail_fe(::llc::append_strings(prompt, "> ", data.as<const ::llc::sc_t>()));
		app.Qwen[1].RequestError.clear();
		app.Qwen[1].RemoteBusy = true;
		if_fail_fe(::consoleWrite(*console, prompt));
		return ::consoleWrite(*console, "Sent to Qwen host.");
	}
	if(type == ::llc::EVENT_AI_ModelLoad)
		return ::consoleWrite(*console, "Model load request sent to Qwen host.");
	return 0;
}

sttc ::llc::err_t ideClientConsoleReceive(SApplication & app) {
	::llc::SEvent<::llc::EVENT_PROCESS> eventCache = {};
	::llc::function<::llc::err_t(::llc::u2_t, SApplication &, cnst ::llc::SEvent<::llc::EVENT_PROCESS> &)> handler =
		[](::llc::u2_t, SApplication & app, cnst ::llc::SEvent<::llc::EVENT_PROCESS> & event) -> ::llc::err_t {
			if(event.Type != ::llc::EVENT_PROCESS_Output)
				return (::llc::err_t)0;
			cnst ::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->RemoteMode && !console->QwenMode; });
			if(consoleIndex < 0)
				return (::llc::err_t)0;
			return ::consoleOutputAppend(*app.Consoles[consoleIndex], event.Data);
		};
	return ::llc::processUDPClientQueueEvents(eventCache, 0, app.Client.QueueReceived, app, handler);
}

sttc ::llc::err_t ideClientAIReceive(SApplication & app) {
	if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_DISCONNECTED) {
		app.Qwen[1].RequestPending = false;
		app.Qwen[1].StatusPending = false;
		app.Qwen[1].RequestSeconds = -1;
		app.Qwen[1].TransportHandle = -1;
	}
	::llc::SEventSystem eventCache = {};
	::llc::function<::llc::err_t(::llc::u2_t, SApplication &, cnst ::llc::SEventSystem &)> handler =
		[](::llc::u2_t, SApplication & app, cnst ::llc::SEventSystem & event) -> ::llc::err_t {
			if(event.Type != ::llc::SYSTEM_EVENT_AI)
				return 0;
			::llc::SEventAI aiEvent = {};
			if_fail_fe(event.ExtractChild(aiEvent));
			cnst ::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode && console->RemoteMode; });
			if(aiEvent.Type == ::llc::EVENT_AI_WorkStatus) {
				::llc::vcu0_t data = aiEvent.Data;
				if(data.size() != sizeof(app.Qwen[1].WorkerStatus)) {
					app.Qwen[1].WorkerStatus = {};
					app.Qwen[1].WorkerStatusReceived = false;
					app.Qwen[1].RequestError.clear();
					if_fail_fe(::llc::append_strings(app.Qwen[1].RequestError, "Worker status payload mismatch: received ", ::llc::str((::llc::u3_t)data.size()), " bytes; client expects ", ::llc::str((::llc::u3_t)sizeof(app.Qwen[1].WorkerStatus)), ". The MELINA and Windows Qwen builds must match."));
					app.Qwen[1].StatusText = "worker status format mismatch";
					app.Qwen[1].StatusReceived = true;
					return 0;
				}
				const ::llc::err_t statusLoad = ::llc::loadPOD(data, app.Qwen[1].WorkerStatus);
				if(::llc::failed(statusLoad)) {
					app.Qwen[1].WorkerStatus = {};
					app.Qwen[1].WorkerStatusReceived = false;
					app.Qwen[1].RequestError.clear();
					if_fail_fe(::llc::append_strings(app.Qwen[1].RequestError, "Worker status payload deserialization failed (", ::llc::str(statusLoad), ")."));
					app.Qwen[1].StatusText = "worker status could not be decoded";
					app.Qwen[1].StatusReceived = true;
					return 0;
				}
				if_true_fe(data.size());
				app.Qwen[1].WorkerStatusReceived = true;
				app.Qwen[1].StatusReceived = true;
				app.Qwen[1].RequestError.clear();
				app.Qwen[1].RemoteBusy = app.Qwen[1].WorkerStatus.Stage != QWEN_WORK_STAGE_READY;
				app.Qwen[1].ModelLoaded = app.Qwen[1].WorkerStatus.LayerCount && app.Qwen[1].WorkerStatus.Stage >= QWEN_WORK_STAGE_TOKENIZE;
				app.Qwen[1].Failed = ::llc::failed(app.Qwen[1].WorkerStatus.FailureCode);
				if(app.Qwen[1].Failed) {
					app.Qwen[1].FailureCode = app.Qwen[1].WorkerStatus.FailureCode;
					app.Qwen[1].FailureStage = app.Qwen[1].WorkerStatus.Stage;
				}
				return 0;
			}
			if(aiEvent.Type == ::llc::EVENT_AI_ModelStatus) {
				const bool statusQueryResponse = app.Qwen[1].StatusPending || !app.Qwen[1].RequestPending;
				if(statusQueryResponse)
					app.Qwen[1].StatusPending = false;
				else
					app.Qwen[1].RequestPending = false;
				app.Qwen[1].RequestSeconds = -1;
				app.Qwen[1].TransportHandle = -1;
				app.Qwen[1].RequestError.clear();
				app.Qwen[1].StatusText.clear();
				if_fail_fe(::llc::append_strings(app.Qwen[1].StatusText, aiEvent.Data.as<const ::llc::sc_t>()));
				app.Qwen[1].StatusReceived = true;
				cnst ::llc::vcst_t status = aiEvent.Data.as<const ::llc::sc_t>();
				if(status == "loaded" || status == "Qwen model already loaded.") {
					app.Qwen[1].ModelLoaded = true;
					app.Qwen[1].RemoteBusy = false;
					app.Qwen[1].Failed = false;
				}
				else if(status == "working") {
					app.Qwen[1].RemoteBusy = true;
				}
				else if(status == "not loaded") {
					app.Qwen[1].ModelLoaded = false;
					app.Qwen[1].RemoteBusy = false;
					app.Qwen[1].WorkerStatus = {};
				}
				if(statusQueryResponse)
					return 0;
				return consoleIndex >= 0 ? ::consoleOutputAppend(*app.Consoles[consoleIndex], aiEvent.Data) : 0;
			}
			if(aiEvent.Type == ::llc::EVENT_AI_ChatResponse || aiEvent.Type == ::llc::EVENT_AI_Error) {
				app.Qwen[1].RequestPending = false;
				app.Qwen[1].StatusPending = false;
				app.Qwen[1].RequestSeconds = -1;
				app.Qwen[1].TransportHandle = -1;
				app.Qwen[1].RemoteBusy = false;
				app.Qwen[1].Failed = aiEvent.Type == ::llc::EVENT_AI_Error;
				app.Qwen[1].RequestError.clear();
				if(aiEvent.Type == ::llc::EVENT_AI_Error) {
					if_fail_fe(::llc::append_strings(app.Qwen[1].RequestError, aiEvent.Data.as<const ::llc::sc_t>()));
				app.Qwen[1].StatusText = "failed";
				app.Qwen[1].StatusReceived = true;
				}
				else {
					app.Qwen[1].StatusText = "response received";
					app.Qwen[1].StatusReceived = true;
				}
				return consoleIndex >= 0 ? ::consoleOutputAppend(*app.Consoles[consoleIndex], aiEvent.Data) : 0;
			}
			return 0;
		};
	return ::llc::processUDPClientQueueEvents(eventCache, 0, app.Client.QueueReceived, app, handler);
}

sttc ::llc::err_t ideQwenSessionRun(SQwenIDEWork & work, ::llc::vcst_t modelPath, ::llc::vcst_t userText, const FQwenIDEProgress & progress = {}) {
	::llc::pobj<SQwenIDEModel> session = work.Session;
	if(!session) {
		if_null_fe(session.create());
		::llc::vcst_t filename = modelPath;
		work.Stage = QWEN_WORK_STAGE_INDEX;
		if(progress) if_fail_fe(progress(work, session));
		cnst ::llc::s3_t fileBytes = ::llc::fileSize(modelPath);
		if(fileBytes > 0)
			work.BytesTotal = (::llc::u3_t)fileBytes;
		cnst ::llc::FGGUFModelLoadProgress loadProgress = [&work, &progress, &session](::llc::u3_t loadedBytes, ::llc::u3_t totalBytes) -> ::llc::err_t {
			work.BytesLoaded = loadedBytes;
			work.BytesTotal = totalBytes;
			work.Stage = QWEN_WORK_STAGE_WEIGHTS;
			if(progress) return progress(work, session);
			return 0;
		};
		if_fail_fe(::llc::loadGGUFModel(filename, session->Model, loadProgress));
		work.Stage = QWEN_WORK_STAGE_CONFIG;
		if(progress) if_fail_fe(progress(work, session));
		if_fail_fe(::llc::loadQwen35ConfigFromModel(session->Model, session->Config));
		if_true_fe(0 == session->Model.Weights.size());
		::llc::view<cnst ::llc::u0_t> modelBytes = {session->Model.Weights[0].begin(), session->Model.Weights[0].size()};
		work.Stage = QWEN_WORK_STAGE_TOKENIZER;
		if(progress) if_fail_fe(progress(work, session));
		if_fail_fe(session->Tokenizer.Load(modelBytes));
		if_fail_fe(session->Tokenizer.FindToken("<|im_end|>", session->EndMessageToken));
		cnst ::llc::u2_t cacheCandidates[] = {8192, 4096, 2048, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2, 1};
		::llc::u2_t cacheCapacity = 0;
		::llc::err_t lastStateFailureCode = -8;
		work.Stage = QWEN_WORK_STAGE_STATE;
		if(progress) if_fail_fe(progress(work, session));
		cnst ::llc::err_t cacheCandidateIndex = ::llc::view<cnst ::llc::u2_t>{cacheCandidates}.find_if([&](cnst ::llc::u2_t & candidate) {
			if(candidate > session->Config.ContextSize)
				return false;
			try {
				lastStateFailureCode = ::llc::qwen35InitializeStateFromModel(session->Model, session->Config, candidate, session->State);
			}
			catch(...) {
				lastStateFailureCode = -9;
			}
			if(::llc::failed(lastStateFailureCode))
				return false;
			cacheCapacity = candidate;
			return true;
		});
		if(cacheCandidateIndex < 0)
			return lastStateFailureCode;
		work.Stage = QWEN_WORK_STAGE_WORKSPACE;
		if(progress) if_fail_fe(progress(work, session));
		if_fail_fe(::llc::qwen35InitializeWorkspaceFromModel(session->Model, session->Config, session->State, session->Workspace));
	}
	if(work.Loading) {
		work.Session = session;
		work.Stage = QWEN_WORK_STAGE_READY;
		if(progress) if_fail_fe(progress(work, session));
		return work.Result.append("Qwen model loaded. Type a message to chat, or /model PATH to switch.");
	}
	::llc::string promptText = {};
	if(session->State.Position)
		if_fail_fe(::llc::append_strings(promptText, "<|im_end|>\n"));
	if_fail_fe(::llc::append_strings(promptText, "<|im_start|>user\n", userText, "<|im_end|>\n<|im_start|>assistant\n"));
	::llc::au3_t promptTokens = {}, generatedTokens = {};
	work.Stage = QWEN_WORK_STAGE_TOKENIZE;
	if(progress) if_fail_fe(progress(work, session));
	if_fail_fe(::llc::qwenEncode(session->Tokenizer, promptText, promptTokens));
	work.TokenCount = promptTokens.size();
	cnst ::llc::view<cnst ::llc::u3_t> prompt = {promptTokens.begin(), promptTokens.size()};
	work.Stage = QWEN_WORK_STAGE_GENERATE;
	if(progress) if_fail_fe(progress(work, session));
	if_fail_fe(::llc::qwen35GenerateTokensFromModel(session->Model, session->Config, session->State, session->Workspace, prompt, 256, generatedTokens, session->EndMessageToken));
	::llc::u2_t responseCount = generatedTokens.size();
	if(responseCount && generatedTokens[responseCount - 1] == session->EndMessageToken)
		--responseCount;
	cnst ::llc::view<cnst ::llc::u3_t> responseTokens = {generatedTokens.begin(), responseCount};
	::llc::string response = {};
	work.Stage = QWEN_WORK_STAGE_DECODE;
	if(progress) if_fail_fe(progress(work, session));
	if_fail_fe(session->Tokenizer.DecodeGPT2(responseTokens, response));
	if_fail_fe(::llc::append_strings(work.Result, "Qwen: ", response));
	work.Session = session;
	work.TokenCount = responseCount;
	work.Stage = QWEN_WORK_STAGE_READY;
	if(progress) if_fail_fe(progress(work, session));
	return 0;
}

sttc ::llc::err_t ideQwenEventFrame(::llc::au0_t & output, ::llc::EVENT_AI type, ::llc::vcu0_t data) {
	::llc::SEventSystem event = {};
	if_fail_fe(::ideSystemEventBuild(event, ::llc::SYSTEM_EVENT_AI, type, data));
	::llc::au0_t serialized = {};
	if_fail_fe(event.Save(serialized));
	if_true_fe(serialized.size() > 65535);
	if_fail_fe(::llc::savePOD(output, (::llc::u2_t)serialized.size()));
	rtrn output.append(serialized);
}

sttc ::llc::err_t ideQwenWorkerStatusBuild(const SQwenIDEWork & work, const SQwenIDEModel * model, SQwenIDEWorkerStatus & status) {
	status = {};
	status.Stage = work.Stage;
	status.FailureCode = work.FailureCode;
	status.BytesLoaded = work.BytesLoaded;
	status.BytesTotal = work.BytesTotal;
	status.TokenCount = work.TokenCount;
#if defined(_WIN32)
	PROCESS_MEMORY_COUNTERS_EX processMemory = {};
	processMemory.cb = sizeof(processMemory);
	if(::GetProcessMemoryInfo(::GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&processMemory, sizeof(processMemory)))
		status.ProcessPeakResidentBytes = (::llc::u3_t)processMemory.PeakWorkingSetSize;
	MEMORYSTATUSEX systemMemory = {};
	systemMemory.dwLength = sizeof(systemMemory);
	if(::GlobalMemoryStatusEx(&systemMemory)) {
		status.SystemTotalBytes = (::llc::u3_t)systemMemory.ullTotalPhys;
		status.SystemAvailableBytes = (::llc::u3_t)systemMemory.ullAvailPhys;
	}
#elif defined(LLC_XCB) || defined(LLC_FRAMEBUFFER)
	struct rusage processMemory = {};
	if(0 == ::getrusage(RUSAGE_SELF, &processMemory))
		status.ProcessPeakResidentBytes = (::llc::u3_t)processMemory.ru_maxrss * 1024;
	struct sysinfo systemMemory = {};
	if(0 == ::sysinfo(&systemMemory)) {
		status.SystemTotalBytes = (::llc::u3_t)systemMemory.totalram * systemMemory.mem_unit;
		status.SystemAvailableBytes = (::llc::u3_t)systemMemory.freeram * systemMemory.mem_unit;
	}
#endif
	if(model) {
		status.LayerCount = model->Config.LayerCount;
		status.EmbeddingSize = model->Config.EmbeddingSize;
		status.FeedForwardSize = model->Config.FeedForwardSize;
		status.ContextSize = model->Config.ContextSize;
		status.CacheCapacity = model->State.CacheCapacity;
		status.TensorCount = model->Model.Tensors.size();
		status.Position = model->State.Position;
		if_fail_fe(model->Model.Weights.for_each([&status](const ::llc::apod<::llc::u0_t> & chunk) -> ::llc::err_t { status.ModelBytes += chunk.size(); return 0; }));
		::llc::u3_t stateElements = 0;
		if_fail_fe(model->State.Storage.enumerate([&stateElements](::llc::u2_t, const ::llc::apod<::llc::f2_t> & chunk) -> ::llc::err_t { stateElements += chunk.size(); return 0; }));
		status.StateBytes = stateElements * sizeof(::llc::f2_t);
		status.WorkspaceBytes = (::llc::u3_t)model->Workspace.Storage.size() * sizeof(::llc::f2_t);
	}
	rtrn 0;
}

sttc ::llc::err_t ideQwenWorkerEventWrite(::llc::EVENT_AI type, ::llc::vcu0_t data) {
	::llc::au0_t frame = {};
	if_fail_fe(::ideQwenEventFrame(frame, type, data));
	rtrn ::llc::standardOutputWrite(frame);
}

sttc ::llc::err_t ideQwenWorkerStatusWrite(const SQwenIDEWork & work, const SQwenIDEModel * model) {
	SQwenIDEWorkerStatus status = {};
	if_fail_fe(::ideQwenWorkerStatusBuild(work, model, status));
	rtrn ::ideQwenWorkerEventWrite(::llc::EVENT_AI_WorkStatus, {reinterpret_cast<const ::llc::u0_t*>(&status), (::llc::u2_t)sizeof(status)});
}

sttc ::llc::err_t ideQwenWorkerReadExact(::llc::vu0_t output, bool allowEnd, bool & endOfInput) {
	endOfInput = false;
	for(::llc::u2_t offset = 0; offset < output.size(); ) {
		::llc::u2_t bytesRead = 0;
		if_fail_fe(::llc::standardInputRead({output.begin() + offset, (::llc::u2_t)(output.size() - offset)}, bytesRead));
		if(0 == bytesRead) {
			if(allowEnd && 0 == offset) { endOfInput = true; return 0; }
			return -1;
		}
		offset += bytesRead;
	}
	rtrn 0;
}

sttc ::llc::err_t ideQwenWorkerEventRead(::llc::SEventSystem & output) {
	bool endOfInput = false;
	::llc::u2_t frameSize = 0;
	if_fail_fe(::ideQwenWorkerReadExact({reinterpret_cast<::llc::u0_t*>(&frameSize), (::llc::u2_t)sizeof(frameSize)}, true, endOfInput));
	if(endOfInput)
		return 1;
	if_true_fe(0 == frameSize || frameSize > 8192);
	::llc::au0_t serialized = {};
	if_fail_fe(serialized.resize(frameSize));
	if_fail_fe(::ideQwenWorkerReadExact(serialized, false, endOfInput));
	::llc::vcu0_t input = serialized;
	if_fail_fe(output.Load(input));
	if_true_fe(input.size());
	rtrn 0;
}

sttc ::llc::err_t ideQwenWorkerRun(SApplication & app) {
	if_fail_fe(::llc::standardStreamsBinary());
	::llc::pobj<SQwenIDEModel> session = {};
	const FQwenIDEProgress progress = [](const SQwenIDEWork & work, const SQwenIDEModel * model) -> ::llc::err_t { return ::ideQwenWorkerStatusWrite(work, model); };
	while(true) {
		::llc::SEventSystem parentEvent = {};
		cnst ::llc::err_t readResult = ::ideQwenWorkerEventRead(parentEvent);
		if(1 == readResult)
			return 0;
		if_fail_fe(readResult);
		if(parentEvent.Type != ::llc::SYSTEM_EVENT_AI)
			continue;
		::llc::SEventAI request = {};
		if_fail_fe(parentEvent.ExtractChild(request));
		if(request.Type != ::llc::EVENT_AI_ModelLoad && request.Type != ::llc::EVENT_AI_ChatRequest)
			continue;
		::llc::vcst_t prompt = request.Data.as<const ::llc::sc_t>();
		if(request.Type == ::llc::EVENT_AI_ChatRequest && prompt == "/clear") {
			if(!session) {
				if_fail_fe(::ideQwenWorkerEventWrite(::llc::EVENT_AI_Error, ::llc::vcst_t{"Load a model before clearing the conversation."}.as<::llc::u0_c>()));
				continue;
			}
			if_fail_fe(session->State.Storage.enumerate([](::llc::u2_t, ::llc::apod<::llc::f2_t> & chunk) -> ::llc::err_t { return chunk.enumerate([](::llc::u2_t, ::llc::f2_t & value) -> ::llc::err_t { value = 0; return 0; }); }));
			session->State.Position = 0;
			SQwenIDEWork statusWork = {};
			statusWork.Stage = QWEN_WORK_STAGE_READY;
			if_fail_fe(::ideQwenWorkerStatusWrite(statusWork, session));
			if_fail_fe(::ideQwenWorkerEventWrite(::llc::EVENT_AI_ChatResponse, ::llc::vcst_t{"Conversation cleared."}.as<::llc::u0_c>()));
			continue;
		}
		SQwenIDEWork work = {};
		work.Loading = request.Type == ::llc::EVENT_AI_ModelLoad;
		work.Session = {};
		if(!work.Loading)
			work.Session = session;
		work.Stage = work.Loading || !session ? QWEN_WORK_STAGE_INDEX : QWEN_WORK_STAGE_TOKENIZE;
		::llc::vcst_t modelPath = work.Loading ? prompt : !session ? ::llc::vcst_t{app.QwenDefaultModelPath} : ::llc::vcst_t{};
		::llc::err_t result = -1;
		try {
			result = ::ideQwenSessionRun(work, modelPath, work.Loading ? ::llc::vcst_t{} : prompt, progress);
		}
		catch(...) {
			result = -1;
		}
		work.FailureCode = result;
		if(::llc::failed(result)) {
			if(0 == work.Result.size()) {
				if_fail_fe(work.Result.append("Qwen model load or generation failed."));
			}
			else {
				if_fail_fe(work.Result.append(" failed."));
			}
			if_fail_fe(::ideQwenWorkerStatusWrite(work, session));
			if_fail_fe(::ideQwenWorkerEventWrite(::llc::EVENT_AI_Error, work.Result.as<::llc::u0_c>()));
			continue;
		}
		session = work.Session;
		const ::llc::EVENT_AI responseType = work.Loading ? ::llc::EVENT_AI_ModelStatus : ::llc::EVENT_AI_ChatResponse;
		if_fail_fe(::ideQwenWorkerEventWrite(responseType, work.Result.as<::llc::u0_c>()));
	}
}

sttc ::llc::err_t ideQwenBrokerStart(SApplication & app, SIDEConsole & console, ::llc::EVENT_AI type, ::llc::vcu0_t data) {
	::llc::string executable = {}, commandLine = {};
	if_fail_fe(::llc::pathAbsolute(app.Framework.RuntimeValues.EntryPointArgs.ProgramName, executable));
	if_fail_fe(::llc::append_strings(commandLine, "\"", executable, "\" --qwen-worker"));
	::llc::asc_t environment = {};
	if_fail_fe(::llc::environmentBlock(environment));
	::llc::au0_t frame = {};
	if_fail_fe(::ideQwenEventFrame(frame, type, data));
	::llc::au0_t request;
	if_fail_fe(request.append(environment.as<::llc::u0_c>()));
	if_fail_fe(request.append(frame));
	if_fail_fe(console.PendingConsole = ::llc::processBrokerCreate(console.ProcessBroker, request, executable, commandLine));
	::llc::err_t result;
	if_fail_ef(result = ::llc::processBrokerRun(console.ProcessBroker, console.PendingConsole), "Qwen worker process: %i.", console.PendingConsole);
	if(::llc::failed(result)) {
		if_fail_fe(::llc::processBrokerClose(console.ProcessBroker, console.PendingConsole));
		console.PendingConsole = -1;
		rtrn result;
	}
	rtrn 0;
}

sttc ::llc::err_t ideQwenBrokerSend(SApplication & app, SIDEConsole & console, ::llc::EVENT_AI type, ::llc::vcu0_t data) {
	if(console.PendingConsole < 0)
		return ::ideQwenBrokerStart(app, console, type, data);
	::llc::au0_t frame = {};
	if_fail_fe(::ideQwenEventFrame(frame, type, data));
	rtrn ::llc::processBrokerWrite(console.ProcessBroker, console.PendingConsole, frame);
}

sttc ::llc::err_t ideQwenWorkerOutputHandle(SApplication & app, SIDEConsole & console, cnst ::llc::SEventSystem & event) {
	if(event.Type != ::llc::SYSTEM_EVENT_AI)
		return 0;
	::llc::SEventAI aiEvent = {};
	if_fail_fe(event.ExtractChild(aiEvent));
	if(aiEvent.Type == ::llc::EVENT_AI_WorkStatus) {
		::llc::vcu0_t input = aiEvent.Data;
		if_fail_fe(::llc::loadPOD(input, app.Qwen[console.RemoteMode].WorkerStatus));
		if_true_fe(input.size());
		app.Qwen[console.RemoteMode].StatusReceived = true;
		app.Qwen[console.RemoteMode].RemoteBusy = app.Qwen[console.RemoteMode].WorkerStatus.Stage != QWEN_WORK_STAGE_READY;
		if(app.Qwen[console.RemoteMode].WorkerStatus.LayerCount && app.Qwen[console.RemoteMode].WorkerStatus.Stage == QWEN_WORK_STAGE_READY)
			app.Qwen[console.RemoteMode].ModelLoaded = true;
		if(app.Qwen[console.RemoteMode].Work) {
			app.Qwen[console.RemoteMode].Work->Stage = app.Qwen[console.RemoteMode].WorkerStatus.Stage;
			app.Qwen[console.RemoteMode].Work->BytesLoaded = app.Qwen[console.RemoteMode].WorkerStatus.BytesLoaded;
			app.Qwen[console.RemoteMode].Work->BytesTotal = app.Qwen[console.RemoteMode].WorkerStatus.BytesTotal;
			app.Qwen[console.RemoteMode].Work->TokenCount = app.Qwen[console.RemoteMode].WorkerStatus.TokenCount;
			app.Qwen[console.RemoteMode].Work->FailureCode = app.Qwen[console.RemoteMode].WorkerStatus.FailureCode;
		}
		if(app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Client >= 0) {
			cnst ::llc::u2_t iClient = (::llc::u2_t)app.Qwen[console.RemoteMode].Work->Client;
			if(iClient < app.Server.SocketServer.Clients.size() && app.Server.SocketServer.Clients[iClient] && app.Server.SocketServer.Clients[iClient]->State == ::llc::CONNECTION_STATE_IDLE)
				(void)::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_WorkStatus, {reinterpret_cast<const ::llc::u0_t*>(&app.Qwen[console.RemoteMode].WorkerStatus), (::llc::u2_t)sizeof(app.Qwen[console.RemoteMode].WorkerStatus)});
		}
		return 0;
	}
	if(aiEvent.Type != ::llc::EVENT_AI_ModelStatus && aiEvent.Type != ::llc::EVENT_AI_ChatResponse && aiEvent.Type != ::llc::EVENT_AI_Error)
		return 0;
	if(!app.Qwen[console.RemoteMode].Work)
		return ::consoleOutputAppend(console, aiEvent.Data);
	app.Qwen[console.RemoteMode].Work->Result.clear();
	if_fail_fe(app.Qwen[console.RemoteMode].Work->Result.append(aiEvent.Data.as<const ::llc::sc_t>()));
	if(aiEvent.Type == ::llc::EVENT_AI_Error) {
		app.Qwen[console.RemoteMode].Work->Status = -1;
		app.Qwen[console.RemoteMode].Failed = true;
		app.Qwen[console.RemoteMode].FailureCode = app.Qwen[console.RemoteMode].Work->FailureCode ? app.Qwen[console.RemoteMode].Work->FailureCode : -1;
		app.Qwen[console.RemoteMode].Work->FailureCode = app.Qwen[console.RemoteMode].FailureCode;
		app.Qwen[console.RemoteMode].FailureStage = app.Qwen[console.RemoteMode].Work->Stage;
	}
	else {
		app.Qwen[console.RemoteMode].Work->Status = 1;
		app.Qwen[console.RemoteMode].Failed = false;
		app.Qwen[console.RemoteMode].ModelLoaded = true;
	}
	rtrn 0;
}

sttc ::llc::err_t ideQwenWorkerOutputAppend(SApplication & app, SIDEConsole & console, ::llc::vcu0_t bytes) {
	if_fail_fe(app.Qwen[console.RemoteMode].WorkerOutput.append(bytes));
	::llc::u2_t consumed = 0;
	while(app.Qwen[console.RemoteMode].WorkerOutput.size() - consumed >= sizeof(::llc::u2_t)) {
		::llc::vcu0_t remaining = {app.Qwen[console.RemoteMode].WorkerOutput.begin() + consumed, (::llc::u2_t)(app.Qwen[console.RemoteMode].WorkerOutput.size() - consumed)};
		::llc::u2_t frameSize = 0;
		if_fail_fe(::llc::loadPOD(remaining, frameSize));
		if(0 == frameSize || remaining.size() < frameSize)
			break;
		::llc::vcu0_t frame = {remaining.begin(), frameSize};
		::llc::SEventSystem event = {};
		if_fail_fe(event.Load(frame));
		if_true_fe(frame.size());
		if_fail_fe(::ideQwenWorkerOutputHandle(app, console, event));
		consumed += (::llc::u2_t)(sizeof(::llc::u2_t) + frameSize);
	}
	if(consumed)
		app.Qwen[console.RemoteMode].WorkerOutput = ::llc::view<cnst ::llc::u0_t>{app.Qwen[console.RemoteMode].WorkerOutput.begin() + consumed, (::llc::u2_t)(app.Qwen[console.RemoteMode].WorkerOutput.size() - consumed)};
	rtrn 0;
}

sttc ::llc::err_t ideQwenBrokerUpdate(SApplication & app, SIDEConsole & console) {
	if(console.PendingConsole < 0)
		return 0;
	::llc::TProcessEventQueue events = {};
	if_fail_fe(::llc::processBrokerCollect(console.ProcessBroker, events));
	rtrn events.for_each([&app, &console](cnst auto & event) -> ::llc::err_t {
		::llc::vcu0_t data = event->Data;
		::llc::err_t handle = -1;
		if_fail_fe(::llc::loadPOD(data, handle));
		if(handle != console.PendingConsole)
			return 0;
		if(event->Type == ::llc::PROCESS_EVENT_Output)
			return ::ideQwenWorkerOutputAppend(app, console, data);
		if(event->Type == ::llc::PROCESS_EVENT_Error) {
			::llc::string diagnostic = "Qwen worker stderr: ";
			if_fail_fe(diagnostic.append(data.as<const ::llc::sc_t>()));
			return ::consoleWrite(console, diagnostic);
		}
		if(event->Type == ::llc::PROCESS_EVENT_Complete) {
			::llc::err_t workerResult = 0;
			if_fail_fe(::llc::loadPOD(data, workerResult));
			::llc::u2_t processId = 0, exitCode = 0;
			if_fail_fe(::llc::processBrokerInfo(console.ProcessBroker, handle, processId, exitCode));
			if_fail_fe(::llc::processBrokerClose(console.ProcessBroker, handle));
			console.PendingConsole = -1;
			app.Qwen[console.RemoteMode].ModelLoaded = false;
			if(app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Status == 0) {
				app.Qwen[console.RemoteMode].Work->FailureCode = ::llc::failed(workerResult) ? workerResult : (::llc::err_t)exitCode;
				app.Qwen[console.RemoteMode].Work->Result = "Qwen worker process exited before completing the request.";
				app.Qwen[console.RemoteMode].Work->Status = -1;
				app.Qwen[console.RemoteMode].Failed = true;
				app.Qwen[console.RemoteMode].FailureCode = app.Qwen[console.RemoteMode].Work->FailureCode;
				app.Qwen[console.RemoteMode].FailureStage = app.Qwen[console.RemoteMode].Work->Stage;
			}
		}
		return 0;
	});
}

sttc ::llc::err_t ideQwenWorkStart(SApplication & app, SIDEConsole & console, ::llc::vcst_t modelPath, ::llc::vcst_t userText, bool loading) {
	if(app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Status == 0)
		return ::consoleWrite(console, "Qwen is still working on the previous request.");
	::llc::pobj<SQwenIDEWork> work = {};
	if_null_fe(work.create());
	work->Loading = loading;
	work->Stage = loading ? QWEN_WORK_STAGE_INDEX : QWEN_WORK_STAGE_TOKENIZE;
	cnst ::llc::s3_t modelSize = loading ? ::llc::fileSize(modelPath) : 0;
	work->BytesTotal = modelSize > 0 ? (::llc::u3_t)modelSize : 0;
	app.Qwen[console.RemoteMode].Failed = false;
	app.Qwen[console.RemoteMode].Work = work;
	if(loading) {
		if_fail_fe(::consoleWrite(console, "Loading Qwen model from "));
		if_fail_fe(::consoleWrite(console, modelPath));
	}
	else {
		::llc::string prompt = {};
		if_fail_fe(::llc::append_strings(prompt, "> ", userText));
		if_fail_fe(::consoleWrite(console, prompt));
		if_fail_fe(::consoleWrite(console, "Generating..."));
	}
	const ::llc::EVENT_AI type = loading ? ::llc::EVENT_AI_ModelLoad : ::llc::EVENT_AI_ChatRequest;
	const ::llc::vcu0_t data = loading ? modelPath.as<::llc::u0_c>() : userText.as<::llc::u0_c>();
	const ::llc::err_t sendResult = ::ideQwenBrokerSend(app, console, type, data);
	if(::llc::failed(sendResult)) {
		work->FailureCode = sendResult;
		work->Status = -1;
		app.Qwen[console.RemoteMode].Failed = true;
		app.Qwen[console.RemoteMode].FailureCode = sendResult;
		app.Qwen[console.RemoteMode].FailureStage = work->Stage;
		if_fail_fe(::llc::append_strings(work->Result, "Could not start or send to the Qwen worker (error ", ::llc::str(sendResult), ")."));
		return ::consoleWrite(console, work->Result);
	}
	return 0;
}

sttc ::llc::err_t ideQwenWorkUpdate(SApplication & app, SIDEConsole & console) {
	if_fail_fe(::ideQwenBrokerUpdate(app, console));
	if(!app.Qwen[console.RemoteMode].Work)
		return 0;
	cnst ::llc::s2_t status = app.Qwen[console.RemoteMode].Work->Status;
	if(0 == status)
		return 0;
	app.Qwen[console.RemoteMode].Failed = status < 0;
	app.Qwen[console.RemoteMode].FailureCode = app.Qwen[console.RemoteMode].Work->FailureCode;
	app.Qwen[console.RemoteMode].FailureStage = app.Qwen[console.RemoteMode].Work->Stage;
	::llc::pobj<SQwenIDEWork> work = app.Qwen[console.RemoteMode].Work;
	if(work->Result.size())
		if_fail_fe(::consoleWrite(console, work->Result));
	if(work->Client >= 0) {
			::llc::string response = work->Result;
			::llc::EVENT_AI responseType = status < 0 ? ::llc::EVENT_AI_Error : work->Response;
			if(status < 0)
				if_fail_fe(::llc::append_strings(response, " (error ", ::llc::str(work->FailureCode), ", stage ", ::llc::str(work->Stage), ")"));
			cnst ::llc::u2_t iClient = (::llc::u2_t)work->Client;
			if(iClient < app.Server.SocketServer.Clients.size() && app.Server.SocketServer.Clients[iClient] && app.Server.SocketServer.Clients[iClient]->State == ::llc::CONNECTION_STATE_IDLE)
				if_fail_fe(::ideAIEventSend(app.Server.SocketServer, iClient, responseType, response.as<::llc::u0_c>()));
		work->Client = -1;
	}
	app.Qwen[console.RemoteMode].Work = {};
	return 0;
}

sttc ::llc::err_t ideQwenStatusUpdate(SApplication & app) {
	cnst double elapsed = app.Framework.FrameInfo.Seconds.Total;
	if(elapsed - app.QwenStatusUpdateSeconds < 0.25)
		return 0;
	app.QwenStatusUpdateSeconds = elapsed;
	SQwenIDEWork appMemoryWork = {};
	SQwenIDEWorkerStatus appMemoryStatus = {};
	if_fail_fe(::ideQwenWorkerStatusBuild(appMemoryWork, nullptr, appMemoryStatus));
	if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_DISCONNECTED) {
		app.Qwen[1].RequestPending = false;
		app.Qwen[1].StatusPending = false;
		app.Qwen[1].RequestSeconds = -1;
		app.Qwen[1].TransportHandle = -1;
		app.Qwen[1].RequestError.clear();
		app.Qwen[1].RemoteBusy = false;
		app.Qwen[1].StatusUpdateSeconds = -1;
		app.Qwen[1].StatusText.clear();
		app.Qwen[1].WorkerStatus = {};
		app.Qwen[1].StatusReceived = false;
		app.Qwen[1].WorkerStatusReceived = false;
		app.Qwen[1].ModelLoaded = false;
		app.Qwen[1].Failed = false;
	}
	cnst ::llc::err_t remoteConsoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->Active && console->RemoteMode && console->QwenMode; });
	const bool remoteConnected = app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE;
	if(remoteConnected && !app.Qwen[1].RequestPending && !app.Qwen[1].StatusPending && !app.Qwen[1].RequestError.size() && (app.Qwen[1].StatusUpdateSeconds < 0 || elapsed - app.Qwen[1].StatusUpdateSeconds >= 1.0)) {
		SIDEConsole * remoteConsole = remoteConsoleIndex >= 0 ? &*app.Consoles[remoteConsoleIndex] : nullptr;
		::llc::vcu0_t empty = {};
		app.Qwen[1].StatusUpdateSeconds = elapsed;
		if_fail_fe(::ideClientAIEventSend(app, remoteConsole, ::llc::EVENT_AI_ModelStatus, empty));
	}
	if(remoteConsoleIndex >= 0 && remoteConnected && !app.Qwen[1].RequestPending && !app.Qwen[1].StatusPending && !app.Qwen[1].RequestError.size()) {
		SIDEConsole & remoteConsole = *app.Consoles[remoteConsoleIndex];
		if(app.Qwen[1].StatusReceived && !app.Qwen[1].ModelLoaded && !app.Qwen[1].RemoteBusy && !app.Qwen[1].Failed) {
			::llc::vcu0_t empty = {};
			if_fail_fe(::ideClientAIEventSend(app, &remoteConsole, ::llc::EVENT_AI_ModelLoad, empty));
		}
	}
	if(remoteConnected && (app.Qwen[1].RequestPending || app.Qwen[1].StatusPending) && app.Qwen[1].RequestSeconds >= 0) {
		const ::llc::err_t transportStatus = app.Qwen[1].TransportHandle < 0 ? -1 : ::llc::connectionSendStatus(app.Client.SocketClient.Connection, app.Qwen[1].TransportHandle);
		const bool hostReported = app.Qwen[1].StatusReceived;
		const double requestAge = elapsed - app.Qwen[1].RequestSeconds;
		const double responseTimeout = transportStatus == 1 && app.Qwen[1].RequestType != ::llc::EVENT_AI_ModelStatus ? 20.0 : 5.0;
		if(!hostReported && requestAge >= responseTimeout) {
			::llc::vcst_t requestName = "AI status";
			switch(app.Qwen[1].RequestType) {
			case ::llc::EVENT_AI_ModelLoad: requestName = "model load"; break;
			case ::llc::EVENT_AI_ChatRequest: requestName = "chat request"; break;
			default: break;
			}
			::llc::string error = {};
		if(transportStatus == 0) {
		if_fail_fe(::llc::append_strings(error, "No transport ACK for Qwen ", requestName, " after ", ::llc::str((::llc::u2_t)requestAge), "s; UDP session is connected."));
		}
		else if(transportStatus == 1) {
			if_fail_fe(::llc::append_strings(error, "Transport ACK received, but no Qwen ", requestName, " response or progress after ", ::llc::str((::llc::u2_t)requestAge), "s."));
		}
		else {
			if_fail_fe(::llc::append_strings(error, "No transport status for Qwen ", requestName, " after ", ::llc::str((::llc::u2_t)requestAge), "s."));
		}
			app.Qwen[1].RequestError = error;
			app.Qwen[1].RequestPending = false;
			app.Qwen[1].StatusPending = false;
			app.Qwen[1].RequestSeconds = -1;
			app.Qwen[1].StatusUpdateSeconds = elapsed;
			app.Qwen[1].RemoteBusy = false;
			if(remoteConsoleIndex >= 0) {
				SIDEConsole & remoteConsole = *app.Consoles[remoteConsoleIndex];
				if_fail_fe(::consoleWrite(remoteConsole, error));
			}
		}
	}
	if_fail_fe(app.Consoles.for_each([&app, elapsed, &appMemoryStatus](::llc::pobj<SIDEConsole> & instance) -> ::llc::err_t {
		SIDEConsole & console = *instance;
		if(!console.QwenMode)
			return 0;
		SQwenIDEState & ai = app.Qwen[console.RemoteMode];
		::llc::string & status = console.QwenStatusText, & metrics = console.QwenMetricsText, & memory = console.QwenMemoryText, & systemMemoryText = console.QwenSystemMemoryText;
		status.clear();
		metrics.clear();
		memory.clear();
		systemMemoryText.clear();
		::llc::vcst_t stageName = "idle";
		::llc::u1_t stage = ai.Failed ? ai.FailureStage : ai.Work ? ai.Work->Stage : console.RemoteMode && ai.RemoteBusy ? ai.WorkerStatus.Stage : ai.ModelLoaded ? QWEN_WORK_STAGE_READY : 0;
		switch(stage) {
		case QWEN_WORK_STAGE_INDEX: stageName = "reading GGUF index"; break;
		case QWEN_WORK_STAGE_WEIGHTS: stageName = "loading packed weights"; break;
		case QWEN_WORK_STAGE_CONFIG: stageName = "reading model config"; break;
		case QWEN_WORK_STAGE_TOKENIZER: stageName = "loading tokenizer"; break;
		case QWEN_WORK_STAGE_STATE: stageName = "allocating inference state"; break;
		case QWEN_WORK_STAGE_WORKSPACE: stageName = "allocating inference workspace"; break;
		case QWEN_WORK_STAGE_TOKENIZE: stageName = "tokenizing prompt"; break;
		case QWEN_WORK_STAGE_GENERATE: stageName = "generating"; break;
		case QWEN_WORK_STAGE_DECODE: stageName = "decoding response"; break;
		case QWEN_WORK_STAGE_READY: stageName = "ready"; break;
		default: break;
		}
		if(console.RemoteMode && app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_DISCONNECTED)
			stageName = "disconnected";
		else if(console.RemoteMode && (ai.RequestPending || ai.StatusPending) && !ai.StatusReceived)
			stageName = "waiting for host response";
		else if(console.RemoteMode && !ai.StatusReceived)
			stageName = ai.StatusPending ? ::llc::vcst_t{"checking host status"} : ::llc::vcst_t{"waiting for host status"};
		else if(console.RemoteMode && ai.RemoteBusy && 0 == stage)
			stageName = "waiting for worker progress";
		if_fail_fe(::llc::append_strings(status, console.RemoteMode ? ::llc::vcst_t{"REMOTE QWEN: "} : ::llc::vcst_t{"LOCAL QWEN: "}));
		if(ai.Failed) {
			if(console.RemoteMode && ai.RequestError.size()) {
				if_fail_fe(::llc::append_strings(status, "FAILED: worker error details below"));
			}
			else {
				if_fail_fe(::llc::append_strings(status, "FAILED at ", stageName, " (", ::llc::str(ai.FailureCode), ")"));
			}
		}
		else if(console.RemoteMode && ai.RequestError.size()) {
			if_fail_fe(::llc::append_strings(status, "host event error; details below"));
		}
		else if(stage == QWEN_WORK_STAGE_WEIGHTS && (ai.Work || console.RemoteMode)) {
			cnst ::llc::u3_t loaded = console.RemoteMode ? ai.WorkerStatus.BytesLoaded : ai.Work->BytesLoaded;
			cnst ::llc::u3_t total = console.RemoteMode ? ai.WorkerStatus.BytesTotal : ai.Work->BytesTotal;
			if_fail_fe(::llc::append_strings(status, stageName, " ", ::llc::str(loaded / (1024 * 1024)), "/", ::llc::str(total / (1024 * 1024)), " MiB"));
		}
		else if(stage == QWEN_WORK_STAGE_GENERATE && (ai.Work || console.RemoteMode)) {
			cnst ::llc::u3_t tokenCount = console.RemoteMode ? ai.WorkerStatus.TokenCount : ai.Work->TokenCount;
			if_fail_fe(::llc::append_strings(status, stageName, " | prompt ", ::llc::str(tokenCount), " tokens"));
		}
		else {
			if_fail_fe(::llc::append_strings(status, stageName));
		}
		if(ai.ModelLoaded && ai.WorkerStatus.LayerCount) {
			const SQwenIDEWorkerStatus & model = ai.WorkerStatus;
			if_fail_fe(::llc::append_strings(metrics, "MODEL: ", ::llc::str(model.LayerCount), "L ", ::llc::str(model.EmbeddingSize), "D FFN ", ::llc::str(model.FeedForwardSize), " ctx ", ::llc::str(model.CacheCapacity), "/", ::llc::str(model.ContextSize), " ", ::llc::str(model.TensorCount), " tensors | pos ", ::llc::str(model.Position)));
			if_fail_fe(::llc::append_strings(memory, "ALLOC: weights ", ::llc::str(model.ModelBytes / (1024 * 1024)), " MiB | state ", ::llc::str(model.StateBytes / (1024 * 1024)), " MiB | workspace ", ::llc::str(model.WorkspaceBytes / (1024 * 1024)), " MiB"));
		}
		else {
			if_fail_fe(::llc::append_strings(metrics, "MODEL: not loaded"));
			if_fail_fe(::llc::append_strings(memory, "ALLOC: waiting for model"));
		}
		if(console.RemoteMode) {
			const bool connected = app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE;
			if_fail_fe(::llc::append_strings(systemMemoryText, app.Client.RemoteIp, ":", app.Client.RemotePort, " UDP ", connected ? ::llc::vcst_t{"UP"} : ::llc::vcst_t{"DOWN"}));
			if(ai.WorkerStatus.SystemTotalBytes) {
				if_fail_fe(::llc::append_strings(systemMemoryText, " | RAM total/free ", ::llc::str(ai.WorkerStatus.SystemTotalBytes / (1024 * 1024)), "/", ::llc::str(ai.WorkerStatus.SystemAvailableBytes / (1024 * 1024)), " MiB"));
				if(ai.WorkerStatus.ProcessPeakResidentBytes)
					if_fail_fe(::llc::append_strings(systemMemoryText, " | PEAK RSS ", ::llc::str(ai.WorkerStatus.ProcessPeakResidentBytes / (1024 * 1024)), " MiB"));
			}
			else
				if_fail_fe(::llc::append_strings(systemMemoryText, " | worker memory not reported yet"));
		}
		else {
			const SQwenIDEWorkerStatus & memoryStatus = ai.WorkerStatus.Stage ? ai.WorkerStatus : appMemoryStatus;
			if_fail_fe(::llc::append_strings(systemMemoryText, ai.WorkerStatus.Stage ? "QWEN PEAK RSS " : "IDE PEAK RSS ", ::llc::str(memoryStatus.ProcessPeakResidentBytes / (1024 * 1024)), " MiB | RAM ", ::llc::str(memoryStatus.SystemTotalBytes / (1024 * 1024)), "/", ::llc::str(memoryStatus.SystemAvailableBytes / (1024 * 1024)), " MiB free"));
		}
		if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, console.QwenStatus, status));
		if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, console.QwenMetrics, metrics));
		if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, console.QwenMemory, memory));
		if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, console.QwenSystemMemory, systemMemoryText));
		::llc::string & transportText = console.QwenTransportText;
		transportText.clear();
		if(console.RemoteMode) {
			if(ai.RequestPending || ai.StatusPending) {
				const ::llc::err_t transportStatus = ai.TransportHandle < 0 ? -1 : ::llc::connectionSendStatus(app.Client.SocketClient.Connection, ai.TransportHandle);
				const ::llc::vcst_t requestName = ai.RequestType == ::llc::EVENT_AI_ModelLoad ? ::llc::vcst_t{"MODEL LOAD"} : ai.RequestType == ::llc::EVENT_AI_ChatRequest ? ::llc::vcst_t{"CHAT"} : ::llc::vcst_t{"STATUS"};
				const ::llc::vcst_t ackName = transportStatus == 1 ? ::llc::vcst_t{"received"} : transportStatus == 0 ? ::llc::vcst_t{"waiting"} : ::llc::vcst_t{"unknown"};
				if_fail_fe(::llc::append_strings(transportText, "AI REQUEST: ", requestName, " | UDP ACK ", ackName, " | ", ::llc::str((::llc::u2_t)(elapsed - ai.RequestSeconds)), "s | Qwen event ", ai.StatusReceived ? ::llc::vcst_t{"received"} : ::llc::vcst_t{"not received"}));
			}
		else if(ai.RequestError.size()) {
				if_fail_fe(::llc::append_strings(transportText, "AI REQUEST: ", ai.RequestError));
		}
			else if(ai.TransportHandle >= 0) {
				const ::llc::err_t transportStatus = ::llc::connectionSendStatus(app.Client.SocketClient.Connection, ai.TransportHandle);
				if_fail_fe(::llc::append_strings(transportText, "AI LINK: last UDP ACK ", transportStatus == 1 ? ::llc::vcst_t{"received"} : transportStatus == 0 ? ::llc::vcst_t{"waiting"} : ::llc::vcst_t{"unknown"}, " | Qwen status ", ai.StatusReceived ? ::llc::vcst_t{"received"} : ::llc::vcst_t{"not received"}));
			}
		else {
				if_fail_fe(::llc::append_strings(transportText, "AI LINK: ", app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE ? ::llc::vcst_t{"connected; waiting for Qwen status"} : ::llc::vcst_t{"disconnected"}));
		}
		}
	else if(ai.Failed) {
			if_fail_fe(::llc::append_strings(transportText, "LOCAL WORKER FAILED (", ::llc::str(ai.FailureCode), ")"));
	}
	else if(ai.Work && ai.Work->Status == 0) {
			if_fail_fe(::llc::append_strings(transportText, "LOCAL WORKER: active | stage ", ::llc::str(ai.Work->Stage)));
	}
	else {
			if_fail_fe(::llc::append_strings(transportText, "LOCAL WORKER: ", ai.ModelLoaded ? ::llc::vcst_t{"model ready"} : ::llc::vcst_t{"not started"}));
	}
		return ::llc::controlTextSet(*app.Framework.GUI, console.QwenTransport, transportText);
	}));
	::llc::string & overview = app.QwenOverviewText;
	overview.clear();
	::llc::string & detail = app.QwenOverviewDetailText;
	detail.clear();
	cnst ::llc::err_t localConsoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode && !console->RemoteMode; });
	const SQwenIDEWorkerStatus & remoteWorker = app.Qwen[1].WorkerStatus;
	if(localConsoleIndex >= 0) {
		const SIDEConsole & console = *app.Consoles[localConsoleIndex];
		cnst ::llc::vcst_t localState = app.Qwen[console.RemoteMode].Failed ? ::llc::vcst_t{"failed"} : app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Status == 0 ? ::llc::vcst_t{"working"} : app.Qwen[console.RemoteMode].ModelLoaded ? ::llc::vcst_t{"ready"} : ::llc::vcst_t{"not loaded"};
		if_fail_fe(::llc::append_strings(overview, "LOCAL: ", localState));
		if(app.Qwen[console.RemoteMode].ModelLoaded && app.Qwen[console.RemoteMode].WorkerStatus.LayerCount)
			if_fail_fe(::llc::append_strings(detail, "LOCAL model alloc: weights/state/workspace ", ::llc::str(app.Qwen[console.RemoteMode].WorkerStatus.ModelBytes / (1024 * 1024)), "/", ::llc::str(app.Qwen[console.RemoteMode].WorkerStatus.StateBytes / (1024 * 1024)), "/", ::llc::str(app.Qwen[console.RemoteMode].WorkerStatus.WorkspaceBytes / (1024 * 1024)), " MiB"));
		if(app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Stage == QWEN_WORK_STAGE_WEIGHTS)
			if_fail_fe(::llc::append_strings(detail, "LOCAL loading: ", ::llc::str(app.Qwen[console.RemoteMode].Work->BytesLoaded / (1024 * 1024)), "/", ::llc::str(app.Qwen[console.RemoteMode].Work->BytesTotal / (1024 * 1024)), " MiB"));
	}
	else
		if_fail_fe(::llc::append_strings(overview, "LOCAL: not loaded"));
	if(0 == detail.size())
		if_fail_fe(::llc::append_strings(detail, "LOCAL worker: not started"));
	if_fail_fe(::llc::append_strings(detail, " | "));
	if_fail_fe(::llc::append_strings(overview, " | REMOTE: ", app.Client.RemoteIp, ":", app.Client.RemotePort, " UDP ", remoteConnected ? ::llc::vcst_t{"connected"} : ::llc::vcst_t{"disconnected"}));
	if(!remoteConnected) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: disconnected"));
	}
	else if(app.Qwen[1].Failed) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: failed"));
	}
	else if(app.Qwen[1].RequestError.size()) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: event failed"));
	}
	else if(app.Qwen[1].StatusPending) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: checking host"));
	}
	else if(app.Qwen[1].RequestPending && !app.Qwen[1].StatusReceived) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: waiting for reply"));
	}
	else if(app.Qwen[1].RequestPending || app.Qwen[1].RemoteBusy) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: working"));
	}
	else if(app.Qwen[1].ModelLoaded) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: ready"));
	}
	else if(app.Qwen[1].StatusReceived) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: ", app.Qwen[1].StatusText.size() ? ::llc::vcst_t{app.Qwen[1].StatusText} : ::llc::vcst_t{"status received"}));
	}
	else if(app.Qwen[1].RequestError.size()) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: no response"));
	}
	else if(app.Qwen[1].RequestPending || app.Qwen[1].StatusPending) {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: waiting for host"));
	}
	else {
		if_fail_fe(::llc::append_strings(overview, " | QWEN: status unknown"));
	}
	if(app.ConfigWarning.size())
		if_fail_fe(::llc::append_strings(overview, " | CONFIG: JSON fallback active"));
	if(app.Qwen[1].RequestPending || app.Qwen[1].StatusPending) {
		const ::llc::vcst_t requestName = app.Qwen[1].RequestType == ::llc::EVENT_AI_ModelLoad ? ::llc::vcst_t{"model load"} : app.Qwen[1].RequestType == ::llc::EVENT_AI_ChatRequest ? ::llc::vcst_t{"chat"} : ::llc::vcst_t{"status"};
		const ::llc::err_t transportStatus = app.Qwen[1].TransportHandle < 0 ? -1 : ::llc::connectionSendStatus(app.Client.SocketClient.Connection, app.Qwen[1].TransportHandle);
		if_fail_fe(::llc::append_strings(detail, "QWEN ", requestName, " event: UDP ACK ", transportStatus == 1 ? ::llc::vcst_t{"received"} : transportStatus == 0 ? ::llc::vcst_t{"waiting"} : ::llc::vcst_t{"unknown"}, " | host event: ", app.Qwen[1].StatusReceived ? ::llc::vcst_t{"received"} : ::llc::vcst_t{"not received"}));
	}
	else if(app.Qwen[1].RequestError.size()) {
		if_fail_fe(::llc::append_strings(detail, "QWEN AI EVENT ERROR: ", app.Qwen[1].RequestError));
	}
	else if(app.Qwen[1].StatusReceived) {
		if_fail_fe(::llc::append_strings(detail, "HOST QWEN: ", app.Qwen[1].StatusText.size() ? ::llc::vcst_t{app.Qwen[1].StatusText} : ::llc::vcst_t{"status received"}));
	}
	else {
		if_fail_fe(::llc::append_strings(detail, "HOST QWEN status: no event received yet"));
	}
	if(app.Qwen[1].WorkerStatusReceived && (remoteWorker.LayerCount || remoteWorker.ModelBytes || remoteWorker.StateBytes || remoteWorker.WorkspaceBytes))
		if_fail_fe(::llc::append_strings(detail, " | host model alloc W/S/WS ", ::llc::str(remoteWorker.ModelBytes / (1024 * 1024)), "/", ::llc::str(remoteWorker.StateBytes / (1024 * 1024)), "/", ::llc::str(remoteWorker.WorkspaceBytes / (1024 * 1024)), " MiB"));
	if(app.Qwen[1].WorkerStatusReceived && remoteWorker.SystemTotalBytes) {
		if_fail_fe(::llc::append_strings(detail, " | host RAM total/free ", ::llc::str(remoteWorker.SystemTotalBytes / (1024 * 1024)), "/", ::llc::str(remoteWorker.SystemAvailableBytes / (1024 * 1024)), " MiB"));
		if(remoteWorker.ProcessPeakResidentBytes)
			if_fail_fe(::llc::append_strings(detail, " | host Qwen RSS ", ::llc::str(remoteWorker.ProcessPeakResidentBytes / (1024 * 1024)), " MiB"));
	}
	if(app.ConfigWarning.size())
		if_fail_fe(::llc::append_strings(detail, " | CONFIG: ", app.ConfigWarning));
	if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, app.Sample.Help, overview));
	rtrn ::llc::controlTextSet(*app.Framework.GUI, app.QwenOverviewDetail, detail);
}

sttc ::llc::err_t ideQwenChatInput(SApplication & app, SIDEConsole & console, ::llc::vcst_t command) {
	cnst bool remote = console.RemoteMode;
	if(!remote && app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Status == 0)
		return ::consoleWrite(console, "Qwen is still working on the previous request.");
	::llc::vcst_t commandPrefix = {};
	if(command.size() > 7 && 0 <= command.slice(commandPrefix, 0, 7) && commandPrefix == "/model ") {
		cnst ::llc::vcst_t path = {command.begin() + 7, (cnst ::llc::u2_t)(command.size() - 7)};
		if(0 == path.size())
			return ::consoleWrite(console, "Usage: /model PATH_TO_GGUF");
		if(remote) {
			app.Qwen[1].ModelPath.clear();
			if_fail_fe(app.Qwen[1].ModelPath.append(path.begin(), path.size()));
			return ::ideClientAIEventSend(app, &console, ::llc::EVENT_AI_ModelLoad, path.as<::llc::u0_c>());
		}
		app.Qwen[console.RemoteMode].ModelPath.clear();
		if_fail_fe(app.Qwen[console.RemoteMode].ModelPath.append(path.begin(), path.size()));
		return ::ideQwenWorkStart(app, console, app.Qwen[console.RemoteMode].ModelPath, {}, true);
	}
	if(command == "/clear") {
		if(remote) {
			if_fail_fe(::ideClientAIEventSend(app, &console, ::llc::EVENT_AI_ChatRequest, command.as<::llc::u0_c>()));
			if_fail_fe(console.ConsoleLines.clear());
			return ::consoleWrite(console, "Clearing remote conversation...");
		}
		if(app.Qwen[console.RemoteMode].ModelLoaded)
			return ::ideQwenWorkStart(app, console, {}, command, false);
		if_fail_fe(console.ConsoleLines.clear());
		return ::consoleWrite(console, "Conversation cleared.");
	}
	if(remote)
		return ::ideClientAIEventSend(app, &console, ::llc::EVENT_AI_ChatRequest, command.as<::llc::u0_c>());
	if(!app.Qwen[console.RemoteMode].ModelLoaded)
		return ::consoleWrite(console, "Load a local GGUF first with /model PATH_TO_GGUF.");
	return ::ideQwenWorkStart(app, console, {}, command, false);
}

sttc ::llc::err_t ideConsoleCreate(SApplication & app, bool remoteMode, bool qwenMode = false) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(remoteMode || qwenMode) {
		cnst ::llc::err_t existing = app.Consoles.find([remoteMode, qwenMode](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->RemoteMode == remoteMode && console->QwenMode == qwenMode && (qwenMode || console->Active); });
		if(existing >= 0) {
			SIDEConsole & console = *app.Consoles[existing];
			console.Active = true;
			app.InputConsole = &console;
			if_fail_fe(::llc::controlSetParent(gui, app.Sample.Input.IdRoot, console.Viewport.IdControl));
			gui.Controls.Placement[app.Sample.Input.IdRoot].Area = {{6, 6}, {620, 22}};
			gui.Controls.Placement[app.Sample.Input.IdRoot].Align = ::llc::ALIGN_BOTTOM_LEFT;
			gui.Controls.Constraints[app.Sample.Input.IdRoot].AttachSizeToControl.x = console.Target;
			gui.Controls.Constraints[app.Sample.Input.IdText].AttachSizeToControl.x = app.Sample.Input.IdRoot;
			app.Sample.Input.MaxLength = 4096;
			gui.Controls.SetHidden(app.Sample.Input.IdText, false);
			gui.Controls.SetHidden(app.Sample.Input.VirtualKeyboard.IdRoot, true);
			gui.Controls.SetHidden(console.Viewport.IdControl, false);
			if_fail_fe(::llc::controlToFront(gui, console.Viewport.IdControl));
			if_fail_fe(app.Sample.Input.Edit(gui, true));
			if_fail_fe(::llc::controlToFront(gui, app.Sample.Input.IdRoot));
			rtrn ::llc::controlMetricsInvalidate(gui, console.Viewport.IdControl);
		}
	}
	::llc::err_t slot = app.Consoles.find([remoteMode, qwenMode](cnst ::llc::pobj<SIDEConsole> & console) { rtrn !console->Active && console->PendingConsole < 0 && console->RemoteMode == remoteMode && console->QwenMode == qwenMode; });
	if(slot < 0) {
		::llc::pobj<SIDEConsole> created = {};
		if_null_fe(created.create(gui));
		if_fail_fe(slot = app.Consoles.push_back(created));
		SIDEConsole & console = *created;
		cnst ::llc::u2_t first = gui.Controls.Draw.size();
		if_fail_fe(::llc::guiCreateViewport(gui, console.Viewport, app.Sample.Desktop));
		console.Target = console.Viewport.IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
		console.BottomInset = 30;
		gui.Controls.Placement[console.Viewport.IdControl].Area = {{(::llc::s1_t)(60 + slot % 8 * 24), (::llc::s1_t)(100 + slot % 8 * 24)}, {640, 360}};
		gui.Controls.Placement[console.Target].Area.Size = {628, 326};
		console.Viewport.UnfoldedSize = {640, 360};
		console.RemoteMode = remoteMode;
		console.QwenMode = qwenMode;
		if(qwenMode) {
			console.Title = remoteMode ? ::llc::vcst_t{"Remote Qwen Chat"} : ::llc::vcst_t{"Local Qwen Chat"};
			if_fail_fe(console.QwenStatusText.reserve(128));
			if_fail_fe(console.QwenMetricsText.reserve(160));
			if_fail_fe(console.QwenMemoryText.reserve(192));
			if_fail_fe(console.QwenSystemMemoryText.reserve(160));
			if_fail_fe(console.QwenTransportText.reserve(256));
			cnst ::llc::s1_t statusRowHeight = 20;
			cnst ::llc::s1_t titleHeight = (cnst ::llc::s1_t)(gui.Fonts[gui.SelectedFont]->CharSize.y + 4);
			console.Viewport.UnfoldedSize.y += statusRowHeight * 5;
			gui.Controls.Placement[console.Viewport.IdControl].Area.Size.y += statusRowHeight * 5;
		gui.Controls.Placement[console.Target].Area.Offset.y = titleHeight + statusRowHeight * 5;
			console.QwenStatus = ::llc::controlCreateChild(gui, console.Viewport.IdControl);
			console.QwenMetrics = ::llc::controlCreateChild(gui, console.Viewport.IdControl);
			console.QwenMemory = ::llc::controlCreateChild(gui, console.Viewport.IdControl);
			console.QwenSystemMemory = ::llc::controlCreateChild(gui, console.Viewport.IdControl);
			console.QwenTransport = ::llc::controlCreateChild(gui, console.Viewport.IdControl);
			if_fail_fe(console.QwenStatus);
			if_fail_fe(console.QwenMetrics);
			if_fail_fe(console.QwenMemory);
			if_fail_fe(console.QwenSystemMemory);
			if_fail_fe(console.QwenTransport);
			gui.Controls.Placement[console.QwenStatus].Area = {{6, titleHeight}, {616, statusRowHeight}};
			gui.Controls.Placement[console.QwenMetrics].Area = {{6, (cnst ::llc::s1_t)(titleHeight + statusRowHeight)}, {616, statusRowHeight}};
			gui.Controls.Placement[console.QwenMemory].Area = {{6, (cnst ::llc::s1_t)(titleHeight + statusRowHeight * 2)}, {616, statusRowHeight}};
			gui.Controls.Placement[console.QwenSystemMemory].Area = {{6, (cnst ::llc::s1_t)(titleHeight + statusRowHeight * 3)}, {616, statusRowHeight}};
			gui.Controls.Placement[console.QwenTransport].Area = {{6, (cnst ::llc::s1_t)(titleHeight + statusRowHeight * 4)}, {616, statusRowHeight}};
			gui.Controls.Placement[console.QwenStatus].Align = gui.Controls.Placement[console.QwenMetrics].Align = gui.Controls.Placement[console.QwenMemory].Align = gui.Controls.Placement[console.QwenSystemMemory].Align = gui.Controls.Placement[console.QwenTransport].Align = ::llc::ALIGN_TOP_LEFT;
			gui.Controls.Text[console.QwenStatus].FontSelected = gui.Controls.Text[console.QwenMetrics].FontSelected = gui.Controls.Text[console.QwenMemory].FontSelected = gui.Controls.Text[console.QwenSystemMemory].FontSelected = gui.Controls.Text[console.QwenTransport].FontSelected = 7;
			::sampleGUIControlThemeApply(gui, console.QwenStatus, 0);
			::sampleGUIControlThemeApply(gui, console.QwenMetrics, 0);
			::sampleGUIControlThemeApply(gui, console.QwenMemory, 0);
			::sampleGUIControlThemeApply(gui, console.QwenSystemMemory, 0);
			::sampleGUIControlThemeApply(gui, console.QwenTransport, 0);
			gui.Controls.States[console.QwenStatus].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
			gui.Controls.States[console.QwenMetrics].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
			gui.Controls.States[console.QwenMemory].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
			gui.Controls.States[console.QwenSystemMemory].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
			gui.Controls.States[console.QwenTransport].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
			if_fail_fe(::llc::controlTextSet(gui, console.QwenStatus, "QWEN: idle"));
			if_fail_fe(::llc::controlTextSet(gui, console.QwenMetrics, "MODEL: not loaded"));
			if_fail_fe(::llc::controlTextSet(gui, console.QwenMemory, "ALLOC: waiting for model"));
		if_fail_fe(::llc::controlTextSet(gui, console.QwenSystemMemory, "SYSTEM RAM: waiting for memory report"));
			if_fail_fe(::llc::controlTextSet(gui, console.QwenTransport, "AI LINK: waiting for host status"));
		}
		else if(remoteMode) {
			if_fail_fe(::llc::append_strings(console.Title, "Remote console ", ::llc::str(slot + 1)));
		}
		else {
			if_fail_fe(::llc::append_strings(console.Title, "Local console ", ::llc::str(slot + 1)));
		}
		if_fail_fe(::llc::controlTextSet(gui, console.Viewport.IdControl + ::llc::VIEWPORT_CONTROL_TITLE, console.Title));
		::llc::aobj<::llc::vcst_t> labels = {};
		if_fail_fe(labels.resize(app.Sample.DesktopRowCapacity));
		::llc::SControlPlacement row = {};
		row.Area.Size = {0, 21};
		row.Margin = {3, 1, 3, 1};
		if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, {labels.begin(), labels.size()}, console.Target, row, ::llc::ALIGN_CENTER_LEFT, console.ConsoleControls));
		console.Command = app.Sample.Input.IdText;
		if(!remoteMode && !qwenMode)
			if_fail_fe(::consoleBrokerSetup(console));
		if_fail_fe(gui.Controls.Draw.enumerate([&gui, first](::llc::u2_t i, ::llc::SControlDraw &) {
			if(i >= first) {
				::sampleGUIControlThemeApply(gui, (::llc::cid_t)i, 0);
				gui.Controls.Text[i].FontSelected = 7;
			}
			rtrn 0;
		}));
	}
	SIDEConsole & console = *app.Consoles[slot];
	if(!remoteMode && !qwenMode)
		if_fail_fe(::consoleBrokerStart(console));
	if_fail_fe(console.ConsoleLines.clear());
	if_fail_fe(app.Sample.Input.SetText(gui, {}));
	app.InputConsole = &console;
	if_fail_fe(::llc::controlSetParent(gui, app.Sample.Input.IdRoot, console.Viewport.IdControl));
	gui.Controls.Placement[app.Sample.Input.IdRoot].Area = {{6, 6}, {620, 22}};
	gui.Controls.Placement[app.Sample.Input.IdRoot].Align = ::llc::ALIGN_BOTTOM_LEFT;
	gui.Controls.Constraints[app.Sample.Input.IdRoot].AttachSizeToControl.x = console.Target;
	gui.Controls.Constraints[app.Sample.Input.IdText].AttachSizeToControl.x = app.Sample.Input.IdRoot;
	app.Sample.Input.MaxLength = 4096;
	gui.Controls.SetHidden(app.Sample.Input.IdText, false);
	gui.Controls.SetHidden(app.Sample.Input.VirtualKeyboard.IdRoot, true);
	console.Active = true;
	gui.Controls.SetHidden(console.Viewport.IdControl, false);
	if_fail_fe(::llc::controlToFront(gui, console.Viewport.IdControl));
	if_fail_fe(app.Sample.Input.Edit(gui, true));
	if_fail_fe(::llc::controlToFront(gui, app.Sample.Input.IdRoot));
	if_fail_fe(::consoleWrite(console, qwenMode ? ::llc::vcst_t{"Set a model with /model PATH_TO_GGUF, then type a message. /clear resets the chat."} : remoteMode ? ::llc::vcst_t{"Remote console ready. Type a command and press Enter."} : ::llc::vcst_t{"Local console ready. Type a command and press Enter."}));
	rtrn ::llc::controlMetricsInvalidate(gui, console.Viewport.IdControl);
}

sttc ::llc::err_t ideRemoteAIEventHandle(SApplication & app, ::llc::u2_t iClient, cnst ::llc::SEventAI & event) {
	if(event.Type == ::llc::EVENT_AI_ModelStatus) {
		::llc::string status = "not loaded";
		cnst ::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode && !console->RemoteMode; });
		if(consoleIndex >= 0) {
			cnst SIDEConsole & console = *app.Consoles[consoleIndex];
			status = app.Qwen[console.RemoteMode].ModelLoaded ? ::llc::vcst_t{"loaded"} : app.Qwen[console.RemoteMode].Work ? ::llc::vcst_t{"working"} : ::llc::vcst_t{"not loaded"};
		}
		if_fail_fe(::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_ModelStatus, status.as<::llc::u0_c>()));
		if(consoleIndex >= 0 && app.Qwen[0].StatusReceived)
			return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_WorkStatus, {reinterpret_cast<const ::llc::u0_t*>(&app.Qwen[0].WorkerStatus), (::llc::u2_t)sizeof(app.Qwen[0].WorkerStatus)});
		SQwenIDEWork appMemoryWork = {};
		SQwenIDEWorkerStatus appMemoryStatus = {};
		if_fail_fe(::ideQwenWorkerStatusBuild(appMemoryWork, nullptr, appMemoryStatus));
		appMemoryStatus.ProcessPeakResidentBytes = 0;
		return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_WorkStatus, {reinterpret_cast<const ::llc::u0_t*>(&appMemoryStatus), (::llc::u2_t)sizeof(appMemoryStatus)});
	}
	if(event.Type != ::llc::EVENT_AI_ModelLoad && event.Type != ::llc::EVENT_AI_ChatRequest)
		return 0;
	::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode && !console->RemoteMode; });
	if(consoleIndex < 0) {
		if_fail_fe(::ideConsoleCreate(app, false, true));
		consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode && !console->RemoteMode; });
	}
	if(consoleIndex < 0)
		return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_Error, ::llc::vcst_t{"Could not create the host Qwen session."}.as<::llc::u0_c>());
	SIDEConsole & console = *app.Consoles[consoleIndex];
	if(app.Qwen[console.RemoteMode].Work && app.Qwen[console.RemoteMode].Work->Status == 0)
		return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_Error, ::llc::vcst_t{"Qwen host is busy."}.as<::llc::u0_c>());
	if(event.Type == ::llc::EVENT_AI_ChatRequest && event.Data.as<const ::llc::sc_t>() == "/clear") {
		if(!app.Qwen[console.RemoteMode].ModelLoaded)
			return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_ChatResponse, ::llc::vcst_t{"Conversation cleared."}.as<::llc::u0_c>());
		if_fail_fe(::ideQwenWorkStart(app, console, {}, event.Data.as<const ::llc::sc_t>(), false));
		app.Qwen[console.RemoteMode].Work->Response = ::llc::EVENT_AI_ChatResponse;
		app.Qwen[console.RemoteMode].Work->Client = (::llc::s2_t)iClient;
		return 0;
	}
	::llc::vcst_t modelPath = event.Data.as<const ::llc::sc_t>();
	if(event.Type == ::llc::EVENT_AI_ModelLoad) {
		if(app.Qwen[console.RemoteMode].ModelLoaded && 0 == modelPath.size())
			return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_ModelStatus, ::llc::vcst_t{"Qwen model already loaded."}.as<::llc::u0_c>());
		if(0 == modelPath.size())
			modelPath = app.QwenDefaultModelPath;
		if(modelPath.size() > 1024)
			return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_Error, ::llc::vcst_t{"Model path exceeds 1024 bytes."}.as<::llc::u0_c>());
		app.Qwen[console.RemoteMode].ModelPath = modelPath;
		if_fail_fe(::ideQwenWorkStart(app, console, modelPath, {}, true));
		app.Qwen[console.RemoteMode].Work->Response = ::llc::EVENT_AI_ModelStatus;
	}
	else {
		if(0 == event.Data.size() || event.Data.size() > 4096)
			return ::ideAIEventSend(app.Server.SocketServer, iClient, ::llc::EVENT_AI_Error, ::llc::vcst_t{"Chat prompt must contain 1 to 4096 bytes."}.as<::llc::u0_c>());
		if(!app.Qwen[console.RemoteMode].ModelLoaded) {
			modelPath = app.QwenDefaultModelPath;
			app.Qwen[console.RemoteMode].ModelPath = modelPath;
		}
		if_fail_fe(::ideQwenWorkStart(app, console, {}, event.Data.as<const ::llc::sc_t>(), false));
		app.Qwen[console.RemoteMode].Work->Response = ::llc::EVENT_AI_ChatResponse;
	}
	app.Qwen[console.RemoteMode].Work->Client = (::llc::s2_t)iClient;
	rtrn 0;
}

sttc ::llc::err_t ideConsolesUpdate(SApplication & app, bool & editing) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsAction(app.NewConsole))
		if_fail_fe(::ideConsoleCreate(app, false));
	if(gui.Controls.IsAction(app.NewRemoteConsole))
		if_fail_fe(::ideConsoleCreate(app, true));
	cnst bool openLocalQwen = gui.Controls.IsAction(app.NewLocalQwenChat) || gui.Controls.IsAction(app.LoadLocalQwenModel);
	cnst bool openRemoteQwen = gui.Controls.IsAction(app.NewRemoteQwenChat) || gui.Controls.IsAction(app.LoadRemoteQwenModel);
	if(openLocalQwen) {
		if_fail_fe(::ideConsoleCreate(app, false, true));
		cnst ::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->Active && console->QwenMode && !console->RemoteMode; });
		if(consoleIndex < 0)
			return -1;
		SIDEConsole & console = *app.Consoles[consoleIndex];
		if(!app.Qwen[console.RemoteMode].ModelLoaded && (!app.Qwen[console.RemoteMode].Work || app.Qwen[console.RemoteMode].Work->Status != 0)) {
			cnst ::llc::vcst_t defaultModelPath = app.QwenDefaultModelPath;
			app.Qwen[console.RemoteMode].ModelPath = defaultModelPath;
			if_fail_fe(::ideQwenWorkStart(app, console, defaultModelPath, {}, true));
		}
	}
	if(openRemoteQwen) {
		if_fail_fe(::ideConsoleCreate(app, true, true));
		cnst ::llc::err_t consoleIndex = app.Consoles.find([](cnst ::llc::pobj<SIDEConsole> & console) { rtrn console->Active && console->QwenMode && console->RemoteMode; });
		if(consoleIndex < 0)
			return -1;
		SIDEConsole & console = *app.Consoles[consoleIndex];
		if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE) {
			if_fail_fe(::consoleWrite(console, "Remote Qwen chat is open. Connect to the host to load its model."));
		}
		else if(!app.Qwen[1].ModelLoaded && !app.Qwen[1].RemoteBusy && !app.Qwen[1].RequestPending && !app.Qwen[1].StatusPending) {
			::llc::vcu0_t empty = {};
			if_fail_fe(::ideClientAIEventSend(app, &console, ::llc::EVENT_AI_ModelLoad, empty));
		}
	}
	::llc::acid controls = {};
	if_fail_fe(::llc::guiGetProcessableControls(gui, controls));
	cnst ::llc::err_t consoleUpdate = app.Consoles.for_each([&](::llc::pobj<SIDEConsole> & instance) -> ::llc::err_t {
		SIDEConsole & console = *instance;
		if(console.QwenMode && !console.RemoteMode) {
			if_fail_fe(::ideQwenWorkUpdate(app, console));
		}
		else if(!console.RemoteMode)
			if_fail_fe(::consoleUpdate(console));
		if(!console.Active) rtrn 0;
		if(gui.Controls.IsAction(console.Viewport.IdControl + ::llc::VIEWPORT_CONTROL_CLOSE)) {
			console.Active = false;
			if(!console.QwenMode && console.PendingConsole >= 0) {
#if defined(LLC_WINDOWS)
				stxp ::llc::sc_t exitCommand[] = "exit\r\n";
#else
				stxp ::llc::sc_t exitCommand[] = "exit\n";
#endif
				if_fail_fe(::llc::processBrokerWrite(console.ProcessBroker, console.PendingConsole, {(::llc::u0_t*)exitCommand, ::llc::size(exitCommand) - 1}));
			}
			if(app.InputConsole == &console) {
				if_fail_fe(app.Sample.Input.Edit(gui, false));
				if_fail_fe(::llc::controlSetParent(gui, app.Sample.Input.IdRoot, ::llc::CID_INVALID));
				gui.Controls.Constraints[app.Sample.Input.IdRoot] = {};
				gui.Controls.Constraints[app.Sample.Input.IdText] = {};
				gui.Controls.Placement[app.Sample.Input.IdRoot] = app.Sample.InputPlacement;
				gui.Controls.SetHidden(app.Sample.Input.IdText, false);
				app.InputConsole = nullptr;
			}
			gui.Controls.SetHidden(console.Viewport.IdControl, true);
			rtrn 0;
		}
		if_fail_fe(::llc::viewportUpdate(gui, *app.Framework.RootWindow.Input, console.Viewport));
		cnst ::llc::s2_t wheel = app.Framework.RootWindow.Input->MouseCurrent.Deltas.z;
		if(wheel && ::llc::in_range(gui.CursorPos.s1(), gui.Controls.Area[console.Target].Total.Global)) {
				cnst ::llc::s1_t rowHeight = console.ConsoleControls.size() ? ::llc::max((::llc::s1_t)1, gui.Controls.Placement[console.ConsoleControls[0]].Area.Size.y) : 1;
				::llc::n2s1_t clientSize = gui.Controls.Area[console.Target].Client.Global.Size;
				if(0 == clientSize.y)
					clientSize = gui.Controls.Placement[console.Target].Area.Size;
				cnst ::llc::u2_t visibleCount = (::llc::u2_t)::llc::min((::llc::s3_t)console.ConsoleControls.size(), ::llc::max((::llc::s3_t)0, ((::llc::s3_t)clientSize.y - console.BottomInset) / rowHeight));
				cnst ::llc::u2_t maxOffset = console.ConsoleLines.size() > visibleCount ? console.ConsoleLines.size() - visibleCount : 0;
				console.ScrollOffset = wheel > 0 ? ::llc::min(maxOffset, (::llc::u2_t)(console.ScrollOffset + 5)) : console.ScrollOffset > 5 ? console.ScrollOffset - 5 : 0;
				if_fail_fe(::consoleRowsRefresh(console));
		}
		if(gui.Controls.IsAction(console.Command) && gui.Controls.States[app.Sample.Input.IdRoot].Parent == console.Viewport.IdControl) {
			app.InputConsole = &console;
			if_fail_fe(app.Sample.Input.Edit(gui, true));
			if_fail_fe(::llc::controlToFront(gui, app.Sample.Input.IdRoot));
		}
		if(app.InputConsole == &console && app.Sample.Input.Editing) {
			editing = true;
			cnst ::llc::err_t result = app.Sample.Input.Update(gui, app.Sample.Input.VirtualKeyboard, app.Framework.RootWindow.EventQueue, controls);
			if_fail_fe(result);
			gui.Controls.SetHidden(app.Sample.Input.IdRoot, false);
			if(result == INT_MAX && app.Sample.Input.Text.size()) {
			if(console.QwenMode) {
				if_fail_fe(::ideQwenChatInput(app, console, app.Sample.Input.Text));
			}
			else if(console.RemoteMode) {
					if_fail_fe(::ideClientConsoleSend(app, console, app.Sample.Input.Text));
				}
				else {
					if_fail_fe(::consoleBrokerRun(console, app.Sample.Input.Text));
				}
				if_fail_fe(app.Sample.Input.SetText(gui, {}));
			}
		}
		rtrn ::consoleRowsRefresh(console);
	});
	if_fail_fe(consoleUpdate);
	return ::ideQwenStatusUpdate(app);
}

::llc::err_t ideEndpointSettings(SApplication & app, ::llc::SGUI & gui) {
	app.Server.Adapter = app.Endpoints[4];
	if_fail_fe(::llc::parseIntegerDecimal(app.Endpoints[3], app.Client.SocketClient.AdapterIndex));
	cnst ::llc::u2_t adapterFields[] = {3, 4};
	if_fail_fe(::llc::view<const ::llc::u2_t>{adapterFields}.for_each([&app](::llc::u2_t i) {
		::llc::s1_t adapter = {};
		::llc::SIPv4End address = {};
		if_fail_fe(::llc::parseIntegerDecimal(app.Endpoints[i], adapter));
		if(::llc::failed(::llc::tcpipAddress(0, adapter, ::llc::TRANSPORT_PROTOCOL_UDP, address)))
			app.Endpoints[i + 2] = "Unavailable";
		else
			app.Endpoints[i + 2] = (::llc::vcst_t)address.toString<16>();
		rtrn 0;
	}));
	if_fail_fe(app.EndpointControls.enumerate([&app, &gui](::llc::u2_t i, ::llc::cid_t & id) {
		app.EndpointLabels[i].clear();
		if_fail_fe(::llc::append_strings(app.EndpointLabels[i], IDE_ENDPOINT_LABELS[i], app.Endpoints[i]));
		rtrn ::llc::controlTextSet(gui, id, app.EndpointLabels[i]);
	}));
	rtrn 0;
}

::llc::err_t setup(SApplication & app) {
	cnst ::llc::vcst_t configProfile = IDE_DEFAULT_CONFIG_PROFILE;
	::llc::err_t configReadResult = ::llc::jsonFileRead(app.Framework.JSONConfig, "llc_config.json");
	::llc::s2_t profileConfigNode = configReadResult < 0 ? -1 : ::llc::jsonExpressionResolve(configProfile, app.Framework.JSONConfig.Reader, 0);
	::llc::s2_t commonConfigNode = profileConfigNode < 0 ? -1 : ::llc::jsonExpressionResolve("application.llc_ide", app.Framework.JSONConfig.Reader, 0);
	::llc::vcst_t configuredModelPath = {}, configuredScreenshotPath = {};
	::llc::u2_t desktopRowCapacity = 0, desktopFileMaxBytes = 0;
	bool configReady = configReadResult >= 0 && profileConfigNode >= 0 && commonConfigNode >= 0;
	if(configReady)
		configReady = !::llc::failed(::llc::jsonExpressionResolve("default_model_path", app.Framework.JSONConfig.Reader, profileConfigNode, configuredModelPath)) && configuredModelPath.size()
			&& !::llc::failed(::llc::jsonExpressionResolve("screenshot_path", app.Framework.JSONConfig.Reader, commonConfigNode, configuredScreenshotPath)) && configuredScreenshotPath.size()
			&& !::llc::failed(::llc::jsonObjectGetAsInteger(app.Framework.JSONConfig.Reader, commonConfigNode, "desktop_row_capacity", desktopRowCapacity)) && desktopRowCapacity
			&& !::llc::failed(::llc::jsonObjectGetAsInteger(app.Framework.JSONConfig.Reader, commonConfigNode, "desktop_file_max_bytes", desktopFileMaxBytes)) && desktopFileMaxBytes
			&& ::llc::jsonExpressionResolve("test_udp_client", app.Framework.JSONConfig.Reader, profileConfigNode) >= 0
			&& ::llc::jsonExpressionResolve("test_udp_server", app.Framework.JSONConfig.Reader, profileConfigNode) >= 0;
	if(!configReady) {
		if_fail_fe(::llc::append_strings(app.ConfigWarning, "llc_config.json unavailable or incomplete; using embedded llc_ide defaults"));
		configReadResult = app.Framework.JSONConfig.Reader.Reader.Tree.clear();
		if(!::llc::failed(configReadResult))
			configReadResult = app.Framework.JSONConfig.Reader.Reset();
		app.Framework.JSONConfig.Bytes.clear();
		if(!::llc::failed(configReadResult))
			if_fail_fe(::llc::append_strings(app.Framework.JSONConfig.Bytes, IDE_DEFAULT_CONFIG_JSON));
		if(!::llc::failed(configReadResult))
			configReadResult = ::llc::readerRead(app.Framework.JSONConfig.Reader.Reader, app.Framework.JSONConfig.Bytes, ::llc::jsonReaderRulesSet(app.Framework.JSONConfig.Reader.Reader), (::llc::u1_t)::llc::JSON_PARSE_LLC);
		profileConfigNode = configReadResult < 0 ? -1 : ::llc::jsonExpressionResolve(configProfile, app.Framework.JSONConfig.Reader, 0);
		commonConfigNode = profileConfigNode < 0 ? -1 : ::llc::jsonExpressionResolve("application.llc_ide", app.Framework.JSONConfig.Reader, 0);
		configReady = configReadResult >= 0 && profileConfigNode >= 0 && commonConfigNode >= 0;
		if(configReady)
			configReady = !::llc::failed(::llc::jsonExpressionResolve("default_model_path", app.Framework.JSONConfig.Reader, profileConfigNode, configuredModelPath)) && configuredModelPath.size()
				&& !::llc::failed(::llc::jsonExpressionResolve("screenshot_path", app.Framework.JSONConfig.Reader, commonConfigNode, configuredScreenshotPath)) && configuredScreenshotPath.size()
				&& !::llc::failed(::llc::jsonObjectGetAsInteger(app.Framework.JSONConfig.Reader, commonConfigNode, "desktop_row_capacity", desktopRowCapacity)) && desktopRowCapacity
				&& !::llc::failed(::llc::jsonObjectGetAsInteger(app.Framework.JSONConfig.Reader, commonConfigNode, "desktop_file_max_bytes", desktopFileMaxBytes)) && desktopFileMaxBytes
				&& ::llc::jsonExpressionResolve("test_udp_client", app.Framework.JSONConfig.Reader, profileConfigNode) >= 0
				&& ::llc::jsonExpressionResolve("test_udp_server", app.Framework.JSONConfig.Reader, profileConfigNode) >= 0;
		if(!configReady)
			if_fail_fe(::llc::append_strings(app.ConfigWarning, "; fallback configuration unavailable; network and Qwen defaults disabled"));
	}
	if(configReady) {
		app.QwenDefaultModelPath = configuredModelPath;
		app.Sample.DesktopRowCapacity = desktopRowCapacity;
		app.Sample.DesktopFileMaxBytes = desktopFileMaxBytes;
		const ::llc::s2_t clientConfigNode = ::llc::jsonExpressionResolve("test_udp_client", app.Framework.JSONConfig.Reader, profileConfigNode);
		if(::llc::failed(::llc::loadClientConfig(app.Framework.JSONConfig.Reader, clientConfigNode, app.Client))) {
			app.Client.RemoteIp = {};
			app.Client.RemotePort = {};
			app.Client.Adapter = {};
			if_fail_fe(::llc::append_strings(app.ConfigWarning, "; invalid client profile"));
		}
		const ::llc::s2_t serverConfigNode = ::llc::jsonExpressionResolve("test_udp_server", app.Framework.JSONConfig.Reader, profileConfigNode);
		if(::llc::failed(::llc::loadServerConfig(app.Framework.JSONConfig.Reader, serverConfigNode, app.Server.Port, app.Server.Adapter))) {
			app.Server.Port = {};
			app.Server.Adapter = {};
			if_fail_fe(::llc::append_strings(app.ConfigWarning, "; invalid server profile"));
		}
	}
	if(0 <= ::llc::argsOptionIndex(app.Framework.RuntimeValues.EntryPointArgs, "qwen-worker")) {
		app.QwenWorkerMode = true;
		return ::ideQwenWorkerRun(app);
	}
	if(configReady && (::llc::failed(::llc::pathNormalize(configuredScreenshotPath, app.ScreenshotDirectory)) || ::llc::failed(::llc::pathCreate(app.ScreenshotDirectory))))
		if_fail_fe(::llc::append_strings(app.ConfigWarning, app.ConfigWarning.size() ? "; screenshot directory unavailable" : "screenshot directory unavailable"));
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::sampleGUIViewportSetup(app.Sample));
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(app.QwenOverviewDetail = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.QwenOverviewDetail].Area = {{18, 60}, {1040, 16}};
	gui.Controls.Placement[app.QwenOverviewDetail].Border = {};
	gui.Controls.Placement[app.QwenOverviewDetail].Margin = {};
	gui.Controls.Text[app.QwenOverviewDetail].FontSelected = 7;
	gui.Controls.Text[app.QwenOverviewDetail].Align = ::llc::ALIGN_CENTER_LEFT;
	::sampleGUIControlThemeApply(gui, app.QwenOverviewDetail, 0);
	if_fail_fe(app.NewConsole = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.NewConsole].Area = {{18, 76}, {140, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.NewConsole, "New console"));
	gui.Controls.Text[app.NewConsole].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.NewConsole, 0);
	if_fail_fe(app.NewRemoteConsole = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.NewRemoteConsole].Area = {{168, 76}, {140, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.NewRemoteConsole, "Remote console"));
	gui.Controls.Text[app.NewRemoteConsole].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.NewRemoteConsole, 0);
	if_fail_fe(app.NewLocalQwenChat = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.NewLocalQwenChat].Area = {{318, 76}, {140, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.NewLocalQwenChat, "Local Qwen"));
	gui.Controls.Text[app.NewLocalQwenChat].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.NewLocalQwenChat, 0);
	if_fail_fe(app.NewRemoteQwenChat = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.NewRemoteQwenChat].Area = {{468, 76}, {140, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.NewRemoteQwenChat, "Remote Qwen"));
	gui.Controls.Text[app.NewRemoteQwenChat].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.NewRemoteQwenChat, 1);
	if_fail_fe(app.LoadLocalQwenModel = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.LoadLocalQwenModel].Area = {{618, 76}, {150, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.LoadLocalQwenModel, "Load local model"));
	gui.Controls.Text[app.LoadLocalQwenModel].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.LoadLocalQwenModel, 0);
	if_fail_fe(app.LoadRemoteQwenModel = ::llc::controlCreateChild(gui, app.Sample.Desktop));
	gui.Controls.Placement[app.LoadRemoteQwenModel].Area = {{778, 76}, {160, 24}};
	if_fail_fe(::llc::controlTextSet(gui, app.LoadRemoteQwenModel, "Load remote model"));
	gui.Controls.Text[app.LoadRemoteQwenModel].FontSelected = 7;
	::sampleGUIControlThemeApply(gui, app.LoadRemoteQwenModel, 1);
	if_fail_fe(::llc::tcpipInitialize());
	cnst ::llc::u2_t firstNetworkControl = gui.Controls.Draw.size();
	if_fail_fe(::llc::setupGUI(app.Client.UI, gui));
	if_fail_fe(::llc::setupGUI(app.Server.UI, gui));
	gui.Controls.SetHidden(app.Client.UI.Root, true);
	gui.Controls.SetHidden(app.Server.UI.Root, true);
	app.Endpoints[0] = app.Client.RemoteIp;
	app.Endpoints[1] = app.Client.RemotePort;
	app.Endpoints[2] = app.Server.Port;
	app.Endpoints[3] = (::llc::vcst_t)::llc::str(app.Client.SocketClient.AdapterIndex);
	app.Endpoints[4] = app.Server.Adapter;
	::llc::cid_t panel = ::llc::controlCreateChild(gui, app.Sample.Desktop);
	if_fail_fe(panel);
	gui.Controls.Placement[panel].Area = {{18, 350}, {360, 308}};
	gui.Controls.Placement[panel].Align = ::llc::ALIGN_TOP_RIGHT;
	gui.Controls.Placement[panel].Margin = ::llc::controlNCRect(gui.Controls.Placement[panel]);
	gui.Controls.Placement[panel].Border = {};
	gui.Controls.States[panel].Mask = ::llc::bit_clear(gui.Controls.States[panel].Mask, ::llc::GUI_CONTROL_FLAG_DrawClient);
	::llc::SControlPlacement row = {};
	row.Area.Size = {360, 22};
	
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, IDE_ENDPOINT_LABELS, panel, row, ::llc::ALIGN_CENTER_LEFT, app.EndpointControls));

		stxp ::llc::vcst_t connectLabels[] = {"Connect .4", "Connect .8"};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, connectLabels, panel, row, ::llc::ALIGN_CENTER, app.ConnectHosts));
	::llc::cid_t controls[] = {app.EndpointControls[0], app.EndpointControls[1], app.EndpointControls[2], app.EndpointControls[3], app.EndpointControls[4], app.EndpointControls[5], app.EndpointControls[6], app.ConnectHosts[0], app.ConnectHosts[1]
		, app.Client.UI.Input[::llc::UI_CLIENT_INPUT_Connect], app.Client.UI.Info[::llc::UI_CLIENT_INFO_Connected]
		, app.Server.UI.Input[::llc::UI_SERVER_INPUT_Stop], app.Server.UI.Info[::llc::UI_SERVER_INFO_Listening]
		, app.Server.UI.Info[::llc::UI_SERVER_INFO_ClientCount]};
	if_fail_fe(::llc::vcid{controls}.enumerate([&app, &gui, panel](::llc::u2_t i, ::llc::cid_t & id) {
		if_fail_fe(::llc::controlSetParent(gui, id, panel));
		gui.Controls.Constraints[id] = {};
		gui.Controls.Placement[id].Area = {{0, (::llc::s1_t)(i * 22)}, {360, 22}};
		gui.Controls.Placement[id].Align = ::llc::ALIGN_TOP_LEFT;
		gui.Controls.Text[id].FontSelected = 7;
		::sampleGUIControlThemeApply(gui, id, (id == app.EndpointControls[2] || id == app.EndpointControls[4] || id == app.EndpointControls[6] || i >= 11) ? 1 : 0);
		if(i == 5 || i == 6 || i == 10 || i >= 12)
			gui.Controls.States[id].Mask &= ~(::llc::GUI_CONTROL_FLAG_Hovered | ::llc::GUI_CONTROL_FLAG_Pressed | ::llc::GUI_CONTROL_FLAG_Action);
		rtrn 0;
	}));
	if_fail_fe(gui.Controls.Draw.enumerate([&gui, firstNetworkControl](::llc::u2_t i, ::llc::SControlDraw & draw) {
		if(i >= firstNetworkControl && !draw.UseNewPalettes)
			::sampleGUIControlThemeApply(gui, (::llc::cid_t)i, 2);
		rtrn 0;
	}));
	if_fail_fe(::ideEndpointSettings(app, gui));
	if_fail_fe(::llc::guiUpdateMetrics(gui, window.Size, false));
	if_fail_w(::llc::serverStart(app.Server, gui));
	rtrn 0;

}

sttc ::llc::err_t ideQwenBrokerStop(SIDEConsole & console) {
	if(console.PendingConsole < 0)
		return 0;
	cnst ::llc::err_t closing = ::llc::processBrokerClose(console.ProcessBroker, console.PendingConsole, true);
	if(::llc::failed(closing))
		return closing;
	if(0 == closing) {
		console.PendingConsole = -1;
		return 0;
	}
	for(::llc::u2_t i = 0; i < 10000; ++i) {
		::llc::u2_t processId = 0, exitCode = 0;
		cnst ::llc::err_t pending = ::llc::processBrokerInfo(console.ProcessBroker, console.PendingConsole, processId, exitCode);
		if(::llc::failed(pending))
			return pending;
		if(0 == pending) {
			::llc::TProcessEventQueue events = {};
			if_fail_fe(::llc::processBrokerCollect(console.ProcessBroker, events));
			if_fail_fe(::llc::processBrokerClose(console.ProcessBroker, console.PendingConsole));
			console.PendingConsole = -1;
			return 0;
		}
		::llc::sleep(1);
	}
	warning_printf("Qwen worker did not stop before shutdown: %i.", console.PendingConsole);
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	if(app.QwenWorkerMode)
		return 0;
	if_fail_w(app.Consoles.for_each([](::llc::pobj<SIDEConsole> & console) { rtrn console->QwenMode ? ::ideQwenBrokerStop(*console) : ::consoleBrokerStop(*console); }));
if_fail_w(app.RemoteConsoles.for_each([](::llc::pobj<SLocalConsole> & console) { rtrn ::consoleBrokerStop(*console); }));
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED)
		if_fail_w(::llc::clientDisconnect(app.Client.SocketClient));
	if(app.Server.SocketServer.Listen)
		if_fail_w(::llc::serverStop(app.Server.SocketServer));
	if_fail_w(::llc::tcpipShutdown());
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t receiveFileEvents(SApplication & app) {
	rtrn ::llc::processEvents<::llc::SEvent<::llc::FILE_EVENT>, SApplication>(app.Server.QueueReceived, app,
		[](::llc::u2_t iClient, SApplication & app, cnst ::llc::SEvent<::llc::FILE_EVENT> & event) {
			if(event.Type == ::llc::FILE_EVENT_WriteRange || event.Type == ::llc::FILE_EVENT_CreateDirectory) {
				if_fail_w(::llc::fileEventApply(event));
				rtrn 0;
			}
			if(event.Type == ::llc::FILE_EVENT_QueryRangeHash || event.Type == ::llc::FILE_EVENT_QueryWorkingDirectory || event.Type == ::llc::FILE_EVENT_QueryDirectory) { ::llc::SEvent<::llc::FILE_EVENT> reply; if_fail_fe(::llc::fileEventApply(event, reply)); if_true_fe(iClient >= app.Server.SocketServer.Clients.size() || !app.Server.SocketServer.Clients[iClient]); ::llc::SConnection & client = *app.Server.SocketServer.Clients[iClient]; ::llc::au0_t serialized; if_fail_fe(reply.Save(serialized)); rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3); }
			rtrn 0;
		});
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(app.QwenWorkerMode)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t result = ::llc::updateFramework(app.Framework);
	if(result)
		rtrn result;
		::llc::SGUI & gui = *app.Framework.GUI;
	bool consoleEditing = false;
	if_fail_fe(::ideConsolesUpdate(app, consoleEditing));
	if_fail_fe(gui.Controls.EventQueue.for_each([&app, &gui](cnst ::llc::pobj<::llc::SEventSystem> & event) {
		if(event->Type == ::llc::SYSTEM_EVENT_GUI)
			if_fail_w(::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(*event, [&app, &gui](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & controlEvent) {
				if_fail_w(::llc::processGUIEvent(app.Client, gui, controlEvent));
				if_fail_w(::llc::processGUIEvent(app.Server, gui, controlEvent));
				rtrn 0;
			}));
		rtrn 0;
	}));
	if_fail_fe(app.ConnectHosts.enumerate([&app, &gui](::llc::u2_t i, ::llc::cid_t & id) {
		if(!gui.Controls.IsAction(id))
			rtrn 0;
		if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED)
			if_fail_fe(::llc::clientDisconnect(app.Client.SocketClient));
		app.Endpoints[0] = IDE_REMOTE_HOSTS[i];
		app.Client.RemoteIp = app.Endpoints[0];
		app.EndpointLabels[0].clear();
		if_fail_fe(::llc::append_strings(app.EndpointLabels[0], IDE_ENDPOINT_LABELS[0], app.Endpoints[0]));
		if_fail_fe(::llc::controlTextSet(gui, app.EndpointControls[0], app.EndpointLabels[0]));
		if_fail_w(::llc::clientConnect(app.Client, gui));
		rtrn 0;
	}));
	if_fail_w(::llc::clientUpdate(app.Client, gui));
	if_fail_fe(::ideClientConsoleReceive(app));
	if_fail_fe(::ideClientAIReceive(app));
	if_fail_w(::llc::serverUpdate(app.Server, gui));
	if_fail_fe(::receiveFileEvents(app));
if_fail_fe(::receiveConsoleEvents(app));
if_fail_fe(::receiveAIEvents(app));
if_fail_fe(::ideRemoteConsolesUpdate(app));
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE)
		if_fail_fe(::llc::controlTextSet(gui, app.Client.UI.Info[::llc::UI_CLIENT_INFO_Connected], app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_HANDSHAKE ? ::llc::vcst_t{"Connecting"} : ::llc::vcst_t{"Disconnected"}));
	if_fail_fe(::llc::controlTextSet(gui, app.Server.UI.Input[::llc::UI_SERVER_INPUT_Stop], app.Server.SocketServer.Listen ? ::llc::vcst_t{"Stop server"} : ::llc::vcst_t{"Start server"}));
	if(app.EndpointEditing >= 0 && app.Sample.Input.Editing) {
		::llc::acid controlsToProcess = {};
		if_fail_fe(::llc::guiGetProcessableControls(gui, controlsToProcess));
		cnst ::llc::err_t editResult = app.Sample.Input.Update(gui, app.Sample.Input.VirtualKeyboard, app.Framework.RootWindow.EventQueue, controlsToProcess);
		if_fail_fe(editResult);
		if(INT_MAX == editResult && app.Sample.Input.Text.size()) {
			cnst ::llc::u2_t i = (::llc::u2_t)app.EndpointEditing;
			app.Endpoints[i] = app.Sample.Input.Text;
			app.Client.RemoteIp = app.Endpoints[0];
			app.Client.RemotePort = app.Endpoints[1];
			app.Server.Port = app.Endpoints[2];
			if_fail_w(::ideEndpointSettings(app, gui));
			if_fail_fe(app.Sample.Input.Edit(gui, false));
			if_fail_fe(::llc::controlSetParent(gui, app.Sample.Input.IdRoot, ::llc::CID_INVALID));
			gui.Controls.Constraints[app.Sample.Input.IdRoot] = {};
			gui.Controls.Constraints[app.Sample.Input.IdText] = {};
			gui.Controls.Placement[app.Sample.Input.IdRoot] = app.Sample.InputPlacement;
			gui.Controls.SetHidden(app.Sample.Input.IdText, false);
			app.EndpointEditing = -1;
		}
		rtrn 0;
	}
	if_fail_fe(app.EndpointControls.enumerate([&app, &gui, &consoleEditing](::llc::u2_t i, ::llc::cid_t & id) {
		if(gui.Controls.IsAction(id)
			&& !consoleEditing && i < 5 && ((i == 2 || i == 4) ? !app.Server.SocketServer.Listen : app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_DISCONNECTED)) {
			app.EndpointEditing = (::llc::s2_t)i;
			app.InputConsole = nullptr;
			if_fail_fe(::llc::controlSetParent(gui, app.Sample.Input.IdRoot, ::llc::CID_INVALID));
			gui.Controls.Constraints[app.Sample.Input.IdRoot] = {};
			gui.Controls.Constraints[app.Sample.Input.IdText] = {};
			gui.Controls.Placement[app.Sample.Input.IdRoot] = app.Sample.InputPlacement;
			app.Sample.Input.MaxLength = i == 0 ? 255 : 5;
			gui.Controls.SetHidden(app.Sample.Input.IdText, false);
			gui.Controls.SetHidden(app.Sample.Input.VirtualKeyboard.IdRoot, false);
			if_fail_fe(app.Sample.Input.SetText(gui, app.Endpoints[i]));
			app.Sample.Input.Edit(gui, true);
		}
		rtrn 0;
	}));
	if((app.EndpointEditing >= 0 && app.Sample.Input.Editing) || consoleEditing) {
		::llc::sleep(1);
		rtrn 0;
	}
	cnst ::llc::err_t resultSample = ::sampleGUIViewportUpdate(app.Sample, false, app.Framework.FrameInfo.Seconds.LastFrame);
	if(resultSample)
		rtrn resultSample;
	if(app.QwenOverviewText.size())
		if_fail_fe(::llc::controlTextSet(gui, app.Sample.Help, app.QwenOverviewText));
	::llc::GUI_VIEWPORT_ACTION action = ::llc::GUI_VIEWPORT_ACTION_NONE;
	bool resized = false;
	cnst ::llc::cid_t idFile = app.Sample.Viewports[1].IdControl + ::llc::VIEWPORT_CONTROL_TARGET;
	if_fail_fe(::llc::guiViewportEvents(app.Sample.GUI, app.Sample.Viewports[1].IdControl, idFile, action, resized));
	if(::llc::GUI_VIEWPORT_ACTION_WRAP == action) {
		app.Sample.WordWrap = !app.Sample.WordWrap;
		app.Sample.FileColumnOffset = 0;
		app.Sample.GUI.Controls.SetSelected(app.Sample.Viewports[1].IdControl + IDE_VIEWPORT_WRAP, app.Sample.WordWrap);
	}
	if(app.Sample.OpenFile.size() && app.Sample.FileBytes.find((sc_t)'\0') < 0) {
		if(::llc::GUI_VIEWPORT_ACTION_SAVE == action)
			if_fail_fe(::llc::fileFromMemory(app.Sample.Editor.FilePath, app.Sample.Editor.FileText));
		if(::llc::GUI_VIEWPORT_ACTION_SELECT_ALL == action) {
			if_fail_fe(app.Sample.Editor.TextSelections.clear());
			if_fail_fe(app.Sample.Editor.TextSelections.push_back({0, app.Sample.Editor.FileText.size()}));
			app.Sample.Editor.SelectionAnchor = (::llc::u2_t)-1;
			app.Sample.Editor.SelectionActive = (::llc::u2_t)-1;
		}
	}
	if(resized || ::llc::GUI_VIEWPORT_ACTION_WRAP == action || app.Sample.VisibleColumns != ::llc::guiViewportTextColumns(app.Sample.GUI, app.Sample.FileControls[0])) {
		if_fail_fe(::desktopTextRowsRebuild(app.Sample));
	}
	else if(::llc::GUI_VIEWPORT_ACTION_SELECT_ALL == action) {
		if_fail_fe(::desktopFileRowsRefresh(app.Sample));
	}
	if_fail_fe(::llc::windowScreenshotHotkey(app.Framework.RootWindow, app.Framework.RuntimeValues.EntryPointArgs.ProgramName, app.ScreenshotDirectory));
	::llc::sleep(1);
	rtrn resultSample;
}

::llc::err_t draw(SApplication & app) {
	if(app.QwenWorkerMode)
		rtrn 0;
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	rtrn ::sampleGUIViewportDraw(app.Sample, app.ClientImages, app.FrameIndex++, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_SAMPLE_GUI_VIEWPORT_TITLE)












