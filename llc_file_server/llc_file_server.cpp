#include "llc_args.h"
#include "llc_chrono.h"
#include "llc_file_event.h"
#include "llc_parse.h"
#include "llc_runtime.h"
#include "llc_socket_server.h"
#include "llc_system_event.h"
#include "llc_tcpip.h"
#include "llc_file_server_path.h"

#include <csignal>
#include <string>
#ifdef LLC_WINDOWS
#	include <Windows.h>
#else
#	include <unistd.h>
#endif

static volatile std::sig_atomic_t fileServerRunning = 1;

static void fileServerStop(int) {
	fileServerRunning = 0;
}

static ::llc::err_t fileServerHandle(::llc::SSocketServer & server, ::llc::u2_t iClient, cnst ::llc::SMessage & message) {
	if(message.Command.Command != ::llc::ENDPOINT_COMMAND_PAYLOAD || message.Command.Type != ::llc::ENDPOINT_COMMAND_TYPE_REQUEST || !message.Payload.size())
		rtrn 0;
	::llc::SEventSystem parent = {};
	::llc::vcu0_t input = message.Payload;
	if(::llc::failed(parent.Load(input)) || input.size() || parent.Type != ::llc::SYSTEM_EVENT_File)
		rtrn 0;
	::llc::SEvent<::llc::FILE_EVENT> event = {};
	if(::llc::failed(parent.ExtractChild(event)))
		rtrn 0;
	if(event.Type != ::llc::FILE_EVENT_QueryWorkingDirectory) {
		::llc::vcu0_t data = event.Data;
		::llc::vcst_t path = {};
		if(::llc::failed(::llc::loadView(data, path)) || !::llc_file_server::pathAllowed(path)) {
			warning_printf("Rejected file event with an invalid path.");
			rtrn 0;
		}
	}
	if(event.Type == ::llc::FILE_EVENT_WriteRange || event.Type == ::llc::FILE_EVENT_CreateDirectory) {
		if(::llc::failed(::llc::fileEventApply(event)))
			warning_printf("Failed to apply file event type %u.", (::llc::u2_t)event.Type);
		rtrn 0;
	}
	if(event.Type != ::llc::FILE_EVENT_QueryRangeHash && event.Type != ::llc::FILE_EVENT_QueryWorkingDirectory && event.Type != ::llc::FILE_EVENT_QueryDirectory)
		rtrn 0;
	::llc::SEvent<::llc::FILE_EVENT> response = {};
	if(::llc::failed(::llc::fileEventApply(event, response))) {
		warning_printf("Failed to answer file event type %u.", (::llc::u2_t)event.Type);
		rtrn 0;
	}
	if(iClient >= server.Clients.size() || !server.Clients[iClient])
		rtrn 0;
	::llc::au0_t serialized = {};
	if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::SYSTEM_EVENT_File, response));
	::llc::SConnection & client = *server.Clients[iClient];
	rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
}

static ::llc::err_t fileServerMain(::llc::SRuntimeValues & runtimeValues) {
	cnst ::llc::SCommandLineArgs & args = runtimeValues.EntryPointArgs;
	::llc::aobj<::llc::vcst_t> values = {};
	if_fail_fe(::llc::argsOptionValues(args, "serve", values));
	if(args.Options.size() != values.size() || args.Positionals.size() || values.size() < 1 || values.size() > 2) {
		warning_printf("Usage: %.*s -serve <root-directory> [port]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	::llc::u1_t port = 9867;
	if(values.size() == 2) {
		::llc::u3_t parsedPort = {};
		if(::llc::parseIntegerDecimal(values[1], parsedPort) != (::llc::err_t)values[1].size() || !parsedPort || parsedPort > 65535)
			rtrn -1;
		port = (::llc::u1_t)parsedPort;
	}
	cnst std::string root(values[0].begin(), values[0].end());
#ifdef LLC_WINDOWS
	if(!::SetCurrentDirectoryA(root.c_str()))
#else
	if(::chdir(root.c_str()))
#endif
		rtrn -1;
	if_fail_fe(::llc::tcpipInitialize());
	::llc::SSocketServer server = {};
	::llc::err_t result = ::llc::serverStart(server, port, 0);
	if(::llc::failed(result)) {
		::llc::tcpipShutdown();
		rtrn result;
	}
	std::signal(SIGINT, fileServerStop);
	std::signal(SIGTERM, fileServerStop);
	always_printf("LLC file server listening on UDP port %u in %s.", (::llc::u2_t)port, root.c_str());
	::llc::aobj<::llc::apobj<::llc::SMessage>> received = {};
	while(fileServerRunning) {
		received.clear();
		result = ::llc::serverPayloadCollect(server, received);
		if(::llc::failed(result))
			break;
		result = received.enumerate([&server](::llc::u2_t iClient, ::llc::apobj<::llc::SMessage> & messages) {
			return messages.for_each([&server, iClient](cnst ::llc::pobj<::llc::SMessage> & message) {
				if(message)
					if_fail_w(::fileServerHandle(server, iClient, *message));
				rtrn 0;
			});
		});
		if(::llc::failed(result))
			break;
		::llc::sleep(1);
	}
	cnst ::llc::err_t stopResult = ::llc::serverStop(server);
	if(!::llc::failed(result))
		result = stopResult;
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(!::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}

LLC_OS_ENTRY_POINT(::fileServerMain);
