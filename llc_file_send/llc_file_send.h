#ifndef LLC_SAMPLE_FILE_SEND_H_23801
#define LLC_SAMPLE_FILE_SEND_H_23801

#include "llc_client_app.h"
#include "llc_file_transfer.h"

#ifdef LLC_WINDOWS
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	include <Windows.h>
#elif defined(LLC_LINUX) || defined(LLC_ANDROID)
#	include <dirent.h>
#endif

namespace llc_file_send {
	using ::llc::SFileSendOptions;
	using ::llc::SFileSend;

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
		::llc::u3_t FileCount = 0;
		::llc::u3_t DirectoryCount = 0;
		::llc::u3_t SourceBytes = 0;
		::llc::aobj<SFileSend> PendingFiles = {};
		bool CurrentEntryReady = false;
		bool Finished = false;
	};

	::llc::err_t fileSendTreeStart(SFileTreeSend & transfer, ::llc::vcst_t sourcePath);
	::llc::err_t fileSendTreeUpdate(SFileTreeSend & transfer, ::llc::SClient & client);
}

#endif

