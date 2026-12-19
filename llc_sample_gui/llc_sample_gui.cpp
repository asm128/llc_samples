#include "llc_string_compose.h"
#include "llc_sample_gui.h"
#include "llc_app_impl.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_runtime.h"
#include "llc_string.h"
#include "llc_system_key.h"

stxp ::llc::u0_t SAMPLE_GUI_THEME_COUNT = 3;
stxp ::llc::u0_t PALETTE_SHADE_COUNT = 16;
stxp ::llc::u0_t THEME_COUNT = SAMPLE_GUI_THEME_COUNT;
stxp ::llc::u0_t STATE_COUNT = 8;
stxp ::llc::u0_t ALIGNMENT_COUNT = 9;

GDEFINE_ENUM_TYPE(SAMPLE_GUI_THEME, ::llc::u0_t);
GDEFINE_ENUM_VALUED(SAMPLE_GUI_THEME, AZURE, 0, "Palette: Azure");
GDEFINE_ENUM_VALUED(SAMPLE_GUI_THEME, AMBER, 1, "Palette: Amber");
GDEFINE_ENUM_VALUED(SAMPLE_GUI_THEME, MONO , 2, "Palette: Mono");

stxp ::llc::GUI_CONTROL_FLAG SAMPLE_GUI_STATE_FLAGS[] =
	{ {}
	, ::llc::GUI_CONTROL_FLAG_Hovered
	, ::llc::GUI_CONTROL_FLAG_Pressed
	, ::llc::GUI_CONTROL_FLAG_Disabled
	, ::llc::GUI_CONTROL_FLAG_Selected
	, (::llc::GUI_CONTROL_FLAG)(::llc::GUI_CONTROL_FLAG_Selected | ::llc::GUI_CONTROL_FLAG_Hovered)
	, (::llc::GUI_CONTROL_FLAG)(::llc::GUI_CONTROL_FLAG_Selected | ::llc::GUI_CONTROL_FLAG_Pressed)
	, (::llc::GUI_CONTROL_FLAG)(::llc::GUI_CONTROL_FLAG_Selected | ::llc::GUI_CONTROL_FLAG_Disabled)
	};
stxp ::llc::vcst_t SAMPLE_GUI_STATE_LABELS[] =
	{ "NORMAL"
	, "HOVERED"
	, "PRESSED"
	, "DISABLED"
	, "SELECTED"
	, "SELECTED + HOVERED"
	, "SELECTED + PRESSED"
	, "SELECTED + DISABLED"
	};
GDEFINE_ENUM_TYPE(SAMPLE_GUI_ALIGNMENT, ::llc::u0_t);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, TOP_LEFT     , ::llc::ALIGN_TOP_LEFT);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, CENTER_TOP   , ::llc::ALIGN_CENTER_TOP);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, TOP_RIGHT    , ::llc::ALIGN_TOP_RIGHT);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, CENTER_LEFT  , ::llc::ALIGN_CENTER_LEFT);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, CENTER       , ::llc::ALIGN_CENTER);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, CENTER_RIGHT , ::llc::ALIGN_CENTER_RIGHT);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, BOTTOM_LEFT  , ::llc::ALIGN_BOTTOM_LEFT);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, CENTER_BOTTOM, ::llc::ALIGN_CENTER_BOTTOM);
GDEFINE_ENUM_VALUE(SAMPLE_GUI_ALIGNMENT, BOTTOM_RIGHT , ::llc::ALIGN_BOTTOM_RIGHT);

sttc ::llc::vcst_t sampleGUIThemeText(::llc::u0_t theme) {
	rtrn ::llc::get_value_descv((SAMPLE_GUI_THEME)(theme % SAMPLE_GUI_THEME_COUNT));
}

sttc ::llc::vcst_t sampleGUIThemeName(::llc::u0_t theme) {
	rtrn ::llc::get_value_namev((SAMPLE_GUI_THEME)(theme % SAMPLE_GUI_THEME_COUNT));
}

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

sttc void sampleGUIThemeApply(::llc::SGUI & gui, ::llc::u0_t theme) nxpt {
	for(::llc::u2_t iControl = 0; iControl < gui.Controls.Draw.size(); ++iControl)
		::sampleGUIControlThemeApply(gui, (::llc::cid_t)iControl, theme);
}

sttc ::llc::ALIGN	sampleGUIControlAlignment	(::llc::u0_t alignment) nxpt	{ rtrn (::llc::ALIGN)::llc::get_enum<SAMPLE_GUI_ALIGNMENT>().get_value_by_index(alignment % ALIGNMENT_COUNT); }
sttc ::llc::ALIGN	sampleGUITextAlignment		(::llc::u0_t alignment) nxpt	{ rtrn (::llc::ALIGN)::llc::get_enum<SAMPLE_GUI_ALIGNMENT>().get_value_by_index(ALIGNMENT_COUNT - 1 - alignment % ALIGNMENT_COUNT); }
sttc ::llc::vcst_t	sampleGUIAlignmentText		(::llc::u0_t alignment)			{ rtrn ::llc::get_enum<SAMPLE_GUI_ALIGNMENT>().get_label_by_index(alignment % ALIGNMENT_COUNT); }

sttc ::llc::GUI_CONTROL_PALETTE sampleGUIControlPalette(bool disabled, cnst ::llc::SControlState & state) nxpt {
	cnst bool highlighted = state.IsHovered() || state.IsFocused();
	if(state.IsSelected()) {
		if(disabled)          rtrn ::llc::GUI_CONTROL_PALETTE_SELECTED_DISABLED;
		if(state.IsPressed()) rtrn ::llc::GUI_CONTROL_PALETTE_SELECTED_PRESSED;
		if(highlighted)       rtrn ::llc::GUI_CONTROL_PALETTE_SELECTED_HOVER;
		rtrn ::llc::GUI_CONTROL_PALETTE_SELECTED;
	}
	if(disabled)          rtrn ::llc::GUI_CONTROL_PALETTE_DISABLED;
	if(state.IsPressed()) rtrn ::llc::GUI_CONTROL_PALETTE_PRESSED;
	if(highlighted)       rtrn ::llc::GUI_CONTROL_PALETTE_HOVER;
	rtrn ::llc::GUI_CONTROL_PALETTE_NORMAL;
}

sttc ::llc::err_t sampleGUIControlCreate(SSampleGUI & app, ::llc::cid_t & idControl, ::llc::vcst_t text, cnst ::llc::rect2s1_t & area, ::llc::s1_t font = -1, ::llc::ALIGN align = ::llc::ALIGN_TOP_LEFT) {
	if_fail_fe(idControl = ::llc::controlCreate(app.GUI));
	::llc::SControlPlacement & placement = app.GUI.Controls.Placement[idControl];
	placement.Area = area;
	placement.Align = align;
	placement.Margin = {2, 2, 2, 2};
	placement.Border = {3, 3, 3, 3};
	::llc::SControlDraw & draw = app.GUI.Controls.Draw[idControl];
	draw.UseNewPalettes = true;
	draw.ColorMode = ::llc::GUI_COLOR_MODE_Default;
	app.GUI.Controls.Text[idControl].Text = text;
	app.GUI.Controls.Text[idControl].FontSelected = font;
	rtrn 0;
}

sttc void sampleGUIThemeApply(SSampleGUI & app) nxpt {
	::sampleGUIThemeApply(app.GUI, app.Theme);
	for(::llc::u0_t iTheme = 0; iTheme < THEME_COUNT; ++iTheme)
		app.GUI.Controls.SetSelected(app.ControlsTheme[iTheme], app.Theme == iTheme);
}

sttc void sampleGUIStateCardsApply(SSampleGUI & app) nxpt {
	for(::llc::u0_t iState = 0; iState < STATE_COUNT; ++iState) {
		::llc::SControlState & state = app.GUI.Controls.States[app.ControlsState[iState]];
		cnst ::llc::GUI_CONTROL_FLAG updated = (::llc::GUI_CONTROL_FLAG)(state.Flag & ::llc::GUI_CONTROL_FLAG_Updated);
		state.Flag = (::llc::GUI_CONTROL_FLAG)(updated | SAMPLE_GUI_STATE_FLAGS[iState]);
	}
}

sttc ::llc::err_t sampleGUIStateFlagAppend(::llc::string & text, ::llc::vcst_t flag) {
	if(text.size())
		if_fail_fe(text.push_back('+'));
	rtrn ::llc::append_string(text, flag);
}

sttc ::llc::err_t sampleGUIStateDescribe(cnst ::llc::SControlState & state, bool disabled, ::llc::string & text) {
	text.clear();
	if(state.IsSelected()) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Selected)));
	if(state.IsHovered ()) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Hovered )));
	if(state.IsPressed ()) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Pressed )));
	if(state.IsFocused ()) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Focused )));
	if(disabled          ) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Disabled)));
	if(state.IsAction  ()) if_fail_fe(::sampleGUIStateFlagAppend(text, ::llc::get_value_namev(::llc::GUI_CONTROL_FLAG_Action  )));
	if(0 == text.size())
		if_fail_fe(::llc::append_string(text, "NORMAL"));
	rtrn text.size();
}

sttc ::llc::err_t sampleGUIControlTextSetOwned(SSampleGUI & app, ::llc::cid_t idControl, ::llc::astsc_t<512> & storage, ::llc::vcst_t text) {
	if(app.GUI.Controls.Text[idControl].Text == text)
		rtrn 0;
	if_true_fe(text.size() >= storage.size());
	for(::llc::u2_t iCharacter = 0; iCharacter < text.size(); ++iCharacter)
		storage.Storage[iCharacter] = text[iCharacter];
	storage.Storage[text.size()] = 0;
	rtrn ::llc::controlTextSet(app.GUI, idControl, {storage.Storage, text.size()});
}

sttc ::llc::vcst_t sampleGUIControlName(cnst SSampleGUI & app, ::llc::cid_t idControl) {
	if(idControl == app.ControlTitle         ) rtrn "TITLE";
	if(idControl == app.ControlMode          ) rtrn "MODE";
	if(idControl == app.ControlLive          ) rtrn "LIVE CONTROL";
	if(idControl == app.ControlInspector     ) rtrn "GLOBAL INSPECTOR";
	if(idControl == app.ControlHelp          ) rtrn "HELP";
	if(idControl == app.ControlExit          ) rtrn "EXIT";
	if(idControl == app.ControlAlignmentTitle) rtrn "ALIGNMENT TITLE";
	if(idControl == app.ControlAlignmentRoot ) rtrn "ALIGNMENT STAGE";

	rtrn app.GUI.Controls.Text[idControl].Text;
}

sttc ::llc::cid_t sampleGUIHoveredControl(cnst SSampleGUI & app) nxpt {
	for(::llc::u2_t iControl = 0; iControl < app.GUI.Controls.States.size(); ++iControl)
		if(false == ::llc::controlInvalid(app.GUI, (::llc::cid_t)iControl) && app.GUI.Controls.IsHovered((::llc::cid_t)iControl))
			rtrn (::llc::cid_t)iControl;
	rtrn ::llc::CID_INVALID;
}

sttc ::llc::err_t sampleGUIFocusedControlUpdate(SSampleGUI & app) {
	::llc::cid_t idFocusedSet = ::llc::CID_INVALID;
	bool focusedCurrentCleared = false;
	if_fail_fe(app.GUI.Controls.EventQueue.for_each([&](cnst ::llc::pobj<::llc::SEventSystem> & event) -> ::llc::err_t {
		if(0 == event.get_ref() || event->Type != ::llc::SYSTEM_EVENT_GUI)
			rtrn 0;
		rtrn ::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(*event, [&](cnst ::llc::SEView<::llc::EVENT_GUI_CONTROL> & child) {
			if(child.Type != ::llc::EVENT_GUI_CONTROL_StateChange)
				rtrn (::llc::err_t)0;
			::llc::vcu0_t payload = child.Data;
			::llc::SChangeControlState change = {};
			if_fail_fe(::llc::loadPOD(payload, change));
			if(change.Set & ::llc::GUI_CONTROL_FLAG_Focused)
				idFocusedSet = change.Id;
			if(change.Id == app.ControlFocused && (change.Clear & ::llc::GUI_CONTROL_FLAG_Focused))
				focusedCurrentCleared = true;
			rtrn (::llc::err_t)0;
		});
	}));
	if(false == ::llc::controlInvalid(app.GUI, idFocusedSet))
		app.ControlFocused = idFocusedSet;
	else if(focusedCurrentCleared)
		app.ControlFocused = ::llc::CID_INVALID;
	rtrn 0;
}

sttc bool sampleGUIKeyboardEnabled(cnst SSampleGUI & app, ::llc::cid_t idControl) nxpt {
	if(::llc::controlInvalid(app.GUI, idControl))
		rtrn false;
	cnst ::llc::SControlState & state = app.GUI.Controls.States[idControl];
	rtrn 0 != (state.Mask & ::llc::GUI_CONTROL_FLAG_Focused)
		&& 0 == ::llc::controlHidden(app.GUI, idControl)
		&& 0 == ::llc::controlDisabled(app.GUI, idControl)
		;
}

sttc ::llc::cid_t sampleGUIFocusMove(SSampleGUI & app, bool roots, bool reverse) {
	cnst ::llc::cid_t idFocused = app.ControlFocused;
	cnst ::llc::cid_t idParent = roots || ::llc::controlInvalid(app.GUI, idFocused) ? ::llc::CID_INVALID : app.GUI.Controls.States[idFocused].Parent;
	::llc::acid controls = {};
	cnst ::llc::vcid controlsKeyboard = app.ControlsKeyboard;
	if_fail_fe(controlsKeyboard.for_each([&](cnst ::llc::cid_t & idControl) -> ::llc::err_t {
		if(false == ::sampleGUIKeyboardEnabled(app, idControl) || app.GUI.Controls.States[idControl].Parent != idParent)
			rtrn 0;
		rtrn controls.push_back(idControl);
	}));
	if(0 == controls.size())
		rtrn ::llc::CID_INVALID;
	cnst ::llc::err_t iFocused = controls.find(idFocused);
	cnst ::llc::u2_t iOrigin = iFocused >= 0 ? (::llc::u2_t)iFocused : (reverse ? 0U : controls.size() - 1U);
	cnst ::llc::u2_t iNext = reverse ? (iOrigin + controls.size() - 1U) % controls.size() : (iOrigin + 1U) % controls.size();
	cnst ::llc::cid_t idNext = controls[iNext];
	if(false == ::llc::controlInvalid(app.GUI, idFocused) && idFocused != idNext)
		app.GUI.Controls.SetFocused(idFocused, false);
	app.GUI.Controls.SetFocused(idNext, true);
	app.ControlFocused = idNext;
	rtrn idNext;
}

sttc ::llc::err_t sampleGUIKeyboardUpdate(SSampleGUI & app) {
	if_fail_fe(::sampleGUIFocusedControlUpdate(app));
	::llc::cid_t idFocused = app.ControlFocused;
	if(app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Tab)) {
		cnst bool roots = 0 != app.Window.Input->KeyboardCurrent.KeyState[::llc::SYSTEM_KEY_Control];
		cnst bool reverse = 0 != app.Window.Input->KeyboardCurrent.KeyState[::llc::SYSTEM_KEY_Shift];
		idFocused = ::sampleGUIFocusMove(app, roots, reverse);
	}
	cnst ::llc::vcid controlsKeyboard = app.ControlsKeyboard;
	if(::llc::controlInvalid(app.GUI, idFocused) || controlsKeyboard.find(idFocused) < 0 || false == ::sampleGUIKeyboardEnabled(app, idFocused))
		rtrn 0;
	if(app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Enter))
		app.GUI.Controls.SetAction(idFocused, true);
	if(app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Space))
		app.GUI.Controls.SetSelected(idFocused, false == app.GUI.Controls.IsSelected(idFocused));
	rtrn 0;
}

sttc ::llc::err_t sampleGUILiveTextUpdate(SSampleGUI & app) {
	cnst ::llc::SControlState & state = app.GUI.Controls.States[app.ControlLive];
	cnst bool disabled = 0 != ::llc::controlDisabled(app.GUI, app.ControlLive);
	::llc::string stateText = {};
	if_fail_fe(::sampleGUIStateDescribe(state, disabled, stateText));
	cnst ::llc::GUI_CONTROL_PALETTE palette = ::sampleGUIControlPalette(disabled, state);
	cnst ::llc::vcst_t paletteName = ::llc::get_value_namev(palette);
	cnst ::llc::s1_t paletteSlot = app.GUI.Controls.Draw[app.ControlLive].Palettes[palette];
	::llc::astsc_t<512> text = {};
	cnst ::llc::err_t length = ::llc::sprintf_s(text.Storage, "LIVE | STATE:%.*s | PALETTE:%.*s [%i] | CLICK TO TOGGLE SELECTED", (int)stateText.size(), stateText.begin(), (int)paletteName.size(), paletteName.begin(), paletteSlot);
	if_fail_fe(length);
	rtrn ::sampleGUIControlTextSetOwned(app, app.ControlLive, app.TextLive, {text.Storage, (::llc::u2_t)length});
}

sttc ::llc::err_t sampleGUIInspectorTextUpdate(SSampleGUI & app, ::llc::cid_t idHovered) {
	cnst ::llc::vcst_t themeName = ::sampleGUIThemeName(app.Theme);
	cnst ::llc::vcst_t modeName = app.GUI.ColorModeDefault == ::llc::GUI_COLOR_MODE_3D ? ::llc::vcst_t{"3D"} : ::llc::vcst_t{"FLAT"};
	::llc::astsc_t<512> text = {};
	::llc::err_t length = 0;
	if(::llc::controlInvalid(app.GUI, idHovered))
		length = ::llc::sprintf_s(text.Storage, "GUI | THEME:%.*s | MODE:%.*s | HOVER:NONE", (int)themeName.size(), themeName.begin(), (int)modeName.size(), modeName.begin());
	else {
		cnst ::llc::SControlState & state = app.GUI.Controls.States[idHovered];
		cnst bool disabled = 0 != ::llc::controlDisabled(app.GUI, idHovered);
		::llc::string stateText = {};
		if_fail_fe(::sampleGUIStateDescribe(state, disabled, stateText));
		cnst ::llc::GUI_CONTROL_PALETTE palette = ::sampleGUIControlPalette(disabled, state);
		cnst ::llc::vcst_t paletteName = ::llc::get_value_namev(palette);
		cnst ::llc::vcst_t controlName = ::sampleGUIControlName(app, idHovered);
		cnst ::llc::vcst_t controlAlignName = ::llc::get_value_namev(app.GUI.Controls.Placement[idHovered].Align);
		cnst ::llc::vcst_t textAlignName = ::llc::get_value_namev(app.GUI.Controls.Text[idHovered].Align);
		cnst ::llc::s1_t paletteSlot = app.GUI.Controls.Draw[idHovered].Palettes[palette];
		length = ::llc::sprintf_s(text.Storage, "GUI | THEME:%.*s | MODE:%.*s | HOVER #%i %.*s | STATE:%.*s | PALETTE:%.*s [%i] | ALIGN:%.*s / TEXT:%.*s", (int)themeName.size(), themeName.begin(), (int)modeName.size(), modeName.begin(), idHovered, (int)controlName.size(), controlName.begin(), (int)stateText.size(), stateText.begin(), (int)paletteName.size(), paletteName.begin(), paletteSlot, (int)controlAlignName.size(), controlAlignName.begin(), (int)textAlignName.size(), textAlignName.begin());
	}
	if_fail_fe(length);
	rtrn ::sampleGUIControlTextSetOwned(app, app.ControlInspector, app.TextInspector, {text.Storage, (::llc::u2_t)length});
}

::llc::err_t sampleGUISetup(SSampleGUI & app) {
	app.GUI.SelectedFont = 2;
	app.GUI.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	if_fail_fe(::sampleGUIResourcesCreate(app.GUI));

	if_fail_fe(::sampleGUIControlCreate(app, app.ControlTitle, "LLC GUI CONTROL PALETTES AND STATES", {{24, 18}, {650, 42}}, 3));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlMode, "Mode: 3D", {{742, 18}, {184, 42}}, 2));
	for(::llc::u0_t iTheme = 0; iTheme < THEME_COUNT; ++iTheme) {
		if_fail_fe(::sampleGUIControlCreate(app, app.ControlsTheme[iTheme], ::sampleGUIThemeText(iTheme), {{(::llc::s1_t)(24 + 226 * iTheme), 76}, {206, 40}}, 2));
	}

	for(::llc::u0_t iState = 0; iState < STATE_COUNT; ++iState) {
		cnst ::llc::s1_t x = (::llc::s1_t)(24 + 226 * (iState % 4));
		cnst ::llc::s1_t y = (::llc::s1_t)(140 + 88 * (iState / 4));
		if_fail_fe(::sampleGUIControlCreate(app, app.ControlsState[iState], SAMPLE_GUI_STATE_LABELS[iState], {{x, y}, {206, 68}}, 2));
	}
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlLive, "LIVE", {{24, 138}, {884, 64}}, 2, ::llc::ALIGN_BOTTOM_LEFT));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlInspector, "GUI | HOVER:NONE", {{24, 68}, {884, 56}}, 1, ::llc::ALIGN_BOTTOM_LEFT));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlHelp, "TAB/SHIFT+TAB LEVEL | CTRL+TAB ROOTS | ENTER ACTIVATE | SPACE SELECT | ESC CLOSE", {{136, 18}, {772, 36}}, 1, ::llc::ALIGN_BOTTOM_LEFT));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlExit, "EXIT", {{24, 18}, {96, 36}}, 2, ::llc::ALIGN_BOTTOM_LEFT));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlAlignmentTitle, "CONTROL ALIGNMENT / OPPOSITE TEXT ALIGNMENT", {{24, 18}, {332, 42}}, 1, ::llc::ALIGN_TOP_RIGHT));
	if_fail_fe(::sampleGUIControlCreate(app, app.ControlAlignmentRoot, "", {{24, 76}, {332, 446}}, -1, ::llc::ALIGN_TOP_RIGHT));
	for(::llc::u0_t iAlignment = 0; iAlignment < ALIGNMENT_COUNT; ++iAlignment) {
		if_fail_fe(::sampleGUIControlCreate(app, app.ControlsAlignment[iAlignment], ::sampleGUIAlignmentText(iAlignment), {{0, 0}, {108, 58}}, 1, ::sampleGUIControlAlignment(iAlignment)));
		app.GUI.Controls.Text[app.ControlsAlignment[iAlignment]].Align = ::sampleGUITextAlignment(iAlignment);
		if_fail_fe(::llc::controlSetParent(app.GUI, app.ControlsAlignment[iAlignment], app.ControlAlignmentRoot));
		app.ControlsKeyboard[6 + iAlignment] = app.ControlsAlignment[iAlignment];
	}
	app.ControlsKeyboard[0] = app.ControlMode;
	for(::llc::u0_t iTheme = 0; iTheme < THEME_COUNT; ++iTheme) {
		app.ControlsKeyboard[1 + iTheme] = app.ControlsTheme[iTheme];
	}
	app.ControlsKeyboard[4] = app.ControlLive;
	app.ControlsKeyboard[5] = app.ControlExit;

	::sampleGUIThemeApply(app);
	::sampleGUIStateCardsApply(app);
	if_fail_fe(::sampleGUILiveTextUpdate(app));
	if_fail_fe(::sampleGUIInspectorTextUpdate(app, ::llc::CID_INVALID));
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIUpdate(SSampleGUI & app, bool systemRequestedExit) {
	if(systemRequestedExit || app.Window.Closed || app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::sampleGUIKeyboardUpdate(app));
	if(app.GUI.Controls.IsAction(app.ControlExit))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.GUI.Controls.IsAction(app.ControlMode))
		app.GUI.ColorModeDefault = app.GUI.ColorModeDefault == ::llc::GUI_COLOR_MODE_3D ? ::llc::GUI_COLOR_MODE_Flat : ::llc::GUI_COLOR_MODE_3D;
	for(::llc::u0_t iTheme = 0; iTheme < THEME_COUNT; ++iTheme)
		if(app.GUI.Controls.IsAction(app.ControlsTheme[iTheme]))
			app.Theme = iTheme;
	if(app.GUI.Controls.IsAction(app.ControlLive))
		app.GUI.Controls.SetSelected(app.ControlLive, false == app.GUI.Controls.IsSelected(app.ControlLive));
	cnst ::llc::cid_t idHovered = ::sampleGUIHoveredControl(app);
	if_fail_fe(::llc::controlTextSet(app.GUI, app.ControlMode, app.GUI.ColorModeDefault == ::llc::GUI_COLOR_MODE_3D ? ::llc::vcst_t{"Mode: 3D"} : ::llc::vcst_t{"Mode: Flat"}));
	::sampleGUIThemeApply(app);
	::sampleGUIStateCardsApply(app);
	if_fail_fe(::sampleGUILiveTextUpdate(app));
	if_fail_fe(::sampleGUIInspectorTextUpdate(app, idHovered));
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIDraw(SSampleGUI & app, ::llc::g8bgra target) {
	if_fail_fe(target.fill(::llc::SColorBGRA{16, 14, 12}));
	rtrn ::llc::guiDraw(app.GUI, target);
}

#define LLC_SAMPLE_GUI_TITLE "LLC GUI palettes, states and alignment"

stct SApplication {
	::llc::SFramework	Framework;
	SSampleGUI			Sample;

	SApplication(::llc::SRuntimeValues & runtimeValues)
		: Framework(runtimeValues, {}), Sample(Framework.RootWindow, *Framework.GUI) {
		if_fail_e(::llc::rasterFontDefaults(Sample.Engine.Scene->Graphics->Fonts));
	}
};

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 540};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	rtrn ::sampleGUISetup(app.Sample);
}

::llc::err_t cleanup(SApplication & app) {
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t result = ::llc::updateFramework(app.Framework);
	if(result)
		rtrn result;
	cnst ::llc::err_t resultSample = ::sampleGUIUpdate(app.Sample, false);
	::llc::sleep(1);
	rtrn resultSample;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	rtrn ::sampleGUIDraw(app.Sample, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_SAMPLE_GUI_TITLE)
