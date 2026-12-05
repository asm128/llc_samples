#include "dryer_app.h"
#include "llc_gui_control_list.h"

static const ::dry::SControlParams control_list_tactical[] =
	{ {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DIALOG			, -1												,  true, true , false, false, ::llc::ALIGN_CENTER	, {{}, {640, 440}}, {1, 1, 1, 1}, {4, 4, 4, 4}}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_TITLE			, ::dry::SCREEN_CONTROL_TACTICAL_DIALOG				,  true, false,  true, false, ::llc::ALIGN_CENTER_TOP	, {{0,  8}, {632, 40}}, {2, 2, 2, 2}, {6, 4, 6, 4}, "TACTICAL COMMAND CENTER", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_MENU_GROUP		, ::dry::SCREEN_CONTROL_TACTICAL_DIALOG				,  true, false,  true, false, ::llc::ALIGN_TOP_LEFT	, {{8, 56}, {208, 360}}, {2, 2, 2, 2}, {4, 4, 4, 4}}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP	, ::dry::SCREEN_CONTROL_TACTICAL_DIALOG				,  true, false,  true, false, ::llc::ALIGN_TOP_LEFT	, {{224, 56}, {408, 224}}, {2, 2, 2, 2}, {8, 8, 8, 8}}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_TITLE	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_CENTER_TOP	, {{0,  0}, {392, 32}}, {1, 1, 1, 1}, {4, 2, 4, 2}, "Start Mission", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_LINE_0	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0, 40}, {392, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Review the squad and deploy to the tactical field.", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_LINE_1	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0, 68}, {392, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Available agents: 6", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_LINE_2	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0, 96}, {392, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Squad maintenance: 1,200 credits", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_LINE_3	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0,124}, {392, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Mission reward: 4,000 credits", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_LINE_4	, ::dry::SCREEN_CONTROL_TACTICAL_DETAIL_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0,152}, {392, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Select an operation from the command list.", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP	, ::dry::SCREEN_CONTROL_TACTICAL_DIALOG				,  true, false,  true, false, ::llc::ALIGN_TOP_LEFT	, {{224,288}, {408, 128}}, {2, 2, 2, 2}, {8, 8, 8, 8}}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_TITLE	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, true ,  true, false, ::llc::ALIGN_CENTER_TOP	, {{0, 0}, {392, 28}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "HEADQUARTERS BALANCE", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_PRODUCTION_LABEL	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0,36}, {152, 28}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Production budget", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_PRODUCTION_DECREASE, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		, false, false, false, false, ::llc::ALIGN_TOP_LEFT	, {{160,36}, {32, 28}}, {2, 2, 2, 2}, {}, "-", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_PRODUCTION_VALUE	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, false,  true, false, ::llc::ALIGN_TOP_LEFT	, {{196,36}, {72, 28}}, {2, 2, 2, 2}, {}, "50%", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_PRODUCTION_INCREASE, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		, false, false, false, false, ::llc::ALIGN_TOP_LEFT	, {{272,36}, {32, 28}}, {2, 2, 2, 2}, {}, "+", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_RESEARCH_LABEL	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, true ,  true, false, ::llc::ALIGN_TOP_LEFT	, {{0,72}, {152, 28}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "Research budget", ::llc::ALIGN_CENTER_LEFT}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_RESEARCH_DECREASE	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		, false, false, false, false, ::llc::ALIGN_TOP_LEFT	, {{160,72}, {32, 28}}, {2, 2, 2, 2}, {}, "-", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_RESEARCH_VALUE	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, false,  true, false, ::llc::ALIGN_TOP_LEFT	, {{196,72}, {72, 28}}, {2, 2, 2, 2}, {}, "50%", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_RESEARCH_INCREASE	, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		, false, false, false, false, ::llc::ALIGN_TOP_LEFT	, {{272,72}, {32, 28}}, {2, 2, 2, 2}, {}, "+", ::llc::ALIGN_CENTER}
	, {DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_TACTICAL_STATUS			, ::dry::SCREEN_CONTROL_TACTICAL_BALANCE_GROUP		,  true, true ,  true, false, ::llc::ALIGN_BOTTOM_RIGHT, {{0, 4}, {80, 24}}, {0, 0, 0, 0}, {4, 2, 4, 2}, "READY", ::llc::ALIGN_CENTER}
	};

::llc::err_t dry::setupScreenTactical(::dry::SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	::dry::SScreenTactical & screen = app.Screens.Tactical;
	::dry::setupScreenFromControlParams(gui, app.Screens.RootControlIndex, screen, ::control_list_tactical);

	static const ::llc::vcst_t menuLabels[] =
		{ ::llc::vcst_t{"Start Mission"}
		, ::llc::vcst_t{"Set Up Squad"}
		, ::llc::vcst_t{"Visit Labs"}
		, ::llc::vcst_t{"Upgrade Center"}
		, ::llc::vcst_t{"Factory"}
		, ::llc::vcst_t{"Buy / Sell"}
		, ::llc::vcst_t{"Memorial"}
		};
	::llc::SControlPlacement menuItemPlacement = {};
	menuItemPlacement.Align = ::llc::ALIGN_TOP_LEFT;
	menuItemPlacement.Area = {{4, 4}, {192, 36}};
	menuItemPlacement.Border = {2, 2, 2, 2};
	menuItemPlacement.Margin = {4, 2, 4, 2};
	::llc::vcid menuControlIds = {screen.ControlIds.begin() + ::dry::SCREEN_CONTROL_TACTICAL_MENU_START_MISSION, ::dry::TACTICAL_SECTION_COUNT};
	{ if_fail_fef(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, menuLabels, screen.ControlIds[::dry::SCREEN_CONTROL_TACTICAL_MENU_GROUP], menuItemPlacement, ::llc::ALIGN_CENTER_LEFT, menuControlIds), "%s", "Failed to create tactical command list."); }

	cnst b8_t tacticalSelected = app.Screens.ScreenSelected == ::dry::SCREEN_TACTICAL;
	gui.Controls.SetHidden(app.Screens.Home.ControlIds[::dry::SCREEN_CONTROL_HOME_DIALOG], tacticalSelected);
	gui.Controls.SetHidden(screen.ControlIds[::dry::SCREEN_CONTROL_TACTICAL_DIALOG], false == tacticalSelected);
	if(tacticalSelected)
		gui.Controls.SetSelected(screen.ControlIds[::dry::SCREEN_CONTROL_TACTICAL_MENU_START_MISSION], true);
	{ if_fail_fef(::dry::updateScreenTactical(app), "%s", "Failed to initialize tactical screen text."); }
	return ::dry::handleResizeScreenTactical(app, app.Framework.RootWindow.Size.s1());
}
