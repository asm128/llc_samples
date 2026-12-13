#include "llc_engine.h"
#include "llc_window.h"
#include "llc_gui_composite.h"
#include "llc_path.h"
#include "llc_ide_common.h"
#include "llc_gui_inputbox.h"
#include "llc_json.h"
#include <atomic>
#include <memory>
#include <mutex>

#ifndef LLC_IDE_H_23627
#define LLC_IDE_H_23627

stxp ::llc::u0_t SAMPLE_GUI_VIEWPORT_COUNT = 5;
stxp ::llc::u2_t IDE_RESULT_ROW_COUNT = 24;

stct SContentSearchWork {
	::llc::string		Root		= {};
	::llc::string		Query		= {};
	::llc::aobj<::llc::string> Results	= {};
	::std::mutex		ResultsMutex	= {};
	::std::atomic<bool> Cancel		= false;
	::std::atomic<int> Status		= 0;
};

stct SSampleGUIViewport {
	::llc::SEngine		Engine			= {};
	::llc::SWindow		& Window;
	::llc::SGUI			& GUI;

	SSampleGUIViewport(::llc::SWindow & window, ::llc::SGUI & gui) : Window(window), GUI(gui) {}
	::llc::cid_t			Desktop			= ::llc::CID_INVALID;
	::llc::cid_t			Help			= ::llc::CID_INVALID;
	::llc::cid_t			Performance		= ::llc::CID_INVALID;
	::llc::cid_t			Exit			= ::llc::CID_INVALID;
	::llc::astsc_t<96>		PerformanceText		= {};
	::llc::string			FolderPath			= {};
	::llc::SPathTree		FolderEntries		= {};
	::llc::acid			FolderControls		= {};
	::llc::aobj<::llc::acid> FolderActions = {};
	::llc::au0_t FolderSelection = {};
	::llc::u2_t FolderVisibleRows = 20;
	::llc::SInputBox RenameInput = {};
	::llc::string RenamePath = {};
	::llc::u2_t			FolderOffset		= 0;
	::llc::SInputBox FilterInput = {};
	::llc::cid_t FilterStatus = ::llc::CID_INVALID;
	::llc::astsc_t<128> FilterStatusText = {};
	::llc::au2_t FileNameEntries = {};
	::llc::acid FileNameControls = {};
	::llc::u2_t FileNameOffset = 0;
	::llc::aobj<::llc::string> ContentResults = {};
	::llc::acid ContentResultControls = {};
	::llc::u2_t ContentResultOffset = 0;
	::std::shared_ptr<SContentSearchWork> PendingContentSearch = {};
	::llc::string SearchQueued = {};
	::llc::u2_t ContentResultsShown = 0;
	::llc::string SelectedPath = {};
	::llc::string			OpenFile			= {};
	::llc::string			FileBytes			= {};
	::llc::string			FileDisplay		= {};
	SFileEditor				Editor			= {};
	::llc::SVirtualKeyboard	Keyboard		= {};
	::llc::SJSONFile		JSONDocument	= {};
	::llc::err_t			JSONParseResult = 0;
	::llc::aobj<::llc::vcst_t> FileLines		= {};
	::llc::aobj<::llc::SGUIViewportTextRow> TextRows = {};
	::llc::acid			FileControls		= {};
	::llc::u2_t			FileOffset			= 0;
	::llc::u2_t			FileColumnOffset	= 0;
	::llc::u2_t			VisibleColumns		= 0;
	bool					WordWrap		= false;
	cnst ::llc::sc_t *	TextBytesBegin	= nullptr;
	::llc::u2_t			TextBytesSize	= 0;
	::llc::u2_t			TextLineCount	= 0;
	::llc::astatic<::llc::SViewport, SAMPLE_GUI_VIEWPORT_COUNT>
						Viewports		= {};
	::llc::astatic<::llc::astcid<::llc::GUI_VIEWPORT_ACTION_COUNT>, SAMPLE_GUI_VIEWPORT_COUNT>
						ViewportActions = {};
};

::llc::err_t	sampleGUIViewportSetup				(SSampleGUIViewport & app);
::llc::err_t	sampleGUIViewportUpdate				(SSampleGUIViewport & app, bool systemRequestedExit, double secondsLastFrame);
::llc::err_t	sampleGUIViewportDraw				(SSampleGUIViewport & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_VIEWPORT_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target);

#endif // LLC_IDE_H_23627
