#ifndef LLC_SAMPLE_FILE_SEND_H_23801
#define LLC_SAMPLE_FILE_SEND_H_23801

#include "llc_client_app.h"
#include "llc_file.h"

#ifdef LLC_WINDOWS
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <Windows.h>
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
#	include <dirent.h>
#endif

namespace llc_file_send {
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
	};

	GDEFINE_ENUM_TYPE(FILE_SEND_STAGE, ::llc::u0_t);
	GDEFINE_ENUM_VALUE(FILE_SEND_STAGE, Write, 0);
	GDEFINE_ENUM_VALUE(FILE_SEND_STAGE, Query, 1);

	struct SFileSend {
		::llc::string SourcePath = {};
		::llc::string DestinationName = {};
		SFileSendOptions Options = {};
		::llc::u3_t SourceSize = 0;
		::llc::u3_t ChunkCount = 0;
		::llc::u3_t ConfirmedCount = 0;
		::llc::u3_t NextRange = 0;
		::llc::u2_t Round = 0;
		::llc::u3_t PendingCount = 0;
		::llc::u3_t QueriesSent = 0;
		::llc::u3_t ResponsesReceived = 0;
		::llc::u2_t WaitTicks = 0;
		FILE_SEND_STAGE Stage = FILE_SEND_STAGE_Write;
		::llc::au3_t Hashes = {};
		::llc::au0_t Confirmed = {};
		::llc::au0_t RoundTargets = {};
		::llc::au0_t Queried = {};
		::llc::au0_t Responded = {};
		bool Finished = false;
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

	bool fileSendQueueIdle(cnst ::llc::SClient & client);
	bool fileSendQueueHasRoom(cnst ::llc::SClient & client, cnst SFileSendOptions & options);
	::llc::err_t fileSendStart(SFileSend & transfer, ::llc::vcst_t sourcePath, ::llc::vcst_t destinationName, cnst SFileSendOptions & options);
	::llc::err_t fileSendQueueWrite(SFileSend & transfer, ::llc::SClient & client);
	::llc::err_t fileSendBeginQueryRound(SFileSend & transfer);
	::llc::err_t fileSendQueueQuery(SFileSend & transfer, ::llc::SClient & client);
	::llc::err_t fileSendCollectReplies(::llc::aobj<SFileSend> & transfers, ::llc::SClient & client);

	::llc::err_t fileSendTreeStart(SFileTreeSend & transfer, ::llc::vcst_t sourcePath);
	::llc::err_t fileSendTreeUpdate(SFileTreeSend & transfer, ::llc::SClient & client);
}

#endif
