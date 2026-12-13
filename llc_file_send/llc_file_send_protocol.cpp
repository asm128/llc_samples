#include "llc_file_send.h"
#include "llc_file_event.h"
#include "llc_crc.h"
#include "llc_chrono.h"
#include <memory>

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

	bool fileSendQueueIdle(cnst ::llc::SClient & client) {
		return client.SocketClient.Connection.Queue.Send.size() == 0 && client.SocketClient.Connection.Queue.Sent.size() == 0;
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
		if_fail_fe(::llc::resize_obj(rangeCount, transfer.Hashes, transfer.WriteMessages, transfer.Confirmed, transfer.RetryWrite, transfer.PendingQuery, transfer.Queried, transfer.Responded, transfer.NextActionAt));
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
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_WriteRange, fileSendName(transfer), range, bytes));
		::llc::au0_t serialized;
		if_fail_fe(event.Save(serialized));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount, ::std::addressof(transfer.WriteMessages[iRange])));
		if(iRange == transfer.NextRange)
			++transfer.NextRange;
		transfer.RetryWrite[iRange] = 0;
		transfer.PendingQuery[iRange] = 1;
		transfer.Responded[iRange] = 0;
		transfer.NextActionAt[iRange] = 0;
		rtrn 0;
	}

	::llc::err_t fileSendQueueQuery(SFileSend & transfer, ::llc::SClient & client, ::llc::u3_t iRange) {
		if(iRange >= transfer.NextRange || !transfer.PendingQuery[iRange] || transfer.Queried[iRange] >= transfer.Options.MaxRounds)
			rtrn -1;
		::llc::CONNECTION_MESSAGE_STATE state;
		::llc::u3_t sentAtMs;
		if_fail_fe(::llc::connectionMessageStatus(client.SocketClient.Connection, transfer.WriteMessages[iRange], state, sentAtMs));
		if(state != ::llc::CONNECTION_MESSAGE_STATE_ACKED || (::llc::u3_t)::llc::timeCurrentInMs() < sentAtMs + transfer.Options.HashDelayMs)
			rtrn -1;
		cnst ::llc::rangeu3_t range = { (::llc::u3_t)iRange * transfer.Options.ChunkSize, fileSendRangeCount(transfer, iRange) };
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_QueryRangeHash, fileSendName(transfer), range, (::llc::u2_t)(transfer.Queried[iRange] + 1)));
		::llc::au0_t serialized;
		if_fail_fe(event.Save(serialized));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		++transfer.Queried[iRange];
		transfer.PendingQuery[iRange] = 0;
		transfer.WriteMessages[iRange].clear();
		transfer.NextActionAt[iRange] = (::llc::u3_t)::llc::timeCurrentInMs() + transfer.Options.HashReplyTimeoutMs;
		rtrn 0;
	}

	static ::llc::err_t fileSendProcessReply(SFileSend & transfer, cnst ::llc::SEvent<::llc::FILE_EVENT> & event) {
		if(event.Type != ::llc::FILE_EVENT_RangeHashResult)
			rtrn 0;
		::llc::vcst_t name = {};
		::llc::rangeu3_t range = {};
		::llc::u2_t generation = {};
		::llc::u3_t hash = {};
		::llc::err_t result = {};
		if_fail_fe(::llc::fileEventLoad(event, ::llc::FILE_EVENT_RangeHashResult, name, range, generation, hash, result));
		if(name != fileSendName(transfer) || range.Offset % transfer.Options.ChunkSize)
			rtrn 0;
		cnst ::llc::u3_t iRange = range.Offset / transfer.Options.ChunkSize;
		if(iRange >= transfer.NextRange || generation != transfer.Queried[iRange] || transfer.PendingQuery[iRange] || transfer.Responded[iRange] || range.Count != fileSendRangeCount(transfer, iRange))
			rtrn 0;
		transfer.Responded[iRange] = 1;
		transfer.WaitTicks = 0;
		if(!::llc::failed(result) && hash == transfer.Hashes[iRange] && !transfer.Confirmed[iRange]) {
			transfer.Confirmed[iRange] = 1;
			++transfer.ConfirmedCount;
		}
		else if(!transfer.Confirmed[iRange])
			transfer.RetryWrite[iRange] = 1;
		rtrn 0;
	}

	::llc::err_t fileSendCollectReplies(::llc::aobj<SFileSend> & transfers, ::llc::SClient & client) {
		::llc::TPacketQueue received;
		if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
		if_fail_fe(received.for_each([&transfers](cnst ::llc::pobj<::llc::SMessage> & message) {
			if(!message || !message->Payload.size())
				rtrn 0;
			::llc::SEvent<::llc::FILE_EVENT> event;
			::llc::vcu0_t input = message->Payload;
			if_fail_fe(event.Load(input));
			for(SFileSend & transfer : transfers)
				if_fail_fe(fileSendProcessReply(transfer, event));
			rtrn 0;
		}));
		rtrn 0;
	}
}
