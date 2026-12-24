#include "llc_engine.h"
#include "llc_window.h"
#include "llc_gui_composite.h"
#include "llc_path.h"

#ifndef LLC_DESKTOP_H_23627
#define LLC_DESKTOP_H_23627

stxp ::llc::u0_t SAMPLE_GUI_VIEWPORT_COUNT = 3;

enum DESKTOP_VIEWPORT_CONTROL : ::llc::u0_t
	{ DESKTOP_VIEWPORT_WRAP = (::llc::u0_t)::llc::COMPOSITE_VIEWPORT_CONTROL_COUNT + (::llc::u0_t)::llc::GUI_VIEWPORT_ACTION_WRAP
	, DESKTOP_VIEWPORT_SAVE = (::llc::u0_t)::llc::COMPOSITE_VIEWPORT_CONTROL_COUNT + (::llc::u0_t)::llc::GUI_VIEWPORT_ACTION_SAVE
	, DESKTOP_VIEWPORT_SELECT_ALL = (::llc::u0_t)::llc::COMPOSITE_VIEWPORT_CONTROL_COUNT + (::llc::u0_t)::llc::GUI_VIEWPORT_ACTION_SELECT_ALL
	, DESKTOP_VIEWPORT_COUNT = (::llc::u0_t)::llc::COMPOSITE_VIEWPORT_CONTROL_COUNT + (::llc::u0_t)::llc::GUI_VIEWPORT_ACTION_COUNT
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
	::llc::u2_t			FolderOffset		= 0;
	::llc::string			OpenFile			= {};
	::llc::string			FileBytes			= {};
	::llc::string			FileDisplay		= {};
	::llc::aobj<::llc::vcst_t> FileLines		= {};
	::llc::aobj<::llc::SGUIViewportTextRow> TextRows = {};
	::llc::acid			FileControls		= {};
	::llc::u2_t			FileOffset			= 0;
	::llc::u2_t			FileColumnOffset	= 0;
	::llc::u2_t			FileLineWidthMax	= 0;
	::llc::u2_t			VisibleColumns		= 0;
	bool					WordWrap		= false;
	bool					SelectAll		= false;
	::llc::astcid<SAMPLE_GUI_VIEWPORT_COUNT>
						Viewports		= {};
};

::llc::err_t	sampleGUIViewportSetup				(SSampleGUIViewport & app);
::llc::err_t	sampleGUIViewportUpdate				(SSampleGUIViewport & app, bool systemRequestedExit, double secondsLastFrame);
::llc::err_t	sampleGUIViewportDraw				(SSampleGUIViewport & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_VIEWPORT_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target);

#endif // LLC_DESKTOP_H_23627
