#include "llc_connection.h"
#include "llc_file.h"
#include "llc_file_event.h"
#include "llc_png.h"
#include "llc_tcpip.h"
#include <cstdio>

namespace {
    static ::llc::err_t replyToHashQuery(::llc::SSocketServer & server, ::llc::u2_t iClient, cnst ::llc::SEvent<::llc::FILE_EVENT> & request) {
        ::llc::vcst_t name = {};
        ::llc::rangeu3_t range = {};
        ::llc::u2_t generation = {};
        if_fail_fe(::llc::fileEventLoad(request, ::llc::FILE_EVENT_QueryRangeHash, name, range, generation));
        ::llc::string filename = name;
        ::llc::au0_t bytes;
        cnst ::llc::s3_t size = ::llc::fileSize(filename);
        cnst ::llc::err_t readResult = ::llc::failed(size) || range.Offset > (::llc::u3_t)size || range.Count > (::llc::u3_t)size - range.Offset || range.Count > (::llc::u3_t)(::llc::u2_t)-1 ? -1 : range.Count ? ::llc::fileToMemory(filename, bytes, (::llc::u2_t)range.Count, range.Offset) : (size == 0 ? 0 : -1);
        cnst ::llc::err_t result = ::llc::failed(readResult) || bytes.size() != range.Count ? -1 : 0;
        ::llc::SEvent<::llc::FILE_EVENT> reply;
        if_fail_fe(::llc::fileEventSave(reply, ::llc::FILE_EVENT_RangeHashResult, name, range, generation, result ? 0 : ::llc::get_crc(bytes), result));
        ::llc::au0_t serialized;
        if_fail_fe(reply.Save(serialized));
        if_true_fe(iClient >= server.Clients.size() || !server.Clients[iClient]);
        ::llc::SConnection & client = *server.Clients[iClient];
        rtrn ::llc::connectionPushData(client, client.Queue, serialized, true, true, 3);
    }

    static ::llc::err_t treeServerRun() {
        if_fail_fe(::llc::tcpipInitialize());
        ::llc::SSocketServer server;
        ::llc::err_t result = ::llc::serverStart(server, 9865, 0);
        if(::llc::failed(result)) {
            ::llc::tcpipShutdown();
            rtrn result;
        }
        ::printf("Tree receiver listening on UDP port 9865.\n");
        ::llc::aobj<::llc::TPacketQueue> queueReceived = {};
        for(;;) {
            queueReceived.clear();
            result = ::llc::serverPayloadCollect(server, queueReceived);
            if(::llc::failed(result))
                break;
            result = queueReceived.enumerate([&server](::llc::u2_t iClient, ::llc::TPacketQueue & messages) {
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
        cnst ::llc::err_t stopResult = ::llc::serverStop(server);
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
