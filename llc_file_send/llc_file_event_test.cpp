#include "llc_event_file.h"
#include "llc_event_system.h"
#include "llc_crc.h"
#include "llc_server_app.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_runtime.h"

sttc ::llc::err_t file_event_test_entry_point(::llc::SRuntimeValues & runtimeValues);
LLC_OS_ENTRY_POINT(::file_event_test_entry_point);

sttc ::llc::err_t fileEventListen(cnst ::llc::SCommandLineArgs & args) {
	cnst ::llc::err_t listenIndex = ::llc::argsOptionIndex(args, "listen");
	cnst bool dropFirst = 0 <= ::llc::argsOptionIndex(args, "drop-first");
	cnst bool reject = 0 <= ::llc::argsOptionIndex(args, "reject");
	if(0 > listenIndex || args.Positionals.size() || args.Options.size() != 1U + dropFirst + reject || (dropFirst && reject)) {
		warning_printf("Usage: %.*s -listen [packet-count] [-drop-first|-reject]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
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
	::llc::err_t result = ::llc::serverStart(server.SocketServer, 9865, 0);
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
					::llc::SEventSystem parent;
					::llc::vcu0_t input = message->Payload;
					if_fail_fe(parent.Load(input));
					if(parent.Type != ::llc::EVENT_SYSTEM_File) rtrn 0;
					::llc::SEventView<::llc::FILE_EVENT> request;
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
					if(reject) rtrn 0; // Deliberately withhold the hash response.
					::llc::SEvent<::llc::FILE_EVENT> receipt;
					bool responseReady = false;
					cnst ::llc::err_t queryResult = ::llc::fileEventApply(request, receipt, responseReady);
					if(::llc::failed(queryResult) || !responseReady) rtrn 0;
					if_true_fe(receipt.Type != ::llc::FILE_EVENT_RangeHashResult);
					::llc::SFileEventRangeHashResult payload = {};
					::llc::vcu0_t receiptData = receipt.Data;
					if_fail_fe(payload.Load(receiptData));
					if_true_fe(receiptData.size());
					cnst ::llc::rangeu3_t & range = payload.Range;
					cnst ::llc::u2_t generation = payload.Generation;
					cnst ::llc::err_t resultHash = payload.Result;
					::llc::au0_t serialized;
					if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, receipt));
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
				::llc::SEventSystem parent;
				::llc::vcu0_t input = message->Payload;
				if_fail_fe(parent.Load(input));
					if(parent.Type != ::llc::EVENT_SYSTEM_File) rtrn 0;
					::llc::SEventView<::llc::FILE_EVENT> request;
					if_fail_fe(parent.ExtractChild(request));
				if(request.Type == ::llc::FILE_EVENT_WriteRange || request.Type == ::llc::FILE_EVENT_CreateDirectory) {
					if_fail_w(::llc::fileEventApply(request));
					rtrn 0;
				}
				if(request.Type != ::llc::FILE_EVENT_QueryRangeHash) rtrn 0;
				::llc::SEvent<::llc::FILE_EVENT> receipt;
				bool responseReady = false;
				cnst ::llc::err_t queryResult = ::llc::fileEventApply(request, receipt, responseReady);
				if(::llc::failed(queryResult) || !responseReady) rtrn 0;
				::llc::au0_t serialized;
				if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, receipt));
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

sttc ::llc::err_t fileEventTestRead(::llc::vcu0_t input, ::llc::SEvent<::llc::FILE_EVENT> & event) {
	::llc::SEventSystem parent;
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size() || parent.Type != ::llc::EVENT_SYSTEM_File);
	rtrn parent.ExtractChild(event);
}

sttc ::llc::err_t fileEventTest() {
	stxp ::llc::vcst_t fileName = "_llc_event_file_test.bin";
	stxp ::llc::vcst_t treeName = "_llc_event_file_test_tree";
	stxp ::llc::vcst_t nestedDirectory = "_llc_event_file_test_tree/sub";
	stxp ::llc::vcst_t nestedFile = "_llc_event_file_test_tree/sub/file.bin";
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	cnst ::llc::u0_t tail[] = {'Q', 'R', 'S'};
	::llc::SEvent<::llc::FILE_EVENT> event = {::llc::FILE_EVENT_WriteRange};
	::llc::au0_t wire;
	::llc::SEvent<::llc::FILE_EVENT> received;
	if_fail_fe((::llc::SFileEventWriteRange{fileName, {0, sizeof(first)}, ::llc::vcu0_c{first}}.Save(event.Data)));
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, event));
	if_fail_fe(::fileEventTestRead(wire, received));
	::llc::SEvent<::llc::FILE_EVENT> mutationReply;
	bool responseReady = true;
	if_fail_fe(::llc::fileEventApply(received, mutationReply, responseReady));
	if_true_fe(responseReady);
	if_fail_fe(::llc::fileEventApply(received));

	::llc::SEvent<::llc::FILE_EVENT> receipt = {::llc::FILE_EVENT_QueryRangeHash};
	if_fail_fe((::llc::SFileEventRangeHashQuery{fileName, {0, sizeof(first)}, 7}.Save(receipt.Data)));
	::llc::au0_t receiptWire;
	if_fail_fe(::llc::systemEventSaveChild(receiptWire, ::llc::EVENT_SYSTEM_File, receipt));
	::llc::SEvent<::llc::FILE_EVENT> receivedReceipt;
	if_fail_fe(::fileEventTestRead(receiptWire, receivedReceipt));
	if_true_fe(receivedReceipt.Type != ::llc::FILE_EVENT_QueryRangeHash);
	::llc::SFileEventRangeHashQuery query = {};
	::llc::vcu0_t input = receivedReceipt.Data;
	if_fail_fe(query.Load(input));
	if_true_fe(input.size() || query.Name != fileName || query.Range.Offset || query.Range.Count != sizeof(first) || query.Generation != 7);
	::llc::u3_t firstHash = {};
	if_fail_fe(::llc::crcGenerate(first, firstHash));
	::llc::SEvent<::llc::FILE_EVENT> apiReply;
	if_fail_fe(::llc::fileEventApply(receivedReceipt, apiReply, responseReady));
	if_true_fe(!responseReady);
	::llc::au0_t replyWire;
	if_fail_fe(::llc::systemEventSaveChild(replyWire, ::llc::EVENT_SYSTEM_File, apiReply));
	::llc::SEvent<::llc::FILE_EVENT> receivedReply;
	if_fail_fe(::fileEventTestRead(replyWire, receivedReply));
	if_true_fe(receivedReply.Type != ::llc::FILE_EVENT_RangeHashResult);
	::llc::SFileEventRangeHashResult result = {};
	input = receivedReply.Data;
	if_fail_fe(result.Load(input));
	if_true_fe(input.size() || result.Name != fileName || result.Range.Offset || result.Range.Count != sizeof(first) || result.Generation != 7 || result.Hash != firstHash || result.Result);

	::llc::SEvent<::llc::FILE_EVENT> directoryEvent = {::llc::FILE_EVENT_CreateDirectory};
	::llc::au0_t directoryWire;
	if_fail_fe((::llc::SFileEventPath{treeName}.Save(directoryEvent.Data)));
	if_fail_fe(::llc::systemEventSaveChild(directoryWire, ::llc::EVENT_SYSTEM_File, directoryEvent));
	::llc::SEvent<::llc::FILE_EVENT> receivedDirectory;
	if_fail_fe(::fileEventTestRead(directoryWire, receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	directoryEvent.Data.clear();
	if_fail_fe((::llc::SFileEventPath{nestedDirectory}.Save(directoryEvent.Data)));
	directoryWire.clear();
	if_fail_fe(::llc::systemEventSaveChild(directoryWire, ::llc::EVENT_SYSTEM_File, directoryEvent));
	if_fail_fe(::fileEventTestRead(directoryWire, receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));
	if_fail_fe(::llc::fileEventApply(receivedDirectory));

	event.Data.clear();
	if_fail_fe((::llc::SFileEventWriteRange{nestedFile, {0, sizeof(first)}, ::llc::vcu0_c{first}}.Save(event.Data)));
	wire.clear();
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, event));
	if_fail_fe(::fileEventTestRead(wire, received));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));
	event.Data.clear();
	if_fail_fe((::llc::SFileEventWriteRange{nestedFile, {70000, sizeof(tail)}, ::llc::vcu0_c{tail}}.Save(event.Data)));
	wire.clear();
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, event));
	if_fail_fe(::fileEventTestRead(wire, received));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));
	cnst ::llc::s3_t nestedSize = ::llc::fileSize(nestedFile);
	if_true_fe(nestedSize != 70003);
	::llc::au0_t nestedTail;
	if_fail_fe(::llc::fileToMemory(nestedFile, nestedTail, 3, 70000));
	if_true_fe(nestedTail.size() != 3 || nestedTail[0] != tail[0] || nestedTail[1] != tail[1] || nestedTail[2] != tail[2]);

	receipt.Data.clear();
	if_fail_fe((::llc::SFileEventRangeHashQuery{nestedFile, {70000, sizeof(tail)}, 8}.Save(receipt.Data)));
	if_true_fe(receipt.Type != ::llc::FILE_EVENT_QueryRangeHash);
	input = receipt.Data;
	if_fail_fe(query.Load(input));
	if_true_fe(input.size() || query.Name != nestedFile || query.Range.Offset != 70000 || query.Range.Count != sizeof(tail) || query.Generation != 8);
	::llc::SEvent<::llc::FILE_EVENT> nestedReply;
	if_fail_fe(::llc::fileEventApply(receipt, nestedReply, responseReady));
	if_true_fe(!responseReady || nestedReply.Type != ::llc::FILE_EVENT_RangeHashResult);
	::llc::u3_t expectedNestedHash = {};
	if_fail_fe(::llc::crcGenerate(tail, expectedNestedHash));
	input = nestedReply.Data;
	if_fail_fe(result.Load(input));
	if_true_fe(input.size() || result.Name != nestedFile || result.Range.Offset != 70000 || result.Range.Count != sizeof(tail) || result.Generation != 8 || result.Result || result.Hash != expectedNestedHash);

	receipt.Data.clear();
	if_fail_fe((::llc::SFileEventRangeHashQuery{nestedFile, {70004, 1}, 9}.Save(receipt.Data)));
	nestedReply.Data.clear();
	responseReady = true;
	if_true_fe(false == ::llc::failed(::llc::fileEventApply(receipt, nestedReply, responseReady)) || responseReady || nestedReply.Data.size());

	event.Data.clear();
	if_fail_fe((::llc::SFileEventWriteRange{fileName, {1, sizeof(second)}, ::llc::vcu0_c{second}}.Save(event.Data)));
	wire.clear();
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, event));
	if_fail_fe(::fileEventTestRead(wire, received));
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
