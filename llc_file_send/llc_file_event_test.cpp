#include "llc_event_file.h"
#include "llc_process_event.h"
#include "llc_event_system.h"
#include "llc_event_ai.h"
#include "llc_crc.h"
#include "llc_server_app.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_runtime.h"

using ::llc::u3_t, ::llc::s3_t;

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
					switch(parent.Type) {
					case ::llc::EVENT_SYSTEM_File: rtrn ::llc::eventExtractAndHandle<::llc::FILE_EVENT>(parent, [&](cnst ::llc::SEventView<::llc::FILE_EVENT> & request) -> ::llc::err_t {
					switch(request.Type) {
					case ::llc::FILE_EVENT_WriteRange: {
						if(dropFirst && !dropped) {
							dropped = true;
							warning_printf("%s", "Deliberately dropped first write event.");
							rtrn 0;
						}
						if(!reject)
							if_fail_fe(::llc::fileEventApply(request));
						rtrn 0;
					}
					case ::llc::FILE_EVENT_QueryRangeHash: break;
					default: llc_warning_unhandled_event(request); rtrn 0;
					}
::llc::SEvent<::llc::FILE_EVENT> receipt;
if(reject) {
::llc::SFileEventRangeHashQuery rejected = {};
input = request.Data;
if_fail_fe(rejected.Load(input));
receipt.Type = ::llc::FILE_EVENT_RangeHashResult;
if_fail_fe((::llc::SFileEventRangeHashResult{rejected.Name, rejected.Range, rejected.Generation, (::llc::u3_t)0, (::llc::err_t)-1}.Save(receipt.Data)));
}
else {
bool responseReady = false;
if_fail_fe(::llc::fileEventApply(request, receipt, responseReady));
if_true_fe(!responseReady);
}
::llc::SFileEventRangeHashResult receiptPayload = {};
input = receipt.Data;
if_fail_fe(receiptPayload.Load(input));
::llc::au0_t serialized;
					if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, receipt));
					if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
					::llc::SConnection & client = *server.SocketServer.Clients[iClient];
					if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized, true, true, 3));
					if(!receiptPayload.Result && receiptPayload.Range.Offset % 60000 == 0 && receiptPayload.Range.Offset / 60000 < expectedPackets && !(dropFirst && receiptPayload.Range.Offset == 0 && receiptPayload.Generation == 0)) {
						cnst ::llc::u2_t iRange = (::llc::u2_t)(receiptPayload.Range.Offset / 60000);
						if(!verifiedRanges[iRange]) {
							verifiedRanges[iRange] = 1;
							++verifiedPackets;
						}
					}
					rtrn 0;
					});
					default: llc_warning_unhandled_event(parent); rtrn 0;
					}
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
				switch(parent.Type) {
				case ::llc::EVENT_SYSTEM_File: rtrn ::llc::eventExtractAndHandle<::llc::FILE_EVENT>(parent, [&](cnst ::llc::SEventView<::llc::FILE_EVENT> & request) -> ::llc::err_t {
				switch(request.Type) {
				case ::llc::FILE_EVENT_WriteRange:
				case ::llc::FILE_EVENT_CreateDirectory:
					if_fail_w(::llc::fileEventApply(request));
					rtrn 0;
				case ::llc::FILE_EVENT_QueryRangeHash: break;
				default: llc_warning_unhandled_event(request); rtrn 0;
				}
::llc::SEvent<::llc::FILE_EVENT> receipt;
bool responseReady = false;
if_fail_fe(::llc::fileEventApply(request, receipt, responseReady));
if_true_fe(!responseReady);
::llc::au0_t serialized;
				if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, receipt));
				if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
				::llc::SConnection & client = *server.SocketServer.Clients[iClient];
				if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized, true, true, 3));
				rtrn 0;
				});
				default: llc_warning_unhandled_event(parent); rtrn 0;
				}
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
	cnst ::llc::u0_t marker[] = {0xA5, 0x5A};
	::llc::SEvent<::llc::FILE_EVENT> file = {::llc::FILE_EVENT_QueryWorkingDirectory};
	if_fail_fe(file.Data.append(::llc::vcu0_c{marker}));
	if_true_fe(file.Type != ::llc::FILE_EVENT_QueryWorkingDirectory || file.Data.size() != sizeof(marker) || file.Data[0] != marker[0] || file.Data[1] != marker[1]);

	::llc::SEvent<::llc::EVENT_PROCESS> process = {};
	cnst ::llc::u0_t command[] = {'l', 's'};
	if_fail_fe(::llc::processEventSave(process, ::llc::EVENT_PROCESS_Input, ::llc::vcu0_c{command}));
	::llc::SEvent<::llc::EVENT_AI> ai = {::llc::EVENT_AI_WorkStatus};
	if_fail_fe(ai.Data.append(::llc::vcu0_c{marker}));

	::llc::au0_t wire = {0x7E};
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, file));
	if_true_fe(wire[0] != 0x7E);
	::llc::vcu0_t input = {wire.begin() + 1, wire.size() - 1};
	::llc::SEventSystem parent = {};
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::EVENT_SYSTEM_File);
	::llc::SEvent<::llc::FILE_EVENT> fileRead = {};
	if_fail_fe(parent.ExtractChild(fileRead));
	if_true_fe(fileRead.Type != file.Type || fileRead.Data != file.Data);

	::llc::au0_t processWire = {};
	if_fail_fe(::llc::systemEventSaveChild(processWire, ::llc::EVENT_SYSTEM_Process, process));
	input = processWire;
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::EVENT_SYSTEM_Process);
	::llc::SEvent<::llc::EVENT_PROCESS> processRead = {};
	if_fail_fe(parent.ExtractChild(processRead));
	if_true_fe(processRead.Type != process.Type || processRead.Data != process.Data);

	::llc::au0_t aiWire = {};
	if_fail_fe(::llc::systemEventSaveChild(aiWire, ::llc::EVENT_SYSTEM_AI, ai));
	input = aiWire;
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::EVENT_SYSTEM_AI);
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
	event.Type = ::llc::FILE_EVENT_WriteRange;
	if_fail_fe((::llc::SFileEventWriteRange{fileName, {0, sizeof(first)}, ::llc::vcu0_c{first}}.Save(event.Data)));
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));

	stxp ::llc::vcst_t heldFile = "_llc_event_file_test_open.bin";
	::llc::SFileEventReceiver receiver = {};
	::llc::SEvent<::llc::FILE_EVENT> heldWrite = {::llc::FILE_EVENT_WriteRange};
	if_fail_fe((::llc::SFileEventWriteRange{heldFile, {0, sizeof(first)}, ::llc::vcu0_c{first}}.Save(heldWrite.Data)));
	::llc::SEvent<::llc::FILE_EVENT> heldResponse = {};
	bool heldResponseReady = false;
	if_fail_fe(::llc::fileEventApply(heldWrite, heldResponse, heldResponseReady, &receiver));
	if_true_fe(heldResponseReady || receiver.OpenFiles.size() != 1);
	::llc::SEvent<::llc::FILE_EVENT> heldQuery = {::llc::FILE_EVENT_QueryRangeHash};
	if_fail_fe((::llc::SFileEventRangeHashQuery{heldFile, {0, sizeof(first)}, 1}.Save(heldQuery.Data)));
	if_fail_fe(::llc::fileEventApply(heldQuery, heldResponse, heldResponseReady, &receiver));
	if_true_fe(!heldResponseReady || receiver.OpenFiles.size() != 1);
	::llc::SFileEventRangeHashResult heldHash = {};
	::llc::vcu0_t heldHashData = heldResponse.Data;
	if_fail_fe(heldHash.Load(heldHashData));
	::llc::u3_t expectedHeldHash = {};
	if_fail_fe(::llc::crcGenerate(first, expectedHeldHash));
	if_true_fe(heldHash.Result || heldHash.Hash != expectedHeldHash);
	::llc::SEvent<::llc::FILE_EVENT> release = {::llc::FILE_EVENT_ReleaseFile};
	if_fail_fe((::llc::SFileEventPath{heldFile}.Save(release.Data)));
	if_fail_fe(::llc::fileEventApply(release, heldResponse, heldResponseReady, &receiver));
	if_true_fe(heldResponseReady || receiver.OpenFiles.size());
	if_fail_fe(::llc::fileEventApply(heldWrite, heldResponse, heldResponseReady, &receiver));
	if_true_fe(receiver.OpenFiles.size() != 1);
	if_fail_fe(::llc::fileEventReceiverCloseIdle(receiver, receiver.OpenFiles[0].LastWriteMs + 30000));
	if_true_fe(receiver.OpenFiles.size());
	if_fail_fe(::llc::fileDelete(heldFile));

	::llc::SEvent<::llc::FILE_EVENT> receipt;
	receipt.Type = ::llc::FILE_EVENT_QueryRangeHash;
	if_fail_fe((::llc::SFileEventRangeHashQuery{fileName, {0, sizeof(first)}, 7}.Save(receipt.Data)));
	::llc::au0_t receiptWire;
	if_fail_fe(receipt.Save(receiptWire));
	input = receiptWire;
	::llc::SEvent<::llc::FILE_EVENT> receivedReceipt;
	if_fail_fe(receivedReceipt.Load(input));
	::llc::SFileEventRangeHashQuery queryPayload = {};
	input = receivedReceipt.Data;
	if_fail_fe(queryPayload.Load(input));
	if_true_fe(queryPayload.Name != fileName || queryPayload.Range.Offset || queryPayload.Range.Count != sizeof(first) || queryPayload.Generation != 7);
	::llc::u3_t firstHash = {};
	if_fail_fe(::llc::crcGenerate(first, firstHash));
	::llc::SEvent<::llc::FILE_EVENT> apiReply;
	bool responseReady = false;
	if_fail_fe(::llc::fileEventApply(receivedReceipt, apiReply, responseReady));
	if_true_fe(!responseReady);
	::llc::SFileEventRangeHashResult resultPayload = {};
	input = apiReply.Data;
	if_fail_fe(resultPayload.Load(input));
	if_true_fe(resultPayload.Hash != firstHash || resultPayload.Result);

	::llc::SEvent<::llc::FILE_EVENT> directoryEvent;
	::llc::au0_t directoryWire;
	directoryEvent.Type = ::llc::FILE_EVENT_CreateDirectory;
	if_fail_fe((::llc::SFileEventPath{treeName}.Save(directoryEvent.Data)));
	if_fail_fe(directoryEvent.Save(directoryWire));
	input = directoryWire;
	::llc::SEvent<::llc::FILE_EVENT> receivedDirectory;
	if_fail_fe(receivedDirectory.Load(input));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	directoryEvent.Data.clear();
	if_fail_fe((::llc::SFileEventPath{nestedDirectory}.Save(directoryEvent.Data)));
	directoryWire.clear();
	if_fail_fe(directoryEvent.Save(directoryWire));
	input = directoryWire;
	if_fail_fe(receivedDirectory.Load(input));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));

	event.Data.clear();
	if_fail_fe((::llc::SFileEventWriteRange{nestedFile, {0, sizeof(first)}, ::llc::vcu0_c{first}}.Save(event.Data)));
	wire.clear();
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));
	event.Data.clear();
	if_fail_fe((::llc::SFileEventWriteRange{nestedFile, {70000, sizeof(tail)}, ::llc::vcu0_c{tail}}.Save(event.Data)));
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
	if_fail_fe((::llc::SFileEventRangeHashQuery{nestedFile, {70000, sizeof(tail)}, 8}.Save(receipt.Data)));
	input = receipt.Data;
	if_fail_fe(queryPayload.Load(input));
	if_true_fe(queryPayload.Name != nestedFile || queryPayload.Range.Offset != 70000 || queryPayload.Range.Count != sizeof(tail) || queryPayload.Generation != 8);
::llc::SEvent<::llc::FILE_EVENT> nestedReply;
if_fail_fe(::llc::fileEventApply(receipt, nestedReply, responseReady));
if_true_fe(!responseReady);
::llc::u3_t expectedNestedHash = {};
if_fail_fe(::llc::crcGenerate(tail, expectedNestedHash));
input = nestedReply.Data;
if_fail_fe(resultPayload.Load(input));
if_true_fe(resultPayload.Name != nestedFile || resultPayload.Range.Offset != 70000 || resultPayload.Range.Count != sizeof(tail) || resultPayload.Generation != 8 || resultPayload.Result || resultPayload.Hash != expectedNestedHash);
receipt.Data.clear();
if_fail_fe((::llc::SFileEventRangeHashQuery{nestedFile, {70004, 1}, 9}.Save(receipt.Data)));
::llc::SEvent<::llc::FILE_EVENT> missingReply;
if_fail_fe(::llc::fileEventApply(receipt, missingReply, responseReady));
if_true_fe(!responseReady || missingReply.Type != ::llc::FILE_EVENT_RangeHashResult);
input = missingReply.Data;
if_fail_fe(resultPayload.Load(input));
if_true_fe(resultPayload.Name != nestedFile || resultPayload.Range.Offset != 70004 || resultPayload.Range.Count != 1 || resultPayload.Generation != 9 || !::llc::failed(resultPayload.Result));


	event.Data.clear();
	wire.clear();
	if_fail_fe((::llc::SFileEventWriteRange{fileName, {1, sizeof(second)}, ::llc::vcu0_c{second}}.Save(event.Data)));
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
