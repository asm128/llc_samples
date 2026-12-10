#include "llc_file_event.h"
#include "llc_client_app.h"
#include "llc_chrono.h"
#include "llc_png.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

int main(int argc, char ** argv) {
	if(argc < 3 || argc > 5 || ::llc::vcst_t{argv[1], (::llc::u2_t)strlen(argv[1])} != "-send") {
		fprintf(stderr, "Usage: llc_file_send -send <file> [host] [port]\n");
		return 2;
	}
	cnst char * host = argc > 3 ? argv[3] : "192.168.1.5";
	cnst char * port = argc > 4 ? argv[4] : "9865";
	cnst ::std::string name = ::std::filesystem::path(argv[2]).filename().string();
	if(name.empty() || name.size() >= 256)
		return 2;
	FILE * source = {};
	if(::llc::fopen_s(source, {argv[2], (::llc::u2_t)strlen(argv[2])}, "rb"))
		return 1;
	if(::llc::tcpipInitialize()) {
		fclose(source);
		return 1;
	}
	::llc::SClient client = {};
	if(::llc::failed(::llc::tcpipAddress({host, (::llc::u2_t)strlen(host)}, {port, (::llc::u2_t)strlen(port)}, client.SocketClient.AddressConnect)) || ::llc::failed(::llc::clientConnect(client.SocketClient))) {
		fclose(source);
		::llc::tcpipShutdown();
		return 1;
	}
	unsigned wait = 0;
	while(client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE && wait++ < 500)
		::llc::sleep(10);
	if(client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE) {
		fclose(source);
		::llc::tcpipShutdown();
		return 1;
	}
	::llc::u0_t buffer[60000] = {};
	::llc::u3_t offset = 0;
	bool failed = false;
	while(!failed) {
		cnst size_t count = fread(buffer, 1, sizeof(buffer), source);
		if(!count && offset)
			break;
		::llc::SEvent<::llc::FILE_EVENT> event;
		::llc::au0_t serialized;
		failed = ::llc::fileEventWrite(event, {name.c_str(), (::llc::u2_t)name.size()}, offset, {buffer, (::llc::u2_t)count}) < 0
			|| event.Save(serialized) < 0;
		cnst ::llc::u2_t checksum = ::llc::get_crc(event.Data);
		bool confirmed = false;
		unsigned attempt = 0;
		while(!failed && !confirmed && attempt++ < 3) {
			failed = client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE
				|| ::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized) < 0;
			unsigned ticks = 0;
			while(!failed && !confirmed && ticks++ < 500) {
				failed = client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE
					|| ::llc::clientUpdate(client.SocketClient) < 0;
				::llc::TPacketQueue received;
				if(!failed)
					failed = ::llc::connectionPayloadCollect(client.SocketClient.Connection, received) < 0;
				if(!failed) {
					cnst ::llc::err_t processResult = received.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
						::llc::SEvent<::llc::FILE_EVENT> receipt;
						::llc::vcu0_t input = message->Payload;
						if_fail_fe(receipt.Load(input));
						if(receipt.Type != ::llc::FILE_EVENT_WriteResult)
							return 0;
						::llc::vcu0_t resultData = receipt.Data;
						::llc::u2_t receivedChecksum = {};
						::llc::err_t writeResult = {};
						if_fail_fe(::llc::loadPOD(resultData, receivedChecksum));
						if_fail_fe(::llc::loadPOD(resultData, writeResult));
						if_true_fe(resultData.size());
						if(receivedChecksum == checksum) {
							confirmed = true;
							failed = ::llc::failed(writeResult);
							if(failed)
								fprintf(stderr, "Receiver rejected write at offset %llu with code %d: %s\n", (unsigned long long)offset, (int)writeResult, name.c_str());
						}
						return 0;
					});
					failed = failed || processResult < 0;
				}
				if(!confirmed && !failed)
					::llc::sleep(10);
			}
			if(!confirmed && !failed && attempt < 3)
				fprintf(stderr, "No write receipt at offset %llu; retry %u/3: %s\n", (unsigned long long)offset, attempt + 1, name.c_str());
		}
		if(!confirmed)
			failed = true;
		if(!failed)
			offset += count;
		if(count < sizeof(buffer))
			break;
	}
	failed = failed || ferror(source);
	fclose(source);
	if(client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE)
		::llc::clientDisconnect(client.SocketClient);
	::llc::tcpipShutdown();
	if(failed) {
		fprintf(stderr, "File write was not confirmed at offset %llu: %s\n", (unsigned long long)offset, name.c_str());
		return 1;
	}
	printf("Confirmed %llu bytes written: %s\n", (unsigned long long)offset, name.c_str());
	return 0;
}
