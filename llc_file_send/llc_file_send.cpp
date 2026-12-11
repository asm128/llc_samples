#include "llc_file_event.h"
#include "llc_png.h"
#include "llc_client_app.h"
#include "llc_chrono.h"
#include "llc_path.h"
#include "llc_runtime.h"

sttc ::llc::err_t file_send_entry_point(::llc::SRuntimeValues & runtimeValues);
LLC_OS_ENTRY_POINT(::file_send_entry_point);

sttc ::llc::err_t fileSend(::llc::SClient & client, ::llc::vcst_t sourcePath, ::llc::vcst_t name) {
	cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourcePath);
	if(::llc::failed(sourceSize))
		rtrn (::llc::err_t)sourceSize;
	if((::llc::u3_t)sourceSize > (::llc::u2_t)-1) {
		warning_printf("File exceeds the current ranged-write capacity: %" LLC_FMT_S3 " bytes: %.*s.", sourceSize, LLC_VIEW_ARGS(sourcePath));
		rtrn -1;
	}

	stxp ::llc::u2_t CHUNK_SIZE = 60000;
	cnst ::llc::u2_t chunkCount = sourceSize ? (::llc::u2_t)(((::llc::u3_t)sourceSize + CHUNK_SIZE - 1) / CHUNK_SIZE) : 1;
	::llc::au2_t hashes;
	::llc::au0_t confirmed;
	if_fail_fe(::llc::resize_obj(chunkCount, hashes, confirmed));
	::llc::u2_t confirmedCount = 0;
	::llc::u2_t round = 0;
	while(round < 5 && confirmedCount < chunkCount) {
		::llc::au0_t responded;
		if_fail_fe(::llc::resize_obj(chunkCount, responded));
		cnst ::llc::u2_t pendingCount = chunkCount - confirmedCount;
		::llc::u2_t respondedCount = 0;
		if_fail_fe(confirmed.enumerate([&](::llc::u2_t i, ::llc::u0_t & isConfirmed) {
			if(isConfirmed)
				rtrn 0;
			cnst ::llc::u3_t offset = (::llc::u3_t)i * CHUNK_SIZE;
			cnst ::llc::u2_t count = (::llc::u2_t)::llc::min((::llc::u3_t)CHUNK_SIZE, (::llc::u3_t)sourceSize - offset);
			::llc::au0_t bytes;
			if(count)
				if_fail_fe(::llc::fileToMemory(sourcePath, bytes, count, offset));
			hashes[i] = ::llc::get_crc(bytes);
			::llc::SEvent<::llc::FILE_EVENT> request;
			if_fail_fe(::llc::fileEventWrite(request, name, offset, bytes));
			::llc::au0_t serialized;
			if_fail_fe(request.Save(serialized));
			if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, true, true, 3));
			if_fail_fe(::llc::clientUpdate(client.SocketClient));
			rtrn 0;
		}));
		if_fail_fe(confirmed.enumerate([&](::llc::u2_t i, ::llc::u0_t & isConfirmed) {
			if(isConfirmed)
				rtrn 0;
			cnst ::llc::u3_t offset = (::llc::u3_t)i * CHUNK_SIZE;
			cnst ::llc::u2_t count = (::llc::u2_t)::llc::min((::llc::u3_t)CHUNK_SIZE, (::llc::u3_t)sourceSize - offset);
			::llc::SEvent<::llc::FILE_EVENT> query;
			if_fail_fe(::llc::fileEventHashQuery(query, name, offset, count, round));
			::llc::au0_t serialized;
			if_fail_fe(query.Save(serialized));
			if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, true, true, 3));
			rtrn 0;
		}));
		::llc::u2_t tick = 0;
		while(tick < 5000 && confirmedCount < chunkCount && respondedCount < pendingCount) {
			if_true_fe(client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE);
			if_fail_fe(::llc::clientUpdate(client.SocketClient));
			::llc::TPacketQueue received;
			if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
			if_fail_fe(received.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
				if_true_fe(!message || !message->Payload.size());
				::llc::SEvent<::llc::FILE_EVENT> reply;
				::llc::vcu0_t input = message->Payload;
				if_fail_fe(reply.Load(input));
				if(reply.Type != ::llc::FILE_EVENT_RangeHashResult)
					rtrn 0;
				::llc::vcst_t receivedName = {};
				::llc::u3_t offset = {};
				::llc::u2_t count = {}, generation = {}, hash = {};
				::llc::err_t result = {};
				if_fail_fe(::llc::fileEventHashResultRead(reply, receivedName, offset, count, generation, hash, result));
				if(receivedName != name || generation != round || offset % CHUNK_SIZE || offset / CHUNK_SIZE >= chunkCount)
					rtrn 0;
				cnst ::llc::u2_t i = (::llc::u2_t)(offset / CHUNK_SIZE);
				cnst ::llc::u2_t expectedCount = (::llc::u2_t)::llc::min((::llc::u3_t)CHUNK_SIZE, (::llc::u3_t)sourceSize - offset);
				if(count != expectedCount || confirmed[i])
					rtrn 0;
				if(!responded[i]) {
					responded[i] = 1;
					++respondedCount;
				}
				if(!::llc::failed(result) && hash == hashes[i]) {
					confirmed[i] = 1;
					++confirmedCount;
				}
				rtrn 0;
			}));
			if(confirmedCount < chunkCount)
				::llc::sleep(10);
			++tick;
		}
		if(confirmedCount < chunkCount)
			warning_printf("Verified %u of %u ranges; resending unconfirmed ranges.", confirmedCount, chunkCount);
		++round;
	}
	if(confirmedCount != chunkCount)
		rtrn -1;
	always_printf("Verified %" LLC_FMT_U3 " bytes by remote range hashes: %.*s.", (::llc::u3_t)sourceSize, LLC_VIEW_ARGS(name));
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
