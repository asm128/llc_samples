#include "llc_file_send.h"
#include "llc_event_file.h"
#include "llc_event_system.h"
#include "llc_crc.h"
#include "llc_chrono.h"

namespace llc_file_send {
	using ::llc::u3_t, ::llc::s3_t;

	bool fileSendQueueIdle(::llc::SClient & client) {
		::llc::SClientQueue & queue = client.SocketClient.Connection.Queue;
		::llc::lock_guard lock(queue.MutexSend);
		return queue.Send.size() == 0 && queue.Sent.size() == 0;
	}

	bool fileSendQueueHasRoom(::llc::SClient & client, cnst SFileSendOptions & options, bool includePayload) {
		::llc::SClientQueue & queue = client.SocketClient.Connection.Queue;
		::llc::lock_guard lock(queue.MutexSend);
		cnst ::llc::u3_t messageCount = (::llc::u3_t)queue.Send.size() + (::llc::u3_t)queue.Sent.size();
		if(messageCount >= options.MaxInFlightMessages)
			return false;
		if(!includePayload)
			return true;
		::llc::u3_t bytes = 0;
		for(::llc::u2_t i = 0; i < queue.Send.size(); ++i)
			if(queue.Send[i])
				bytes += queue.Send[i]->Payload.size();
		for(::llc::u2_t i = 0; i < queue.Sent.size(); ++i)
			if(queue.Sent[i])
				bytes += queue.Sent[i]->Payload.size();
		return bytes < options.BatchBytes;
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
		if_fail_fe(::llc::resize_obj(rangeCount, transfer.Hashes, transfer.WriteHandles, transfer.Confirmed, transfer.RetryWrite, transfer.PendingQuery, transfer.Queried, transfer.Responded, transfer.NextActionAt));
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
		::llc::SEvent<::llc::FILE_EVENT> event = {::llc::FILE_EVENT_WriteRange};
		if_fail_fe((::llc::SFileEventWriteRange{fileSendName(transfer), range, bytes}.Save(event.Data)));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, event));
		if_fail_fe(transfer.WriteHandles[iRange] = ::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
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
		cnst ::llc::rangeu3_t range = { (::llc::u3_t)iRange * transfer.Options.ChunkSize, fileSendRangeCount(transfer, iRange) };
		::llc::SEvent<::llc::FILE_EVENT> event = {::llc::FILE_EVENT_QueryRangeHash};
		if_fail_fe((::llc::SFileEventRangeHashQuery{fileSendName(transfer), range, (::llc::u2_t)(transfer.Queried[iRange] + 1)}.Save(event.Data)));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, event));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		++transfer.Queried[iRange];
		transfer.PendingQuery[iRange] = 0;
		transfer.NextActionAt[iRange] = (::llc::u3_t)::llc::timeCurrentInMs() + transfer.Options.HashReplyTimeoutMs;
		rtrn 0;
	}

	::llc::err_t fileSendQueueRelease(SFileSend & transfer, ::llc::SClient & client) {
		::llc::SEvent<::llc::FILE_EVENT> event = {::llc::FILE_EVENT_ReleaseFile};
		if_fail_fe((::llc::SFileEventPath{fileSendName(transfer)}.Save(event.Data)));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::EVENT_SYSTEM_File, event));
		if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		rtrn 0;
	}

	static ::llc::err_t fileSendHandleRangeHashResult(SFileSend & transfer, cnst ::llc::SEventView<::llc::FILE_EVENT> & event) {
		::llc::SFileEventRangeHashResult payload = {};
		::llc::vcu0_t input = event.Data;
		if_fail_fe(payload.Load(input));
		if(payload.Name != fileSendName(transfer) || payload.Range.Offset % transfer.Options.ChunkSize)
			rtrn 0;
		cnst ::llc::u3_t iRange = payload.Range.Offset / transfer.Options.ChunkSize;
		if(iRange >= transfer.NextRange || payload.Range.Count != fileSendRangeCount(transfer, iRange))
			rtrn 0;
		if(payload.Generation && payload.Generation <= transfer.Queried[iRange] && !::llc::failed(payload.Result) && payload.Hash == transfer.Hashes[iRange]) {
			if(!transfer.Confirmed[iRange]) {
				transfer.Confirmed[iRange] = 1;
				++transfer.ConfirmedCount;
				while(transfer.FirstUnconfirmed < transfer.NextRange && transfer.Confirmed[transfer.FirstUnconfirmed])
					++transfer.FirstUnconfirmed;
			}
			transfer.Responded[iRange] = 1;
			transfer.RetryWrite[iRange] = 0;
			transfer.PendingQuery[iRange] = 0;
			transfer.WaitTicks = 0;
			rtrn 0;
		}
		if(payload.Generation != transfer.Queried[iRange] || transfer.PendingQuery[iRange] || transfer.Responded[iRange])
			rtrn 0;
		transfer.Responded[iRange] = 1;
		transfer.WaitTicks = 0;
		if(!transfer.Confirmed[iRange])
			transfer.RetryWrite[iRange] = 1;
		rtrn 0;
	}

	static ::llc::err_t fileSendProcessReply(SFileSend & transfer, cnst ::llc::SEventView<::llc::FILE_EVENT> & event) {
		switch(event.Type) {
		case ::llc::FILE_EVENT_RangeHashResult: rtrn fileSendHandleRangeHashResult(transfer, event);
		default: llc_warning_unhandled_event(event); rtrn 0;
		}
	}

	::llc::err_t fileSendCollectReplies(::llc::aobj<SFileSend> & transfers, ::llc::SClient & client) {
		::llc::TPacketQueue received;
		if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
		if_fail_fe(received.for_each([&transfers](cnst ::llc::pobj<::llc::SMessage> & message) {
			if(!message || !message->Payload.size())
				rtrn 0;
			::llc::SEventSystem parent = {};
			::llc::vcu0_t input = message->Payload;
			if_fail_fe(parent.Load(input));
			switch(parent.Type) {
			case ::llc::EVENT_SYSTEM_File:
				if_fail_fe(::llc::eventExtractAndHandle<::llc::FILE_EVENT>(parent, [&transfers](cnst ::llc::SEventView<::llc::FILE_EVENT> & event) {
					for(SFileSend & transfer : transfers)
						if_fail_fe(fileSendProcessReply(transfer, event));
					rtrn (::llc::err_t)0;
				}));
				break;
			default: llc_warning_unhandled_event(parent); break;
			}
			rtrn 0;
		}));
		rtrn 0;
	}
}
