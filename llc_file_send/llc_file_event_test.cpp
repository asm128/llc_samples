#include "llc_event_file.h"
#include "llc_process_event.h"
#include "llc_system_event.h"
#include "llc_event_ai.h"
#include "llc_crc.h"
#include "llc_server_app.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_runtime.h"
#include "../llc_file_server/llc_file_server_path.h"

sttc ::llc::err_t file_event_test_entry_point(::llc::SRuntimeValues & runtimeValues);
LLC_OS_ENTRY_POINT(::file_event_test_entry_point);

sttc ::llc::err_t fileEventListen(cnst ::llc::SCommandLineArgs & args) {
	cnst ::llc::err_t listenIndex = ::llc::argsOptionIndex(args, "listen");
	cnst bool dropFirst = 0 <= ::llc::argsOptionIndex(args, "drop-first");
	cnst bool reject = 0 <= ::llc::argsOptionIndex(args, "reject");
	cnst ::llc::err_t portIndex = ::llc::argsOptionIndex(args, "port");
	if(0 > listenIndex || args.Positionals.size() || args.Options.size() != 1U + dropFirst + reject + (portIndex >= 0) || (dropFirst && reject)) {
		warning_printf("Usage: %.*s -listen [packet-count] [-drop-first|-reject] [-port N]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	::llc::u1_t listenPort = 9865;
	if(portIndex >= 0) {
		cnst ::llc::vcst_t portText = args.Options[portIndex].Val;
		::llc::u3_t parsedPort = {};
		if(::llc::parseIntegerDecimal(portText, parsedPort) != (::llc::err_t)portText.size() || !parsedPort || parsedPort > 65535)
			rtrn -1;
		listenPort = (::llc::u1_t)parsedPort;
	}

	::llc::u2_t expectedPackets = 1;
	cnst ::llc::vcst_t expectedText = args.Options[listenIndex].Val;
	if(expectedText.size()) {
		::llc::u3_t parsedPackets = {};
		cnst ::llc::err_t digits = ::llc::parseIntegerDecimal(expectedText, parsedPackets);
		if(digits != (::llc::err_t)expectedText.size() || !parsedPackets || parsedPackets > (::llc::u2_t)-1) {
			warning_printf("Invalid packet count: '%.*s'.", LLC_VIEW_ARGS(expectedText));
			rtrn -1;
		}
		expectedPackets = (::llc::u2_t)parsedPackets;
	}

	if_fail_fe(::llc::tcpipInitialize());
	::llc::SServer server;
	::llc::err_t result = ::llc::serverStart(server.SocketServer, listenPort, 0);
	cnst bool serverStarted = false == ::llc::failed(result);
	::llc::u2_t verifiedPackets = 0;
	::llc::au0_t verifiedRanges;
	if_fail_fe(::llc::resize_obj(expectedPackets, verifiedRanges));
	if(serverStarted) {
		bool dropped = false;
		for(::llc::u2_t wait = 0; wait < 30000 && verifiedPackets < expectedPackets; ++wait) {
			server.QueueReceived.clear();
			result = ::llc::serverPayloadCollect(server.SocketServer, server.QueueReceived);
			if(::llc::failed(result))
				break;
			result = server.QueueReceived.enumerate([&](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
				return messages.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
					if_true_fe(!message || !message->Payload.size());
					::llc::SEventSystem parent = {};
					::llc::vcu0_t input = message->Payload;
					if_fail_fe(parent.Load(input));
					if(parent.Type != ::llc::SYSTEM_EVENT_File)
						rtrn 0;
					::llc::SEvent<::llc::FILE_EVENT> request = {};
					if_fail_fe(parent.ExtractChild(request));
					if(request.Type == ::llc::FILE_EVENT_WriteRange) {
						if(dropFirst && !dropped) {
							dropped = true;
							warning_printf("%s", "Deliberately dropped first write event.");
							rtrn 0;
						}
						if(!reject)
							if_fail_fe(::llc::fileEventApply(request));
						rtrn 0;
					}
					if(request.Type != ::llc::FILE_EVENT_QueryRangeHash) rtrn 0;
::llc::SEvent<::llc::FILE_EVENT> receipt;
if(reject) {
::llc::vcst_t rejectedName = {};
::llc::rangeu3_t rejectedRange = {};
::llc::u2_t rejectedGeneration = {};
if_fail_fe(::llc::fileEventLoad(request, ::llc::FILE_EVENT_QueryRangeHash, rejectedName, rejectedRange, rejectedGeneration));
if_fail_fe(::llc::fileEventSave(receipt, ::llc::FILE_EVENT_RangeHashResult, rejectedName, rejectedRange, rejectedGeneration, (::llc::u3_t)0, (::llc::err_t)-1));
}
else if_fail_fe(::llc::fileEventApply(request, receipt));
::llc::vcst_t name = {};
::llc::rangeu3_t range = {};
::llc::u2_t generation = {};
::llc::u3_t hash = {};
::llc::err_t resultHash = -1;
if_fail_fe(::llc::fileEventLoad(receipt, ::llc::FILE_EVENT_RangeHashResult, name, range, generation, hash, resultHash));
::llc::au0_t serialized;
					if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::SYSTEM_EVENT_File, receipt));
					if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
					::llc::SConnection & client = *server.SocketServer.Clients[iClient];
					if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized, true, true, 3));
					if(!resultHash && range.Offset % 60000 == 0 && range.Offset / 60000 < expectedPackets && !(dropFirst && range.Offset == 0 && generation == 0)) {
						cnst ::llc::u2_t iRange = (::llc::u2_t)(range.Offset / 60000);
						if(!verifiedRanges[iRange]) {
							verifiedRanges[iRange] = 1;
							++verifiedPackets;
						}
					}
					rtrn 0;
				});
			});
			if(::llc::failed(result))
				break;
			::llc::sleep(10);
		}
		if(false == ::llc::failed(result) && verifiedPackets != expectedPackets)
			result = -1;
		::llc::sleep(250);
	}
	if(serverStarted) {
		cnst ::llc::err_t stopResult = ::llc::serverStop(server.SocketServer);
		if(false == ::llc::failed(result))
			result = stopResult;
	}
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(false == ::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}

sttc ::llc::err_t fileEventTreeListen(cnst ::llc::SCommandLineArgs & args) {
	cnst ::llc::err_t listenIndex = ::llc::argsOptionIndex(args, "listen-tree");
	if(0 > listenIndex || args.Positionals.size() || args.Options.size() != 1) {
		warning_printf("Usage: %.*s -listen-tree", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	if_fail_fe(::llc::tcpipInitialize());
	::llc::SServer server;
	::llc::err_t result = ::llc::serverStart(server.SocketServer, 9865, 0);
	if(::llc::failed(result)) {
		::llc::tcpipShutdown();
		rtrn result;
	}
	always_printf("Tree receiver listening on UDP port 9865.");
	for(;;) {
		server.QueueReceived.clear();
		result = ::llc::serverPayloadCollect(server.SocketServer, server.QueueReceived);
		if(::llc::failed(result))
			break;
		result = server.QueueReceived.enumerate([&](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
			return messages.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
				if(!message || !message->Payload.size())
					rtrn 0;
				::llc::SEventSystem parent = {};
				::llc::vcu0_t input = message->Payload;
				if_fail_fe(parent.Load(input));
				if(parent.Type != ::llc::SYSTEM_EVENT_File)
					rtrn 0;
				::llc::SEvent<::llc::FILE_EVENT> request = {};
				if_fail_fe(parent.ExtractChild(request));
				if(request.Type == ::llc::FILE_EVENT_WriteRange || request.Type == ::llc::FILE_EVENT_CreateDirectory) {
					if_fail_w(::llc::fileEventApply(request));
					rtrn 0;
				}
				if(request.Type != ::llc::FILE_EVENT_QueryRangeHash) rtrn 0;
::llc::SEvent<::llc::FILE_EVENT> receipt;
if_fail_fe(::llc::fileEventApply(request, receipt));
::llc::au0_t serialized;
				if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::SYSTEM_EVENT_File, receipt));
				if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
				::llc::SConnection & client = *server.SocketServer.Clients[iClient];
				if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized, true, true, 3));
				rtrn 0;
			});
		});
		if(::llc::failed(result))
			break;
		::llc::sleep(1);
	}
	cnst ::llc::err_t stopResult = ::llc::serverStop(server.SocketServer);
	if(false == ::llc::failed(result))
		result = stopResult;
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(false == ::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}

sttc ::llc::err_t eventEnvelopeTest() {
	if_true_fe(!::llc_file_server::pathAllowed("dir/file.bin") || !::llc_file_server::pathAllowed("file.bin"));
	if_true_fe(::llc_file_server::pathAllowed("") || ::llc_file_server::pathAllowed("../escape") || ::llc_file_server::pathAllowed("dir/../escape"));
	if_true_fe(::llc_file_server::pathAllowed("/absolute") || ::llc_file_server::pathAllowed("C:/drive") || ::llc_file_server::pathAllowed("dir\\escape"));
	cnst char nulPath[] = {'a', 0, 'b'};
	if_true_fe(::llc_file_server::pathAllowed(::llc::vcst_t{nulPath, sizeof(nulPath)}));
	cnst ::llc::u0_t marker[] = {0xA5, 0x5A};
	::llc::SEvent<::llc::FILE_EVENT> file = {};
	if_fail_fe(file.Data.append(::llc::vcu0_c{marker}));
	if_fail_fe(::llc::fileEventWorkingDirectoryQuery(file));
	if_true_fe(file.Type != ::llc::FILE_EVENT_QueryWorkingDirectory || file.Data.size() != sizeof(marker) || file.Data[0] != marker[0] || file.Data[1] != marker[1]);

	::llc::SEvent<::llc::EVENT_PROCESS> process = {};
	cnst ::llc::u0_t command[] = {'l', 's'};
	if_fail_fe(::llc::processEventSave(process, ::llc::EVENT_PROCESS_Input, ::llc::vcu0_c{command}));
	::llc::SEvent<::llc::EVENT_AI> ai = {::llc::EVENT_AI_WorkStatus};
	if_fail_fe(ai.Data.append(::llc::vcu0_c{marker}));
	if_true_fe((::llc::u0_t)file.Type != (::llc::u0_t)process.Type || (::llc::u0_t)file.Type != (::llc::u0_t)ai.Type);

	::llc::au0_t wire = {0x7E};
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::SYSTEM_EVENT_File, file));
	if_true_fe(wire[0] != 0x7E);
	::llc::vcu0_t input = {wire.begin() + 1, wire.size() - 1};
	::llc::SEventSystem parent = {};
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::SYSTEM_EVENT_File);
	::llc::SEvent<::llc::FILE_EVENT> fileRead = {};
	if_fail_fe(parent.ExtractChild(fileRead));
	if_true_fe(fileRead.Type != file.Type || fileRead.Data != file.Data);

	::llc::au0_t processWire = {};
	if_fail_fe(::llc::systemEventSaveChild(processWire, ::llc::SYSTEM_EVENT_Process, process));
	input = processWire;
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::SYSTEM_EVENT_Process);
	::llc::SEvent<::llc::EVENT_PROCESS> processRead = {};
	if_fail_fe(parent.ExtractChild(processRead));
	if_true_fe(processRead.Type != process.Type || processRead.Data != process.Data);

	::llc::au0_t aiWire = {};
	if_fail_fe(::llc::systemEventSaveChild(aiWire, ::llc::SYSTEM_EVENT_AI, ai));
	input = aiWire;
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::SYSTEM_EVENT_AI);
	::llc::SEvent<::llc::EVENT_AI> aiRead = {};
	if_fail_fe(parent.ExtractChild(aiRead));
	if_true_fe(aiRead.Type != ai.Type || aiRead.Data != ai.Data);
	rtrn 0;
}

sttc ::llc::err_t fileEventTest() {
    if_fail_fe(::eventEnvelopeTest());
	stxp ::llc::vcst_t fileName = "_llc_event_file_test.bin";
	stxp ::llc::vcst_t treeName = "_llc_event_file_test_tree";
	stxp ::llc::vcst_t nestedDirectory = "_llc_event_file_test_tree/sub";
	stxp ::llc::vcst_t nestedFile = "_llc_event_file_test_tree/sub/file.bin";
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	cnst ::llc::u0_t tail[] = {'Q', 'R', 'S'};
	::llc::SEvent<::llc::FILE_EVENT> event;
	::llc::au0_t wire;
	::llc::vcu0_t input;
	::llc::SEvent<::llc::FILE_EVENT> received;
	if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_WriteRange, fileName, ::llc::rangeu3_t{0, sizeof(first)}, ::llc::vcu0_c{first}));
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));

	::llc::SEvent<::llc::FILE_EVENT> receipt;
	if_fail_fe(::llc::fileEventSave(receipt, ::llc::FILE_EVENT_QueryRangeHash, fileName, ::llc::rangeu3_t{0, sizeof(first)}, 7));
	::llc::au0_t receiptWire;
	if_fail_fe(receipt.Save(receiptWire));
	input = receiptWire;
	::llc::SEvent<::llc::FILE_EVENT> receivedReceipt;
	if_fail_fe(receivedReceipt.Load(input));
	::llc::vcst_t queryName = {};
	::llc::rangeu3_t queryRange = {};
	::llc::u2_t queryGeneration = {};
	if_fail_fe(::llc::fileEventLoad(receivedReceipt, ::llc::FILE_EVENT_QueryRangeHash, queryName, queryRange, queryGeneration));
	if_true_fe(queryName != fileName || queryRange.Offset || queryRange.Count != sizeof(first) || queryGeneration != 7);
	::llc::u3_t firstHash = {};
	if_fail_fe(::llc::crcGenerate(first, firstHash));
	::llc::SEvent<::llc::FILE_EVENT> apiReply; if_fail_fe(::llc::fileEventApply(receivedReceipt, apiReply));
	::llc::u3_t queryHash = {};
	::llc::err_t queryResult = -1;
	if_fail_fe(::llc::fileEventLoad(apiReply, ::llc::FILE_EVENT_RangeHashResult, queryName, queryRange, queryGeneration, queryHash, queryResult));
	if_true_fe(queryHash != firstHash || queryResult);

	::llc::SEvent<::llc::FILE_EVENT> directoryEvent;
	::llc::au0_t directoryWire;
	if_fail_fe(::llc::fileEventSave(directoryEvent, ::llc::FILE_EVENT_CreateDirectory, treeName));
	if_fail_fe(directoryEvent.Save(directoryWire));
	input = directoryWire;
	::llc::SEvent<::llc::FILE_EVENT> receivedDirectory;
	if_fail_fe(receivedDirectory.Load(input));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	directoryEvent.Data.clear();
	if_fail_fe(::llc::fileEventSave(directoryEvent, ::llc::FILE_EVENT_CreateDirectory, nestedDirectory));
	directoryWire.clear();
	if_fail_fe(directoryEvent.Save(directoryWire));
	input = directoryWire;
	if_fail_fe(receivedDirectory.Load(input));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));

	event.Data.clear();
	if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_WriteRange, nestedFile, ::llc::rangeu3_t{0, sizeof(first)}, ::llc::vcu0_c{first}));
	wire.clear();
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));
	event.Data.clear();
	if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_WriteRange, nestedFile, ::llc::rangeu3_t{70000, sizeof(tail)}, ::llc::vcu0_c{tail}));
	wire.clear();
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));
	cnst ::llc::s3_t nestedSize = ::llc::fileSize(nestedFile);
	if_true_fe(nestedSize != 70003);
	::llc::au0_t nestedTail;
	if_fail_fe(::llc::fileToMemory(nestedFile, nestedTail, 3, 70000));
	if_true_fe(nestedTail.size() != 3 || nestedTail[0] != tail[0] || nestedTail[1] != tail[1] || nestedTail[2] != tail[2]);
	receipt.Data.clear();
	if_fail_fe(::llc::fileEventSave(receipt, ::llc::FILE_EVENT_QueryRangeHash, nestedFile, ::llc::rangeu3_t{70000, sizeof(tail)}, 8));
	if_fail_fe(::llc::fileEventLoad(receipt, ::llc::FILE_EVENT_QueryRangeHash, queryName, queryRange, queryGeneration));
	if_true_fe(queryName != nestedFile || queryRange.Offset != 70000 || queryRange.Count != sizeof(tail) || queryGeneration != 8);
::llc::SEvent<::llc::FILE_EVENT> nestedReply;
if_fail_fe(::llc::fileEventApply(receipt, nestedReply));
::llc::u3_t nestedHash = {};
::llc::u3_t expectedNestedHash = {};
if_fail_fe(::llc::crcGenerate(tail, expectedNestedHash));
if_fail_fe(::llc::fileEventLoad(nestedReply, ::llc::FILE_EVENT_RangeHashResult, queryName, queryRange, queryGeneration, nestedHash, queryResult));
if_true_fe(queryName != nestedFile || queryRange.Offset != 70000 || queryRange.Count != sizeof(tail) || queryGeneration != 8 || queryResult || nestedHash != expectedNestedHash);
receipt.Data.clear();
if_fail_fe(::llc::fileEventSave(receipt, ::llc::FILE_EVENT_QueryRangeHash, nestedFile, ::llc::rangeu3_t{70004, 1}, 9));
if_true_fe(false == ::llc::failed(::llc::fileEventApply(receipt, nestedReply)));


	event.Data.clear();
	wire.clear();
	if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_WriteRange, fileName, ::llc::rangeu3_t{1, sizeof(second)}, ::llc::vcu0_c{second}));
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));

	::llc::au0_t actual;
	if_fail_fe(::llc::fileToMemory(fileName, actual));
	if_fail_fe(::llc::fileDelete(fileName));
	cnst ::llc::au0_t expected = {'A', 'X', 'Y', 'D'};
	if_true_fe(actual != expected);
	if_fail_fe(::llc::fileDelete(nestedFile));
	rtrn 0;
}

sttc ::llc::err_t file_event_test_entry_point(::llc::SRuntimeValues & runtimeValues) {
	cnst ::llc::SCommandLineArgs & args = runtimeValues.EntryPointArgs;
	if(0 <= ::llc::argsOptionIndex(args, "listen-tree"))
		rtrn ::fileEventTreeListen(args);
	if(0 <= ::llc::argsOptionIndex(args, "listen"))
		rtrn ::fileEventListen(args);
	if(args.Order.size()) {
		warning_printf("Usage: %.*s [-listen [packet-count] [-drop-first|-reject]]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	rtrn ::fileEventTest();
}
