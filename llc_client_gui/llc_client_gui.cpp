#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_client_app.h"
#include "llc_tcpip.h"
#include <cstring>

stct SApplication {
	::llc::SFramework Framework;
	::llc::SClient Client = {};
	::llc::string RemoteHost = {}, RemotePort = {};
	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {720, 480};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::llc::tcpipInitialize());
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
	::llc::SGUI & gui = *app.Framework.GUI;
	app.Framework.Settings.GUIZoom = false;
	gui.SelectedFont = 7;
	if_fail_fe(::llc::setupGUI(app.Client.UI, gui));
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
	bool exitRequested = false;
	if_fail_fe(gui.Controls.EventQueue.for_each([&](cnst ::llc::pobj<::llc::SEventSystem> & event) -> ::llc::err_t {
		if(event->Type == ::llc::SYSTEM_EVENT_GUI)
			if_fail_w(::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(*event, [&](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & change) {
				cnst ::llc::err_t handled = ::llc::processGUIEvent(app.Client, gui, change);
				if(handled == 1) exitRequested = true;
				return handled < 0 ? handled : 0;
			}));
		rtrn 0;
	}));
	if(exitRequested)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::llc::clientUpdate(app.Client, gui));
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

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC Client")
