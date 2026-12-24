#include "llc_app_impl.h"
#include "llc_framework.h"
#include "llc_server_app.h"
#include "llc_tcpip.h"

stct SApplication {
	::llc::SFramework Framework;
	::llc::SServer Server = {};
	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {720, 480};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::llc::tcpipInitialize());
	::llc::SGUI & gui = *app.Framework.GUI;
	app.Framework.Settings.GUIZoom = false;
	gui.SelectedFont = 7;
	if_fail_fe(::llc::setupGUI(app.Server.UI, gui));
	if_fail_fe(::llc::guiUpdateMetrics(gui, window.Size, true));
	if_fail_w(::llc::serverStart(app.Server, gui));
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	if(app.Server.SocketServer.Listen)
		if_fail_w(::llc::serverStop(app.Server.SocketServer));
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
			if_fail_fe(::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(*event, [&](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & change) {
				cnst ::llc::err_t handled = ::llc::processGUIEvent(app.Server, gui, change);
				if(handled == 1) exitRequested = true;
				return handled < 0 ? handled : 0;
			}));
		rtrn 0;
	}));
	if(exitRequested)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Server.SocketServer.Listen)
		if_fail_fe(::llc::serverUpdate(app.Server, gui));
	if(!app.Server.SocketServer.Listen) {
		if_fail_fe(::llc::controlTextSet(gui, app.Server.UI.Input[::llc::UI_SERVER_INPUT_Stop], "Start"));
		if_fail_fe(::llc::controlTextSet(gui, app.Server.UI.Info[::llc::UI_SERVER_INFO_Listening], "Stopped"));
	}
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

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC Server")
