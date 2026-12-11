#include "llc_file_event.h"
#include "llc_client_app.h"
#include "llc_chrono.h"
#include "llc_path.h"
#include "llc_runtime.h"

sttc ::llc::err_t file_send_entry_point(::llc::SRuntimeValues & runtimeValues);
LLC_OS_ENTRY_POINT(::file_send_entry_point);

sttc ::llc::err_t fileSendChunk(::llc::SClient & client, ::llc::vcst_t name, ::llc::u3_t offset, cnst ::llc::SEvent<::llc::FILE_EVENT> & request, ::llc::vcu0_t serialized) {
	::llc::u3_t checksum = {};
	if_fail_fe(::llc::crcGenerate(request.Data, checksum));
	for(::llc::u2_t attempt = 0; attempt < 3; ++attempt) {
		if_true_fe(client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE);
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized));
		bool confirmed = false;
		::llc::err_t writeResult = {};
		for(::llc::u2_t tick = 0; tick < 500 && !confirmed; ++tick) {
			if_true_fe(client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE);
			if_fail_fe(::llc::clientUpdate(client.SocketClient));
			::llc::TPacketQueue received;
			if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
			if_fail_fe(received.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
				if_true_fe(!message || !message->Payload.size());
				::llc::SEvent<::llc::FILE_EVENT> receipt;
				::llc::vcu0_t input = message->Payload;
				if_fail_fe(receipt.Load(input));
				if(receipt.Type != ::llc::FILE_EVENT_WriteResult)
					rtrn 0;
				::llc::u3_t receivedChecksum = {};
				::llc::err_t receivedResult = {};
				if_fail_fe(::llc::fileEventResult(receipt, receivedChecksum, receivedResult));
				if(receivedChecksum == checksum) {
					confirmed = true;
					writeResult = receivedResult;
				}
				rtrn 0;
			}));
			if(!confirmed)
				::llc::sleep(10);
		}
		if(confirmed) {
			if(::llc::failed(writeResult))
				warning_printf("Receiver rejected write at offset %" LLC_FMT_U3 " with code %i: %.*s.", offset, writeResult, LLC_VIEW_ARGS(name));
			rtrn writeResult;
		}
		if(attempt + 1 < 3)
			warning_printf("No write receipt at offset %" LLC_FMT_U3 "; retry %u/3: %.*s.", offset, attempt + 2, LLC_VIEW_ARGS(name));
	}
	warning_printf("File write was not confirmed at offset %" LLC_FMT_U3 ": %.*s.", offset, LLC_VIEW_ARGS(name));
	rtrn -1;
}

sttc ::llc::err_t fileSend(::llc::SClient & client, ::llc::vcst_t sourcePath, ::llc::vcst_t name) {
	cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourcePath);
	if(::llc::failed(sourceSize))
		rtrn (::llc::err_t)sourceSize;
	if((::llc::u3_t)sourceSize > (::llc::u2_t)-1) {
		warning_printf("File exceeds the current ranged-write capacity: %" LLC_FMT_S3 " bytes: %.*s.", sourceSize, LLC_VIEW_ARGS(sourcePath));
		rtrn -1;
	}

	stxp ::llc::u2_t CHUNK_SIZE = 60000;
	::llc::u3_t offset = 0;
	bool firstChunk = true;
	while(firstChunk || offset < (::llc::u3_t)sourceSize) {
		firstChunk = false;
		cnst ::llc::u2_t count = (::llc::u2_t)::llc::min((::llc::u3_t)CHUNK_SIZE, (::llc::u3_t)sourceSize - offset);
		::llc::au0_t bytes;
		if(count)
			if_fail_fe(::llc::fileToMemory(sourcePath, bytes, count, offset));
		::llc::SEvent<::llc::FILE_EVENT> request;
		if_fail_fe(::llc::fileEventWrite(request, name, offset, bytes));
		::llc::au0_t serialized;
		if_fail_fe(request.Save(serialized));
		cnst ::llc::err_t sendResult = ::fileSendChunk(client, name, offset, request, serialized);
		if(::llc::failed(sendResult))
			rtrn sendResult;
		offset += count;
	}
	always_printf("Confirmed %" LLC_FMT_U3 " bytes written: %.*s.", offset, LLC_VIEW_ARGS(name));
	rtrn 0;
}

sttc ::llc::err_t file_send_entry_point(::llc::SRuntimeValues & runtimeValues) {
	cnst ::llc::SCommandLineArgs & args = runtimeValues.EntryPointArgs;
	::llc::aobj<::llc::vcst_t> sendValues;
	if_fail_fe(::llc::argsOptionValues(args, "send", sendValues));
	if(sendValues.size() < 1 || sendValues.size() > 3 || args.Options.size() != sendValues.size() || args.Positionals.size()) {
		warning_printf("Usage: %.*s -send <file> [host] [port]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}

	cnst ::llc::vcst_t sourcePath = sendValues[0];
	::llc::vcst_t name = {};
	if_fail_fe(::llc::pathFilename(sourcePath, name));
	if(!name.size() || name.size() >= 256) {
		warning_printf("Invalid destination filename: %.*s.", LLC_VIEW_ARGS(name));
		rtrn -1;
	}
	cnst ::llc::vcst_t host = sendValues.size() > 1 ? sendValues[1] : ::llc::vcst_t{"192.168.1.5"};
	cnst ::llc::vcst_t port = sendValues.size() > 2 ? sendValues[2] : ::llc::vcst_t{"9865"};

	if_fail_fe(::llc::tcpipInitialize());
	::llc::SClient client = {};
	::llc::err_t result = ::llc::tcpipAddress(host, port, client.SocketClient.AddressConnect);
	if(false == ::llc::failed(result))
		result = ::llc::clientConnect(client.SocketClient);
	if(false == ::llc::failed(result))
		result = ::fileSend(client, sourcePath, name);
	if(client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE) {
		cnst ::llc::err_t disconnectResult = ::llc::clientDisconnect(client.SocketClient);
		if(false == ::llc::failed(result))
			result = disconnectResult;
	}
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(false == ::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}
