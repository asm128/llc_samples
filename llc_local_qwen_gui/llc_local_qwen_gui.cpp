#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_control_list.h"
#include "../llc_local_console.h"
#include "../llc_qwen_session.h"
#include <climits>
#include <mutex>
#include <string>
#include <thread>

stct SQwenWork {
	::std::mutex Mutex;
	::std::thread Thread;
	::llc::pobj<SQwenSession> Session = {};
	::std::string Result = {};
	bool Busy = false, Complete = false;
};

stct SApplication {
	::llc::SFramework Framework;
	SLocalConsole Console;
	::llc::SInputBox Input = {};
	SQwenWork Work = {};
	::llc::cid_t Viewport = ::llc::CID_INVALID;
	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}), Console(*Framework.GUI) {}
};

sttc ::llc::err_t qwenSubmit(SApplication & app, ::llc::vcst_t text) {
	{
		::std::lock_guard lock(app.Work.Mutex);
		if(app.Work.Busy)
			rtrn ::consoleWrite(app.Console, "Qwen is still working.");
		app.Work.Busy = true;
		app.Work.Complete = false;
	}
	if(app.Work.Thread.joinable())
		app.Work.Thread.join();
	cnst ::std::string command(text.begin(), text.end());
	app.Work.Thread = ::std::thread([&work = app.Work, command]() {
		::std::string message;
		::llc::err_t result = -1;
		try {
			cnst ::llc::vcst_t request = {command.data(), (::llc::u2_t)command.size()};
			if(command.starts_with("/model ")) {
				::llc::pobj<SQwenSession> candidate = {};
				if(candidate.create()) {
					result = ::qwenSessionLoad(*candidate, {request.begin() + 7, request.size() - 7});
					if(!::llc::failed(result)) { work.Session = candidate; message = "Qwen model loaded."; }
				}
			}
			else if(command == "/clear" && work.Session) {
				result = ::qwenSessionClear(*work.Session);
				if(!::llc::failed(result)) message = "Conversation cleared.";
			}
			else if(work.Session) {
				::llc::string response = {};
				result = ::qwenSessionGenerate(*work.Session, request, response);
				if(!::llc::failed(result)) { message = "Qwen: "; message.append(response.begin(), response.size()); }
			}
			else message = "Load a GGUF with /model PATH_TO_GGUF first.";
		}
		catch(...) { result = -1; }
		if(message.empty()) message = "Qwen request failed (" + ::std::to_string(result) + ").";
		::std::lock_guard lock(work.Mutex);
		work.Result = ::std::move(message);
		work.Complete = true;
		work.Busy = false;
	});
	rtrn ::consoleWrite(app.Console, command.starts_with("/model ") ? ::llc::vcst_t{"Loading GGUF model..."} : ::llc::vcst_t{"Qwen working..."});
}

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
	if_fail_fe(::llc::controlTextSet(gui, app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_TITLE_LABEL, "Local Qwen"));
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
	if_fail_fe(::consoleWrite(app.Console, "Use /model PATH_TO_GGUF to load a local model, then type a message. /clear resets the chat."));
	rtrn ::llc::guiUpdateMetrics(gui, window.Size, true);
}

::llc::err_t cleanup(SApplication & app) {
	if(app.Work.Thread.joinable())
		app.Work.Thread.join();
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
	::std::string completed = {};
	{
		::std::lock_guard lock(app.Work.Mutex);
		if(app.Work.Complete) { completed = ::std::move(app.Work.Result); app.Work.Complete = false; }
	}
	if(!completed.empty())
		if_fail_fe(::consoleWrite(app.Console, {completed.data(), (::llc::u2_t)completed.size()}));
	::llc::acid processable = {};
	if_fail_fe(::llc::guiGetProcessableControls(gui, processable));
	cnst ::llc::err_t inputResult = app.Input.Update(gui, app.Input.VirtualKeyboard, app.Framework.RootWindow.EventQueue, processable);
	if_fail_fe(inputResult);
	if(inputResult == INT_MAX && app.Input.Text.size()) {
		if_fail_fe(::qwenSubmit(app, app.Input.Text));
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

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC Local Qwen")
