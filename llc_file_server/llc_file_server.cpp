#include "llc_app_impl.h"
#include "llc_args.h"
#include "llc_file_event_server.h"
#include "llc_framework.h"
#include "llc_parse.h"
#include "llc_runtime.h"
#include "llc_server_app.h"
#include "llc_system_key.h"

#ifdef LLC_WINDOWS
#	include <Windows.h>
#else
#	include <unistd.h>
#endif

stct SApplication {
	::llc::SFramework Framework;
	::llc::SServer Server = {};
	::llc::SFileServerStats Stats = {};
	::llc::string Root = {};
	::llc::cid_t Title = ::llc::CID_INVALID;
	::llc::cid_t RootLabel = ::llc::CID_INVALID;
	::llc::cid_t PortLabel = ::llc::CID_INVALID;
	::llc::cid_t Help = ::llc::CID_INVALID;
	::llc::cid_t StatsEvents = ::llc::CID_INVALID;
	::llc::cid_t StatsFiles = ::llc::CID_INVALID;
	::llc::cid_t StatsRanges = ::llc::CID_INVALID;
	::llc::cid_t StatsBytes = ::llc::CID_INVALID;
	::llc::cid_t StatsSource = ::llc::CID_INVALID;
	::llc::string PortText = {};
	::llc::string StatsText[5] = {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

sttc ::llc::err_t fileServerLabel(SApplication & app, ::llc::cid_t & id, cnst ::llc::rect2s1_t & area, ::llc::vcst_t text) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(id = ::llc::controlCreateChild(gui, app.Server.UI.Root));
	gui.Controls.Placement[id].Area = area;
	gui.Controls.Text[id].Align = ::llc::ALIGN_CENTER_LEFT;
	gui.Controls.Text[id].FontSelected = 7;
	rtrn ::llc::controlTextSet(gui, id, text);
}

sttc ::llc::err_t fileServerLayout(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	gui.SelectedFont = 7;
	gui.ColorModeDefault = ::llc::GUI_COLOR_MODE_Flat;
	app.Framework.Settings.GUIZoom = false;
	if_fail_fe(::llc::setupGUI(app.Server.UI, gui));
	if_fail_fe(::fileServerLabel(app, app.Title, {{20, 20}, {760, 38}}, "MELINA FILE SERVER"));
	if_fail_fe(::fileServerLabel(app, app.RootLabel, {{20, 72}, {760, 28}}, app.Root));
	if_fail_fe(::llc::append_strings(app.PortText, "UDP port: ", app.Server.Port));
	if_fail_fe(::fileServerLabel(app, app.PortLabel, {{20, 106}, {760, 28}}, app.PortText));
	if_fail_fe(::fileServerLabel(app, app.Help, {{20, 510}, {760, 32}}, "File events use the LLC receiver. Stop or restart the server here."));
	if_fail_fe(::fileServerLabel(app, app.StatsEvents, {{400, 170}, {380, 32}}, "Events: 0"));
	if_fail_fe(::fileServerLabel(app, app.StatsFiles, {{400, 210}, {380, 32}}, "Files: 0"));
	if_fail_fe(::fileServerLabel(app, app.StatsRanges, {{400, 250}, {380, 32}}, "Distinct ranges / 1 s: 0"));
	if_fail_fe(::fileServerLabel(app, app.StatsBytes, {{400, 290}, {380, 32}}, "Bytes written: 0"));
	if_fail_fe(::fileServerLabel(app, app.StatsSource, {{400, 330}, {380, 32}}, "Last source: -"));

	cnst ::llc::cid_t info[] = {
		app.Server.UI.Info[::llc::UI_SERVER_INFO_Listening],
		app.Server.UI.Info[::llc::UI_SERVER_INFO_ClientCount],
		app.Server.UI.Info[::llc::UI_SERVER_INFO_TimeStarted],
		app.Server.UI.Info[::llc::UI_SERVER_INFO_DateTime]
	};
	for(::llc::u2_t i = 0; i < ::llc::size(info); ++i) {
		cnst ::llc::cid_t id = info[i];
		if_fail_fe(::llc::controlSetParent(gui, id, app.Server.UI.Root));
		gui.Controls.Constraints[id] = {};
		gui.Controls.Placement[id].Area = {{20, (::llc::s1_t)(170 + i * 48)}, {360, 36}};
		gui.Controls.Placement[id].Align = ::llc::ALIGN_TOP_LEFT;
		gui.Controls.Text[id].FontSelected = 7;
	}
	cnst ::llc::cid_t actions[] = {
		app.Server.UI.Input[::llc::UI_SERVER_INPUT_Stop],
		app.Server.UI.Input[::llc::UI_SERVER_INPUT_Restart],
		app.Server.UI.Input[::llc::UI_SERVER_INPUT_Exit]
	};
	for(::llc::u2_t i = 0; i < ::llc::size(actions); ++i) {
		cnst ::llc::cid_t id = actions[i];
		if_fail_fe(::llc::controlSetParent(gui, id, app.Server.UI.Root));
		gui.Controls.Constraints[id] = {};
		gui.Controls.Placement[id].Area = {{20 + (::llc::s1_t)i * 190, 390}, {176, 40}};
		gui.Controls.Placement[id].Align = ::llc::ALIGN_TOP_LEFT;
		gui.Controls.Text[id].FontSelected = 7;
	}
	gui.Controls.SetHidden(app.Server.UI.Input[::llc::UI_SERVER_INPUT_Disconnect], true);
	rtrn ::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, false);
}

::llc::err_t setup(SApplication & app) {
	cnst ::llc::SCommandLineArgs & args = app.Framework.RuntimeValues.EntryPointArgs;
	::llc::aobj<::llc::vcst_t> values = {};
	if_fail_fe(::llc::argsOptionValues(args, "serve", values));
	if(values.size() < 1 || values.size() > 2 || args.Positionals.size()) {
		warning_printf("Usage: %.*s -serve <root-directory> [port]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	::llc::string rootInput = values[0];
#ifdef LLC_WINDOWS
	for(::llc::u2_t i = 0; i < rootInput.size(); ++i)
		if(rootInput[i] == '\\') rootInput[i] = '/';
#endif
	if_fail_fe(::llc::pathAbsolute(rootInput, app.Root));
	if_fail_fe(::llc::append_strings(app.Stats.JournalPath, app.Root, ".events.tsv"));
	app.Server.Port = values.size() == 2 ? values[1] : ::llc::vcst_t{"9867"};
	::llc::u3_t port = {};
	if(::llc::parseIntegerDecimal(app.Server.Port, port) != (::llc::err_t)app.Server.Port.size() || !port || port > 65535)
		rtrn -1;
#ifdef LLC_WINDOWS
	if(!::SetCurrentDirectoryA(app.Root.begin()))
#else
	if(::chdir(app.Root.begin()))
#endif
		rtrn -1;
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {800, 560};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	if_fail_fe(::fileServerLayout(app));
	if_fail_fe(::llc::tcpipInitialize());
	rtrn ::llc::serverStart(app.Server, *app.Framework.GUI);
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
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.Input->KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(gui.Controls.EventQueue.for_each([&app, &gui](cnst ::llc::pobj<::llc::SEventSystem> & event) {
		if(event->Type != ::llc::SYSTEM_EVENT_GUI)
			rtrn (::llc::err_t)0;
		rtrn ::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(*event,
			[&app, &gui](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & controlEvent) {
				rtrn ::llc::processGUIEvent(app.Server, gui, controlEvent);
			});
	}));
	if(gui.Controls.IsAction(app.Server.UI.Input[::llc::UI_SERVER_INPUT_Exit]))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::llc::serverUpdate(app.Server, gui));
	cnst ::llc::err_t receiveResult = ::llc::processEvents<::llc::SEventSystem, SApplication>(app.Server.QueueReceived, app,
		[](::llc::u2_t iClient, SApplication & state, cnst ::llc::SEventSystem & event) {
			rtrn ::llc::serverFileEventProcess(state.Server, iClient, event, &state.Stats);
		});
	if_fail_fe(receiveResult);
	::llc::u3_t fileCount = 0;
	for(cnst ::llc::SFileSourceStats & source : app.Stats.Sources)
		fileCount += source.Files.size();
	cnst ::llc::u3_t now = (::llc::u3_t)::llc::timeCurrentInMs();
	::llc::u3_t recentRanges = 0;
	if_fail_fe(::llc::serverFileRangesWritten(app.Stats, now > 1000 ? now - 1000 : 0, now + 1, recentRanges));
	app.StatsText[0] = {};
	if_fail_fe(::llc::append_strings(app.StatsText[0], "Events: ", app.Stats.EventCount, "  Writes: ", app.Stats.AppliedWriteCount, '/', app.Stats.WriteCount));
	if_fail_fe(::llc::controlTextSet(gui, app.StatsEvents, app.StatsText[0]));
	app.StatsText[1] = {};
	if_fail_fe(::llc::append_strings(app.StatsText[1], "Files: ", fileCount, "  Created: ", app.Stats.FileCreateCount, "  Dirs: ", app.Stats.AppliedDirectoryCreateCount));
	if_fail_fe(::llc::controlTextSet(gui, app.StatsFiles, app.StatsText[1]));
	app.StatsText[2] = {};
	if_fail_fe(::llc::append_strings(app.StatsText[2], "Distinct ranges / 1 s: ", recentRanges));
	if_fail_fe(::llc::controlTextSet(gui, app.StatsRanges, app.StatsText[2]));
	app.StatsText[3] = {};
	if_fail_fe(::llc::append_strings(app.StatsText[3], "Bytes written: ", app.Stats.BytesWritten, "  Failed: ", app.Stats.FailedCount));
	if_fail_fe(::llc::controlTextSet(gui, app.StatsBytes, app.StatsText[3]));
	if(app.Stats.Sources.size()) {
		cnst ::llc::SIPv4End & source = app.Stats.Sources[app.Stats.Sources.size() - 1].Source;
		char endpoint[32] = {};
		if_true_fe(::sprintf_s(endpoint, "%u.%u.%u.%u:%u", LLC_IPV4_EXPAND(source)) < 0);
		app.StatsText[4] = {};
		if_fail_fe(::llc::append_strings(app.StatsText[4], "Last source: ", endpoint));
		if_fail_fe(::llc::controlTextSet(gui, app.StatsSource, app.StatsText[4]));
	}
	::llc::sleep(1);
	rtrn 0;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill({12, 14, 18, 255}));
	rtrn ::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "MELINA File Server")
