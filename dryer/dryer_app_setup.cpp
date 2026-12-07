#include "dryer_app.h"
#include "dryer_palette.h"

#include "llc_png.h"

usns llc;

sttc cnst ::dry::SControlParams			control_list_hud			[]	=
	{	{DRY_MENU_COLOR_MODE		, ::dry::SCREEN_CONTROL_HUD_DIALOG		, -1								,  true, true, false, false, ::llc::ALIGN_CENTER_TOP	, {{}, {0, 40}}, {1, 1, 1, 1}, {4, 4, 4, 4}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_DOOR		, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER_RIGHT	, {{ 10, 0}, {48, 40}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_lock-off.024.png"		, "./icons/icon_lock-on.024.png"		, {}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_ETHERNET	, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER_LEFT	, {{  0, 0}, {48, 40}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_ethernet-off.024.png"	, "./icons/icon_ethernet-on.024.png"	, {}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_WIFI		, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER_LEFT	, {{ 48, 0}, {48, 40}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon-wifi-01.024.png"		, "./icons/icon-wifi-01.024.png"		, {}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_RFID		, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER_LEFT	, {{ 96, 0}, {48, 40}}, {}, {}, ""				, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_rfid.024.png"			, "./icons/icon_rfid.024.png"			, {}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_SERIAL		, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER_LEFT	, {{144, 0}, {48, 40}}, {}, {}, "Serial"		, ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "", "", {true,}}
	,	{::llc::GUI_COLOR_MODE_Flat	, ::dry::SCREEN_CONTROL_HUD_CALENDAR	, ::dry::SCREEN_CONTROL_HUD_DIALOG	, false, true, false, false, ::llc::ALIGN_CENTER		, {{  0, 0}, {32, 40}}, {}, {}, "Jan 01 | 23:59", ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "", "", {true,}}
	};

sttc cnst ::dry::SControlParams			control_list_menu			[]	=
	{	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_DIALOG			, -1								,  true, true				, false, false, ::llc::ALIGN_CENTER_BOTTOM	, {{}, {  0, 24}}, {0, 1, 0, 1}, {}}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_HOME			, ::dry::SCREEN_CONTROL_MENU_DIALOG	, false, BACKGROUND_3D_ONLY , false, false, ::llc::ALIGN_CENTER_LEFT	, {{0, 0}			, {128, 40}}, {2, 2, 2, 2}, {6, 6, 10, 6}, "Simplified View", ::llc::ALIGN_CENTER}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_HOME			, ::dry::SCREEN_CONTROL_MENU_DIALOG	, false, BACKGROUND_3D_ONLY , false, false, ::llc::ALIGN_CENTER_LEFT	, {{0, 0}			, { 88, 40}}, {2, 2, 2, 2}, {6, 6, 10, 6}, "Home"			, ::llc::ALIGN_CENTER_RIGHT, ::llc::ALIGN_LEFT, "../smart-data/icons/icon_menu-home.024.png"	}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_LOAD_FILAMENT	, ::dry::SCREEN_CONTROL_MENU_DIALOG	, false, BACKGROUND_3D_ONLY , false, false, ::llc::ALIGN_CENTER_LEFT	, {{88, 0}			, {168, 40}}, {2, 2, 2, 2}, {6, 6, 10, 6}, "Load filament"	, ::llc::ALIGN_CENTER_RIGHT, ::llc::ALIGN_LEFT, "../smart-data/icons/icon_menu-filament.024.png"}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_INFO			, ::dry::SCREEN_CONTROL_MENU_DIALOG	, false, BACKGROUND_3D_ONLY , false, false, ::llc::ALIGN_CENTER_LEFT	, {{88+168, 0}		, { 88, 40}}, {2, 2, 2, 2}, {6, 6, 10, 6}, "Info"			, ::llc::ALIGN_CENTER_RIGHT, ::llc::ALIGN_LEFT, "../smart-data/icons/icon_menu-info.024.png"	}
	//,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MENU_CONFIG			, ::dry::SCREEN_CONTROL_MENU_DIALOG	, false, BACKGROUND_3D_ONLY , false, false, ::llc::ALIGN_CENTER_LEFT	, {{88+168+88, 0}	, {104, 40}}, {2, 2, 2, 2}, {6, 6, 10, 6}, "Config"			, ::llc::ALIGN_CENTER_RIGHT, ::llc::ALIGN_LEFT, "../smart-data/icons/icon_menu-config.024.png"	}
	};

sttc cnst ::dry::SControlParams			control_list_modal			[]	=
	{	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_DIALOG		, -1								, false, false,  true,  true, ::llc::ALIGN_CENTER		, {{}, {}}, {2, 2, 2, 2}, {}, "Close the door correctly to start drying"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_ICON_START	, ::dry::SCREEN_CONTROL_MODAL_DIALOG, true,  true, false, false	, ::llc::ALIGN_CENTER_TOP	, {{  0, 16}, {48, 48}}, {}, {}, "", ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_play.032.png"}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_ICON_STOP		, ::dry::SCREEN_CONTROL_MODAL_DIALOG, true,  true, false, false	, ::llc::ALIGN_CENTER_TOP	, {{  0, 16}, {48, 48}}, {}, {}, "", ::llc::ALIGN_CENTER, ::llc::ALIGN_CENTER, "./icons/icon_stop.032.png"}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_YES			, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{-64, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "Yes"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_NO			, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{ 64, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "No"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_CLOSE			, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{  0, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "OK"		, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_LOAD			, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{-96, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "Load"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_UNLOAD		, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{-96, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "Unload"	, ::llc::ALIGN_CENTER}
	,	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_MODAL_CANCEL		, ::dry::SCREEN_CONTROL_MODAL_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_BOTTOM, {{ 96, 24}, {72, 40}}, {3, 3, 3, 3}, {}, "Cancel"	, ::llc::ALIGN_CENTER}
	};

sttc cnst ::dry::SControlParams			control_list_spool_info		[]	=
	{ 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG			, -1,  true, true, true, true, ::llc::ALIGN_CENTER_TOP}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_TITLE			, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, true, false, true, true, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 0		}, { 64, 30}}, {3, 3, 3, 3}, {}, "Spool Scanned!", ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_BRAND		, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 1 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Brand"		, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_MATERIAL	, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 2 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Material"	, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_COLOR		, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 3 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Color"		, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_SPOOL_SIZE	, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 4 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Spool Size"		, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_DENSITY	, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 5 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Density"	, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_DIAMETER	, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 6 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Diameter"	, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_NOTES		, ::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG, false, false, false, false, ::llc::ALIGN_CENTER_TOP, {{0, 24 * 7 + 6	}, {256, 24}}, {1, 1, 1, 1}, {2,}, "Notes"	, ::llc::ALIGN_CENTER_LEFT}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_BRAND		, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_BRAND		, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "Kodak"				, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_MATERIAL	, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_MATERIAL	, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "ABS"					, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_COLOR		, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_COLOR		, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "Red"					, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_NOTES		, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_NOTES		, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "Filament prototype"	, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_DENSITY	, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_DENSITY	, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "?"					, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_DIAMETER	, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_DIAMETER	, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "1.75mm"				, ::llc::ALIGN_CENTER}
	, 	{DRY_MENU_COLOR_MODE, ::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_SPOOL_SIZE	, ::dry::SCREEN_CONTROL_SPOOL_INFO_LABEL_SPOOL_SIZE	, true, false, true, false, ::llc::ALIGN_CENTER_RIGHT, {{}, {72, 22}}, {1, 1, 1, 1}, {}, "750g"					, ::llc::ALIGN_CENTER}
	};

sttc cnst ::dry::SControlParams			control_list_load_filament	[]	=
	{	{::llc::GUI_COLOR_MODE_Flat, ::dry::SCREEN_CONTROL_LOAD_FILAMENT_DIALOG	, -1,  true, true}
	};

sttc cnst ::dry::SControlParams			control_list_info			[]	=
	{	{::llc::GUI_COLOR_MODE_Flat, ::dry::SCREEN_CONTROL_INFO_DIALOG	, -1,  true, true}
	};

sttc cnst ::dry::SControlParams			control_list_config			[]	=
	{	{::llc::GUI_COLOR_MODE_Flat, ::dry::SCREEN_CONTROL_CONFIG_DIALOG, -1,  true, true}
	};

sttc llc::err_t						setupScreenHUD				(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.HUD , ::control_list_hud);
	return ::dry::handleResizeScreenHUD (app, app.Framework.RootWindow.Size.s1());
}

sttc llc::err_t						setupScreenMenu				(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.Menu, ::control_list_menu);
	cnst ::llc::cid_t								indexControlMenuItem		= app.Screens.Menu.ControlIds[::dry::SCREEN_CONTROL_MENU_HOME];
	if(-1 == indexControlMenuItem)
		return 1;
	app.Framework.GUI->Controls.SetSelected(indexControlMenuItem, true);
	return ::dry::handleResizeScreenMenu(app, app.Framework.RootWindow.Size.s1());
}
sttc llc::err_t						setupScreenSpoolInfo		(::dry::SApplication & app)	{
	::llc::SGUI								& gui						= *app.Framework.GUI;
	::dry::SScreenSpoolInfo					& screen					= app.Screens.SpoolInfo;
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, screen, ::control_list_spool_info);
	::llc::controlSetParent(app.Framework.GUI->Controls, screen.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG], app.Screens.Modal.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG]);
	gui.Controls.SetHidden(screen.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG], true);
	return ::dry::handleResizeScreenSpoolInfo(app, app.Framework.RootWindow.Size.s1());
}

sttc llc::err_t						setupScreenModal			(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.Modal, ::control_list_modal);
	cnst ::dry::SCREEN_CONTROL_MODAL				controlsToHide	[]			=
		{ ::dry::SCREEN_CONTROL_MODAL_DIALOG
		, ::dry::SCREEN_CONTROL_MODAL_ICON_STOP
		, ::dry::SCREEN_CONTROL_MODAL_YES
		, ::dry::SCREEN_CONTROL_MODAL_NO
		};
	for(u2_t  iControl = 0; iControl < ::llc::size(controlsToHide); ++iControl) {
		cnst ::llc::cid_t								indexControl			= app.Screens.Modal.ControlIds[controlsToHide[iControl]];
		if(indexControl == -1)
			continue;
		app.Framework.GUI->Controls.SetHidden(indexControl, true);
	}
	return ::dry::handleResizeScreenModal(app, app.Framework.RootWindow.Size.s1());
}

::llc::err_t								dry::setupScreenLoadFilament		(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.LoadFilament, ::control_list_load_filament);
	cnst ::dry::SCREEN_CONTROL_LOAD_FILAMENT		controlsToHide	[]			=
		{ ::dry::SCREEN_CONTROL_LOAD_FILAMENT_DIALOG
		};
	for(u2_t  iControl = 0; iControl < ::llc::size(controlsToHide); ++iControl) {
		cnst ::llc::cid_t								indexControl			= app.Screens.LoadFilament.ControlIds[controlsToHide[iControl]];
		if(indexControl == -1)
			continue;
		app.Framework.GUI->Controls.SetHidden(indexControl, true);
	}
	return ::dry::handleResizeScreenHome(app, app.Framework.RootWindow.Size.s1());
}

::llc::err_t								dry::setupScreenInfo		(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.Info, ::control_list_info);
	cnst ::dry::SCREEN_CONTROL_INFO				controlsToHide	[]			=
		{ ::dry::SCREEN_CONTROL_INFO_DIALOG
		};
	for(u2_t  iControl = 0; iControl < ::llc::size(controlsToHide); ++iControl) {
		cnst ::llc::cid_t								indexControl			= app.Screens.Info.ControlIds[controlsToHide[iControl]];
		if(indexControl == -1)
			continue;
		app.Framework.GUI->Controls.SetHidden(indexControl, true);
	}
	return ::dry::handleResizeScreenHome(app, app.Framework.RootWindow.Size.s1());
}

::llc::err_t								dry::setupScreenConfig		(::dry::SApplication & app)	{
	::dry::setupScreenFromControlParams(*app.Framework.GUI, app.Screens.RootControlIndex, app.Screens.Config, ::control_list_config);
	cnst ::dry::SCREEN_CONTROL_CONFIG				controlsToHide	[]			=
		{ ::dry::SCREEN_CONTROL_CONFIG_DIALOG
		};
	for(u2_t  iControl = 0; iControl < ::llc::size(controlsToHide); ++iControl) {
		cnst ::llc::cid_t								indexControl			= app.Screens.Config.ControlIds[controlsToHide[iControl]];
		if(indexControl == -1)
			continue;
		app.Framework.GUI->Controls.SetHidden(indexControl, true);
	}
	return ::dry::handleResizeScreenHome(app, app.Framework.RootWindow.Size.s1());
}

sttc llc::err_t						setupScreens				(::dry::SApplication & app)	{
	::llc::SGUI										& gui						= *app.Framework.GUI;
	app.Screens.RootControlIndex				= ::llc::controlCreate(gui);
	info_printf("Created root control with index %i.", app.Screens.RootControlIndex);
	::llc::SControlPlacement						& rootControl				= gui.Controls.Placement[app.Screens.RootControlIndex];
	::llc::SControlDraw								& controlDraw				= gui.Controls.Draw		[app.Screens.RootControlIndex];
	rootControl.Area.Size						= app.Framework.RootWindow.Size.s1();
	controlDraw.NoBorder						= true;
	//controlMode.NoBackgroundRect				= true;
	rootControl.Border							= {};
	rootControl.Margin							= {};
	if_fail_e(::llc::failed(::setupScreenHUD				(app)));
	if_fail_e(::llc::failed(::setupScreenMenu				(app)));
	if_fail_e(::llc::failed(::dry::setupScreenHome			(app)));
	if_fail_e(::llc::failed(::dry::setupScreenTactical		(app)));
	if_fail_e(::llc::failed(::dry::setupScreenLoadFilament	(app)));
	if_fail_e(::llc::failed(::dry::setupScreenInfo			(app)));
	if_fail_e(::llc::failed(::dry::setupScreenConfig			(app)));
	if_fail_e(::llc::failed(::setupScreenModal				(app)));
	if_fail_e(::llc::failed(::setupScreenSpoolInfo			(app)));
	return 0;
}


sttc llc::err_t						setupGauge					(::dry::SGaugeFeeder	& feeder, cnst ::llc::n2s1_t feederControlSize)	{
	cnst ::llc::circlef2_t							gaugeMetrics				= {feederControlSize.x / 2.0f - 4, feederControlSize.f2() / 2.0f};
//#define GAUGE_LOW_RES
#if defined(GAUGE_LOW_RES)
	u2_c 									resolution					= 12;
#else
	u2_c 									resolution					= 64;
#endif
	::dry::gaugeBuildRadial(feeder, gaugeMetrics, resolution, 8);
	feeder.Image.resize(feederControlSize.u2());
	::dry::gaugeImageUpdate(feeder);
	return 0;
}

sttc llc::err_t						setupGaugeControl			(::dry::SApplication & app, ::dry::SGaugeFeeder & feeder, s2_t feederControlId)	{
	::llc::SGUI										& gui						= *app.Framework.GUI;
	cnst s2_t									indexControlFeeder			= app.Screens.Home.ControlIds[feederControlId];
	::llc::SControlPlacement						& control					= gui.Controls.Placement[indexControlFeeder];
	cnst ::llc::n2s1_t								feederControlSize			= control.Area.Size;
	::setupGauge(feeder, feederControlSize);
	gui.Controls.Views[indexControlFeeder]		= feeder.Image;
	return 0;
}

sttc llc::err_t						setupGauges					(::dry::SApplication & app)	{
	for(u2_t  iFeeder = 0; iFeeder < ::llc::size(app.Screens.Home.GaugeFeederSmall); ++iFeeder)
		::setupGaugeControl(app, app.Screens.Home.GaugeFeederSmall[iFeeder], ::dry::SCREEN_CONTROL_HOME_FEEDER_0_SMALL + iFeeder);

	::setupGaugeControl(app, app.Screens.Home.GaugeDryerSmall.Gauges[::dry::GAUGE_TEMPERATURE], ::dry::SCREEN_CONTROL_HOME_DRYER_SMALL);
	return 0;
}

::llc::err_t								dry::setupGUI				(::dry::SApplication & app)	{
	auto											& framework					= app.Framework;
	::llc::SGUI										& gui						= *framework.GUI;
	gui.ColorModeDefault						= ::llc::GUI_COLOR_MODE_Flat;

	gui.ThemeDefault							= 7 * 16 + 11;
	//gui.ThemeDefault							= 18 * 16 + 10;
	if_fail_fef(::setupScreens(app), "%s", "Failed to initialize screens.");
	if_fail_fef(::dry::setupPalettes(*gui.Colors), "%s", "Failed to set up palettes.");
	if_fail_fef(::setupGauges(app), "%s", "Failed to initialize screens.");

	::llc::pobj<::llc::rt<::llc::bgra, u2_t >>
												& guiRenderTarget			= framework.RootWindow.BackBuffer;
	cnst auto								& guiRenderTargetMetrics	= guiRenderTarget->Color.View.metrics();
	{ if_fail_fef(::llc::guiUpdateMetrics(gui, guiRenderTargetMetrics.u1(), true), "Failed to update GUI metrics to {w: %i, h: %i}.", guiRenderTargetMetrics.x, guiRenderTargetMetrics.y); }
	info_printf("Render target size: [%u x %u]", guiRenderTargetMetrics.x, guiRenderTargetMetrics.y);
	return 0;
}
