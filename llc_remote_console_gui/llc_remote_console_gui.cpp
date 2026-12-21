#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_control_list.h"
#include "llc_client_app.h"
#include "llc_process_event.h"
#include "llc_connection.h"
#include "llc_tcpip.h"
#include "../llc_local_console.h"
#include <climits>
#include <cstring>

stct SApplication {
	::llc::SFramework Framework;
	SLocalConsole Console;
	::llc::SClient Client = {};
	::llc::string RemoteHost = {}, RemotePort = {};
	::llc::string StatusText = {};
	::llc::SInputBox Input = {};
	::llc::cid_t Viewport = ::llc::CID_INVALID;
	::llc::cid_t Connect = ::llc::CID_INVALID;
	::llc::cid_t Status = ::llc::CID_INVALID;
	::llc::u0_t LastConnectionState = 255;
	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}), Console(*Framework.GUI) {}
};

sttc ::llc::err_t consoleSend(SApplication & app, ::llc::vcst_t command) {
	::llc::SEvent<::llc::EVENT_PROCESS> event;
	if_fail_fe(::llc::processEventSave(event, ::llc::EVENT_PROCESS_Input, command.as<::llc::u0_c>()));
	::llc::pobj<::llc::au0_t> payload = {};
	if_null_fe(payload.create());
	if_fail_fe(event.Save(*payload));
	if_fail_fe(app.Client.QueueToSend.push_back(payload));
	app.Console.ConsoleLineOpen = false;
	::llc::string prompt = {};
	if_fail_fe(::llc::append_strings(prompt, "> ", command));
	if_fail_fe(::consoleWrite(app.Console, prompt));
	rtrn ::consoleWrite(app.Console, "Command queued for IDE host.");
}

sttc ::llc::err_t consoleReceive(SApplication & app) {
	::llc::SEvent<::llc::EVENT_PROCESS> cache = {};
	::llc::function<::llc::err_t(::llc::u2_t, SApplication &, cnst ::llc::SEvent<::llc::EVENT_PROCESS> &)> handler =
		[](::llc::u2_t, SApplication & state, cnst ::llc::SEvent<::llc::EVENT_PROCESS> & event) -> ::llc::err_t {
			return event.Type == ::llc::EVENT_PROCESS_Output ? ::consoleOutputAppend(state.Console, event.Data) : 0;
		};
	rtrn ::llc::processUDPClientQueueEvents(cache, 0, app.Client.QueueReceived, app, handler);
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {960, 600};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::llc::tcpipInitialize());
	app.Framework.Settings.GUIZoom = false;
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 7;
	::llc::SIPv4End localAddress = {};
	char localHost[32] = {};
	if(::llc::tcpipAddress((::llc::u1_t)9865, 0, ::llc::TRANSPORT_PROTOCOL_UDP, localAddress) >= 0
	&& ::llc::sprintf_s(localHost, "%u.%u.%u.%u", (::llc::u2_t)::llc::byte_at(localAddress.IP, 0), (::llc::u2_t)::llc::byte_at(localAddress.IP, 1), (::llc::u2_t)::llc::byte_at(localAddress.IP, 2), (::llc::u2_t)::llc::byte_at(localAddress.IP, 3)) >= 0)
		app.RemoteHost = ::llc::vcst_t{localHost, (::llc::u2_t)::strlen(localHost)};
	else
		app.RemoteHost = "127.0.0.1";
	app.RemotePort = "9865";
	::llc::vcst_t option = {};
	if(::llc::argsOptionValue(app.Framework.RuntimeValues.EntryPointArgs, "host", option) >= 0)
		app.RemoteHost = option;
	if(::llc::argsOptionValue(app.Framework.RuntimeValues.EntryPointArgs, "port", option) >= 0)
		app.RemotePort = option;
	app.Client.RemoteIp = app.RemoteHost;
	app.Client.RemotePort = app.RemotePort;
	if_fail_fe(::llc::setupGUI(app.Client.UI, gui));
	gui.Controls.SetHidden(app.Client.UI.Root, true);
	cnst ::llc::cid_t desktop = ::llc::createScreenLayout(gui);
	if_fail_fe(desktop);
	app.Connect = ::llc::controlCreateChild(gui, desktop);
	app.Status = ::llc::controlCreateChild(gui, desktop);
	if_fail_fe(app.Connect);
	if_fail_fe(app.Status);
	gui.Controls.Placement[app.Connect].Area = {{800, 0}, {140, 20}};
	gui.Controls.Placement[app.Status].Area = {{20, 0}, {760, 20}};
	if_fail_fe(::llc::controlTextSet(gui, app.Connect, "Connect"));
	if_fail_fe(::llc::append_strings(app.StatusText, "Disconnected: ", app.Client.RemoteIp, ":", app.Client.RemotePort));
	if_fail_fe(::llc::controlTextSet(gui, app.Status, app.StatusText));
	if_fail_fe(::llc::viewportCreate(gui, app.Viewport, desktop));
	app.Console.Target = app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_TARGET;
	app.Console.BottomInset = 28;
	gui.Controls.Placement[app.Viewport].Area = {{20, 20}, {920, 550}};
	gui.Controls.Placement[app.Console.Target].Area.Size = {908, 516};
	if_fail_fe(::llc::controlTextSet(gui, app.Viewport + ::llc::COMPOSITE_VIEWPORT_CONTROL_TITLE_LABEL, "Remote console"));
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
	if_fail_fe(::consoleWrite(app.Console, "Connect to an IDE host, then type a command and press Enter."));
	rtrn ::llc::guiUpdateMetrics(gui, window.Size, true);
}

::llc::err_t cleanup(SApplication & app) {
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_DISCONNECTED)
		if_fail_w(::llc::clientDisconnect(app.Client.SocketClient));
	if_fail_w(::llc::tcpipShutdown());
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
	if(gui.Controls.IsAction(app.Connect)) {
		if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_DISCONNECTED) {
			if_fail_w(::llc::clientConnect(app.Client, gui));
		}
		else if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE) {
			if_fail_w(::llc::clientDisconnect(app.Client.SocketClient));
		}
	}
	if_fail_w(::llc::clientUpdate(app.Client, gui));
	if_fail_fe(::consoleReceive(app));
	cnst ::llc::u0_t currentState = (::llc::u0_t)app.Client.SocketClient.Connection.State;
	if(currentState != app.LastConnectionState) {
		app.LastConnectionState = currentState;
		cnst ::llc::vcst_t label = currentState == ::llc::CONNECTION_STATE_IDLE ? ::llc::vcst_t{"Connected"} : currentState == ::llc::CONNECTION_STATE_HANDSHAKE ? ::llc::vcst_t{"Connecting"} : ::llc::vcst_t{"Disconnected"};
		if_fail_fe(app.StatusText.clear());
		if_fail_fe(::llc::append_strings(app.StatusText, label, ": ", app.Client.RemoteIp, ":", app.Client.RemotePort));
		if_fail_fe(::llc::controlTextSet(gui, app.Status, app.StatusText));
		if_fail_fe(::llc::controlTextSet(gui, app.Connect, currentState == ::llc::CONNECTION_STATE_IDLE ? ::llc::vcst_t{"Disconnect"} : ::llc::vcst_t{"Connect"}));
	}
	::llc::acid processable = {};
	if_fail_fe(::llc::guiGetProcessableControls(gui, processable));
	cnst ::llc::err_t inputResult = app.Input.Update(gui, app.Input.VirtualKeyboard, app.Framework.RootWindow.EventQueue, processable);
	if_fail_fe(inputResult);
	if(inputResult == INT_MAX && app.Input.Text.size()) {
		if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE) {
			if_fail_fe(::consoleSend(app, app.Input.Text));
		}
		else {
			if_fail_fe(::consoleWrite(app.Console, "Not connected to the IDE host."));
		}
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

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC Remote Console")
