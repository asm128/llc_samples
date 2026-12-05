#include "llc_framework.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_viewport.h"
#include "llc_cgi_runtime.h"
#include "lnn_index.h"
#include "llc_path.h"
#include "llc_aobj_pobj.h"

#ifndef APPLICATION_H_23627
#define APPLICATION_H_23627

stxp ::llc::u2_t LNN_FOLDER_ROW_COUNT = 21;
stxp ::llc::u2_t LNN_INDEX_LEAF_ITEMS = 64;
stxp ::llc::u2_t LNN_INDEX_ROUTE_ITEMS = 32;

GDEFINE_ENUM_TYPE(LNN_FOLDER_MODE, ::llc::u0_t);
GDEFINE_ENUM_VALUE(LNN_FOLDER_MODE, OPEN , 0);
GDEFINE_ENUM_VALUE(LNN_FOLDER_MODE, INDEX, 1);

GDEFINE_ENUM_TYPE(LNN_INDEX_STAGE, ::llc::u0_t);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, SOURCE_LIST , 0);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, INPUT_SIZE  , 1);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, INPUT_CLASSIFY, 2);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, OUTPUT_PATH , 3);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, LEAF_BUILD  , 4);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, LEAF_SAVE   , 5);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, CHILD_LOAD  , 6);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, ROUTE_BUILD , 7);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, ROUTE_SAVE  , 8);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, ROOT_BUILD  , 9);
GDEFINE_ENUM_VALUE(LNN_INDEX_STAGE, ROOT_SAVE   ,10);

stct SIndexInput {
	::llc::string	Path		= {};
	::llc::string	Item		= {};
	::llc::CGI_MEDIA_TYPE MediaType = ::llc::CGI_MEDIA_TYPE_APPLICATION_OCTET_STREAM;
};

stct SNeuralStateFile {
	::llc::string		Path		= {};
	::llc::apod<::llc::u0_t>	Bytes		= {};
	SLNNIndex		Index		= {};
	bool			IsIndex		= false;
	::llc::cid_t		Message		= ::llc::CID_INVALID;
};

stct SApplication {
	::llc::SFramework	Framework;
	::llc::cid_t		Desktop		= ::llc::CID_INVALID;
	::llc::cid_t		Open		= ::llc::CID_INVALID;
	::llc::cid_t		CreateIndex	= ::llc::CID_INVALID;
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
	LNN_FOLDER_MODE		FolderMode		= LNN_FOLDER_MODE_OPEN;
	::llc::string		IndexSource		= {};
	::llc::string		IndexPath		= {};
	::llc::SInputBox	IndexName		= {};
	::llc::cid_t		IndexBuild		= ::llc::CID_INVALID;
	::llc::u2_t		IndexItemCount	= 0;
	::llc::u2_t		IndexLeafCount	= 0;
	::llc::u2_t		IndexRouteCount	= 0;
	LNN_INDEX_STAGE		IndexStage		= LNN_INDEX_STAGE_SOURCE_LIST;
	::llc::string		IndexCurrentPath	= {};
	::llc::string		IndexLastWritten	= {};
	::llc::u2_t		IndexWrittenCount	= 0;
	::llc::aobj<::llc::SViewport>	StateViewports	= {};
	::llc::apobj<SNeuralStateFile>	StateFiles	= {};

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

#endif // APPLICATION_H_23627
