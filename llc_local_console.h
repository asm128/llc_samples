#pragma once
#include "llc_process_broker.h"
#include "llc_apod_serialize.h"
#include "llc_gui_composite.h"
#include "llc_gui_control_list.h"
#include "llc_runtime.h"
#include "llc_args.h"
#include "llc_path.h"
#include "llc_string_compose.h"

struct SLocalConsole {
	::llc::SGUI * GUI = {};
	::llc::cid_t Target = ::llc::CID_INVALID;
	::llc::s1_t BottomInset = 0;
	::llc::u2_t ScrollOffset = 0;
	::llc::string CommandLineApp = {}, CommandLine = {};
	::llc::astcid<100> ConsoleControls = {};
	::llc::aobj<::llc::string> ConsoleLines = {};
	::llc::SProcessBroker ProcessBroker = {};
	::llc::err_t PendingConsole = -1;
	::llc::err_t RemoteClient = -1;
	::llc::string RemoteOutput = {};
	bool RemoteOutputEnabled = false;
	bool ConsoleLineOpen = false;
	SLocalConsole() = default;
	SLocalConsole(::llc::SGUI & gui) : GUI(&gui) {}
};

inline ::llc::err_t consoleRowsRefresh(SLocalConsole & app) {
	if(!app.GUI)
		rtrn 0;
	::llc::view<::llc::cid_t> controls = app.ConsoleControls;
	cnst ::llc::cid_t target = app.Target;
	cnst ::llc::s1_t rowHeight = controls.size() ? ::llc::max((::llc::s1_t)1, (*app.GUI).Controls.Placement[controls[0]].Area.Size.y) : 1;
	::llc::n2s1_t clientSize = (*app.GUI).Controls.Area[target].Client.Global.Size;
	if(0 == clientSize.y)
		clientSize = (*app.GUI).Controls.Placement[target].Area.Size;
	cnst ::llc::u2_t visibleCount = (::llc::u2_t)::llc::min((::llc::s3_t)controls.size(), ::llc::max((::llc::s3_t)0, ((::llc::s3_t)clientSize.y - app.BottomInset) / rowHeight));
	cnst ::llc::u2_t maxOffset = app.ConsoleLines.size() > visibleCount ? app.ConsoleLines.size() - visibleCount : 0;
	app.ScrollOffset = ::llc::min(app.ScrollOffset, maxOffset);
	cnst ::llc::u2_t first = maxOffset - app.ScrollOffset;
	rtrn controls.enumerate([&app, first, visibleCount](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst bool visible = i < visibleCount && first + i < app.ConsoleLines.size();
		::llc::vcst_t text = {};
		if(visible) {
			text = app.ConsoleLines[first + i];
			cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns((*app.GUI), id);
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), columns)));
		}
		if_fail_fe(::llc::controlTextSet(*app.GUI, id, text));
		if_fail_fe((*app.GUI).Controls.TextState[id].resize(text.size(), ::llc::STextState{}));
		(*app.GUI).Controls.SetHidden(id, !visible);
		rtrn 0;
	});
}

inline ::llc::err_t consoleWrite(SLocalConsole & app, ::llc::vcst_t message) {
	::llc::string & line = app.ConsoleLines[app.ConsoleLines.push_back({})];
	if_fail_fe(::llc::append_strings(line, message));
	if(app.ConsoleLines.size() > 512)
		if_fail_fe(app.ConsoleLines.remove(0));
	rtrn ::consoleRowsRefresh(app);
}

inline ::llc::err_t consoleOutputAppend(SLocalConsole & app, ::llc::vcu0_t output) {
	if(app.RemoteOutputEnabled)
		if_fail_fe(app.RemoteOutput.append(output.as<const char>()));
	::llc::vcst_t remaining = output.as<const char>();
	while(remaining.size()) {
		::llc::vcst_t line = {}, next = {};
		cnst ::llc::err_t found = ::llc::split('\n', remaining, line, next);
		if(app.ConsoleLineOpen) {
			if_fail_fe(app.ConsoleLines[app.ConsoleLines.size() - 1].append(line));
		}
		else {
			if_fail_fe(::consoleWrite(app, line));
		}
		::llc::string & current = app.ConsoleLines[app.ConsoleLines.size() - 1];
		if(found >= 0 && current.size() && current[current.size() - 1] == '\r')
			if_fail_fe(current.resize(current.size() - 1));
		app.ConsoleLineOpen = found < 0;
		remaining = found < 0 ? ::llc::vcst_t{} : next;
	}
	rtrn ::consoleRowsRefresh(app);
}

inline ::llc::err_t consoleBrokerSetup(SLocalConsole & app) {
#if defined(LLC_WINDOWS)
	char systemDirectory[MAX_PATH] = {};
	cnst UINT directoryLength = ::GetSystemDirectoryA(systemDirectory, ::llc::size(systemDirectory));
	if_zero_fef(directoryLength && directoryLength < ::llc::size(systemDirectory), "GetSystemDirectoryA size:%u.", directoryLength);
	if_fail_fe(::llc::pathNameCompose(::llc::vcst_t{systemDirectory, directoryLength}, "cmd.exe", app.CommandLineApp));
	app.CommandLine = "cmd.exe /Q /D";
#else
	app.CommandLineApp = "/bin/sh";
	app.CommandLine = "sh -s";
#endif
	rtrn 0;
}

inline ::llc::err_t consoleBrokerStart(SLocalConsole & app) {
	::llc::asc_t environment = {};
	if_fail_fe(::llc::environmentBlock(environment));
	::llc::au0_t request;
	if_fail_fe(request.append(environment.as<::llc::u0_c>()));
	if_fail_fe(app.PendingConsole = ::llc::processBrokerCreate(app.ProcessBroker, request, app.CommandLineApp, app.CommandLine));
	::llc::err_t submitted;
	if_fail_ef(submitted = ::llc::processBrokerRun(app.ProcessBroker, app.PendingConsole), "Console session: %i.", app.PendingConsole);
	if(::llc::failed(submitted)) {
		if_fail_fe(::llc::processBrokerClose(app.ProcessBroker, app.PendingConsole));
		app.PendingConsole = -1;
		rtrn submitted;
	}
	rtrn 0;
}

inline ::llc::err_t consoleBrokerRun(SLocalConsole & app, ::llc::vcst_t command) {
	if(app.PendingConsole < 0)
		rtrn ::consoleWrite(app, "Console session is not running.");
	::llc::string input = {};
	if_fail_fe(input.append(command));
#if defined(LLC_WINDOWS)
	if_fail_fe(input.append(::llc::vcst_t{"\r\n"}));
#else
	if_fail_fe(input.append(::llc::vcst_t{"\n"}));
#endif
	if_fail_ef(::llc::processBrokerWrite(app.ProcessBroker, app.PendingConsole, input.as<::llc::u0_c>()), "Command: %.*s.", LLC_VIEW_ARGS(command));
	app.ConsoleLineOpen = false;
	::llc::string prompt = {};
	if_fail_fe(::llc::append_strings(prompt, "> ", command));
	if_fail_fe(::consoleWrite(app, prompt));
	rtrn ::consoleWrite(app, "Command running...");
}

inline ::llc::err_t consoleUpdate(SLocalConsole & app);

inline ::llc::err_t consoleBrokerStop(SLocalConsole & app) {
	if(app.PendingConsole < 0)
		rtrn 0;
#if defined(LLC_WINDOWS)
	stxp ::llc::sc_t exitCommand[] = "exit\r\n";
#else
	stxp ::llc::sc_t exitCommand[] = "exit\n";
#endif
	::llc::u2_t processId, exitCode;
	::llc::err_t pending;
	if_fail_fe(pending = ::llc::processBrokerInfo(app.ProcessBroker, app.PendingConsole, processId, exitCode));
	if(pending)
		if_fail_fe(::llc::processBrokerWrite(app.ProcessBroker, app.PendingConsole, {(::llc::u0_t*)exitCommand, ::llc::size(exitCommand) - 1}));
	for(::llc::u2_t i = 0; i < 10000 && app.PendingConsole >= 0; ++i) {
		if_fail_fe(::consoleUpdate(app));
		if(app.PendingConsole >= 0)
			::llc::sleep(1);
	}
	if(app.PendingConsole >= 0)
		warning_printf("Console session did not finish before shutdown: %i.", app.PendingConsole);
	rtrn 0;
}

inline ::llc::err_t consoleUpdate(SLocalConsole & app) {
	::llc::TProcessEventQueue events;
	if_fail_fe(::llc::processBrokerCollect(app.ProcessBroker, events));
	rtrn events.for_each([&app](cnst auto & event) -> ::llc::err_t {
		::llc::vcu0_t data = event->Data;
		::llc::err_t handle;
		if_fail_fe(::llc::loadPOD(data, handle));
		if_true_fef(handle != app.PendingConsole, "Console job: %i. Event job: %i.", app.PendingConsole, handle);
		switch(event->Type) {
		case ::llc::PROCESS_EVENT_Output: rtrn ::consoleOutputAppend(app, data);
		case ::llc::PROCESS_EVENT_Error:
			if(app.RemoteOutputEnabled)
				if_fail_fe(app.RemoteOutput.append(data.as<const char>()));
			warning_printf("Console job: %i. Stderr: %.*s.", handle, LLC_VIEW_ARGS(data));
			break;
		case ::llc::PROCESS_EVENT_Complete: {
			::llc::err_t result;
			if_fail_fe(::llc::loadPOD(data, result));
			if_fail_fe(::llc::processBrokerClose(app.ProcessBroker, handle));
			app.PendingConsole = -1;
			app.ConsoleLineOpen = false;
			if_fail_ef(result, "Console job: %i.", handle);
			break;
		}
		}
		rtrn 0;
	});
}
