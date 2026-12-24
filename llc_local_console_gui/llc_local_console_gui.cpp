#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_control_list.h"
#include "../llc_local_console.h"
#include <climits>

stct SApplication {
	::llc::SFramework Framework;
	SLocalConsole Console;
	::llc::SInputBox Input = {};
	::llc::cid_t Viewport = ::llc::CID_INVALID;
	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}), Console(*Framework.GUI) {}
};

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {960, 600};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	app.Framework.Settings.GUIZoom = false;
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 7;
	cnst ::llc::cid_t desktop = ::llc::createScreenLayout(gui);
	if_fail_fe(desktop);
	if_fail_fe(::llc::viewportCreate(gui, app.Viewport, desktop));
	app.Console.Target = app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_TARGET;
	app.Console.BottomInset = 28;
	gui.Controls.Placement[app.Viewport].Area = {{20, 20}, {920, 550}};
	gui.Controls.Placement[app.Console.Target].Area.Size = {908, 516};
	if_fail_fe(::llc::controlTextSet(gui, app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_TITLE_LABEL, "Local console"));
	::llc::aobj<::llc::vcst_t> labels = {};
	if_fail_fe(labels.resize(app.Console.ConsoleControls.size()));
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Margin = {3, 1, 3, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, {labels.begin(), labels.size()}, app.Console.Target, row, ::llc::ALIGN_CENTER_LEFT, app.Console.ConsoleControls));
	if_fail_fe(::llc::inputBoxCreate(app.Input, gui, app.Viewport));
	gui.Controls.Placement[app.Input.IdRoot].Area = {{6, 6}, {880, 22}};
	gui.Controls.Placement[app.Input.IdRoot].Align = ::llc::ALIGN_BOTTOM_LEFT;
	gui.Controls.Placement[app.Input.IdText].Area.Size = {880, 22};
	gui.Controls.SetHidden(app.Input.VirtualKeyboard.IdRoot, true);
	app.Input.MaxLength = 4096;
	if_fail_fe(app.Input.Edit(gui, true));
	if_fail_fe(::consoleBrokerSetup(app.Console));
	if_fail_fe(::consoleBrokerStart(app.Console));
	if_fail_fe(::consoleWrite(app.Console, "Local console ready. Type a command and press Enter."));
	rtrn ::llc::guiUpdateMetrics(gui, window.Size, true);
}

::llc::err_t cleanup(SApplication & app) {
	if_fail_w(::consoleBrokerStop(app.Console));
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t frameworkResult = ::llc::updateFramework(app.Framework);
	if(frameworkResult)
		rtrn frameworkResult;
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsAction(app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_CLOSE))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::consoleUpdate(app.Console));
	::llc::acid processable = {};
	if_fail_fe(::llc::guiGetProcessableControls(gui, processable));
	cnst ::llc::err_t inputResult = app.Input.Update(gui, app.Input.VirtualKeyboard, app.Framework.RootWindow.EventQueue, processable);
	if_fail_fe(inputResult);
	if(inputResult == INT_MAX && app.Input.Text.size()) {
		if_fail_fe(::consoleBrokerRun(app.Console, app.Input.Text));
		if_fail_fe(app.Input.SetText(gui, {}));
	}
	cnst ::llc::s2_t wheel = app.Framework.RootWindow.Input->MouseCurrent.Deltas.z;
	if(wheel && ::llc::in_range(gui.CursorPos.s1(), gui.Controls.Area[app.Console.Target].Total.Global)) {
		cnst ::llc::u2_t maximum = app.Console.ConsoleLines.size();
		app.Console.ScrollOffset = wheel > 0 ? ::llc::min(maximum, app.Console.ScrollOffset + 5) : app.Console.ScrollOffset > 5 ? app.Console.ScrollOffset - 5 : 0;
	}
	if_fail_fe(::consoleRowsRefresh(app.Console));
	if_fail_fe(::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, false));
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

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC Local Console")
