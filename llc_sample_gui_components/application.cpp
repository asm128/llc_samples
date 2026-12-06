#include "application.h"

#include "llc_app_impl.h"
#include "llc_apod_serialize.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_runtime.h"
#include "llc_system_key.h"

#include <limits.h>

#define LLC_SAMPLE_GUI_COMPONENTS_TITLE "LLC GUI components"

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_SAMPLE_GUI_COMPONENTS_TITLE)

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
	if(::llc::controlInvalid(gui.Controls, idControl))
		rtrn;
	::llc::SControlDraw & draw = gui.Controls.Draw[idControl];
	draw.UseNewPalettes = true;
	for(::llc::u0_t iState = 0; iState < ::llc::GUI_CONTROL_PALETTE_COUNT; ++iState)
		draw.Palettes[iState] = (::llc::s1_t)((theme % SAMPLE_GUI_THEME_COUNT) * ::llc::GUI_CONTROL_PALETTE_COUNT + iState);
}

stxp ::llc::n2s1_t sampleDragDelta(::llc::ALIGN align, ::llc::n2s1_t delta) {
	if(::llc::bit_false(align, ::llc::ALIGN_HCENTER) && ::llc::bit_true(align, ::llc::ALIGN_RIGHT))
		delta.x = -delta.x;
	if(::llc::bit_false(align, ::llc::ALIGN_VCENTER) && ::llc::bit_true(align, ::llc::ALIGN_BOTTOM))
		delta.y = -delta.y;
	rtrn delta;
}

static_assert(::sampleDragDelta(::llc::ALIGN_CENTER_BOTTOM, {3, 5}) == ::llc::n2s1_t{ 3, -5});
static_assert(::sampleDragDelta(::llc::ALIGN_TOP_RIGHT   , {3, 5}) == ::llc::n2s1_t{-3,  5});
static_assert(::sampleDragDelta(::llc::ALIGN_CENTER      , {3, 5}) == ::llc::n2s1_t{ 3,  5});
static_assert(::sampleDragDelta(::llc::ALIGN_BOTTOM_LEFT , {3, 5}) == ::llc::n2s1_t{ 3, -5});

sttc ::llc::err_t sampleVirtualKeyboardUpdate(SApplication & app, ::llc::SGUI & gui, cnst ::llc::SInput & input, bool & dragCanceled) {
	dragCanceled = false;
	cnst ::llc::cid_t idKeyboard = app.InputBox.VirtualKeyboard.IdRoot;
	cnst ::llc::cid_t idInputBox = app.InputBox.IdRoot;
	::llc::SControlPlacement & placement = gui.Controls.Placement[idInputBox];
	if(input.ButtonUp(0)) {
		app.InputBoxDragging = false;
		app.InputBoxDragCanceled = false;
	}
	if(app.InputBoxDragging && (input.KeyDown(::llc::SYSTEM_KEY_Escape) || input.ButtonDown(1))) {
		placement.Area.Offset = app.InputBoxDragOrigin;
		app.InputBoxDragging = false;
		app.InputBoxDragCanceled = true;
		dragCanceled = true;
		rtrn ::llc::controlMetricsInvalidate(gui.Controls, idInputBox);
	}
	if(false == app.InputBoxDragging && false == app.InputBoxDragCanceled && input.MouseCurrent.ButtonState[0] && gui.Controls.IsPressed(idKeyboard)) {
		app.InputBoxDragOrigin = placement.Area.Offset;
		app.InputBoxDragging = true;
	}
	if(false == app.InputBoxDragging || (0 == input.MouseCurrent.Deltas.x && 0 == input.MouseCurrent.Deltas.y))
		rtrn 0;
	cnst ::llc::n2f3_t scale = gui.Zoom.DPI * gui.Zoom.ZoomLevel;
	if_zero_fef(scale.x && scale.y, "Invalid GUI scale:{%f, %f}.", scale.x, scale.y);
	cnst ::llc::n2s1_t delta = ::sampleDragDelta(placement.Align, ::llc::n2s2_t{input.MouseCurrent.Deltas.x, input.MouseCurrent.Deltas.y}.f3().GetScaled(1.0 / scale.x, 1.0 / scale.y).s1());
	placement.Area.Offset += delta;
	rtrn ::llc::controlMetricsInvalidate(gui.Controls, idInputBox);
}

sttc void sampleGUIComponentsImageUpdate(::llc::img8bgra & image, ::llc::u0_t theme, ::llc::u2_t frameIndex) nxpt {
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

sttc ::llc::err_t sampleGUIComponentsCreate(SApplication & app, ::llc::SGUI & gui, ::llc::u0_t iViewport, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area) {
	if_true_fe(iViewport >= app.Viewports.size());
	::llc::SViewport & viewport = app.Viewports[iViewport];
	if_fail_fe(::llc::viewportInitialize(gui, viewport));
	if_fail_fe(::llc::controlSetParent(gui.Controls, viewport.IdControl, app.Desktop));
	::llc::SControlPlacement & root = gui.Controls.Placement[viewport.IdControl];
	root.Area = area;
	root.Border = {3, 3, 3, 3};
	cnst ::llc::cid_t idTitle = viewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE];
	cnst ::llc::cid_t idClient = viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	gui.Controls.Text[idTitle].Text = title;
	gui.Controls.Text[idTitle].FontSelected = 2;
	gui.Controls.Placement[idTitle].Border = {2, 2, 2, 2};
	gui.Controls.Placement[idClient].Border = {1, 1, 1, 1};
	::sampleGUIControlThemeApply(gui, viewport.IdControl, iViewport);
	for(::llc::u0_t iControl = 0; iControl < viewport.IdControls.size(); ++iControl)
		::sampleGUIControlThemeApply(gui, viewport.IdControls[iControl], iViewport);
	rtrn ::llc::controlMetricsInvalidate(gui.Controls, viewport.IdControl);
}

sttc ::llc::err_t sampleGUIComponentsPerformanceUpdate(SApplication & app, ::llc::SGUI & gui, double secondsLastFrame) {
	if(secondsLastFrame <= 0)
		rtrn 0;
	cnst ::llc::err_t textLength = ::llc::sprintf_s(app.PerformanceText.Storage, "FPS %.2f    Frame %.2f ms", 1.0 / secondsLastFrame, secondsLastFrame * 1000.0);
	if_fail_fe(textLength);
	gui.Controls.Text[app.Performance].Text = {app.PerformanceText.Storage, (::llc::u2_t)textLength};
	gui.Controls.SetUpdated(app.Performance, false);
	rtrn 0;
}

sttc ::llc::cid_t sampleGUIComponentsControlCreate(SApplication & app, ::llc::SGUI & gui, ::llc::vcst_t text, cnst ::llc::rect2s1_t & area) {
	cnst ::llc::cid_t idControl = ::llc::controlCreateChild(gui, app.ComponentsPanel);
	if(idControl < 0)
		rtrn idControl;
	::llc::SControlPlacement & placement = gui.Controls.Placement[idControl];
	placement.Area = area;
	placement.Margin = {1, 1, 1, 1};
	placement.Border = {2, 2, 2, 2};
	gui.Controls.Text[idControl].Align = ::llc::ALIGN_CENTER;
	gui.Controls.Text[idControl].FontSelected = 2;
	if(::llc::failed(::llc::controlTextSet(gui.Controls, idControl, text))) {
		::llc::controlDelete(gui.Controls, idControl);
		rtrn -1;
	}
	rtrn idControl;
}

sttc ::llc::err_t sampleGUIComponentsKeyboardAppend(SApplication & app) {
	if_fail_fe(app.ControlsKeyboard.push_back(app.CheckBox.IdControl));
	if_fail_fe(app.ControlsKeyboard.push_back(app.SliderHorizontal.IdRoot));
	if_fail_fe(app.ControlsKeyboard.push_back(app.SliderVertical.IdRoot));
	if_fail_fe(app.ControlsKeyboard.push_back(app.ControlEdit));
	if_fail_fe(app.InputBox.VirtualKeyboard.IdKeys.for_each([&app](cnst ::llc::cid_t & idControl) { rtrn app.ControlsKeyboard.push_back(idControl); }));
	rtrn app.ControlsKeyboard.push_back(app.ControlExit);
}

sttc void sampleGUIComponentsThemeApply(SApplication & app, ::llc::SGUI & gui) nxpt {
	::sampleGUIControlThemeApply(gui, app.CheckBox.IdControl, 0);
	::sampleGUIControlThemeApply(gui, app.SliderHorizontal.IdRoot, 1);
	::sampleGUIControlThemeApply(gui, app.SliderHorizontal.IdThumb, 1);
	::sampleGUIControlThemeApply(gui, app.SliderVertical.IdRoot, 2);
	::sampleGUIControlThemeApply(gui, app.SliderVertical.IdThumb, 2);
	::sampleGUIControlThemeApply(gui, app.ControlEdit, 0);
	::sampleGUIControlThemeApply(gui, app.ControlExit, 1);
	::sampleGUIControlThemeApply(gui, app.InputBox.IdRoot, 2);
	::sampleGUIControlThemeApply(gui, app.InputBox.IdText, 2);
	::sampleGUIControlThemeApply(gui, app.InputBox.VirtualKeyboard.IdRoot, 2);
	app.InputBox.VirtualKeyboard.IdKeys.for_each([&gui](cnst ::llc::cid_t & idControl) { ::sampleGUIControlThemeApply(gui, idControl, 2); rtrn 0; });
}

sttc ::llc::err_t sampleGUIComponentsControlsSetup(SApplication & app, ::llc::SGUI & gui) {
	app.ComponentsPanel = ::llc::controlCreateChild(gui, app.Desktop);
	if_true_fe(app.ComponentsPanel < 0);
	::llc::SControlPlacement & panelPlacement = gui.Controls.Placement[app.ComponentsPanel];
	panelPlacement.Area = {{18, 18}, {500, 112}};
	panelPlacement.Align = ::llc::ALIGN_BOTTOM_LEFT;
	panelPlacement.Margin = {};
	panelPlacement.Border = {};
	gui.Controls.Draw[app.ComponentsPanel].NoBorder = true;
	gui.Controls.Draw[app.ComponentsPanel].NoClient = true;
	::sampleGUIControlThemeApply(gui, app.ComponentsPanel, 2);

	if_fail_fe(::llc::checkBoxCreate(app.CheckBox, gui, app.ComponentsPanel, {{0, 0}, {32, 32}}));
	cnst ::llc::cid_t idCheckBoxLabel = ::sampleGUIComponentsControlCreate(app, gui, "CHECK BOX | ENTER / SPACE", {{38, 0}, {212, 32}});
	if_true_fe(idCheckBoxLabel < 0);
	gui.Controls.Draw[idCheckBoxLabel].NoBorder = true;
	gui.Controls.Draw[idCheckBoxLabel].NoClient = true;
	gui.Controls.Text[idCheckBoxLabel].Align = ::llc::ALIGN_CENTER_LEFT;
	::sampleGUIControlThemeApply(gui, idCheckBoxLabel, 0);

	if_fail_fe(::llc::sliderCreate(app.SliderHorizontal, gui, app.ComponentsPanel, {{0, 40}, {250, 30}}, false, 35));
	if_fail_fe(::llc::sliderCreate(app.SliderVertical, gui, app.ComponentsPanel, {{260, 0}, {40, 108}}, true, 65));

	app.ControlEdit = ::sampleGUIComponentsControlCreate(app, gui, "EDIT TEXT / CP437 KEYBOARD", {{310, 0}, {190, 32}});
	if_true_fe(app.ControlEdit < 0);
	app.ControlExit = ::sampleGUIComponentsControlCreate(app, gui, "EXIT", {{310, 40}, {190, 32}});
	if_true_fe(app.ControlExit < 0);

	if_fail_fe(::llc::inputBoxCreate(app.InputBox, gui, app.Desktop));
	gui.Controls.Placement[app.InputBox.IdRoot].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Placement[app.InputBox.IdRoot].Area.Offset.y = 70;
	gui.Controls.Text[app.InputBox.IdText].FontSelected = 2;
	if_fail_fe(::sampleGUIComponentsKeyboardAppend(app));
	::sampleGUIComponentsThemeApply(app, gui);
	rtrn 0;
}

sttc ::llc::err_t sampleGUIComponentsSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 2;
	gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	if_fail_fe(::sampleGUIResourcesCreate(gui));
	app.Desktop = ::llc::controlCreate(gui);
	if_true_fe(app.Desktop < 0);
	gui.Controls.Draw[app.Desktop].NoBorder = true;
	gui.Controls.Draw[app.Desktop].NoClient = true;
	gui.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	::sampleGUIControlThemeApply(gui, app.Desktop, 2);
	app.Help = ::llc::controlCreateChild(gui, app.Desktop);
	if_true_fe(app.Help < 0);
	gui.Controls.Placement[app.Help].Area = {{18, 18}, {1040, 42}};
	gui.Controls.Placement[app.Help].Border = {2, 2, 2, 2};
	gui.Controls.Placement[app.Help].Margin = {1, 1, 1, 1};
	gui.Controls.Text[app.Help].Text = "DRAG / CLICK TITLE TO FOLD VIEWPORTS | TAB / SHIFT+TAB FOCUS | ENTER / SPACE ACTIVATE | ARROWS / PAGE / HOME / END SLIDE | ESC CLOSES / EXITS";
	gui.Controls.Text[app.Help].Align = ::llc::ALIGN_CENTER_LEFT;
	gui.Controls.Text[app.Help].FontSelected = 1;
	::sampleGUIControlThemeApply(gui, app.Help, 2);
	if_fail_fe(::sampleGUIComponentsCreate(app, gui, 0, "AZURE CPU SURFACE", {{80, 92}, {420, 250}}));
	if_fail_fe(::sampleGUIComponentsCreate(app, gui, 1, "AMBER CPU SURFACE", {{408, 184}, {430, 280}}));
	if_fail_fe(::sampleGUIComponentsCreate(app, gui, 2, "MONO CPU SURFACE", {{754, 104}, {360, 230}}));
	if_fail_fe(::llc::controlToFront(gui.Controls, app.Viewports[2].IdControl));
	if_fail_fe(::sampleGUIComponentsControlsSetup(app, gui));
	app.Performance = ::llc::controlCreate(gui);
	if_true_fe(app.Performance < 0);
	gui.Controls.Placement[app.Performance].Area = {{0, 14}, {360, 36}};
	gui.Controls.Placement[app.Performance].Align = ::llc::ALIGN_CENTER_BOTTOM;
	gui.Controls.Placement[app.Performance].Border = {1, 1, 1, 1};
	gui.Controls.Placement[app.Performance].Margin = {1, 1, 1, 1};
	gui.Controls.Text[app.Performance].Text = "FPS --    Frame -- ms";
	gui.Controls.Text[app.Performance].FontSelected = 2;
	::sampleGUIControlThemeApply(gui, app.Performance, 2);
	rtrn 0;
}

sttc ::llc::err_t sampleGUIComponentsUpdate(SApplication & app, double secondsLastFrame) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::llc::SInput & input = *app.Framework.RootWindow.Input;
	::llc::TQueueSystemEvent & eventQueue = app.Framework.RootWindow.EventQueue;
	cnst bool editingAtFrameStart = app.InputBox.Editing;
	if_fail_fe(::llc::checkBoxUpdate(app.CheckBox, gui));
	if_fail_fe(::llc::sliderUpdate(app.SliderHorizontal, gui, input));
	if_fail_fe(::llc::sliderUpdate(app.SliderVertical, gui, input));
	if(gui.Controls.IsAction(app.ControlEdit))
		app.InputBox.Edit(gui, true);
	if(editingAtFrameStart) {
		bool dragCanceled = false;
		if_fail_fe(::sampleVirtualKeyboardUpdate(app, gui, input, dragCanceled));
		if(false == dragCanceled) {
			cnst ::llc::err_t inputResult = app.InputBox.Update(gui, app.InputBox.VirtualKeyboard, eventQueue, app.ControlsKeyboard);
			if_fail_fe(inputResult);
			if(INT_MAX == inputResult)
				app.InputBox.Edit(gui, false);
		}
	}
	else if(input.KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(gui.Controls.IsAction(app.ControlExit))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::sampleGUIComponentsPerformanceUpdate(app, gui, secondsLastFrame));
	for(::llc::u0_t iViewport = 0; iViewport < app.Viewports.size(); ++iViewport) {
		::llc::SViewport & viewport = app.Viewports[iViewport];
		cnst ::llc::cid_t idClose = viewport.IdControls[::llc::VIEWPORT_CONTROL_CLOSE];
		if(gui.Controls.IsAction(idClose))
			gui.Controls.SetHidden(viewport.IdControl, true);
	}
	rtrn 0;
}

sttc ::llc::err_t sampleGUIComponentsDraw(SApplication & app, ::llc::g8bgra target) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(target.fill(::llc::SColorBGRA{16, 14, 12}));
	for(::llc::u0_t iViewport = 0; iViewport < SAMPLE_GUI_COMPONENTS_COUNT; ++iViewport) {
		cnst ::llc::cid_t idClient = app.Viewports[iViewport].IdControls[::llc::VIEWPORT_CONTROL_TARGET];
		cnst ::llc::n2u2_t imageSize = gui.Controls.Area[idClient].Client.Global.Size.u2();
		if(app.ClientImages[iViewport].metrics() != imageSize)
			if_fail_fe(app.ClientImages[iViewport].resize(imageSize));
		::sampleGUIComponentsImageUpdate(app.ClientImages[iViewport], iViewport, app.FrameIndex);
		gui.Controls.Views[idClient] = app.ClientImages[iViewport].View;
		gui.Controls.Images[idClient].ImageAlign = ::llc::ALIGN_CENTER;
	}
	rtrn ::llc::guiDraw(gui, target);
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::llc::rasterFontDefaults(app.Engine.Scene->Graphics->Fonts));
	rtrn ::sampleGUIComponentsSetup(app);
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
	cnst ::llc::err_t resultSample = ::sampleGUIComponentsUpdate(app, app.Framework.FrameInfo.Seconds.LastFrame);
	::llc::sleep(1);
	rtrn resultSample;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	cnst ::llc::err_t result = ::sampleGUIComponentsDraw(app, window.BackBuffer->Color.View);
	++app.FrameIndex;
	rtrn result;
}

