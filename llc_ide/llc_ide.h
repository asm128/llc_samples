#include "llc_engine.h"
#include "llc_window.h"
#include "llc_gui_composite.h"
#include "llc_path.h"
#include "llc_ide_common.h"
#include "llc_gui_inputbox.h"
#include "llc_json.h"

#ifndef LLC_IDE_H_23627
#define LLC_IDE_H_23627

stxp ::llc::u0_t SAMPLE_GUI_VIEWPORT_COUNT = 3;

enum IDE_VIEWPORT_CONTROL : ::llc::u0_t
	{ IDE_VIEWPORT_ROOT = ::llc::VIEWPORT_CONTROL_ROOT
	, IDE_VIEWPORT_RESIZE_LEFT, IDE_VIEWPORT_RESIZE_TOP, IDE_VIEWPORT_RESIZE_RIGHT, IDE_VIEWPORT_RESIZE_BOTTOM
	, IDE_VIEWPORT_RESIZE_TOP_LEFT, IDE_VIEWPORT_RESIZE_TOP_RIGHT, IDE_VIEWPORT_RESIZE_BOTTOM_LEFT, IDE_VIEWPORT_RESIZE_BOTTOM_RIGHT
	, IDE_VIEWPORT_TITLE, IDE_VIEWPORT_CLOSE, IDE_VIEWPORT_TARGET, IDE_VIEWPORT_WRAP, IDE_VIEWPORT_SAVE, IDE_VIEWPORT_SELECT_ALL, IDE_VIEWPORT_COUNT
	};

GDEFINE_ENUM_TYPE (IDE_HEADER, ::llc::u0_t);
GDEFINE_ENUM_VALUE(IDE_HEADER, Root, 0);
GDEFINE_ENUM_VALUE(IDE_HEADER, Binary, 1);
GDEFINE_ENUM_VALUE(IDE_HEADER, Output, 2);
GDEFINE_ENUM_VALUE(IDE_HEADER, Performance, 3);

GDEFINE_ENUM_TYPE (IDE_FOOTER, ::llc::u0_t);
GDEFINE_ENUM_VALUE(IDE_FOOTER, Root, 0);
GDEFINE_ENUM_VALUE(IDE_FOOTER, FolderPath, 1);

stct SSampleGUIViewport {
	::llc::SEngine		Engine			= {};
	::llc::SWindow		& Window;
	::llc::SGUI			& GUI;

	SSampleGUIViewport(::llc::SWindow & window, ::llc::SGUI & gui) : Window(window), GUI(gui) {}
	::llc::cid_t		Header			= ::llc::CID_INVALID;
	::llc::cid_t		Footer			= ::llc::CID_INVALID;
	::llc::string		BinaryPath		= {};
	::llc::string		BuildOutputPath		= {};
	::llc::cid_t			Desktop			= ::llc::CID_INVALID;
	::llc::cid_t			Performance		= ::llc::CID_INVALID;
	::llc::cid_t			Exit			= ::llc::CID_INVALID;
	::llc::astsc_t<96>		PerformanceText		= {};
	::llc::string			FolderPath			= {};
	::llc::SPathTree		FolderEntries		= {};
	::llc::acid			FolderControls		= {};
	::llc::aobj<::llc::acid> FolderActions = {};
	::llc::au0_t FolderSelection = {};
	::llc::astu2_t<2> VisibleRows = {{20, 20}};
	::llc::SInputBox RenameInput = {};
	::llc::string RenamePath = {};
	::llc::u2_t			FolderOffset		= 0;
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
};

::llc::err_t	sampleGUIViewportSetup				(SSampleGUIViewport & app);
::llc::err_t	sampleGUIViewportUpdate				(SSampleGUIViewport & app, bool systemRequestedExit, double secondsLastFrame);
::llc::err_t	sampleGUIViewportDraw				(SSampleGUIViewport & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_VIEWPORT_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target);

#endif // LLC_IDE_H_23627
