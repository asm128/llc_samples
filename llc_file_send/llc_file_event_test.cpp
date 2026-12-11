#include "llc_file_event.h"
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
	::llc::u2_t receivedPackets = 0;
	if(serverStarted) {
		bool dropped = false;
		for(::llc::u2_t wait = 0; wait < 300000 && receivedPackets < expectedPackets; ++wait) {
			server.QueueReceived.clear();
			result = ::llc::serverPayloadCollect(server.SocketServer, server.QueueReceived);
			if(::llc::failed(result))
				break;
			result = server.QueueReceived.enumerate([&](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
				return messages.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
					if_true_fe(!message || !message->Payload.size());
					::llc::SEvent<::llc::FILE_EVENT> request;
					::llc::vcu0_t input = message->Payload;
					if_fail_fe(request.Load(input));
					if(request.Type != ::llc::FILE_EVENT_WriteRange)
						rtrn 0;
					if(dropFirst && !dropped) {
						dropped = true;
						warning_printf("%s", "Deliberately dropped first write event.");
						rtrn 0;
					}
					cnst ::llc::err_t writeResult = reject ? -1 : ::llc::fileEventApply(request);
					::llc::SEvent<::llc::FILE_EVENT> receipt;
					if_fail_fe(::llc::fileEventResult(receipt, request, writeResult));
					::llc::au0_t serialized;
					if_fail_fe(receipt.Save(serialized));
					if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
					::llc::SConnection & client = *server.SocketServer.Clients[iClient];
					if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized));
					++receivedPackets;
					rtrn 0;
				});
			});
			if(::llc::failed(result))
				break;
			::llc::sleep(10);
		}
		if(false == ::llc::failed(result) && receivedPackets != expectedPackets)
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

sttc ::llc::err_t fileEventTest() {
	stxp ::llc::vcst_t fileName = "_llc_file_event_test.bin";
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	::llc::SEvent<::llc::FILE_EVENT> event;
	::llc::au0_t wire;
	::llc::vcu0_t input;
	::llc::SEvent<::llc::FILE_EVENT> received;
	if_fail_fe(::llc::fileEventWrite(event, fileName, 0, first));
	if_fail_fe(event.Save(wire));
	input = wire;
	if_fail_fe(received.Load(input));
	if_fail_fe(::llc::fileEventApply(received));
	if_fail_fe(::llc::fileEventApply(received));

	::llc::u3_t expectedChecksum = {};
	if_fail_fe(::llc::crcGenerate(received.Data, expectedChecksum));
	::llc::SEvent<::llc::FILE_EVENT> receipt;
	if_fail_fe(::llc::fileEventResult(receipt, received, 0));
	::llc::au0_t receiptWire;
	if_fail_fe(receipt.Save(receiptWire));
	input = receiptWire;
	::llc::SEvent<::llc::FILE_EVENT> receivedReceipt;
	if_fail_fe(receivedReceipt.Load(input));
	::llc::u3_t actualChecksum = {};
	::llc::err_t writeResult = -1;
	if_fail_fe(::llc::fileEventResult(receivedReceipt, actualChecksum, writeResult));
	if_true_fe(actualChecksum != expectedChecksum || writeResult);

	event.Data.clear();
	wire.clear();
	if_fail_fe(::llc::fileEventWrite(event, fileName, 1, second));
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
	rtrn 0;
}

sttc ::llc::err_t file_event_test_entry_point(::llc::SRuntimeValues & runtimeValues) {
	cnst ::llc::SCommandLineArgs & args = runtimeValues.EntryPointArgs;
	if(0 <= ::llc::argsOptionIndex(args, "listen"))
		rtrn ::fileEventListen(args);
	if(args.Order.size()) {
		warning_printf("Usage: %.*s [-listen [packet-count] [-drop-first|-reject]]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	rtrn ::fileEventTest();
}
