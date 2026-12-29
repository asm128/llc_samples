#include "llc_file_send.h"
#include "llc_event_file.h"
#include "llc_event_system.h"
#include "llc_crc.h"
#include "llc_chrono.h"

namespace llc_file_send {
	static ::llc::u3_t fileSendQueuePayloadBytes(cnst ::llc::SClient & client) {
		::llc::u3_t bytes = 0;
		for(::llc::u2_t i = 0; i < client.SocketClient.Connection.Queue.Send.size(); ++i)
			if(client.SocketClient.Connection.Queue.Send[i])
				bytes += client.SocketClient.Connection.Queue.Send[i]->Payload.size();
		for(::llc::u2_t i = 0; i < client.SocketClient.Connection.Queue.Sent.size(); ++i)
			if(client.SocketClient.Connection.Queue.Sent[i])
				bytes += client.SocketClient.Connection.Queue.Sent[i]->Payload.size();
		return bytes;
	}

	bool fileSendQueueHasRoom(cnst ::llc::SClient & client, cnst SFileSendOptions & options, bool includePayload) {
		cnst ::llc::u3_t messageCount = (::llc::u3_t)client.SocketClient.Connection.Queue.Send.size() + (::llc::u3_t)client.SocketClient.Connection.Queue.Sent.size();
		return messageCount < options.MaxInFlightMessages && (!includePayload || fileSendQueuePayloadBytes(client) < options.BatchBytes);
	}

	static ::llc::u2_t fileSendRangeCount(cnst SFileSend & transfer, ::llc::u3_t iRange) {
		cnst ::llc::u3_t offset = (::llc::u3_t)iRange * transfer.Options.ChunkSize;
		return (::llc::u2_t)::llc::min((::llc::u3_t)transfer.Options.ChunkSize, transfer.SourceSize - offset);
	}

	static ::llc::vcst_t fileSendName(cnst SFileSend & transfer) {
		return {transfer.DestinationName.begin(), transfer.DestinationName.size()};
	}

	::llc::err_t fileSendStart(SFileSend & transfer, ::llc::vcst_t sourcePath, ::llc::vcst_t destinationName, cnst SFileSendOptions & options) {
		transfer = {};
		transfer.SourcePath = sourcePath;
		transfer.DestinationName = destinationName;
		transfer.Options = options;
		cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourcePath);
		if(::llc::failed(sourceSize))
			rtrn -1;
		transfer.SourceSize = (::llc::u3_t)sourceSize;
		cnst ::llc::u3_t chunkCount = transfer.SourceSize ? (transfer.SourceSize + transfer.Options.ChunkSize - 1) / transfer.Options.ChunkSize : 1;
		if(chunkCount > 0xFFFFFFFFU)
			rtrn -1;
		transfer.ChunkCount = chunkCount;
		cnst ::llc::u2_t rangeCount = (::llc::u2_t)chunkCount;
		if_fail_fe(::llc::resize_obj(rangeCount, transfer.Hashes, transfer.Confirmed, transfer.RetryWrite, transfer.PendingQuery, transfer.Queried, transfer.Responded, transfer.NextActionAt));
		rtrn 0;
	}

	::llc::err_t fileSendQueueWrite(SFileSend & transfer, ::llc::SClient & client, ::llc::u3_t iRange) {
		if(iRange >= transfer.ChunkCount || transfer.Confirmed[iRange] || transfer.Queried[iRange] >= transfer.Options.MaxRounds)
			rtrn -1;
		cnst ::llc::rangeu3_t range = { (::llc::u3_t)iRange * transfer.Options.ChunkSize, fileSendRangeCount(transfer, iRange) };
		::llc::au0_t bytes;
		if(range.Count)
			if_fail_fe(::llc::fileToMemory(transfer.SourcePath, bytes, (::llc::u2_t)range.Count, range.Offset));
		if(bytes.size() != range.Count)
			rtrn -1;
		if_fail_fe(::llc::crcGenerate(bytes, transfer.Hashes[iRange]));
		::llc::SEvent<::llc::FILE_EVENT> event{::llc::FILE_EVENT_WriteRange};
		if_fail_fe((::llc::SFileEventWriteRange{fileSendName(transfer), range, bytes}.Save(event.Data)));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, event));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		if(iRange == transfer.NextRange)
			++transfer.NextRange;
		transfer.RetryWrite[iRange] = 0;
		transfer.PendingQuery[iRange] = 1;
		transfer.Responded[iRange] = 0;
		transfer.NextActionAt[iRange] = (::llc::u3_t)::llc::timeCurrentInMs() + transfer.Options.HashDelayMs;
		rtrn 0;
	}

	::llc::err_t fileSendQueueQuery(SFileSend & transfer, ::llc::SClient & client, ::llc::u3_t iRange) {
		if(iRange >= transfer.NextRange || !transfer.PendingQuery[iRange] || transfer.Queried[iRange] >= transfer.Options.MaxRounds)
			rtrn -1;
		cnst ::llc::rangeu3_t range = { (::llc::u3_t)iRange * transfer.Options.ChunkSize, fileSendRangeCount(transfer, iRange) };
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventHashQuery(event, fileSendName(transfer), range.Offset, (::llc::u2_t)range.Count, transfer.Queried[iRange] + 1));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, event));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		++transfer.Queried[iRange];
		transfer.PendingQuery[iRange] = 0;
		transfer.NextActionAt[iRange] = (::llc::u3_t)::llc::timeCurrentInMs() + transfer.Options.HashReplyTimeoutMs;
		rtrn 0;
	}

	static ::llc::err_t fileSendProcessReply(SFileSend & transfer, cnst ::llc::SFileEventRangeHashResult & reply) {
		cnst ::llc::rangeu3_t & range = reply.Range;
		if(reply.Name != fileSendName(transfer) || range.Offset % transfer.Options.ChunkSize)
			rtrn 0;
		cnst ::llc::u3_t iRange = range.Offset / transfer.Options.ChunkSize;
		if(iRange >= transfer.NextRange || reply.Generation != transfer.Queried[iRange] || transfer.PendingQuery[iRange] || transfer.Responded[iRange] || range.Count != fileSendRangeCount(transfer, iRange))
			rtrn 0;
		transfer.Responded[iRange] = 1;
		transfer.WaitTicks = 0;
		if(!::llc::failed(reply.Result) && reply.Hash == transfer.Hashes[iRange] && !transfer.Confirmed[iRange]) {
			transfer.Confirmed[iRange] = 1;
			++transfer.ConfirmedCount;
		}
		else if(!transfer.Confirmed[iRange])
			transfer.RetryWrite[iRange] = 1;
		rtrn 1;
	}

	::llc::err_t fileSendCollectReplies(::llc::aobj<SFileSend> & transfers, ::llc::SClient & client) {
		::llc::TPacketQueue & received = client.QueueReceived;
		if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
		for(::llc::u2_t i = received.size(); i > 0; --i) {
			cnst ::llc::pobj<::llc::SMessage> & message = received[i - 1];
			if(!message || !message->Payload.size())
				continue;
			::llc::vcu0_t input = message->Payload;
			::llc::SEViewSystem parent = {};
			if_fail_fe(parent.Load(input));
			if(parent.Type != ::llc::EVENT_SYSTEM_File)
				continue;
			::llc::SEventView<::llc::FILE_EVENT> event = {};
			input = parent.Data;
			if_fail_fe(event.Load(input));
			if(event.Type != ::llc::FILE_EVENT_RangeHashResult)
				continue;
			::llc::SFileEventRangeHashResult reply = {};
			input = event.Data;
			if_fail_fe(reply.Load(input));
			for(SFileSend & transfer : transfers)
				if(fileSendProcessReply(transfer, reply)) {
					if_fail_fe(received.remove(i - 1));
					break;
				}
		}
		rtrn 0;
	}
}
