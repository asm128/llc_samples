#include "llc_file_event.h"
#include "llc_app_impl.h"
#include "llc_client_app.h"
#include "llc_chrono.h"
#include "llc_file.h"
#include "llc_path.h"
#include "llc_png.h"
#include "llc_parse.h"
#include "llc_runtime.h"

#ifdef LLC_WINDOWS
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <Windows.h>
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
#	include <dirent.h>
#	include <sys/stat.h>
#endif

namespace {
	struct SFileSendOptions {
		::llc::u2_t ChunkSize = 64U * 1024U;
		::llc::u3_t RangesPerTick = 1000;
		::llc::u0_t RetryCount = 3;
		::llc::b8_t Encrypt = true;
		::llc::b8_t Compress = true;
		::llc::u3_t BatchBytes = 64U * 1024U * 1024U;
		::llc::u3_t MaxBatchFiles = 65535;
		::llc::u3_t MaxInFlightMessages = 65535;
		::llc::u2_t MaxRounds = 5;
		::llc::u2_t MaxWaitTicks = 5000;
		::llc::u2_t TransportMessageLimit = 1000;
		::llc::u3_t TransportByteLimit = 128U * 1024U;
		::llc::u3_t TransportInFlightBytes = 128U * 1024U;
		::llc::u2_t TransportPackedByteLimit = 1200;
	};

	GDEFINE_ENUM_TYPE(FILE_SEND_STAGE, ::llc::u0_t);
	GDEFINE_ENUM_VALUE(FILE_SEND_STAGE, Write, 0);
	GDEFINE_ENUM_VALUE(FILE_SEND_STAGE, Query, 1);

	struct SFileSend {
	::llc::string	SourcePath		= {};
		::llc::string	DestinationName	= {};
		SFileSendOptions Options = {};
		::llc::u3_t	SourceSize		= 0;
		::llc::u3_t	ChunkCount		= 0;
		::llc::u3_t	ConfirmedCount	= 0;
		::llc::u3_t	NextRange		= 0;
		::llc::u2_t	Round			= 0;
		::llc::u3_t	PendingCount	= 0;
		::llc::u3_t	QueriesSent		= 0;
		::llc::u3_t	ResponsesReceived	= 0;
		::llc::u2_t	WaitTicks		= 0;
		FILE_SEND_STAGE Stage = FILE_SEND_STAGE_Write;
	::llc::au2_t Hashes = {};
	::llc::au0_t Confirmed = {};
	::llc::au0_t RoundTargets = {};
	::llc::au0_t Queried = {};
	::llc::au0_t Responded = {};
		bool			Finished		= false;
	};

	struct SFileTreeEntry {
		::llc::string SourcePath = {};
		::llc::string DestinationName = {};
		bool Directory = false;
	};

	struct SDirectoryFrame {
		::llc::string SourcePath = {};
		::llc::string DestinationName = {};
#ifdef LLC_WINDOWS
		HANDLE Search = INVALID_HANDLE_VALUE;
		WIN32_FIND_DATAA Current = {};
#else
		::DIR * Search = nullptr;
		::dirent * Current = nullptr;
#endif
		bool CurrentReady = false;
		bool Finished = false;
	};

	struct SFileTreeSend {
		SFileSendOptions Options = {};
		::llc::string RootDestinationName = {};
		::llc::aobj<SDirectoryFrame> Directories = {};
		SFileTreeEntry CurrentEntry = {};
		SFileSend Current = {};
		::llc::u3_t FileCount = 0;
		::llc::u3_t DirectoryCount = 0;
		::llc::u3_t SourceBytes = 0;
	::llc::aobj<SFileSend> PendingFiles = {};
	::llc::u3_t BatchBytes = 0;
	bool BatchQuerying = false;
		bool CurrentEntryReady = false;
		bool CurrentStarted = false;
		bool Finished = false;
	};

	static bool fileSendQueueIdle(cnst ::llc::SClient & client) {
		return client.SocketClient.Connection.Queue.Send.size() == 0 && client.SocketClient.Connection.Queue.Sent.size() == 0;
	}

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

	static bool fileSendQueueHasRoom(cnst ::llc::SClient & client, cnst SFileSendOptions & options) {
		cnst ::llc::u3_t messageCount = (::llc::u3_t)client.SocketClient.Connection.Queue.Send.size() + (::llc::u3_t)client.SocketClient.Connection.Queue.Sent.size();
		cnst ::llc::u3_t payloadBytes = fileSendQueuePayloadBytes(client);
		return messageCount < options.MaxInFlightMessages && payloadBytes < options.BatchBytes;
	}

	static ::llc::u2_t fileSendRangeCount(cnst SFileSend & transfer, ::llc::u3_t iRange) {
		cnst ::llc::u3_t offset = (::llc::u3_t)iRange * transfer.Options.ChunkSize;
		return (::llc::u2_t)::llc::min((::llc::u3_t)transfer.Options.ChunkSize, transfer.SourceSize - offset);
	}

	static ::llc::vcst_t fileSendName(cnst SFileSend & transfer) {
		return {transfer.DestinationName.begin(), transfer.DestinationName.size()};
	}

	static ::llc::err_t fileSendStart(SFileSend & transfer, ::llc::vcst_t sourcePath, ::llc::vcst_t destinationName, cnst SFileSendOptions & options) {
	transfer = {};
	transfer.SourcePath = sourcePath;
	transfer.DestinationName = destinationName;
	transfer.Options = options;
	cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourcePath);
	if(::llc::failed(sourceSize) || (::llc::u3_t)sourceSize > 0xFFFFFFFFU)
		rtrn -1;
	transfer.SourceSize = (::llc::u3_t)sourceSize;
	cnst ::llc::u3_t chunkCount = transfer.SourceSize ? (transfer.SourceSize + transfer.Options.ChunkSize - 1) / transfer.Options.ChunkSize : 1;
	if(chunkCount > 0xFFFFFFFFU)
		rtrn -1;
	transfer.ChunkCount = chunkCount;
	cnst ::llc::u2_t rangeCount = (::llc::u2_t)chunkCount;
	// POD arrays only change their logical size on resize(); newly exposed
	// elements are not value-initialized by the LLC array implementation.  The
	// transfer state must start clear, otherwise stale Confirmed bytes can make
	// the writer skip every range while the tick loop still counts attempts.
	transfer.Hashes.resize(rangeCount, (::llc::u2_t)0);
	transfer.Confirmed.resize(rangeCount, (::llc::u0_t)0);
	transfer.RoundTargets.resize(rangeCount, (::llc::u0_t)0);
	transfer.Queried.resize(rangeCount, (::llc::u0_t)0);
	transfer.Responded.resize(rangeCount, (::llc::u0_t)0);
	transfer.Stage = FILE_SEND_STAGE_Write;
	rtrn 0;
	}

	static ::llc::err_t fileSendQueueWrite(SFileSend & transfer, ::llc::SClient & client) {
		::llc::u3_t iRange = transfer.NextRange;
		while(iRange < transfer.ChunkCount && transfer.Confirmed[iRange])
			++iRange;
		if(iRange >= transfer.ChunkCount)
			rtrn 0;
	cnst ::llc::u3_t offset = (::llc::u3_t)iRange * transfer.Options.ChunkSize;
		cnst ::llc::u2_t count = fileSendRangeCount(transfer, iRange);
		::llc::au0_t bytes;
		if(count)
			if_fail_fe(::llc::fileToMemory(transfer.SourcePath, bytes, count, offset));
		if(bytes.size() != count)
			rtrn -1;
		transfer.Hashes[iRange] = ::llc::get_crc(bytes);
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventWrite(event, fileSendName(transfer), offset, bytes));
		::llc::au0_t serialized;
		if_fail_fe(event.Save(serialized));
	if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		transfer.NextRange = iRange + 1;
		rtrn 0;
	}

	static ::llc::err_t fileSendBeginQueryRound(SFileSend & transfer) {
		transfer.NextRange = 0;
		transfer.PendingCount = 0;
		transfer.QueriesSent = 0;
		transfer.ResponsesReceived = 0;
		transfer.WaitTicks = 0;
		for(::llc::u3_t iRange = 0; iRange < transfer.ChunkCount; ++iRange) {
			transfer.RoundTargets[iRange] = transfer.Confirmed[iRange] ? 0 : 1;
			transfer.Queried[iRange] = 0;
			transfer.Responded[iRange] = 0;
			transfer.PendingCount += transfer.RoundTargets[iRange];
		}
		transfer.Stage = FILE_SEND_STAGE_Query;
		rtrn 0;
	}

	static ::llc::err_t fileSendQueueQuery(SFileSend & transfer, ::llc::SClient & client) {
		::llc::u3_t iRange = transfer.NextRange;
		while(iRange < transfer.ChunkCount && (!transfer.RoundTargets[iRange] || transfer.Queried[iRange]))
			++iRange;
		if(iRange >= transfer.ChunkCount)
			rtrn 0;
	cnst ::llc::u3_t offset = (::llc::u3_t)iRange * transfer.Options.ChunkSize;
		cnst ::llc::u2_t count = fileSendRangeCount(transfer, iRange);
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventHashQuery(event, fileSendName(transfer), offset, count, transfer.Round));
		::llc::au0_t serialized;
		if_fail_fe(event.Save(serialized));
	if_fail_fe(::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, transfer.Options.Encrypt, transfer.Options.Compress, transfer.Options.RetryCount));
		transfer.Queried[iRange] = 1;
		++transfer.QueriesSent;
		transfer.NextRange = iRange + 1;
		rtrn 0;
	}

	static ::llc::err_t fileSendProcessReply(SFileSend & transfer, cnst ::llc::SEvent<::llc::FILE_EVENT> & event) {
		if(event.Type != ::llc::FILE_EVENT_RangeHashResult)
			rtrn 0;
		::llc::vcst_t name = {};
		::llc::u3_t offset = {};
		::llc::u2_t count = {}, generation = {}, hash = {};
		::llc::err_t result = {};
		if_fail_fe(::llc::fileEventHashResultRead(event, name, offset, count, generation, hash, result));
	if(name != fileSendName(transfer) || generation != transfer.Round || offset % transfer.Options.ChunkSize)
			rtrn 0;
	cnst ::llc::u3_t index = offset / transfer.Options.ChunkSize;
		if(index >= transfer.ChunkCount)
			rtrn 0;
		cnst ::llc::u3_t iRange = index;
		if(!transfer.RoundTargets[iRange] || transfer.Responded[iRange] || count != fileSendRangeCount(transfer, iRange))
			rtrn 0;
		transfer.Responded[iRange] = 1;
		++transfer.ResponsesReceived;
		if(!::llc::failed(result) && hash == transfer.Hashes[iRange] && !transfer.Confirmed[iRange]) {
			transfer.Confirmed[iRange] = 1;
			++transfer.ConfirmedCount;
		}
		rtrn 0;
	}

	static ::llc::err_t fileSendCollectReplies(SFileSend & transfer, ::llc::SClient & client) {
		::llc::TPacketQueue received;
		if_fail_fe(::llc::connectionPayloadCollect(client.SocketClient.Connection, received));
		if_fail_fe(received.for_each([&transfer](cnst ::llc::pobj<::llc::SMessage> & message) {
			if(!message || !message->Payload.size())
				rtrn 0;
			::llc::SEvent<::llc::FILE_EVENT> event;
			::llc::vcu0_t input = message->Payload;
			if_fail_fe(event.Load(input));
			rtrn fileSendProcessReply(transfer, event);
		}));
		rtrn 0;
	}

	static ::llc::err_t fileSendCollectReplies(::llc::aobj<SFileSend> & transfers, ::llc::SClient & client) {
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

	static ::llc::err_t fileSendUpdate(SFileSend & transfer, ::llc::SClient & client) {
		if(transfer.Finished)
			rtrn 0;
		if_fail_fe(fileSendCollectReplies(transfer, client));
		if(transfer.Stage == FILE_SEND_STAGE_Write) {
			if(transfer.NextRange < transfer.ChunkCount) {
				for(::llc::u3_t iRange = 0; iRange < transfer.Options.RangesPerTick && transfer.NextRange < transfer.ChunkCount && fileSendQueueHasRoom(client, transfer.Options); ++iRange)
					if_fail_fe(fileSendQueueWrite(transfer, client));
			}
			else if(fileSendQueueIdle(client) && transfer.ConfirmedCount == transfer.ChunkCount) {
					transfer.Finished = true;
					rtrn 0;
			}
			else if(fileSendQueueIdle(client))
					if_fail_fe(fileSendBeginQueryRound(transfer));
		}
		else {
			++transfer.WaitTicks;
			for(::llc::u3_t iQuery = 0; iQuery < transfer.Options.RangesPerTick && transfer.QueriesSent < transfer.PendingCount && fileSendQueueHasRoom(client, transfer.Options); ++iQuery)
				if_fail_fe(fileSendQueueQuery(transfer, client));
			if(transfer.QueriesSent == transfer.PendingCount && transfer.ResponsesReceived == transfer.PendingCount && fileSendQueueIdle(client)) {
				if(transfer.ConfirmedCount == transfer.ChunkCount) {
					transfer.Finished = true;
					rtrn 0;
				}
				if(transfer.Round + 1 >= transfer.Options.MaxRounds)
					rtrn -1;
				++transfer.Round;
				transfer.Stage = FILE_SEND_STAGE_Write;
				transfer.NextRange = 0;
			}
			else if(transfer.WaitTicks >= transfer.Options.MaxWaitTicks)
				rtrn -1;
		}
		if_fail_fe(::llc::clientUpdate(client.SocketClient));
		rtrn 0;
	}

	static ::llc::err_t fileSendPathIsDirectory(::llc::vcst_t path, bool & output) {
#ifdef LLC_WINDOWS
		cnst DWORD attributes = ::GetFileAttributesA(path.begin());
		if(attributes == INVALID_FILE_ATTRIBUTES)
			rtrn -1;
		output = 0 != (attributes & FILE_ATTRIBUTE_DIRECTORY);
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
		struct ::stat status = {};
		if(0 != ::stat(path.begin(), &status))
			rtrn -1;
		output = S_ISDIR(status.st_mode);
#else
		(void)path;
		output = false;
		rtrn -1;
#endif
		rtrn 0;
	}

	static void fileSendDirectoryClose(SDirectoryFrame & frame) {
#ifdef LLC_WINDOWS
		if(frame.Search != INVALID_HANDLE_VALUE) {
			::FindClose(frame.Search);
			frame.Search = INVALID_HANDLE_VALUE;
		}
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
		if(frame.Search) {
			::closedir(frame.Search);
			frame.Search = nullptr;
		}
#endif
		frame.CurrentReady = false;
	}

	// Advances one native directory handle. The caller owns the frame and only
	// keeps the current entry, never a whole directory listing.
	static ::llc::err_t fileSendDirectoryAdvance(SDirectoryFrame & frame) {
		if(frame.Finished)
			rtrn 1;
#ifdef LLC_WINDOWS
		for(;;) {
			bool first = frame.Search == INVALID_HANDLE_VALUE;
			if(first) {
				::llc::string pattern = {};
				if_fail_fe(::llc::pathNameCompose(frame.SourcePath, "*", pattern));
				frame.Search = ::FindFirstFileA(pattern.begin(), &frame.Current);
				if(frame.Search == INVALID_HANDLE_VALUE)
					rtrn -1;
			}
			else if(!::FindNextFileA(frame.Search, &frame.Current)) {
				if(::GetLastError() == ERROR_NO_MORE_FILES) {
					frame.Finished = true;
					fileSendDirectoryClose(frame);
					rtrn 1;
				}
				rtrn -1;
			}
			if(0 == ::strcmp(frame.Current.cFileName, ".") || 0 == ::strcmp(frame.Current.cFileName, ".."))
				continue;
			frame.CurrentReady = true;
			rtrn 0;
		}
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
		if(!frame.Search) {
			frame.Search = ::opendir(frame.SourcePath.begin());
			if(!frame.Search)
				rtrn -1;
		}
		for(;;) {
			::dirent * entry = ::readdir(frame.Search);
			if(!entry) {
				frame.Finished = true;
				fileSendDirectoryClose(frame);
				rtrn 1;
			}
			if(0 == ::strcmp(entry->d_name, ".") || 0 == ::strcmp(entry->d_name, ".."))
				continue;
			frame.Current = entry;
			frame.CurrentReady = true;
			rtrn 0;
		}
#else
		(void)frame;
		rtrn -1;
#endif
	}

	static ::llc::err_t fileSendTreePushDirectory(SFileTreeSend & transfer, ::llc::vcst_t sourcePath, ::llc::vcst_t destinationName) {
		cnst ::llc::err_t index = transfer.Directories.emplace_back();
		if(::llc::failed(index))
			rtrn index;
		SDirectoryFrame & frame = transfer.Directories[(::llc::u2_t)index];
		frame.SourcePath = sourcePath;
		frame.DestinationName = destinationName;
		cnst ::llc::err_t advanceResult = fileSendDirectoryAdvance(frame);
		if(::llc::failed(advanceResult)) {
			fileSendDirectoryClose(frame);
			transfer.Directories.pop_back();
			rtrn advanceResult;
		}
		rtrn 0;
	}

	static void fileSendTreeClose(SFileTreeSend & transfer) {
		for(::llc::u2_t i = transfer.Directories.size(); i > 0; --i)
			fileSendDirectoryClose(transfer.Directories[i - 1]);
		transfer.Directories.clear();
	}

	static ::llc::err_t fileSendTreeStart(SFileTreeSend & transfer, ::llc::vcst_t sourcePath) {
		cnst SFileSendOptions options = transfer.Options;
		fileSendTreeClose(transfer);
		transfer = {};
		transfer.Options = options;
		bool isDirectory = false;
		if_fail_fe(fileSendPathIsDirectory(sourcePath, isDirectory));
		if(!isDirectory) {
			::llc::vcst_t destinationName = {};
			if_fail_fe(::llc::pathFilename(sourcePath, destinationName));
			if(!destinationName.size())
				rtrn -1;
			if_fail_fe(::llc::fileEventPathValidate(destinationName));
			transfer.CurrentEntry.SourcePath = sourcePath;
			transfer.CurrentEntry.DestinationName = destinationName;
			transfer.CurrentEntryReady = true;
			transfer.FileCount = 1;
			cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourcePath);
			if(::llc::failed(sourceSize) || (::llc::u3_t)sourceSize > 0xFFFFFFFFU)
				rtrn -1;
			transfer.SourceBytes = (::llc::u3_t)sourceSize;
			rtrn 0;
		}

		::llc::string normalizedSource = {};
		if_fail_fe(::llc::pathNormalize(sourcePath, normalizedSource));
		::llc::vcst_t rootName = {};
		if_fail_fe(::llc::pathFilename(normalizedSource, rootName));
		if(!rootName.size())
			rtrn -1;
		if_fail_fe(::llc::fileEventPathValidate(rootName));
		transfer.RootDestinationName = rootName;
		transfer.CurrentEntry.SourcePath = normalizedSource;
		transfer.CurrentEntry.DestinationName = rootName;
		transfer.CurrentEntry.Directory = true;
		transfer.CurrentEntryReady = true;
		transfer.DirectoryCount = 1;
		if_fail_fe(fileSendTreePushDirectory(transfer, normalizedSource, rootName));
		rtrn 0;
	}

	static ::llc::err_t fileSendTreePrepareNext(SFileTreeSend & transfer) {
		if(transfer.CurrentEntryReady)
			rtrn 0;
		while(transfer.Directories.size()) {
			SDirectoryFrame & frame = transfer.Directories[transfer.Directories.size() - 1];
			if(!frame.CurrentReady) {
				if(frame.Finished) {
					fileSendDirectoryClose(frame);
					transfer.Directories.pop_back();
					continue;
				}
				cnst ::llc::err_t advanceResult = fileSendDirectoryAdvance(frame);
				if(::llc::failed(advanceResult))
					rtrn advanceResult;
				if(!frame.CurrentReady) {
					fileSendDirectoryClose(frame);
					transfer.Directories.pop_back();
					continue;
				}
			}

			::llc::string entryName = {};

#ifdef LLC_WINDOWS
			if_fail_fe(entryName.append_string(frame.Current.cFileName));
			cnst bool isDirectory = 0 != (frame.Current.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
			if_fail_fe(entryName.append_string(frame.Current->d_name));
			bool isDirectory = frame.Current->d_type == DT_DIR;
#else
			rtrn -1;
#endif
			::llc::string sourceName = {}, destinationName = {};
			if_fail_fe(::llc::pathNameCompose(frame.SourcePath, entryName, sourceName));
#if defined(LLC_LINUX) || defined(LLC_ANDROID)
			if(frame.Current->d_type == DT_UNKNOWN)
				if_fail_fe(fileSendPathIsDirectory(sourceName, isDirectory));
#endif
			if_fail_fe(::llc::append_strings(destinationName, frame.DestinationName, '/', entryName));
			if_fail_fe(::llc::fileEventPathValidate(destinationName));
			frame.CurrentReady = false;
			cnst ::llc::err_t advanceResult = fileSendDirectoryAdvance(frame);
			if(::llc::failed(advanceResult))
				rtrn advanceResult;

			transfer.CurrentEntry = {};
			transfer.CurrentEntry.SourcePath = sourceName;
			transfer.CurrentEntry.DestinationName = destinationName;
			transfer.CurrentEntry.Directory = isDirectory;
			if(isDirectory) {
				++transfer.DirectoryCount;
				if_fail_fe(fileSendTreePushDirectory(transfer, sourceName, destinationName));
			}
			else {
				cnst ::llc::s3_t sourceSize = ::llc::fileSize(sourceName);
				if(::llc::failed(sourceSize) || (::llc::u3_t)sourceSize > 0xFFFFFFFFU || ::llc::u3_t(-1) - transfer.SourceBytes < (::llc::u3_t)sourceSize)
					rtrn -1;
				transfer.SourceBytes += (::llc::u3_t)sourceSize;
				++transfer.FileCount;
			}
			transfer.CurrentEntryReady = true;
			rtrn 0;
		}
		rtrn 0;
	}

	static ::llc::err_t fileSendTreeQueueDirectory(cnst SFileTreeEntry & entry, cnst SFileSendOptions & options, ::llc::SClient & client) {
		::llc::SEvent<::llc::FILE_EVENT> event;
		if_fail_fe(::llc::fileEventDirectory(event, entry.DestinationName));
		::llc::au0_t serialized;
		if_fail_fe(event.Save(serialized));
		rtrn ::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, options.Encrypt, options.Compress, options.RetryCount);
	}

	static bool fileSendTreeSourceExhausted(cnst SFileTreeSend & transfer) {
		return !transfer.CurrentEntryReady && !transfer.CurrentStarted && transfer.Directories.size() == 0;
	}

	static ::llc::err_t fileSendTreeQueueBatch(SFileTreeSend & transfer, ::llc::SClient & client) {
		::llc::u2_t queuedRanges = 0;
		while(queuedRanges < transfer.Options.RangesPerTick && transfer.BatchBytes < transfer.Options.BatchBytes && transfer.PendingFiles.size() < transfer.Options.MaxBatchFiles && fileSendQueueHasRoom(client, transfer.Options)) {
			if(!transfer.CurrentEntryReady)
				if_fail_fe(fileSendTreePrepareNext(transfer));
			if(!transfer.CurrentEntryReady)
				break;
			SFileTreeEntry & entry = transfer.CurrentEntry;
			if(entry.Directory) {
				if_fail_fe(fileSendTreeQueueDirectory(entry, transfer.Options, client));
				transfer.CurrentEntryReady = false;
				continue;
			}
			if(!transfer.CurrentStarted) {
				if_fail_fe(fileSendStart(transfer.Current, entry.SourcePath, entry.DestinationName, transfer.Options));
				transfer.CurrentStarted = true;
			}
			while(queuedRanges < transfer.Options.RangesPerTick && transfer.Current.NextRange < transfer.Current.ChunkCount && fileSendQueueHasRoom(client, transfer.Options)) {
				cnst ::llc::u3_t previousRange = transfer.Current.NextRange;
				if_fail_fe(fileSendQueueWrite(transfer.Current, client));
				if(transfer.Current.NextRange == previousRange)
					break;
				++queuedRanges;
			}
			if(transfer.Current.NextRange < transfer.Current.ChunkCount)
				break;
			transfer.BatchBytes += transfer.Current.SourceSize;
			if(::llc::failed(transfer.PendingFiles.emplace_back(transfer.Current)))
				rtrn -1;
			transfer.Current = {};
			transfer.CurrentEntryReady = false;
			transfer.CurrentStarted = false;
		}
		rtrn 0;
	}

	static ::llc::err_t fileSendTreeVerifyBatch(SFileTreeSend & transfer, ::llc::SClient & client) {
		if_fail_fe(fileSendCollectReplies(transfer.PendingFiles, client));
		::llc::u2_t queuedRanges = 0;
		bool allFinished = true;
		for(SFileSend & file : transfer.PendingFiles) {
			if(file.Finished)
				continue;
			allFinished = false;
			if(file.Stage == FILE_SEND_STAGE_Write) {
				while(queuedRanges < transfer.Options.RangesPerTick && file.NextRange < file.ChunkCount && fileSendQueueHasRoom(client, transfer.Options)) {
					cnst ::llc::u3_t previousRange = file.NextRange;
					if_fail_fe(fileSendQueueWrite(file, client));
					if(file.NextRange == previousRange)
						break;
					++queuedRanges;
				}
				if(file.NextRange >= file.ChunkCount && fileSendQueueIdle(client))
					if_fail_fe(fileSendBeginQueryRound(file));
			}
			else {
				++file.WaitTicks;
				while(queuedRanges < transfer.Options.RangesPerTick && file.QueriesSent < file.PendingCount && fileSendQueueHasRoom(client, transfer.Options)) {
					if_fail_fe(fileSendQueueQuery(file, client));
					++queuedRanges;
				}
				if(file.QueriesSent == file.PendingCount && file.ResponsesReceived == file.PendingCount && fileSendQueueIdle(client)) {
					if(file.ConfirmedCount == file.ChunkCount)
						file.Finished = true;
					else {
						if(file.Round + 1 >= transfer.Options.MaxRounds)
							rtrn -1;
						++file.Round;
						file.Stage = FILE_SEND_STAGE_Write;
						file.NextRange = 0;
					}
				}
				if(file.WaitTicks >= transfer.Options.MaxWaitTicks)
					rtrn -1;
			}
		}
		if(allFinished && fileSendQueueIdle(client)) {
			transfer.PendingFiles.clear();
			transfer.BatchBytes = 0;
			transfer.BatchQuerying = false;
		}
		rtrn 0;
	}

	static ::llc::err_t fileSendTreeUpdate(SFileTreeSend & transfer, ::llc::SClient & client) {
		if(transfer.Finished)
			rtrn 0;
		if(transfer.BatchQuerying)
			if_fail_fe(fileSendTreeVerifyBatch(transfer, client));
		if(!transfer.BatchQuerying) {
			if_fail_fe(fileSendTreeQueueBatch(transfer, client));
			if((transfer.BatchBytes >= transfer.Options.BatchBytes || transfer.PendingFiles.size() >= transfer.Options.MaxBatchFiles || fileSendTreeSourceExhausted(transfer)) && fileSendQueueIdle(client)) {
				if(transfer.PendingFiles.size())
					transfer.BatchQuerying = true;
				else if(fileSendTreeSourceExhausted(transfer)) {
					transfer.Finished = true;
					rtrn 0;
				}
			}
		}
		if_fail_fe(::llc::clientUpdate(client.SocketClient));
		rtrn 0;
	}
}

stct SApplication {
	::llc::SRuntimeValues & RuntimeValues;
	::llc::SClient Client = {};
	SFileTreeSend Transfer = {};
	::llc::vcst_t Host = {};
	::llc::vcst_t Port = {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : RuntimeValues(runtimeValues) {}
};

static ::llc::err_t fileSendReadIntegerOption(cnst ::llc::SCommandLineArgs & args, ::llc::vcst_t key, ::llc::u3_t minimum, ::llc::u3_t maximum, ::llc::u3_t & output) {
	cnst ::llc::err_t index = ::llc::argsOptionIndex(args, key);
	if(index < 0)
		rtrn 0;
	cnst ::llc::vcst_t text = args.Options[(::llc::u2_t)index].Val;
	::llc::u3_t value = {};
	cnst ::llc::err_t digits = ::llc::parseIntegerDecimal(text, value);
	if(digits != (::llc::err_t)text.size() || value < minimum || value > maximum) {
		warning_printf("Invalid -%.*s value: '%.*s'.", LLC_VIEW_ARGS(key), LLC_VIEW_ARGS(text));
		rtrn -1;
	}
	output = value;
	rtrn 0;
}

static ::llc::err_t fileSendReadBoolOption(cnst ::llc::SCommandLineArgs & args, ::llc::vcst_t key, ::llc::b8_t & output) {
	cnst ::llc::err_t index = ::llc::argsOptionIndex(args, key);
	if(index < 0)
		rtrn 0;
	cnst ::llc::vcst_t text = args.Options[(::llc::u2_t)index].Val;
	if(!text.size() || text == "1" || text == "true" || text == "on") {
		output = true;
		rtrn 0;
	}
	if(text == "0" || text == "false" || text == "off") {
		output = false;
		rtrn 0;
	}
	warning_printf("Invalid -%.*s value: '%.*s'. Use 0 or 1.", LLC_VIEW_ARGS(key), LLC_VIEW_ARGS(text));
	rtrn -1;
}

static ::llc::err_t fileSendReadOptions(cnst ::llc::SCommandLineArgs & args, SFileSendOptions & options) {
	::llc::u3_t value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "chunk-size", 1, ::llc::UDP_PAYLOAD_SIZE_LIMIT - 1024U, value));
	if(value)
		options.ChunkSize = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "ranges-per-tick", 1, 0xFFFFFFFFU, value));
	if(value)
		options.RangesPerTick = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "retry-count", 0, 0xFFU, value));
	if(value || 0 <= ::llc::argsOptionIndex(args, "retry-count"))
		options.RetryCount = (::llc::u0_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "batch-bytes", 1, 0xFFFFFFFFU, value));
	if(value)
		options.BatchBytes = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-batch-files", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxBatchFiles = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-in-flight", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxInFlightMessages = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-rounds", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxRounds = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "max-wait-ticks", 1, 0xFFFFFFFFU, value));
	if(value)
		options.MaxWaitTicks = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "transport-message-limit", 1, 0xFFFFFFFFU, value));
	if(value)
		options.TransportMessageLimit = (::llc::u2_t)value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "transport-byte-limit", 1, 0xFFFFFFFFU, value));
	if(value)
		options.TransportByteLimit = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "transport-in-flight-bytes", 1, 0xFFFFFFFFU, value));
	if(value)
		options.TransportInFlightBytes = value;
	value = {};
	if_fail_fe(fileSendReadIntegerOption(args, "transport-packed-byte-limit", 1, ::llc::UDP_PAYLOAD_SIZE_LIMIT, value));
	if(value)
		options.TransportPackedByteLimit = (::llc::u2_t)value;
	if_fail_fe(fileSendReadBoolOption(args, "encrypt", options.Encrypt));
	if_fail_fe(fileSendReadBoolOption(args, "compress", options.Compress));
	rtrn 0;
}

::llc::err_t setup(SApplication & app) {
	cnst ::llc::SCommandLineArgs & args = app.RuntimeValues.EntryPointArgs;
	::llc::aobj<::llc::vcst_t> sendValues;
	if_fail_fe(::llc::argsOptionValues(args, "send", sendValues));
	if(sendValues.size() < 1 || sendValues.size() > 3 || args.Positionals.size()) {
		warning_printf("Usage: %.*s -send <file-or-folder> [host] [port] [-chunk-size N] [-ranges-per-tick N] [-retry-count N] [-encrypt 0|1] [-compress 0|1]", LLC_VIEW_ARGS(args.ProgramName));
		rtrn -1;
	}
	if_fail_fe(fileSendReadOptions(args, app.Transfer.Options));
	cnst ::llc::vcst_t sourcePath = sendValues[0];
	app.Host = sendValues.size() > 1 ? sendValues[1] : ::llc::vcst_t{"192.168.1.5"};
	app.Port = sendValues.size() > 2 ? sendValues[2] : ::llc::vcst_t{"9865"};
	if_fail_fe(::llc::tcpipInitialize());
	if_fail_fe(::llc::tcpipAddress(app.Host, app.Port, app.Client.SocketClient.AddressConnect));
	if_fail_fe(::llc::clientConnect(app.Client.SocketClient));
	app.Client.SocketClient.Connection.SendMessageLimit = app.Transfer.Options.TransportMessageLimit;
	app.Client.SocketClient.Connection.SendByteLimit = app.Transfer.Options.TransportByteLimit;
	app.Client.SocketClient.Connection.InFlightByteLimit = app.Transfer.Options.TransportInFlightBytes;
	app.Client.SocketClient.Connection.PackedPayloadLimit = app.Transfer.Options.TransportPackedByteLimit;
	if_fail_fe(::fileSendTreeStart(app.Transfer, sourcePath));
	rtrn 0;
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Client.SocketClient.Connection.State != ::llc::CONNECTION_STATE_IDLE)
		rtrn -1;
	if_fail_fe(::fileSendTreeUpdate(app.Transfer, app.Client));
	if(app.Transfer.Finished) {
		always_printf("Verified %" LLC_FMT_U3 " bytes in %" LLC_FMT_U3 " files and %" LLC_FMT_U3 " directories by remote range hashes.", app.Transfer.SourceBytes, app.Transfer.FileCount, app.Transfer.DirectoryCount);
		rtrn ::llc::APPLICATION_STATE_EXIT;
	}
	::llc::sleep(1);
	rtrn 0;
}

::llc::err_t draw(SApplication &) {
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	::llc::err_t result = 0;
	if(app.Client.SocketClient.Connection.State == ::llc::CONNECTION_STATE_IDLE)
		result = ::llc::clientDisconnect(app.Client.SocketClient);
	cnst ::llc::err_t shutdownResult = ::llc::tcpipShutdown();
	if(!::llc::failed(result))
		result = shutdownResult;
	rtrn result;
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLC File Send")
