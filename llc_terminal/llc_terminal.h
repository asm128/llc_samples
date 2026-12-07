#include "llc_engine.h"
#include "llc_framework.h"
#include "llc_process_broker.h"
#include "llc_server_app.h"
#include "llc_window.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_viewport.h"
#include "llc_minmax.h"

#ifndef LLC_TERMINAL_H_23627
#define LLC_TERMINAL_H_23627

stxp ::llc::u0_t SAMPLE_GUI_COMPONENTS_COUNT = 3;

stct SSampleGUIComponents {
	::llc::SEngine		Engine			= {};
	::llc::SWindow		& Window;
	::llc::SGUI			& GUI;
	::llc::cid_t			Desktop			= ::llc::CID_INVALID;
	::llc::cid_t			Help			= ::llc::CID_INVALID;
	::llc::cid_t			Performance		= ::llc::CID_INVALID;
	::llc::astsc_t<96>		PerformanceText	= {};
	::llc::cid_t			ComponentsPanel	= ::llc::CID_INVALID;
	::llc::cid_t			ControlEdit		= ::llc::CID_INVALID;
	::llc::cid_t			ControlExit		= ::llc::CID_INVALID;
	::llc::SCheckBox		CheckBox			= {};
	::llc::SSlider		SliderHorizontal	= {};
	::llc::SSlider		SliderVertical		= {};
	::llc::SInputBox		InputBox			= {};
	::llc::n2s1_t			InputBoxDragOrigin	= {};
	bool					InputBoxDragging	= false;
	bool					InputBoxDragCanceled	= false;
	::llc::acid			ControlsKeyboard	= {};
	::llc::astcid<SAMPLE_GUI_COMPONENTS_COUNT> Viewports = {{::llc::CID_INVALID, ::llc::CID_INVALID, ::llc::CID_INVALID}};
	SSampleGUIComponents(::llc::SWindow & window, ::llc::SGUI & gui) : Window(window), GUI(gui) {}
};

stct SApplication {
	::llc::SFramework		Framework;
	::llc::SProcessBroker	ProcessBroker	= {};
	::llc::po<::llc::SServer>	Server;
	SSampleGUIComponents	Sample;
	::llc::img8bgra		ClientImages[SAMPLE_GUI_COMPONENTS_COUNT] = {};
	::llc::u2_t			FrameIndex = 0;

	SApplication(::llc::SRuntimeValues & runtimeValues)
		: Framework(runtimeValues), Sample(Framework.RootWindow, *Framework.GUI) {
		if_fail_e(::llc::rasterFontDefaults(Sample.Engine.Scene->Graphics->Fonts));
	}
};

::llc::err_t	sampleGUIComponentsSetup				(SSampleGUIComponents & app);
::llc::err_t	sampleGUIComponentsUpdate				(SSampleGUIComponents & app, bool systemRequestedExit, double secondsLastFrame);
::llc::err_t	sampleGUIComponentsDraw					(SSampleGUIComponents & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_COMPONENTS_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target);

#endif // LLC_TERMINAL_H_23627
