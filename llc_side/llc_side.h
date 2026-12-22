#include "llc_framework.h"
#include "llc_gui_control_list.h"
#include "llc_gui_inputbox.h"
#include "llc_gui_slider.h"
#include "llc_gui_viewport.h"
#include "../llc_ide/llc_ide_common.h"

#ifndef LLC_SIDE_H_23627
#define LLC_SIDE_H_23627

stxp ::llc::u0_t SIDE_MAX_EDITORS = 4;
stxp ::llc::u0_t SIDE_MAX_DIRECTORIES = 2;
stxp ::llc::u2_t SIDE_ROW_CAPACITY = 256;

enum SIDE_LAYOUT : ::llc::u0_t {
	SIDE_LAYOUT_FLOATING = 0,
	SIDE_LAYOUT_SPLIT = 1,
};

stct SSideApp {
	::llc::SFramework Framework;
	::llc::SGUI & GUI;
	::llc::cid_t Desktop = ::llc::CID_INVALID;
	::llc::cid_t MenuBar = ::llc::CID_INVALID;
	::llc::cid_t AddEditor = ::llc::CID_INVALID;
	::llc::cid_t AddDirectory = ::llc::CID_INVALID;
	::llc::cid_t Exit = ::llc::CID_INVALID;
	::llc::acid EditorTabs = {};
	::llc::acid DirectoryTabs = {};
	::llc::astatic<SFileEditor, SIDE_MAX_EDITORS> Editors = {};
	::llc::astatic<SPathList, SIDE_MAX_DIRECTORIES> Directories = {};
	::llc::astatic<::llc::SVirtualKeyboard, SIDE_MAX_EDITORS> Keyboards = {};
	::llc::astatic<::llc::SSlider, SIDE_MAX_EDITORS> EditorScrollX = {};
	::llc::astatic<::llc::SSlider, SIDE_MAX_EDITORS> EditorScrollY = {};
	::llc::astatic<::llc::SSlider, SIDE_MAX_DIRECTORIES> DirectoryScrollY = {};
	::llc::u0_t EditorCount = 0;
	::llc::u0_t DirectoryCount = 0;
	::llc::u0_t ActiveEditor = 0;
	::llc::u0_t ActiveDirectory = 0;
	::llc::string RootPath = {};
	::llc::string DirectoryPath = {};
	::llc::n2u1_t LastWindowSize = {};
	::llc::u2_t FrameIndex = 0;

	SSideApp(::llc::SRuntimeValues & runtimeValues)
		: Framework(runtimeValues, {}), GUI(*Framework.GUI) {}
};

void sideThemeApply(::llc::SGUI & gui, ::llc::cid_t idControl, ::llc::u0_t theme) nxpt;
::llc::err_t setup(SSideApp & app);
::llc::err_t update(SSideApp & app, bool systemRequestedExit);
::llc::err_t draw(SSideApp & app);
::llc::err_t cleanup(SSideApp & app);

#endif // LLC_SIDE_H_23627
