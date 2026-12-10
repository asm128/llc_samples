#include "llc_file_event.h"
#include "llc_server_app.h"
#include "llc_chrono.h"
#include "llc_png.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char ** argv) {
	if(argc >= 2 && argc <= 4 && !strcmp(argv[1], "-listen")) {
		if(::llc::tcpipInitialize())
			return 10;
		::llc::SServer server;
		if(::llc::serverStart(server.SocketServer, 9865, 0))
			return 11;
		cnst int expectedPackets = argc >= 3 ? atoi(argv[2]) : 1;
		cnst bool dropFirst = argc == 4 && !strcmp(argv[3], "-drop-first");
		cnst bool reject = argc == 4 && !strcmp(argv[3], "-reject");
		bool dropped = false;
		int receivedPackets = 0;
		unsigned wait = 0;
		while(wait++ < 300000 && receivedPackets < expectedPackets) {
			server.QueueReceived.clear();
			if(::llc::failed(::llc::serverPayloadCollect(server.SocketServer, server.QueueReceived)))
				return 12;
			if(::llc::failed(server.QueueReceived.enumerate([&](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
				return messages.for_each([&](cnst ::llc::pobj<::llc::SMessage> & message) {
					::llc::SEvent<::llc::FILE_EVENT> event;
					::llc::vcu0_t input = message->Payload;
					if_fail_fe(event.Load(input));
					if(dropFirst && !dropped) {
						dropped = true;
						fprintf(stderr, "Deliberately dropped first write event.\n");
						return 0;
					}
					cnst ::llc::u2_t checksum = ::llc::get_crc(event.Data);
					cnst ::llc::err_t writeResult = reject ? -1 : ::llc::fileEventApply(event);
					::llc::SEvent<::llc::FILE_EVENT> receipt{::llc::FILE_EVENT_WriteResult};
					if_fail_fe(::llc::savePOD(receipt.Data, checksum));
					if_fail_fe(::llc::savePOD(receipt.Data, writeResult));
					::llc::au0_t serialized;
					if_fail_fe(receipt.Save(serialized));
					::llc::SConnection & client = *server.SocketServer.Clients[iClient];
					if_fail_fe(::llc::connectionPushData(client, client.Queue, serialized));
					++receivedPackets;
					return 0;
				});
			})))
				return 13;
			::llc::sleep(10);
		}
		::llc::sleep(250);
		::llc::serverStop(server.SocketServer);
		::llc::tcpipShutdown();
		return receivedPackets == expectedPackets ? 0 : 14;
	}
	cnst ::llc::u0_t first[] = {'A', 'B', 'C', 'D'};
	cnst ::llc::u0_t second[] = {'X', 'Y'};
	::llc::SEvent<::llc::FILE_EVENT> event;
	::llc::au0_t wire;
	::llc::vcu0_t input;
	::llc::SEvent<::llc::FILE_EVENT> received;
	if(::llc::fileEventWrite(event, "_llc_file_event_test.bin", 0, first) < 0 || event.Save(wire) < 0)
		return 1;
	input = wire;
	if(received.Load(input) < 0 || ::llc::fileEventApply(received) < 0 || ::llc::fileEventApply(received) < 0)
		return 2;
	event.Data.clear(); wire.clear();
	if(::llc::fileEventWrite(event, "_llc_file_event_test.bin", 1, second) < 0 || event.Save(wire) < 0)
		return 3;
	input = wire;
	if(received.Load(input) < 0 || ::llc::fileEventApply(received) < 0 || ::llc::fileEventApply(received) < 0)
		return 4;
	FILE * file = fopen("_llc_file_event_test.bin", "rb");
	if(!file)
		return 5;
	char actual[5] = {};
	cnst size_t count = fread(actual, 1, 5, file);
	fclose(file);
	remove("_llc_file_event_test.bin");
	return count == 4 && !memcmp(actual, "AXYD", 4) ? 0 : 6;
}
