#include "llc_framework.h"
#include "llc_gui_viewport.h"
#include "llc_path.h"

#ifndef APPLICATION_H_23627
#define APPLICATION_H_23627

stxp ::llc::u2_t LNN_FOLDER_ROW_COUNT = 21;

stct SNeuralStateFile {
	::llc::string		Path		= {};
	::llc::apod<::llc::u0_t>	Bytes		= {};
	::llc::cid_t		Message		= ::llc::CID_INVALID;
};

stct SApplication {
	::llc::SFramework	Framework;
	::llc::cid_t		Desktop		= ::llc::CID_INVALID;
	::llc::cid_t		Open		= ::llc::CID_INVALID;
	::llc::cid_t		Exit		= ::llc::CID_INVALID;
	::llc::cid_t		Status		= ::llc::CID_INVALID;
	::llc::SViewport	Folder		= {};
	::llc::cid_t		OpenSelected	= ::llc::CID_INVALID;
	::llc::string		FolderPath	= {};
	::llc::SPathTree	FolderEntries	= {};
	::llc::acid		FolderRows	= {};
	::llc::acid		FolderChecks	= {};
	::llc::au0_t		FolderSelection	= {};
	::llc::u2_t		FolderOffset	= 0;
	::llc::aobj<::llc::SViewport>	StateViewports	= {};
	::llc::aobj<SNeuralStateFile>	StateFiles	= {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

#endif // APPLICATION_H_23627
