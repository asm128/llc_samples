#include "dryer_app.h"
#include "llc_label.h"

usns llc;

llc::err_t dry::handleResizeScreenModal	(::dry::SApplication & app, ::llc::n2s1_t newSize)	{
	(void)newSize;
	::llc::SGUI								& gui							= *app.Framework.GUI;
	cnst ::llc::cid_t						indexDialog						= app.Screens.Modal.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG];
	gui.Controls.Placement[indexDialog].Area.Size	= (::dry::MODAL_SCAN_SPOOL == app.Screens.ModalSelected)
		? ::llc::n2s1_t{448, 288} // {s1_t(newSize.x / 5.0f * 3), s1_t(newSize.y / 2.0f * 1)};
		: ::llc::n2s1_t{384, 200} // {s1_t(newSize.x / 5.0f * 3), s1_t(newSize.y / 2.0f * 1)};
		;

	gui.Controls.SetUpdated(indexDialog, false);
	return 0;
}

sttc llc::err_t				modalDisplayScanSpool			(::dry::SApplication & app, ::llc::view<cnst ::dry::SSpoolData> scanned) {
	::llc::SGUI								& gui							= *app.Framework.GUI;
	cnst ::dry::SScreenModal				& screen						= app.Screens.Modal;
	gui.Controls.SetUpdated(screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG], false);
	gui.Controls.SetHidden (screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG], false);
	gui.Controls.SetUpdated(app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG], false);
	gui.Controls.SetHidden (app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_DIALOG], false);
	b8_c								isLoaded						= app.Catalog.Exists(scanned[0].UniqueId);
	gui.Controls.SetUpdated(screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_LOAD  ], isLoaded);
	gui.Controls.SetHidden (screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_LOAD  ], isLoaded);
	gui.Controls.SetUpdated(screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_CANCEL], false);
	gui.Controls.SetHidden (screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_CANCEL], false);
	gui.Controls.SetUpdated(screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_UNLOAD], false == isLoaded);
	gui.Controls.SetHidden (screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_UNLOAD], false == isLoaded);
	if(0 == scanned.size())
		return 0;
	cnst ::dry::SSpoolData					& lastScanned					= scanned[scanned.size() - 1];
	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_BRAND	], lastScanned.Brand		);
	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_MATERIAL	], lastScanned.Material	);
	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_COLOR	], lastScanned.Color		);
	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_NOTES	], lastScanned.Notes		);
	sc_t									density[64]						= {};
	snprintf(density, ::llc::size(density), "%.2fg/cm\xfd"	, lastScanned.Density	);	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_DENSITY		], ::llc::label(density));
	snprintf(density, ::llc::size(density), "%.2fmm"		, lastScanned.Diameter	);	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_DIAMETER		], ::llc::label(density));
	snprintf(density, ::llc::size(density), "%ig"			, lastScanned.SpoolSize	);	::llc::controlTextSet(gui.Controls, app.Screens.SpoolInfo.ControlIds[::dry::SCREEN_CONTROL_SPOOL_INFO_VALUE_SPOOL_SIZE	], ::llc::label(density));
	return 0;
}

sttc llc::err_t				modalDisplayDryingStop			(::dry::SApplication & app) {
	::llc::SGUI								& gui							= *app.Framework.GUI;
	cnst ::dry::SScreenModal				& screen						= app.Screens.Modal;
	::llc::controlTextSet(gui.Controls, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG], "Stop Drying?");
	cnst ::llc::cid_t controls[] =
		{ screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_YES]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_NO]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_ICON_STOP]
		};
	for(cnst ::llc::cid_t idControl : controls) {
		gui.Controls.SetHidden(idControl, false);
		gui.Controls.SetUpdated(idControl, false);
	}
	return 0;
}
sttc llc::err_t				modalDisplayDryingCompleted		(::dry::SApplication & app) {
	::llc::SGUI								& gui							= *app.Framework.GUI;
	cnst ::dry::SScreenModal				& screen						= app.Screens.Modal;
	::llc::controlTextSet(gui.Controls, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG], "Drying completed successfully!");
	cnst ::llc::cid_t controls[] =
		{ screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_CLOSE]
		};
	for(cnst ::llc::cid_t idControl : controls) {
		gui.Controls.SetHidden(idControl, false);
		gui.Controls.SetUpdated(idControl, false);
	}
	return 0;
}
sttc llc::err_t				modalDisplayCloseDoor			(::dry::SApplication & app) {
	::llc::SGUI								& gui							= *app.Framework.GUI;
	cnst ::dry::SScreenModal				& screen						= app.Screens.Modal;
	::llc::controlTextSet(gui.Controls, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG], "Close the door correctly to start drying");
	cnst ::llc::cid_t controls[] =
		{ screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_CLOSE]
		, screen.ControlIds[::dry::SCREEN_CONTROL_MODAL_ICON_START]
		};
	for(cnst ::llc::cid_t idControl : controls) {
		gui.Controls.SetHidden(idControl, false);
		gui.Controls.SetUpdated(idControl, false);
	}
	return 0;
}
llc::err_t dry::modalDisplay				(::dry::SApplication & app, ::dry::MODAL modal) {
	::dry::modalClose(app);
	::llc::SGUI								& gui							= *app.Framework.GUI;
	::llc::vcid							children						= gui.Controls.Children[app.Screens.Modal.ControlIds[::dry::SCREEN_CONTROL_MODAL_DIALOG]];
	for(u2_t  iChild = 0; iChild < children.size(); ++iChild) {
		gui.Controls.SetHidden(children[iChild], true);
	}
	switch(modal) {
	case ::dry::MODAL_CLOSE_DOOR		: ::modalDisplayCloseDoor		(app); app.Screens.ModalEnabled = true; app.Screens.ModalSelected = modal; ::dry::handleResizeScreenModal(app, gui.Controls.LastSize.s1()); break;
	case ::dry::MODAL_DRYING_COMPLETE	: ::modalDisplayDryingCompleted	(app); app.Screens.ModalEnabled = true; app.Screens.ModalSelected = modal; ::dry::handleResizeScreenModal(app, gui.Controls.LastSize.s1()); break;
	case ::dry::MODAL_DRYING_STOP		: ::modalDisplayDryingStop		(app); app.Screens.ModalEnabled = true; app.Screens.ModalSelected = modal; ::dry::handleResizeScreenModal(app, gui.Controls.LastSize.s1()); break;
	case ::dry::MODAL_SCAN_SPOOL		:
		::modalDisplayScanSpool(app, app.Scanned);
		app.Screens.ModalEnabled			= true;
		app.Screens.ModalSelected			= modal;
		::dry::handleResizeScreenModal(app, gui.Controls.LastSize.s1());
		::dry::handleResizeScreenSpoolInfo(app, gui.Controls.LastSize.s1());
		break;
	}
	::llc::guiUpdateMetrics(gui, gui.Controls.LastSize, false);
	return 0;
}
