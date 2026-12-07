#include "llc_framework.h"
#include "llc_engine.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_viewport.h"
#include "llc_minmax.h"

#ifndef APPLICATION_H_23627
#define APPLICATION_H_23627

stxp ::llc::u0_t SAMPLE_GUI_COMPONENTS_COUNT = 3;

stct SApplication {
	::llc::SFramework	Framework;
	::llc::SEngine		Engine			= {};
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
	::llc::img8bgra		ClientImages[SAMPLE_GUI_COMPONENTS_COUNT] = {};
	::llc::u2_t			FrameIndex		= 0;

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

#endif // APPLICATION_H_23627
