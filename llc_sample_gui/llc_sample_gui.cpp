#include "llc_app_impl.h"
#include "llc_framework.h"

#define LLC_SAMPLE_GUI_TITLE "LLC GUI Lab"

stxp ::llc::u2_t SAMPLE_FONT_8X16 = 7;

stct SApplication {
	::llc::SFramework		Framework;
	::llc::acid				AllControls		= {};
	::llc::acid				ActionControls		= {};
	::llc::acid				ModeControls		= {};
	::llc::astcid<4>		Roots				= {};
	::llc::aobj<::llc::acid>	FocusGroups		= {};
	::llc::apod<::llc::n2u1_t>	FocusLocation	= {};
	::llc::apod<::llc::b8_t>	Focusable		= {};

	::llc::cid_t			Title				= ::llc::CID_INVALID;
	::llc::cid_t			GlobalProperties	= ::llc::CID_INVALID;
	::llc::cid_t			InteractionStates	= ::llc::CID_INVALID;
	::llc::cid_t			PaletteDiagnostics	= ::llc::CID_INVALID;
	::llc::cid_t			GeometryClipping	= ::llc::CID_INVALID;
	::llc::cid_t			Status				= ::llc::CID_INVALID;

	::llc::cid_t			Render3D			= ::llc::CID_INVALID;
	::llc::cid_t			RenderFlat			= ::llc::CID_INVALID;
	::llc::cid_t			FormatArea			= ::llc::CID_INVALID;
	::llc::cid_t			FormatIndexed		= ::llc::CID_INVALID;
	::llc::cid_t			ThemeValue			= ::llc::CID_INVALID;
	::llc::cid_t			ThemePrevious		= ::llc::CID_INVALID;
	::llc::cid_t			ThemeNext			= ::llc::CID_INVALID;
	::llc::cid_t			FontValue			= ::llc::CID_INVALID;
	::llc::cid_t			FontPrevious		= ::llc::CID_INVALID;
	::llc::cid_t			FontNext			= ::llc::CID_INVALID;

	::llc::astcid<8>		StateCards			= {};
	::llc::astcid<5>		KeyboardControls	= {};
	::llc::cid_t			DiagnosticControl	= ::llc::CID_INVALID;
	::llc::astcid<4>		BorderControls		= {};
	::llc::astcid<9>		AlignmentControls	= {};

	::llc::cid_t			StatusFocus			= ::llc::CID_INVALID;
	::llc::cid_t			StatusEvent			= ::llc::CID_INVALID;
	::llc::cid_t			StatusMetrics		= ::llc::CID_INVALID;
	::llc::cid_t			FocusedControl		= ::llc::CID_INVALID;
	::llc::u1_t			FocusGroup			= 0;
	::llc::u1_t			FocusItem			= 0;
	bool					FocusOnRoot		= false;
	bool					IndexedFormat		= false;

	::llc::astsc_t<64>		ThemeText			= {};
	::llc::astsc_t<64>		FontText			= {};
	::llc::astsc_t<128>		FocusText			= {};
	::llc::astsc_t<128>		EventText			= {};
	::llc::astsc_t<128>		MetricsText		= {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

sttc ::llc::cid_t sampleControlCreate
	( SApplication & app
	, ::llc::cid_t parent
	, cnst ::llc::rect2s1_t & area
	, ::llc::vcst_t text
	, ::llc::ALIGN textAlign = ::llc::ALIGN_CENTER
	, bool interactive = false
	, bool followGlobalFormat = true
	) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::llc::cid_t id = ::llc::controlInvalid(gui.Controls, parent) ? ::llc::controlCreate(gui) : ::llc::controlCreateChild(gui, parent);
	if_fail_fe(id);
	gui.Controls.Placement[id].Area = area;
	gui.Controls.Text[id].Align = textAlign;
	gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Dragging);
	if(false == interactive) {
		gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Hovered);
		gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Focused);
		gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Pressed);
		gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Selected);
		gui.Controls.States[id].Mask = ::llc::bit_clear(gui.Controls.States[id].Mask, ::llc::GUI_CONTROL_FLAG_Action);
	}
	if_fail_fe(::llc::controlTextSet(gui, id, text));
	if_fail_fe(app.AllControls.push_back(id));
	if(interactive)
		if_fail_fe(app.ActionControls.push_back(id));
	if(followGlobalFormat)
		if_fail_fe(app.ModeControls.push_back(id));
	rtrn id;
}

sttc ::llc::err_t sampleFocusableAdd(SApplication & app, ::llc::u1_t group, ::llc::cid_t id) {
	if(app.FocusGroups.size() <= group)
		if_fail_fe(app.FocusGroups.resize(group + 1));
	cnst ::llc::u2_t index = app.FocusGroups[group].size();
	if_fail_fe(app.FocusGroups[group].push_back(id));
	cnst ::llc::u2_t controlCount = app.Framework.GUI->Controls.States.size();
	if(app.FocusLocation.size() < controlCount)
		if_fail_fe(::llc::resize(controlCount, app.FocusLocation, app.Focusable));
	app.FocusLocation[id] = {(::llc::u1_t)index, group};
	app.Focusable[id] = true;
	rtrn 0;
}

sttc ::llc::err_t sampleFocusSet(SApplication & app, ::llc::cid_t id) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(false == ::llc::controlInvalid(gui.Controls, app.FocusedControl) && app.FocusedControl != id)
		gui.Controls.SetFocused(app.FocusedControl, false);
	app.FocusedControl = id;
	if(false == ::llc::controlInvalid(gui.Controls, id))
		gui.Controls.SetFocused(id, true);
	rtrn 0;
}

sttc ::llc::err_t sampleFocusRoot(SApplication & app, bool reverse) {
	cnst ::llc::u2_t count = app.Roots.size();
	app.FocusGroup = (::llc::u1_t)((app.FocusGroup + count + (reverse ? -1 : 1)) % count);
	app.FocusOnRoot = true;
	app.FocusItem = 0;
	rtrn ::sampleFocusSet(app, app.Roots[app.FocusGroup]);
}

sttc ::llc::err_t sampleFocusSibling(SApplication & app, bool reverse) {
	::llc::acid & siblings = app.FocusGroups[app.FocusGroup];
	if(0 == siblings.size())
		rtrn 0;
	if(app.FocusOnRoot)
		app.FocusItem = (::llc::u1_t)(reverse ? siblings.size() - 1 : 0);
	else
		app.FocusItem = (::llc::u1_t)((app.FocusItem + siblings.size() + (reverse ? -1 : 1)) % siblings.size());
	app.FocusOnRoot = false;
	rtrn ::sampleFocusSet(app, siblings[app.FocusItem]);
}

sttc ::llc::err_t sampleGlobalStateSync(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.Controls.SetSelected(app.Render3D, gui.ColorModeDefault == ::llc::GUI_COLOR_MODE_3D);
	gui.Controls.SetSelected(app.RenderFlat, gui.ColorModeDefault == ::llc::GUI_COLOR_MODE_Flat);
	gui.Controls.SetSelected(app.FormatArea, false == app.IndexedFormat);
	gui.Controls.SetSelected(app.FormatIndexed, app.IndexedFormat);
	cnst ::llc::err_t themeLength = ::llc::sprintf_s(app.ThemeText.Storage, "%u", (::llc::u2_t)gui.ThemeDefault);
	if_fail_fe(themeLength);
	if_fail_fe(::llc::controlTextSet(gui, app.ThemeValue, {app.ThemeText.Storage, (::llc::u2_t)themeLength}));
	cnst ::llc::n2u0_t fontSize = gui.Fonts[gui.SelectedFont]->CharSize;
	cnst ::llc::err_t fontLength = ::llc::sprintf_s(app.FontText.Storage, "%u  %ux%u", (::llc::u2_t)gui.SelectedFont, (::llc::u2_t)fontSize.x, (::llc::u2_t)fontSize.y);
	if_fail_fe(fontLength);
	rtrn ::llc::controlTextSet(gui, app.FontValue, {app.FontText.Storage, (::llc::u2_t)fontLength});
}

sttc ::llc::err_t sampleFormatSet(SApplication & app, bool indexed) {
	app.IndexedFormat = indexed;
	if_fail_fe(app.ModeControls.for_each([&app, indexed](cnst ::llc::cid_t & id) {
		app.Framework.GUI->Controls.Draw[id].UseNewPalettes = indexed;
		rtrn 0;
	}));
	rtrn ::sampleGlobalStateSync(app);
}

sttc ::llc::err_t sampleThemeStep(SApplication & app, bool reverse) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::u2_t count = gui.Colors->ControlThemes->size();
	gui.ThemeDefault = (::llc::u1_t)((gui.ThemeDefault + count + (reverse ? -1 : 1)) % count);
	rtrn ::sampleGlobalStateSync(app);
}

sttc ::llc::err_t sampleFontStep(SApplication & app, bool reverse) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::u2_t count = gui.Fonts.size();
	gui.SelectedFont = (::llc::u1_t)((gui.SelectedFont + count + (reverse ? -1 : 1)) % count);
	if_fail_fe((::llc::view<cnst ::llc::cid_t>{app.Roots}).for_each([&gui](cnst ::llc::cid_t & id) { rtrn ::llc::controlMetricsInvalidate(gui, id); }));
	rtrn ::sampleGlobalStateSync(app);
}

sttc ::llc::err_t sampleAction(SApplication & app, ::llc::cid_t id) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(id < (::llc::cid_t)app.Focusable.size() && app.Focusable[id]) {
		cnst ::llc::n2u1_t location = app.FocusLocation[id];
		app.FocusGroup = location.y;
		app.FocusItem = location.x;
		app.FocusOnRoot = false;
		if_fail_fe(::sampleFocusSet(app, id));
	}
	if(id == app.Render3D)
		gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	else if(id == app.RenderFlat)
		gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_Flat;
	else if(id == app.FormatArea) {
		if_fail_fe(::sampleFormatSet(app, false));
	}
	else if(id == app.FormatIndexed) {
		if_fail_fe(::sampleFormatSet(app, true));
	}
	else if(id == app.ThemePrevious) {
		if_fail_fe(::sampleThemeStep(app, true));
	}
	else if(id == app.ThemeNext) {
		if_fail_fe(::sampleThemeStep(app, false));
	}
	else if(id == app.FontPrevious) {
		if_fail_fe(::sampleFontStep(app, true));
	}
	else if(id == app.FontNext) {
		if_fail_fe(::sampleFontStep(app, false));
	}
	if_fail_fe(::sampleGlobalStateSync(app));
	cnst ::llc::vcst_t label = gui.Controls.Text[id].Text;
	cnst ::llc::err_t length = ::llc::sprintf_s(app.EventText.Storage, "EVENT: ACTION  %.*s", (::llc::s2_t)label.size(), label.begin());
	if_fail_fe(length);
	rtrn ::llc::controlTextSet(gui, app.StatusEvent, {app.EventText.Storage, (::llc::u2_t)length});
}

sttc ::llc::err_t sampleKeyboardUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::SInput & input = *app.Framework.RootWindow.Input;
	cnst bool shift = 0 != input.KeyboardCurrent.KeyState[::llc::SYSTEM_KEY_Shift];
	cnst bool control = 0 != input.KeyboardCurrent.KeyState[::llc::SYSTEM_KEY_Control];
	if(input.KeyDown(::llc::SYSTEM_KEY_Tab))
		rtrn control ? ::sampleFocusRoot(app, shift) : ::sampleFocusSibling(app, shift);
	if(input.KeyDown(::llc::SYSTEM_KEY_Enter) && false == ::llc::controlInvalid(gui.Controls, app.FocusedControl))
		gui.Controls.SetAction(app.FocusedControl, true);
	if(input.KeyDown(::llc::SYSTEM_KEY_Space) && false == ::llc::controlInvalid(gui.Controls, app.FocusedControl))
		gui.Controls.SetSelected(app.FocusedControl, false == gui.Controls.IsSelected(app.FocusedControl));
	rtrn 0;
}

sttc ::llc::err_t sampleActionsUpdate(SApplication & app) {
	::llc::SControlTable & controls = app.Framework.GUI->Controls;
	rtrn app.ActionControls.for_each([&app, &controls](cnst ::llc::cid_t & id) {
		if(false == controls.IsAction(id))
			rtrn 0;
		if_fail_fe(::sampleAction(app, id));
		controls.SetAction(id, false);
		rtrn 0;
	});
}

sttc ::llc::err_t sampleStatusUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::llc::vcst_t label = "ROOT";
	if(false == ::llc::controlInvalid(gui.Controls, app.FocusedControl) && gui.Controls.Text[app.FocusedControl].Text.size())
		label = gui.Controls.Text[app.FocusedControl].Text;
	cnst ::llc::err_t focusLength = ::llc::sprintf_s(app.FocusText.Storage, "FOCUS: %.*s", (::llc::s2_t)label.size(), label.begin());
	if_fail_fe(focusLength);
	if_fail_fe(::llc::controlTextSet(gui, app.StatusFocus, {app.FocusText.Storage, (::llc::u2_t)focusLength}));
	cnst double seconds = app.Framework.FrameInfo.Seconds.LastFrame;
	cnst ::llc::err_t metricsLength = ::llc::sprintf_s(app.MetricsText.Storage, "DPI %u%%   ZOOM %u%%   FPS %.1f"
		, (::llc::u2_t)(gui.Zoom.DPI.x * 100)
		, (::llc::u2_t)(gui.Zoom.ZoomLevel * 100)
		, seconds > 0 ? 1.0 / seconds : 0.0
		);
	if_fail_fe(metricsLength);
	rtrn ::llc::controlTextSet(gui, app.StatusMetrics, {app.MetricsText.Storage, (::llc::u2_t)metricsLength});
}

sttc ::llc::err_t samplePanelCreate(SApplication & app, ::llc::cid_t & root, cnst ::llc::rect2s1_t & area, ::llc::vcst_t title) {
	if_fail_fe(root = ::sampleControlCreate(app, ::llc::CID_INVALID, area, {}));
	if_fail_fe(::sampleControlCreate(app, root, {{0, 0}, {area.Size.x, 28}}, title, ::llc::ALIGN_CENTER_LEFT));
	rtrn 0;
}

sttc ::llc::err_t sampleGlobalSetup(SApplication & app) {
	if_fail_fe(app.GlobalProperties = ::sampleControlCreate(app, ::llc::CID_INVALID, {{8, 48}, {1264, 48}}, {}));
	if_fail_fe(::sampleControlCreate(app, app.GlobalProperties, {{8, 7}, {220, 32}}, "GLOBAL PROPERTIES", ::llc::ALIGN_CENTER_LEFT));
	if_fail_fe(::sampleControlCreate(app, app.GlobalProperties, {{238, 7}, {74, 32}}, "RENDER:", ::llc::ALIGN_CENTER_RIGHT));
	if_fail_fe(app.Render3D = ::sampleControlCreate(app, app.GlobalProperties, {{320, 7}, {52, 32}}, "3D", ::llc::ALIGN_CENTER, true));
	if_fail_fe(app.RenderFlat = ::sampleControlCreate(app, app.GlobalProperties, {{378, 7}, {64, 32}}, "FLAT", ::llc::ALIGN_CENTER, true));
	if_fail_fe(::sampleControlCreate(app, app.GlobalProperties, {{452, 7}, {70, 32}}, "COLOR:", ::llc::ALIGN_CENTER_RIGHT));
	if_fail_fe(app.FormatArea = ::sampleControlCreate(app, app.GlobalProperties, {{530, 7}, {70, 32}}, "AREA", ::llc::ALIGN_CENTER, true));
	if_fail_fe(app.FormatIndexed = ::sampleControlCreate(app, app.GlobalProperties, {{606, 7}, {86, 32}}, "INDEXED", ::llc::ALIGN_CENTER, true));
	if_fail_fe(::sampleControlCreate(app, app.GlobalProperties, {{704, 7}, {68, 32}}, "THEME:", ::llc::ALIGN_CENTER_RIGHT));
	if_fail_fe(app.ThemeValue = ::sampleControlCreate(app, app.GlobalProperties, {{780, 7}, {48, 32}}, {}));
	if_fail_fe(app.ThemePrevious = ::sampleControlCreate(app, app.GlobalProperties, {{834, 7}, {38, 32}}, "<", ::llc::ALIGN_CENTER, true));
	if_fail_fe(app.ThemeNext = ::sampleControlCreate(app, app.GlobalProperties, {{878, 7}, {38, 32}}, ">", ::llc::ALIGN_CENTER, true));
	if_fail_fe(::sampleControlCreate(app, app.GlobalProperties, {{928, 7}, {52, 32}}, "FONT:", ::llc::ALIGN_CENTER_RIGHT));
	if_fail_fe(app.FontValue = ::sampleControlCreate(app, app.GlobalProperties, {{988, 7}, {86, 32}}, {}));
	if_fail_fe(app.FontPrevious = ::sampleControlCreate(app, app.GlobalProperties, {{1082, 7}, {38, 32}}, "<", ::llc::ALIGN_CENTER, true));
	if_fail_fe(app.FontNext = ::sampleControlCreate(app, app.GlobalProperties, {{1126, 7}, {38, 32}}, ">", ::llc::ALIGN_CENTER, true));
	cnst ::llc::cid_t focusable[] = {app.Render3D, app.RenderFlat, app.FormatArea, app.FormatIndexed, app.ThemePrevious, app.ThemeNext, app.FontPrevious, app.FontNext};
	rtrn (::llc::view<cnst ::llc::cid_t>{focusable}).for_each([&app](cnst ::llc::cid_t & id) { rtrn ::sampleFocusableAdd(app, 0, id); });
}

sttc ::llc::err_t sampleInteractionSetup(SApplication & app) {
	if_fail_fe(::samplePanelCreate(app, app.InteractionStates, {{8, 104}, {380, 540}}, "INTERACTION STATES"));
	sttc cnst ::llc::vcst_t labels[] = {"NORMAL", "HOVERED", "PRESSED", "DISABLED", "SELECTED", "SELECTED + HOVERED", "SELECTED + PRESSED", "SELECTED + DISABLED"};
	if_fail_fe((::llc::view<cnst ::llc::vcst_t>{labels}).enumerate([&app](::llc::u2_t index, cnst ::llc::vcst_t & label) {
		cnst ::llc::s1_t x = (::llc::s1_t)(12 + (index % 2) * 182);
		cnst ::llc::s1_t y = (::llc::s1_t)(38 + (index / 2) * 62);
		if_fail_fe(app.StateCards[index] = ::sampleControlCreate(app, app.InteractionStates, {{x, y}, {172, 54}}, label, ::llc::ALIGN_CENTER, true));
		rtrn 0;
	}));
	app.Framework.GUI->Controls.SetDisabled(app.StateCards[3], true);
	app.Framework.GUI->Controls.SetSelected(app.StateCards[4], true);
	app.Framework.GUI->Controls.SetSelected(app.StateCards[5], true);
	app.Framework.GUI->Controls.SetSelected(app.StateCards[6], true);
	app.Framework.GUI->Controls.SetSelected(app.StateCards[7], true);
	app.Framework.GUI->Controls.SetDisabled(app.StateCards[7], true);
	if_fail_fe(::sampleControlCreate(app, app.InteractionStates, {{12, 292}, {356, 28}}, "KEYBOARD FOCUS PATH", ::llc::ALIGN_CENTER_LEFT));
	sttc cnst ::llc::vcst_t keyboardLabels[] = {"TAB", "SHIFT+TAB", "CTRL+TAB", "ENTER", "SPACE"};
	sttc cnst ::llc::rect2s1_t keyboardAreas[] = {{{18, 328}, {76, 40}}, {{106, 328}, {104, 40}}, {{222, 328}, {116, 40}}, {{82, 386}, {100, 40}}, {{198, 386}, {100, 40}}};
	if_fail_fe((::llc::view<cnst ::llc::vcst_t>{keyboardLabels}).enumerate([&app](::llc::u2_t index, cnst ::llc::vcst_t & label) {
		if_fail_fe(app.KeyboardControls[index] = ::sampleControlCreate(app, app.InteractionStates, keyboardAreas[index], label, ::llc::ALIGN_CENTER, true));
		rtrn ::sampleFocusableAdd(app, 1, app.KeyboardControls[index]);
	}));
	if_fail_fe(::sampleControlCreate(app, app.InteractionStates, {{12, 446}, {356, 72}}, "TAB / SHIFT+TAB: SIBLINGS\nCTRL+TAB: ROOTS   ENTER: ACTION   SPACE: SELECT", ::llc::ALIGN_CENTER));
	rtrn 0;
}

sttc ::llc::err_t samplePaletteSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(::samplePanelCreate(app, app.PaletteDiagnostics, {{396, 104}, {456, 540}}, "PALETTE / CORNER DIAGNOSTICS"));
	if_fail_fe(app.DiagnosticControl = ::sampleControlCreate(app, app.PaletteDiagnostics, {{18, 40}, {420, 252}}, "PALETTE ZERO / EIGHT CORNER TRIANGLES", ::llc::ALIGN_CENTER, true));
	gui.Controls.Placement[app.DiagnosticControl].Border = {12, 12, 12, 12};
	gui.Controls.Draw[app.DiagnosticControl].ColorTheme = 1;
	gui.Controls.Draw[app.DiagnosticControl].Palettes = {};
	if_fail_fe(::sampleFocusableAdd(app, 2, app.DiagnosticControl));
	if_fail_fe(::sampleControlCreate(app, app.PaletteDiagnostics, {{18, 302}, {420, 24}}, "AREA COLORS / THEMES 0 - 15", ::llc::ALIGN_CENTER_LEFT));
	if_fail_fe(::sampleControlCreate(app, app.PaletteDiagnostics, {{18, 372}, {420, 24}}, "INDEXED COLORS / PALETTES 0 - 13", ::llc::ALIGN_CENTER_LEFT));
	sttc cnst ::llc::vcst_t indices[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15"};
	if_fail_fe((::llc::view<cnst ::llc::vcst_t>{indices}).enumerate([&app, &gui](::llc::u2_t index, cnst ::llc::vcst_t & label) {
		cnst ::llc::s1_t x = (::llc::s1_t)(18 + index * 26);
		::llc::cid_t area = ::sampleControlCreate(app, app.PaletteDiagnostics, {{x, 332}, {24, 30}}, label, ::llc::ALIGN_CENTER, false, false);
		if_fail_fe(area);
		gui.Controls.Draw[area].UseNewPalettes = false;
		gui.Controls.Draw[area].ColorTheme = (::llc::s1_t)(index + 1);
		if(index < gui.Colors->Palettes.size()) {
			::llc::cid_t indexed = ::sampleControlCreate(app, app.PaletteDiagnostics, {{x, 402}, {24, 30}}, label, ::llc::ALIGN_CENTER, false, false);
			if_fail_fe(indexed);
			gui.Controls.Draw[indexed].UseNewPalettes = true;
			gui.Controls.Draw[indexed].Palettes = {};
			if_fail_fe((::llc::view<::llc::s1_t>{gui.Controls.Draw[indexed].Palettes}).fill((::llc::s1_t)index));
		}
		rtrn 0;
	}));
	if_fail_fe(::sampleControlCreate(app, app.PaletteDiagnostics, {{18, 450}, {126, 50}}, "SELECTED", ::llc::ALIGN_CENTER, true));
	if_fail_fe(::sampleControlCreate(app, app.PaletteDiagnostics, {{164, 450}, {126, 50}}, "HOVERED", ::llc::ALIGN_CENTER, true));
	if_fail_fe(::sampleControlCreate(app, app.PaletteDiagnostics, {{310, 450}, {126, 50}}, "PRESSED", ::llc::ALIGN_CENTER, true));
	rtrn 0;
}

sttc ::llc::err_t sampleGeometrySetup(SApplication & app) {
	if_fail_fe(::samplePanelCreate(app, app.GeometryClipping, {{860, 104}, {412, 540}}, "GEOMETRY / CLIPPING"));
	sttc cnst ::llc::vcst_t borderLabels[] = {"BORDER 1", "BORDER 2", "BORDER 3", "BORDER 4"};
	if_fail_fe((::llc::view<cnst ::llc::vcst_t>{borderLabels}).enumerate([&app](::llc::u2_t index, cnst ::llc::vcst_t & label) {
		cnst ::llc::s1_t x = (::llc::s1_t)(14 + (index % 2) * 198);
		cnst ::llc::s1_t y = (::llc::s1_t)(40 + (index / 2) * 112);
		if_fail_fe(app.BorderControls[index] = ::sampleControlCreate(app, app.GeometryClipping, {{x, y}, {184, 102}}, label, ::llc::ALIGN_TOP_LEFT, true));
		cnst ::llc::u1_t width = (::llc::u1_t)(index + 1);
		app.Framework.GUI->Controls.Placement[app.BorderControls[index]].Border = {width, width, width, width};
		rtrn 0;
	}));
	if_fail_fe(::sampleControlCreate(app, app.GeometryClipping, {{14, 268}, {382, 24}}, "TEXT ALIGNMENT", ::llc::ALIGN_CENTER_LEFT));
	sttc cnst ::llc::vcst_t alignmentLabels[] = {"TOP-LEFT", "TOP-CENTER", "TOP-RIGHT", "CENTER-LEFT", "CENTER", "CENTER-RIGHT", "BOTTOM-LEFT", "BOTTOM-CENTER", "BOTTOM-RIGHT"};
	sttc cnst ::llc::ALIGN alignments[] = {::llc::ALIGN_TOP_LEFT, ::llc::ALIGN_TOP, ::llc::ALIGN_TOP_RIGHT, ::llc::ALIGN_LEFT, ::llc::ALIGN_CENTER, ::llc::ALIGN_RIGHT, ::llc::ALIGN_BOTTOM_LEFT, ::llc::ALIGN_BOTTOM, ::llc::ALIGN_BOTTOM_RIGHT};
	if_fail_fe((::llc::view<cnst ::llc::vcst_t>{alignmentLabels}).enumerate([&app](::llc::u2_t index, cnst ::llc::vcst_t & label) {
		cnst ::llc::s1_t x = (::llc::s1_t)(14 + (index % 3) * 127);
		cnst ::llc::s1_t y = (::llc::s1_t)(300 + (index / 3) * 70);
		if_fail_fe(app.AlignmentControls[index] = ::sampleControlCreate(app, app.GeometryClipping, {{x, y}, {120, 62}}, label, alignments[index], true));
		rtrn ::sampleFocusableAdd(app, 3, app.AlignmentControls[index]);
	}));
	rtrn 0;
}

sttc ::llc::err_t sampleGUISetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = (::llc::u1_t)SAMPLE_FONT_8X16;
	gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_Flat;
	app.Framework.Settings.GUIZoom = false;
	if_fail_fe(app.Title = ::sampleControlCreate(app, ::llc::CID_INVALID, {{8, 8}, {1264, 32}}, "LLC GUI LAB - INTERACTION / PALETTE / GEOMETRY", ::llc::ALIGN_CENTER_LEFT));
	if_fail_fe(::sampleGlobalSetup(app));
	if_fail_fe(::sampleInteractionSetup(app));
	if_fail_fe(::samplePaletteSetup(app));
	if_fail_fe(::sampleGeometrySetup(app));
	if_fail_fe(app.Status = ::sampleControlCreate(app, ::llc::CID_INVALID, {{8, 652}, {1264, 44}}, {}));
	if_fail_fe(app.StatusFocus = ::sampleControlCreate(app, app.Status, {{6, 6}, {330, 32}}, {}, ::llc::ALIGN_CENTER_LEFT));
	if_fail_fe(app.StatusEvent = ::sampleControlCreate(app, app.Status, {{344, 6}, {560, 32}}, "EVENT: READY", ::llc::ALIGN_CENTER_LEFT));
	if_fail_fe(app.StatusMetrics = ::sampleControlCreate(app, app.Status, {{912, 6}, {344, 32}}, {}, ::llc::ALIGN_CENTER_RIGHT));
	app.Roots = {app.GlobalProperties, app.InteractionStates, app.PaletteDiagnostics, app.GeometryClipping};
	if_fail_fe(::sampleFormatSet(app, false));
	app.FocusGroup = 0;
	app.FocusItem = 4;
	app.FocusOnRoot = false;
	if_fail_fe(::sampleFocusSet(app, app.ThemePrevious));
	if_fail_fe(::sampleGlobalStateSync(app));
	rtrn ::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, true);
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	rtrn ::sampleGUISetup(app);
}

::llc::err_t cleanup(SApplication & app) {
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t frameworkResult = ::llc::updateFramework(app.Framework);
	if(frameworkResult)
		rtrn frameworkResult;
	if(app.Framework.RootWindow.Input->KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::sampleKeyboardUpdate(app));
	if_fail_fe(::sampleActionsUpdate(app));
	if_fail_fe(::sampleStatusUpdate(app));
	::llc::sleep(1);
	rtrn 0;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill({12, 10, 8, 255}));
	rtrn ::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_SAMPLE_GUI_TITLE)
