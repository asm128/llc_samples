#include "../llc_file_event.h"
#include "llc_client_app.h"
#include "llc_chrono.h"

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
			|| event.Save(serialized) < 0
			|| ::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized) < 0
			|| ::llc::clientUpdate(client.SocketClient) < 0;
		offset += count;
		if(count < sizeof(buffer))
			break;
	}
	failed = failed || ferror(source);
	fclose(source);
	wait = 0;
	while(!failed && client.SocketClient.Connection.Queue.Sent.size() && wait++ < 500) {
		failed = ::llc::clientUpdate(client.SocketClient) < 0;
		::llc::sleep(10);
	}
	failed = failed || client.SocketClient.Connection.Queue.Sent.size();
	if(client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE)
		::llc::clientDisconnect(client.SocketClient);
	::llc::tcpipShutdown();
	if(failed)
		return 1;
	printf("Sent %llu bytes: %s\n", (unsigned long long)offset, name.c_str());
	return 0;
}
