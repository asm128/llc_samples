#pragma once
#include "llc_process_broker.h"
#include "llc_gui_composite.h"
#include "llc_gui_control_list.h"
#include "llc_runtime.h"
#include "llc_args.h"
#include "llc_path.h"
#include "llc_string_compose.h"
#if defined(LLC_WINDOWS)
# include <process.h>
#endif

struct SConsoleWork {
    ::llc::pobj<::llc::SProcessBroker> Broker = {};
    ::llc::err_t Job = -1;
    ::llc::refcount_t Status = 0;
    ~SConsoleWork() { if(Job >= 0) if_fail_w(::llc::processBrokerClose(*Broker, Job)); }
};

struct SLocalConsole {
    ::llc::SGUI * GUI = {};
    ::llc::cid_t Target = ::llc::CID_INVALID;
    ::llc::s1_t BottomInset = 0;
    ::llc::string CommandLineApp = {}, CommandLine = {};
    ::llc::astcid<100> ConsoleControls = {};
    ::llc::aobj<::llc::string> ConsoleLines = {};
    ::llc::pobj<SConsoleWork> PendingConsole = {};
    SLocalConsole() = default;
    SLocalConsole(::llc::SGUI & gui) : GUI(&gui) {}
};
inline ::llc::err_t consoleRowsRefresh(SLocalConsole & app) {
	::llc::view<::llc::cid_t> controls = app.ConsoleControls;
	cnst ::llc::cid_t target = app.Target;
	cnst ::llc::s1_t rowHeight = controls.size() ? ::llc::max((::llc::s1_t)1, (*app.GUI).Controls.Placement[controls[0]].Area.Size.y) : 1;
	::llc::n2s1_t clientSize = (*app.GUI).Controls.Area[target].Client.Global.Size;
	if(0 == clientSize.y)
		clientSize = (*app.GUI).Controls.Placement[target].Area.Size;
	cnst ::llc::u2_t visibleCount = (::llc::u2_t)::llc::min((::llc::s3_t)controls.size(), ::llc::max((::llc::s3_t)0, ((::llc::s3_t)clientSize.y - app.BottomInset) / rowHeight));
	cnst ::llc::u2_t first = app.ConsoleLines.size() > visibleCount ? app.ConsoleLines.size() - visibleCount : 0;
	rtrn controls.enumerate([&app, first, visibleCount](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst bool visible = i < visibleCount && first + i < app.ConsoleLines.size();
		::llc::vcst_t text = {};
		if(visible) {
			text = app.ConsoleLines[first + i];
			cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns((*app.GUI), id);
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), columns)));
		}
		if_fail_fe(::llc::controlTextSet((*app.GUI), id, text));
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
	::llc::vcst_t remaining = {(cnst char*)output.begin(), ::llc::min(output.size(), (::llc::u2_t)(64 * 1024))};
	while(remaining.size()) {
		::llc::vcst_t line = {}, next = {};
		cnst ::llc::err_t found = ::llc::split('\n', remaining, line, next);
		if(line.size() && line[line.size() - 1] == '\r')
			if_fail_fe(line.slice(line, 0, line.size() - 1));
		if_fail_fe(::consoleWrite(app, line));
		remaining = found < 0 ? ::llc::vcst_t{} : next;
	}
	rtrn 0;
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

inline void consoleBrokerThread(void * workReference) {
	::llc::pobj<SConsoleWork> work = {};
	work.set_ref((::llc::gref<SConsoleWork>*)workReference);
	cnst ::llc::err_t result = ::llc::processBrokerRun(*work->Broker, work->Job);
	llc_sync_exchange(work->Status, ::llc::failed(result) ? -1 : 1);
}

inline ::llc::err_t consoleBrokerRun(SLocalConsole & app, ::llc::vcst_t command) {
	if(app.PendingConsole)
		rtrn ::consoleWrite(app, "Previous command is still running.");
	if_null_fe(app.PendingConsole.create());
	if_null_fe(app.PendingConsole->Broker.create());
	::llc::aobj<::llc::vcst_t> environmentViews = {};
	if_fail_fe(::llc::viewsFromEnvp(environmentViews, environ));
	::llc::as0_t environment = {};
	if_fail_fe(::llc::environmentBlock(environment, environmentViews));
	::llc::au0_t request;
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)environment.begin(), environment.size()}));
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)command.begin(), command.size()}));
	#if defined(LLC_WINDOWS)
	stxp char tail[] = "\r\nexit\r\n";
#else
	stxp char tail[] = "\nexit\n";
#endif
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)tail, ::llc::size(tail) - 1}));
	if_fail_fe(app.PendingConsole->Job = ::llc::processBrokerCreate(*app.PendingConsole->Broker, request, app.CommandLineApp, app.CommandLine));
	::llc::gref<SConsoleWork> * workReference = ::llc::ref_acquire(*&app.PendingConsole);
	#if defined(LLC_WINDOWS)
	if((::llc::uP_t)-1L == ::_beginthread(::consoleBrokerThread, 0, workReference)) {
		if_fail_fe(::llc::ref_release(&workReference));
		if_fail_fe(::llc::processBrokerClose(*app.PendingConsole->Broker, app.PendingConsole->Job));
		app.PendingConsole->Job = -1;
		if_fail_fe(app.PendingConsole.clear());
		rtrn ::consoleWrite(app, "Process launch failed.");
	}
	#else
	::std::thread(::consoleBrokerThread, workReference).detach();
#endif
	::llc::string prompt = {};
	if_fail_fe(::llc::append_strings(prompt, "> ", command));
	if_fail_fe(::consoleWrite(app, prompt));
	rtrn ::consoleWrite(app, "Command running...");
}

inline ::llc::err_t consoleUpdate(SLocalConsole & app) {
	cnst ::llc::refcount_t status = app.PendingConsole ? llc_sync_compare_exchange(app.PendingConsole->Status, 1, 1) : 0;
	if(status) {
		::llc::pobj<SConsoleWork> completed = app.PendingConsole;
		if_fail_fe(app.PendingConsole.clear());
		::llc::vcu0_t response, errorOutput;
		if_fail_fe(::llc::processBrokerRead(*completed->Broker, completed->Job, response, errorOutput));
		if_fail_fe(::consoleOutputAppend(app, response));
		if(errorOutput.size())
			warning_printf("Process error: %.*s", (int)errorOutput.size(), errorOutput.begin());
		if_fail_fe(::llc::processBrokerClose(*completed->Broker, completed->Job));
		completed->Job = -1;
		if(status < 0)
			if_fail_fe(::consoleWrite(app, "Process launch failed."));
	}
	rtrn 0;
}

