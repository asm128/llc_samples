#include "llc_connection.h"
#include "llc_file.h"
#include "llc_file_event.h"
#include "llc_png.h"
#include "llc_socket_server.h"
#include "llc_tcpip.h"
#include <cstdio>

namespace {
    struct STreeServer {
        ::llc::SSocketServer SocketServer = {};
        ::llc::aobj<::llc::TPacketQueue> QueueReceived = {};
    };

    static ::llc::err_t replyToHashQuery(STreeServer & server, ::llc::u2_t iClient, cnst ::llc::SEvent<::llc::FILE_EVENT> & request) {
        ::llc::vcst_t name = {};
        ::llc::u3_t offset = {};
        ::llc::u2_t count = {}, generation = {};
        if_fail_fe(::llc::fileEventHashQueryRead(request, name, offset, count, generation));
        ::llc::string filename = name;
        ::llc::au0_t bytes;
        cnst ::llc::s3_t size = ::llc::fileSize(filename);
        cnst ::llc::err_t readResult = ::llc::failed(size) || (::llc::u3_t)size < offset + count ? -1 : count ? ::llc::fileToMemory(filename, bytes, count, offset) : (size == 0 ? 0 : -1);
        cnst ::llc::err_t result = ::llc::failed(readResult) || bytes.size() != count ? -1 : 0;
        ::llc::SEvent<::llc::FILE_EVENT> reply;
        if_fail_fe(::llc::fileEventHashResult(reply, name, offset, count, generation, result ? 0 : ::llc::get_crc(bytes), result));
        ::llc::au0_t serialized;
        if_fail_fe(reply.Save(serialized));
        if_true_fe(iClient >= server.SocketServer.Clients.size() || !server.SocketServer.Clients[iClient]);
        ::llc::SConnection & client = *server.SocketServer.Clients[iClient];
        rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
    }

    static ::llc::err_t treeServerRun() {
        if_fail_fe(::llc::tcpipInitialize());
        STreeServer server;
        ::llc::err_t result = ::llc::serverStart(server.SocketServer, 9865, 0);
        if(::llc::failed(result)) {
            ::llc::tcpipShutdown();
            rtrn result;
        }
        std::printf("Tree receiver listening on UDP port 9865.\n");
        for(;;) {
            server.QueueReceived.clear();
            result = ::llc::serverPayloadCollect(server.SocketServer, server.QueueReceived);
            if(::llc::failed(result))
                break;
            result = server.QueueReceived.enumerate([&server](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
                return messages.for_each([&server, iClient](cnst ::llc::pobj<::llc::SMessage> & message) {
                    if(!message || !message->Payload.size())
                        rtrn 0;
                    ::llc::SEvent<::llc::FILE_EVENT> request;
                    ::llc::vcu0_t input = message->Payload;
                    if_fail_fe(request.Load(input));
                    if(request.Type == ::llc::FILE_EVENT_WriteRange || request.Type == ::llc::FILE_EVENT_CreateDirectory) {
                        if_fail_fe(::llc::fileEventApply(request));
                        rtrn 0;
                    }
                    if(request.Type != ::llc::FILE_EVENT_QueryRangeHash)
                        rtrn 0;
                    rtrn replyToHashQuery(server, iClient, request);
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
}

int main() {
    return ::llc::failed(treeServerRun()) ? 1 : 0;
}
