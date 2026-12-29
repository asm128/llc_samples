#include "llc_event_file.h"
#include "llc_event_system.h"
#include "llc_crc.h"
#include "llc_server_app.h"
#include "llc_chrono.h"
#include "llc_parse.h"
#include "llc_runtime.h"

sttc ::llc::err_t file_event_test_entry_point(::llc::SRuntimeValues & runtimeValues);
LLC_OS_ENTRY_POINT(::file_event_test_entry_point);

sttc ::llc::err_t fileEventReadWire(::llc::vcu0_t input, ::llc::SEventView<::llc::FILE_EVENT> & event) {
	::llc::SEViewSystem parent = {};
	if_fail_fe(parent.Load(input));
	if_true_fe(input.size());
	if(parent.Type != ::llc::EVENT_SYSTEM_File)
		rtrn 1;
	input = parent.Data;
	if_fail_fe(event.Load(input));
	if_true_fe(input.size());
	rtrn 0;
}

sttc ::llc::err_t fileEventSendReply(::llc::SServer & server, ::llc::u2_t iClient, cnst ::llc::SEvent<::llc::FILE_EVENT> & reply) {
	if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
	::llc::au0_t serialized;
	if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, reply));
	::llc::SConnection & client = *server.SocketServer.Clients[iClient];
	rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
}

sttc bool fileEventLocalFixture(::llc::SServer & server, ::llc::u2_t iClient, cnst ::llc::SEventView<::llc::FILE_EVENT> & request, ::llc::vcst_t fileName) {
	bool local = false;
	{
		::llc::lock_guard lock(server.SocketServer.Mutex);
		for(cnst ::llc::pobj<::llc::SSocketConnection> & socket : server.SocketServer.Sockets)
			if(socket && socket->IdConnection == iClient && socket->Address.IP == server.SocketServer.Address.IP)
				local = true;
	}
	if(!local)
		rtrn false;
	::llc::vcu0_t input = request.Data;
	if(request.Type == ::llc::FILE_EVENT_WriteRange) {
		::llc::SFileEventWriteRange payload = {};
		rtrn !::llc::failed(payload.Load(input)) && !input.size() && payload.Name == fileName;
	}
	if(request.Type == ::llc::FILE_EVENT_QueryRangeHash) {
		::llc::SFileEventRangeHashQuery payload = {};
		rtrn !::llc::failed(payload.Load(input)) && !input.size() && payload.Name == fileName;
	}
	rtrn false;
}

sttc ::llc::err_t fileEventListen(cnst ::llc::SCommandLineArgs & args) {
	cnst ::llc::err_t listenIndex = ::llc::argsOptionIndex(args, "listen");
	cnst bool dropFirst = 0 <= ::llc::argsOptionIndex(args, "drop-first");
	cnst bool reject = 0 <= ::llc::argsOptionIndex(args, "reject");
	cnst ::llc::err_t localIndex = ::llc::argsOptionIndex(args, "local-file");
	if(0 > listenIndex || args.Positionals.size() || args.Options.size() != 1U + dropFirst + reject + (localIndex >= 0) || (dropFirst && reject)) {
		warning_printf("Usage: %.*s -listen [packet-count] [-drop-first|-reject] [-local-file filename]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	::llc::vcst_t localFile = {};
	if(localIndex >= 0) {
		localFile = args.Options[(::llc::u2_t)localIndex].Val;
		if_true_fe(!localFile.size() || localFile == "." || localFile == "..");
		for(char c : localFile)
			if_true_fe(c == '/' || c == '\\' || c == ':');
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
	::llc::u2_t verifiedPackets = 0, writes = 0, queries = 0, replies = 0, silentQueries = 0;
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
					::llc::SEventView<::llc::FILE_EVENT> request = {};
					cnst ::llc::err_t decoded = ::fileEventReadWire(message->Payload, request);
					if_fail_fe(decoded);
					if(decoded || (localFile.size() && !::fileEventLocalFixture(server, iClient, request, localFile)))
						rtrn 0;
					if(request.Type == ::llc::FILE_EVENT_WriteRange) {
						++writes;
						if(dropFirst && !dropped) {
							dropped = true;
							warning_printf("%s", "Deliberately dropped first write event.");
							rtrn 0;
						}
						if(!reject)
							if_fail_w(::llc::fileEventApply(request));
						rtrn 0;
					}
					if(request.Type != ::llc::FILE_EVENT_QueryRangeHash)
						rtrn 0;
					++queries;
					::llc::SEvent<::llc::FILE_EVENT> reply = {};
					bool responseReady = false;
					if(!reject)
						if_fail_w(::llc::fileEventApply(request, reply, responseReady));
					if(!responseReady) {
						++silentQueries;
						rtrn 0;
					}
					::llc::SFileEventRangeHashResult receipt = {};
					::llc::vcu0_t input = reply.Data;
					if_fail_fe(receipt.Load(input));
					if_true_fe(input.size() || reply.Type != ::llc::FILE_EVENT_RangeHashResult || receipt.Result);
					if_fail_fe(::fileEventSendReply(server, iClient, reply));
					++replies;
					if(receipt.Range.Offset % 60000 == 0 && receipt.Range.Offset / 60000 < expectedPackets) {
						cnst ::llc::u2_t iRange = (::llc::u2_t)(receipt.Range.Offset / 60000);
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
	always_printf("File application events: writes=%u queries=%u hashReplies=%u silentQueries=%u.", writes, queries, replies, silentQueries);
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
				::llc::SEventView<::llc::FILE_EVENT> request = {};
				cnst ::llc::err_t decoded = ::fileEventReadWire(message->Payload, request);
				if_fail_fe(decoded);
				if(decoded || (request.Type != ::llc::FILE_EVENT_WriteRange && request.Type != ::llc::FILE_EVENT_CreateDirectory && request.Type != ::llc::FILE_EVENT_QueryRangeHash))
					rtrn 0;
				::llc::SEvent<::llc::FILE_EVENT> reply = {};
				bool responseReady = false;
				if_fail_w(::llc::fileEventApply(request, reply, responseReady));
				if(responseReady)
					if_fail_fe(::fileEventSendReply(server, iClient, reply));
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

tplt<tpnm T>
sttc ::llc::err_t fileEventTestApply(::llc::FILE_EVENT type, cnst T & payload, ::llc::SEvent<::llc::FILE_EVENT> & reply, bool & responseReady) {
	::llc::SEvent<::llc::FILE_EVENT> event{type};
	if_fail_fe(payload.Save(event.Data));
	::llc::au0_t wire;
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, event));
	::llc::SEventView<::llc::FILE_EVENT> request = {};
	if_fail_fe(::fileEventReadWire(wire, request));
	if_true_fe(request.Type != type || request.Data != event.Data);
	rtrn ::llc::fileEventApply(request, reply, responseReady);
}

sttc ::llc::err_t fileEventTestWrite(::llc::vcst_t name, ::llc::rangeu3_t range, ::llc::vcu0_t bytes) {
	::llc::SEvent<::llc::FILE_EVENT> reply = {};
	bool responseReady = true;
	if_fail_fe(::fileEventTestApply(::llc::FILE_EVENT_WriteRange, ::llc::SFileEventWriteRange{name, range, bytes}, reply, responseReady));
	if_true_fe(responseReady || reply.Data.size());
	rtrn 0;
}

sttc ::llc::err_t fileEventTestHash(::llc::vcst_t name, ::llc::rangeu3_t range, ::llc::u2_t generation, ::llc::vcu0_t bytes) {
	::llc::SEvent<::llc::FILE_EVENT> reply = {};
	bool responseReady = false;
	if_fail_fe(::fileEventTestApply(::llc::FILE_EVENT_QueryRangeHash, ::llc::SFileEventRangeHashQuery{name, range, generation}, reply, responseReady));
	if_true_fe(!responseReady || reply.Type != ::llc::FILE_EVENT_RangeHashResult);
	::llc::au0_t wire;
	if_fail_fe(::llc::systemEventSaveChild(wire, ::llc::EVENT_SYSTEM_File, reply));
	::llc::SEventView<::llc::FILE_EVENT> received = {};
	if_fail_fe(::fileEventReadWire(wire, received));
	if_true_fe(received.Type != ::llc::FILE_EVENT_RangeHashResult);
	::llc::SFileEventRangeHashResult result = {};
	::llc::vcu0_t input = received.Data;
	if_fail_fe(result.Load(input));
	::llc::u3_t expectedHash = {};
	if_fail_fe(::llc::crcGenerate(bytes, expectedHash));
	if_true_fe(input.size() || result.Name != name || result.Range.Offset != range.Offset || result.Range.Count != range.Count || result.Generation != generation || result.Hash != expectedHash || result.Result);
	rtrn 0;
}

sttc ::llc::err_t fileEventTest() {
	stxp ::llc::vcst_t fileName = "_llc_event_file_test.bin";
	stxp ::llc::vcst_t treeName = "_llc_event_file_test_tree";
	stxp ::llc::vcst_t nestedDirectory = "_llc_event_file_test_tree/sub";
	stxp ::llc::vcst_t nestedFile = "_llc_event_file_test_tree/sub/file.bin";
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	cnst ::llc::u0_t tail[] = {'Q', 'R', 'S'};
	for(::llc::u2_t i = 0; i < 2; ++i)
		if_fail_fe(::fileEventTestWrite(fileName, {0, sizeof(first)}, first));
	if_fail_fe(::fileEventTestHash(fileName, {0, sizeof(first)}, 7, first));
	for(::llc::vcst_t directory : {treeName, nestedDirectory}) {
		::llc::SEvent<::llc::FILE_EVENT> reply = {};
		bool responseReady = true;
		for(::llc::u2_t i = 0; i < 2; ++i) {
			if_fail_fe(::fileEventTestApply(::llc::FILE_EVENT_CreateDirectory, ::llc::SFileEventPath{directory}, reply, responseReady));
			if_true_fe(responseReady || reply.Data.size());
		}
	}
	for(::llc::u2_t i = 0; i < 2; ++i) {
		if_fail_fe(::fileEventTestWrite(nestedFile, {0, sizeof(first)}, first));
		if_fail_fe(::fileEventTestWrite(nestedFile, {70000, sizeof(tail)}, tail));
	}
	if_true_fe(::llc::fileSize(nestedFile) != 70003);
	::llc::au0_t nestedTail;
	if_fail_fe(::llc::fileToMemory(nestedFile, nestedTail, 3, 70000));
	if_true_fe(nestedTail != ::llc::vcu0_t{tail});
	{
		::llc::SEvent<::llc::FILE_EVENT> reply = {};
		bool responseReady = true;
		cnst ::llc::err_t invalid = ::fileEventTestApply(::llc::FILE_EVENT_QueryRangeHash, ::llc::SFileEventRangeHashQuery{nestedFile, {70004, 1}, 9}, reply, responseReady);
		if_true_fe(!::llc::failed(invalid) || responseReady || reply.Data.size());
	}
	if_fail_fe(::fileEventTestHash(nestedFile, {70000, sizeof(tail)}, 10, tail));
	for(::llc::u2_t i = 0; i < 2; ++i)
		if_fail_fe(::fileEventTestWrite(fileName, {1, sizeof(second)}, second));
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
