#include "llc_file_send.h"
#include "llc_event_file.h"
#include "llc_system_event.h"
#include "llc_path.h"
#include "llc_chrono.h"

namespace llc_file_send {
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

	::llc::err_t fileSendTreeStart(SFileTreeSend & transfer, ::llc::vcst_t sourcePath) {
		cnst SFileSendOptions options = transfer.Options;
		fileSendTreeClose(transfer);
		transfer = {};
		transfer.Options = options;
		::llc::string platformSource = sourcePath;
#ifdef LLC_WINDOWS
		for(::llc::u2_t i = 0; i < platformSource.size(); ++i)
			if(platformSource[i] == '\\')
				platformSource[i] = '/';
#endif
		bool isDirectory = false;
		if_fail_fe(fileSendPathIsDirectory(platformSource, isDirectory));
		if(!isDirectory) {
			::llc::vcst_t destinationName = {};
			if_fail_fe(::llc::pathFilename(platformSource, destinationName));
			if(!destinationName.size())
				rtrn -1;
			transfer.CurrentEntry.SourcePath = platformSource;
			transfer.CurrentEntry.DestinationName = destinationName;
			transfer.CurrentEntryReady = true;
			transfer.FileCount = 1;
			cnst ::llc::s3_t sourceSize = ::llc::fileSize(platformSource);
			if(::llc::failed(sourceSize))
				rtrn -1;
			transfer.SourceBytes = (::llc::u3_t)sourceSize;
			rtrn 0;
		}

		::llc::string normalizedSource = {};
		if_fail_fe(::llc::pathNormalize(platformSource, normalizedSource));
		::llc::vcst_t rootName = {};
		if_fail_fe(::llc::pathFilename(normalizedSource, rootName));
		if(!rootName.size())
			rtrn -1;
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
				if(::llc::failed(sourceSize) || ::llc::u3_t(-1) - transfer.SourceBytes < (::llc::u3_t)sourceSize)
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
		if_fail_fe(::llc::fileEventSave(event, ::llc::FILE_EVENT_CreateDirectory, entry.DestinationName));
		::llc::au0_t serialized;
		if_fail_fe(::llc::systemEventSaveChild(serialized, ::llc::SYSTEM_EVENT_File, event));
		rtrn ::llc::connectionPushData(client.SocketClient.Connection, client.SocketClient.Connection.Queue, serialized, options.Encrypt, options.Compress, options.RetryCount);
	}

	static bool fileSendTreeSourceExhausted(cnst SFileTreeSend & transfer) {
		return !transfer.CurrentEntryReady && transfer.Directories.size() == 0;
	}

	static ::llc::err_t fileSendTreeQueueBatch(SFileTreeSend & transfer, ::llc::SClient & client) {
		::llc::u2_t queuedEntries = 0;
		::llc::u3_t queuedFiles = 0;
		while(queuedEntries < transfer.Options.RangesPerTick && transfer.PendingFiles.size() < transfer.Options.MaxBatchFiles && fileSendQueueHasRoom(client, transfer.Options)) {
			if(!transfer.CurrentEntryReady)
				if_fail_fe(fileSendTreePrepareNext(transfer));
			if(!transfer.CurrentEntryReady)
				break;
			SFileTreeEntry & entry = transfer.CurrentEntry;
			if(entry.Directory) {
				if_fail_fe(fileSendTreeQueueDirectory(entry, transfer.Options, client));
				++transfer.Stats.DirectoriesQueued;
			}
			else {
				cnst ::llc::err_t index = transfer.PendingFiles.emplace_back();
				if_fail_fe(index);
				if_fail_fe(fileSendStart(transfer.PendingFiles[(::llc::u2_t)index], entry.SourcePath, entry.DestinationName, transfer.Options));
				++queuedFiles;
			}
			transfer.CurrentEntryReady = false;
			++queuedEntries;
		}
		if(queuedFiles) {
			++transfer.Stats.QueuePassCount;
			transfer.Stats.FilesQueued += queuedFiles;
			if(transfer.Stats.QueuePassCount == 1 || transfer.Stats.MinFilesPerPass > queuedFiles)
				transfer.Stats.MinFilesPerPass = queuedFiles;
			if(transfer.Stats.MaxFilesPerPass < queuedFiles)
				transfer.Stats.MaxFilesPerPass = queuedFiles;
		}
		rtrn 0;
	}

	static ::llc::err_t fileSendTreeVerifyBatch(SFileTreeSend & transfer, ::llc::SClient & client) {
		::llc::u2_t queuedWrites = 0;
		::llc::u2_t queuedQueries = 0;
		cnst ::llc::u3_t now = (::llc::u3_t)::llc::timeCurrentInMs();
		for(SFileSend & file : transfer.PendingFiles)
			for(::llc::u3_t iRange = 0; iRange < file.NextRange; ++iRange)
				if(!file.Confirmed[iRange] && !file.PendingQuery[iRange] && !file.Responded[iRange] && file.Queried[iRange] && now >= file.NextActionAt[iRange])
					file.RetryWrite[iRange] = 1;
		for(SFileSend & file : transfer.PendingFiles)
			for(::llc::u3_t iRange = 0; iRange < file.NextRange && queuedQueries < transfer.Options.RangesPerTick && fileSendQueueHasRoom(client, transfer.Options, false); ++iRange)
				if(file.PendingQuery[iRange]) {
					if(file.PendingQuery[iRange] == 1) {
						cnst ::llc::err_t state = ::llc::connectionSendStatus(client.SocketClient.Connection, file.WriteHandles[iRange]);
						if_fail_fe(state);
						if(state == 1) {
							file.PendingQuery[iRange] = 2;
							file.NextActionAt[iRange] = now + transfer.Options.HashDelayMs;
						}
						else if(!file.NextActionAt[iRange])
							file.NextActionAt[iRange] = now + transfer.Options.MaxWaitTicks;
						else if(now >= file.NextActionAt[iRange]) {
							if(++file.Queried[iRange] >= transfer.Options.MaxRounds)
								rtrn -1;
							file.PendingQuery[iRange] = 0;
							file.RetryWrite[iRange] = 1;
						}
					}
					if(file.PendingQuery[iRange] == 2 && now >= file.NextActionAt[iRange]) {
						if_fail_fe(fileSendQueueQuery(file, client, iRange));
						++queuedQueries;
					}
				}
		// A failed range is retransmitted alongside fresh ranges, without a verification barrier.
		cnst ::llc::u3_t writeBudget = transfer.Options.RangesPerTick;
		for(SFileSend & file : transfer.PendingFiles) {
			for(::llc::u3_t iRange = 0; iRange < file.NextRange && queuedWrites < writeBudget && fileSendQueueHasRoom(client, transfer.Options); ++iRange)
				if(file.RetryWrite[iRange]) {
					if_fail_fe(fileSendQueueWrite(file, client, iRange));
					++queuedWrites;
				}
		}
		for(SFileSend & file : transfer.PendingFiles)
			while(file.NextRange < file.ChunkCount && queuedWrites < writeBudget && fileSendQueueHasRoom(client, transfer.Options)) {
				if_fail_fe(fileSendQueueWrite(file, client, file.NextRange));
				++queuedWrites;
			}
		for(::llc::u2_t iFile = transfer.PendingFiles.size(); iFile > 0; --iFile) {
			SFileSend & file = transfer.PendingFiles[iFile - 1];
			if(file.ConfirmedCount == file.ChunkCount) {
				if_fail_fe(transfer.PendingFiles.remove_unordered(iFile - 1));
				continue;
			}
			if(file.NextRange < file.ChunkCount)
				continue;
			bool pendingQuery = false;
			for(::llc::u3_t iRange = 0; iRange < file.NextRange; ++iRange)
				pendingQuery |= !!file.PendingQuery[iRange];
			if(pendingQuery)
				continue;
			if(++file.WaitTicks < transfer.Options.MaxWaitTicks)
				continue;
			file.WaitTicks = 0;
			for(::llc::u3_t iRange = 0; iRange < file.ChunkCount; ++iRange)
				if(!file.Confirmed[iRange])
					file.RetryWrite[iRange] = 1;
		}
		rtrn 0;
	}

	::llc::err_t fileSendTreeUpdate(SFileTreeSend & transfer, ::llc::SClient & client) {
		if(transfer.Finished)
			rtrn 0;
		if_fail_fe(fileSendCollectReplies(transfer.PendingFiles, client));
		if_fail_fe(fileSendTreeQueueBatch(transfer, client));
		if_fail_fe(fileSendTreeVerifyBatch(transfer, client));
		if_fail_fe(::llc::clientUpdate(client.SocketClient));
		if(fileSendTreeSourceExhausted(transfer) && !transfer.PendingFiles.size() && fileSendQueueIdle(client))
			transfer.Finished = true;
		rtrn 0;
	}
}
