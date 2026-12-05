#include "dryer_app.h"

usns llc;

sttc cnst ::dry::SControlParams	control_list_home[]				=
	{	{::llc::GUI_COLOR_MODE_Flat, ::dry::SCREEN_CONTROL_HOME_DIALOG	, -1								,  true, true}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, true	, ::llc::ALIGN_TOP_LEFT			, {{}, {168, 222}}			, {1, 1, 1, 1}, {0, 0, 0, 2}}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_GAUGE	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, true	, ::llc::ALIGN_TOP_RIGHT		, {{}, {272, 166}}			, {1, 1, 1, 1}, {2, 2, 2, 2}}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, true	, ::llc::ALIGN_BOTTOM_LEFT		, {{}, {272, 24 * 8 + 2}}	, {1, 1, 1, 1}, {}}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_STATS	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, true	, ::llc::ALIGN_CENTER_BOTTOM	, {{}, {}}					, {1, 1, 1, 1}, {1, 1, 1, 1}}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_SPOOL	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, true	, ::llc::ALIGN_BOTTOM_RIGHT		, {{}, {272, 120}}			, {1, 1, 1, 1}, {1, 1, 1, 1}}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_GROUP_ERROR	, ::dry::SCREEN_CONTROL_HOME_DIALOG,  true, false, true, false	, ::llc::ALIGN_CENTER_BOTTOM	, {{}, {}}					, {1, 1, 1, 1}, {1, 1, 1, 1}}
	//
	,	{DRY_MENU_COLOR_MODE		, ::dry::SCREEN_CONTROL_HOME_PROGRAM_START			, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	, false, BACKGROUND_3D_ONLY, false, false, ::llc::ALIGN_CENTER_BOTTOM	, {{}, {176, 72}}, {3, 3, 3, 3}, {0, 8, 0, 8}, "Start Drying", ::llc::ALIGN_CENTER_BOTTOM}
	,	{DRY_MENU_COLOR_MODE		, ::dry::SCREEN_CONTROL_HOME_PROGRAM_STOP			, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	, false, BACKGROUND_3D_ONLY, false, false, ::llc::ALIGN_CENTER_BOTTOM	, {{}, {176, 72}}, {3, 3, 3, 3}, {0, 8, 0, 8}, "Stop Drying", ::llc::ALIGN_CENTER_BOTTOM}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_PROGRAM_START_ICON		, ::dry::SCREEN_CONTROL_HOME_PROGRAM_START	,  true, true, false, false, ::llc::ALIGN_CENTER_TOP					, {{}, { 32, 32}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_play.032.png"}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_PROGRAM_STOP_ICON		, ::dry::SCREEN_CONTROL_HOME_PROGRAM_STOP	,  true, true, false, false, ::llc::ALIGN_CENTER_TOP					, {{}, { 32, 32}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_stop.032.png"}
	//
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_FEEDER_0_SMALL			, ::dry::SCREEN_CONTROL_HOME_GROUP_GAUGE	, false, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0,  0}, {112,112}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_FEEDER_1_SMALL			, ::dry::SCREEN_CONTROL_HOME_GROUP_GAUGE	, false, true, false, false, ::llc::ALIGN_TOP_RIGHT		, {{0,  0}, {112,112}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_DRYER_SMALL			, ::dry::SCREEN_CONTROL_HOME_GROUP_GAUGE	, false, true, false, false, ::llc::ALIGN_CENTER_BOTTOM	, {{0,  0}, {144,144}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_LABEL_DRYER_SMALL		, ::dry::SCREEN_CONTROL_HOME_DRYER_SMALL	,  true, true, false, false, ::llc::ALIGN_CENTER		, {{0,-16}, {128, 32}}, {}, {}, "Temperature"	, ::llc::ALIGN_CENTER}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_LABEL_FEEDER_0_SMALL	, ::dry::SCREEN_CONTROL_HOME_FEEDER_0_SMALL	,  true, true, false, false, ::llc::ALIGN_CENTER		, {{0,-16}, {128, 32}}, {}, {}, "Pressure"		, ::llc::ALIGN_CENTER}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HOME_LABEL_FEEDER_1_SMALL	, ::dry::SCREEN_CONTROL_HOME_FEEDER_1_SMALL	,  true, true, false, false, ::llc::ALIGN_CENTER		, {{0,-16}, {128, 32}}, {}, {}, "Humidity"		, ::llc::ALIGN_CENTER}
	//
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SESSION_STATUS_LABEL		, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 0}, {272, 48}}, {2, 2, 2, 2}, {24, 2, 0, 2}	, "STATUS:"						, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_ELAPSED_TIME_LABEL			, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 2}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Elapsed time (total)"		, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PRE_PREHEATING_TIME_LABEL	, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 3}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Elapsed time (warming)"		, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PREHEATING_TIME_LABEL		, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 4}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Elapsed time (preheating)"	, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_DRYING_TIME_LABEL			, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 5}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Elapsed time (pump)"			, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_REMAINING_TIME_LABEL		, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 6}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Estimated remaining time"	, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_CURRENT_CYCLE_LABEL		, ::dry::SCREEN_CONTROL_HOME_GROUP_SESSION				,  true, true, false, false, ::llc::ALIGN_TOP_LEFT		, {{0, 24 * 7}, {272, 24}}, {1, 1, 1, 1}, {4, 2, 0, 2}	, "Current cycle"				, ::llc::ALIGN_CENTER_LEFT	}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SESSION_STATUS_VALUE		, ::dry::SCREEN_CONTROL_HOME_SESSION_STATUS_LABEL		,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, {168, 44}}, {2, 2, 2, 2}, {}, "READY"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_ELAPSED_TIME_TIME			, ::dry::SCREEN_CONTROL_HOME_ELAPSED_TIME_LABEL			,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "00:00m"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PRE_PREHEATING_TIME_TIME	, ::dry::SCREEN_CONTROL_HOME_PRE_PREHEATING_TIME_LABEL	,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "00:00m"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PREHEATING_TIME_TIME		, ::dry::SCREEN_CONTROL_HOME_PREHEATING_TIME_LABEL		,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "00:00m"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_DRYING_TIME_TIME			, ::dry::SCREEN_CONTROL_HOME_DRYING_TIME_LABEL			,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "00:00m"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_REMAINING_TIME_TIME		, ::dry::SCREEN_CONTROL_HOME_REMAINING_TIME_LABEL		,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "00:00Hs"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_CURRENT_CYCLE_NUMBER		, ::dry::SCREEN_CONTROL_HOME_CURRENT_CYCLE_LABEL		,  true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,  0}, { 64, 22}}, {2, 2, 2, 2}, {}, "1"		, ::llc::ALIGN_CENTER}
	//
	// 10438147 ft
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_NAME						, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 0}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Program:"				, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_TEMPERATURE				, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 1}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Temperature"				, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_PRESSURE					, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 2}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Pressure"				, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_PRE_HEATING_TIME			, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 3}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Pre-heating time"		, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_SUBCYCLE_DURATION		, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 4}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Drying cycle time"		, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_SUBCYCLES				, ::dry::SCREEN_CONTROL_HOME_GROUP_PROGRAM	,  true, true, false, false, ::llc::ALIGN_TOP_LEFT	, {{0,24 * 5}, {0, 24}}, {1, 1, 1, 1}, {4, }, "Cycles"					, ::llc::ALIGN_CENTER_LEFT}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_NAME				, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_NAME				,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, {176, 22}}, {2, 2, 2, 2}, {}, "default"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_TEMPERATURE		, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_TEMPERATURE		,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 80, 22}}, {2, 2, 2, 2}, {}, "45"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_PRESSURE			, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_PRESSURE			,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 80, 22}}, {2, 2, 2, 2}, {}, "600"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_PRE_HEATING_TIME	, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_PRE_HEATING_TIME	,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 80, 22}}, {2, 2, 2, 2}, {}, "10"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_SUBCYCLE_DURATION	, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_SUBCYCLE_DURATION,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 80, 22}}, {2, 2, 2, 2}, {}, "40"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_SUBCYCLES			, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_SUBCYCLES		,   true, true,  true, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 80, 22}}, {2, 2, 2, 2}, {}, "3"			, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_PREV							, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_NAME		,  false, true, false, false, ::llc::ALIGN_CENTER_LEFT	, {{0,0}, { 32, 24}}, {3, 3, 3, 3}, {}, "<"			, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_PROGRAM_NEXT							, ::dry::SCREEN_CONTROL_HOME_PROGRAM_LABEL_VALUE_NAME		,  false, true, false, false, ::llc::ALIGN_CENTER_RIGHT	, {{0,0}, { 32, 24}}, {3, 3, 3, 3}, {}, ">"			, ::llc::ALIGN_CENTER}
	//
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST								, ::dry::SCREEN_CONTROL_HOME_GROUP_SPOOL	,  true,  true,  true, false, ::llc::ALIGN_CENTER_BOTTOM, {{0, 0}, {272, 24}}, {2, 2, 2, 2}, }
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST_TITLE						, ::dry::SCREEN_CONTROL_HOME_GROUP_SPOOL	,  true,  true, false, false, ::llc::ALIGN_CENTER_TOP	, {{0, 0}, {272, 24}}, {2, 2, 2, 2}, {}, "Loaded Spools", ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_SCROLLABLE						, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST		,  true,  true,  true, false, ::llc::ALIGN_TOP_LEFT		, {{0, 0}, {272, 24}}, }
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_SCROLLBAR						, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST		, false, false,  true, false, ::llc::ALIGN_TOP_RIGHT	, {{0, 0}, {32, 24}}, {1, 1, 1, 1}, {1, 1, 1, 1}}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST_PREV						, ::dry::SCREEN_CONTROL_HOME_SPOOL_SCROLLBAR, false, false, false, false, ::llc::ALIGN_CENTER_TOP	, {{0, 0}, {24, 24}}, {2, 2, 2, 2}, {}, "\x1e", ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_HOME_SPOOL_LIST_NEXT						, ::dry::SCREEN_CONTROL_HOME_SPOOL_SCROLLBAR, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{0, 0}, {24, 24}}, {2, 2, 2, 2}, {}, "\x1f", ::llc::ALIGN_CENTER}
};

llc::err_t dry::setupScreenHome			(::dry::SApplication & app)	{
	::llc::SGUI								& gui							= *app.Framework.GUI;
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.Home, ::control_list_home);
	cnst ::dry::SCREEN_CONTROL_HOME				controlsToHide	[]		=
		{ ::dry::SCREEN_CONTROL_HOME_PROGRAM_STOP
		//, ::dry::SCREEN_CONTROL_HOME_CURRENT_CYCLE_TIME_LABEL
		};
	for(u2_t  iControl = 0; iControl < ::llc::size(controlsToHide); ++iControl) {
		cnst ::llc::cid_t								indexControl			= app.Screens.Home.ControlIds[controlsToHide[iControl]];
		if(indexControl == -1)
			continue;
		gui.Controls.SetHidden(indexControl, true);
	}
	::dry::updateProgramDisplay(app);
	::dry::updateCatalogDisplay(app);
	return ::dry::handleResizeScreenHome(app, app.Framework.RootWindow.Size.s1());
}
