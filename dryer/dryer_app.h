#include "dryer.h"
#include "dryer_gauge.h"
#include "dryer_screen_home.h"
#include "dryer_screen_tactical.h"
#include "filament_catalog.h"
#include "llc_framework.h"

#ifndef DRYER_APP_H_092743982
#define DRYER_APP_H_092743982

namespace dry
{
	GDEFINE_ENUM_TYPE(SCREEN, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN, ROOT									, 0);
	GDEFINE_ENUM_VALUE(SCREEN, HUD									, 1);
	GDEFINE_ENUM_VALUE(SCREEN, MENU									, 2);
	GDEFINE_ENUM_VALUE(SCREEN, MODAL								, 3);
	//GDEFINE_ENUM_VALUE(SCREEN, , 4);
	GDEFINE_ENUM_VALUE(SCREEN, HOME									, 5);
	GDEFINE_ENUM_VALUE(SCREEN, LOAD_FILAMENT						, 6);
	GDEFINE_ENUM_VALUE(SCREEN, INFO									, 7);
	GDEFINE_ENUM_VALUE(SCREEN, CONFIG								, 8);
	GDEFINE_ENUM_VALUE(SCREEN, TACTICAL							, 9);
	GDEFINE_ENUM_VALUE(SCREEN, COUNT								, 10);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_MENU, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, DIALOG					, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, HOME					, 1);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, LOAD_FILAMENT			, 2);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, INFO					, 3);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, CONFIG					, 4);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MENU, COUNT					, 5);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_HUD, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, DIALOG					, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, CALENDAR					, 1);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, DOOR						, 2);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, ETHERNET					, 3);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, WIFI						, 4);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, RFID						, 5);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, SERIAL					, 6);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_HUD, COUNT					, 7);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_MODAL, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, DIALOG					, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, CLOSE					, 1);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, YES					, 2);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, NO						, 3);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, LOAD					, 4);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, UNLOAD					, 5);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, CANCEL					, 6);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, ICON_START				, 7);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, ICON_STOP				, 8);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_MODAL, COUNT					, 9);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_LOAD_FILAMENT, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_LOAD_FILAMENT, DIALOG			, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_LOAD_FILAMENT, COUNT			, 1);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_SPOOL_INFO, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, DIALOG			,  0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, TITLE				,  1);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_BRAND		,  2);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_MATERIAL	,  3);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_COLOR		,  4);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_NOTES		,  5);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_DENSITY		,  6);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_DIAMETER	,  7);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, LABEL_SPOOL_SIZE	,  8);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_BRAND		,  9);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_MATERIAL	, 10);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_COLOR		, 11);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_NOTES		, 12);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_DENSITY		, 13);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_DIAMETER	, 14);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, VALUE_SPOOL_SIZE	, 15);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_SPOOL_INFO, COUNT				, 16);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_INFO, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_INFO, DIALOG					, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_INFO, COUNT					, 1);

	GDEFINE_ENUM_TYPE(SCREEN_CONTROL_CONFIG, u0_t );
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_CONFIG, DIALOG				, 0);
	GDEFINE_ENUM_VALUE(SCREEN_CONTROL_CONFIG, COUNT					, 1);

	struct SScreenMenu				: public ::dry::SScreen<::dry::SCREEN_CONTROL_MENU_COUNT			> {};
	struct SScreenHUD				: public ::dry::SScreen<::dry::SCREEN_CONTROL_HUD_COUNT				> {};
	struct SScreenModal				: public ::dry::SScreen<::dry::SCREEN_CONTROL_MODAL_COUNT			> {};
	struct SScreenSpoolInfo			: public ::dry::SScreen<::dry::SCREEN_CONTROL_SPOOL_INFO_COUNT		> {};
	struct SScreenLoadFilament		: public ::dry::SScreen<::dry::SCREEN_CONTROL_LOAD_FILAMENT_COUNT	> {};
	struct SScreenInfo				: public ::dry::SScreen<::dry::SCREEN_CONTROL_INFO_COUNT			> {};
	struct SScreenConfig			: public ::dry::SScreen<::dry::SCREEN_CONTROL_CONFIG_COUNT			> {};

	GDEFINE_ENUM_TYPE(MODAL, u0_t );
	GDEFINE_ENUM_VALUE(MODAL, CLOSE_DOOR		, 0);
	GDEFINE_ENUM_VALUE(MODAL, SCAN_SPOOL		, 1);
	GDEFINE_ENUM_VALUE(MODAL, DRYING_COMPLETE	, 2);
	GDEFINE_ENUM_VALUE(MODAL, DRYING_STOP		, 3);

	struct SScreens {
		::dry::SScreenMenu					Menu;
		::dry::SScreenHUD					HUD;
		::dry::SScreenModal					Modal;
		::dry::SScreenHome					Home;
		::dry::SScreenTactical				Tactical;
		::dry::SScreenSpoolInfo				SpoolInfo;

		::dry::SScreenInfo					Info;
		::dry::SScreenLoadFilament			LoadFilament;
		::dry::SScreenConfig				Config;

		b8_t								ModalEnabled			= false;
		::dry::MODAL						ModalSelected			= ::dry::MODAL_CLOSE_DOOR;
		SCREEN								ScreenSelected			=
#if defined(LLC_DRYER_TACTICAL)
			::dry::SCREEN_TACTICAL;
#else
			::dry::SCREEN_HOME;
#endif
		::llc::cid_t						RootControlIndex		= -1;
	};
#pragma pack(push, 1)
	struct SCommState {
		b8_t								Ethernet				: 1;
		b8_t								WiFi					: 1;
		b8_t								RFID					: 1;
	};
#pragma pack(pop)

	struct SApplication {
		::llc::SFramework					Framework;
		::dry::SDryer						Dryer					= {};
		::dry::SSpoolCatalog				Catalog					= {};
		::llc::array_static<::llc::sc_t, 64>	TimeString				= {};

		::dry::SScreens						Screens					= {};
		::dry::SCommState					Comms					= {};
		::llc::array_obj<::dry::SSpoolData>	Scanned					= {};

		sttc constexpr	u2_t 		MAX_HUMIDITY			= 100;

											SApplication			(::llc::SRuntimeValues& runtimeValues)	: Framework(runtimeValues) {}
	};

	// ----
	::llc::err_t						setupGUI					(::dry::SApplication & app);
	::llc::err_t						setupScreenHome				(::dry::SApplication & app);
	::llc::err_t						setupScreenTactical			(::dry::SApplication & app);
	// TODO:
	::llc::err_t						setupScreenLoadFilament		(::dry::SApplication & app);
	::llc::err_t						setupScreenInfo				(::dry::SApplication & app);
	::llc::err_t						setupScreenConfig			(::dry::SApplication & app);

	::llc::err_t						updateApp					(::dry::SApplication & app);

	// ----
	::llc::err_t						updateScreenHUD				(::dry::SApplication & app);
	::llc::err_t						updateScreenHome			(::dry::SApplication & app);
	::llc::err_t						updateScreenTactical			(::dry::SApplication & app);
	// TODO:
	sttc inln ::llc::err_t		updateScreenInfo			(::dry::SApplication & /*app*/) { return 0; }
	sttc inln ::llc::err_t		updateScreenLoadFilament	(::dry::SApplication & /*app*/) { return 0; }
	sttc inln ::llc::err_t		updateScreenConfig			(::dry::SApplication & /*app*/) { return 0; }

	// ----
	::llc::err_t						handleControlHome			(::dry::SApplication & app, s2_t idControl);
	::llc::err_t						handleControlTactical		(::dry::SApplication & app, s2_t idControl);
	// TODO: Nothing to do here yet
	sttc inln ::llc::err_t		handleControlInfo			(::dry::SApplication & /*app*/, s2_t /*idControl*/) { return 0; }
	sttc inln ::llc::err_t		handleControlLoadFilament	(::dry::SApplication & /*app*/, s2_t /*idControl*/) { return 0; }
	sttc inln ::llc::err_t		handleControlConfig			(::dry::SApplication & /*app*/, s2_t /*idControl*/) { return 0; }

	// ---- Resize handlers
	::llc::err_t						handleResizeScreenHUD		(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResizeScreenMenu		(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResizeScreenModal		(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResizeScreenHome		(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResizeScreenTactical	(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResizeScreenSpoolInfo	(::dry::SApplication & app, ::llc::n2s1_t newSIze);
	::llc::err_t						handleResize				(::dry::SApplication & app);

	// ---- Modals
	::llc::err_t						modalClose					(::dry::SApplication & app);
	::llc::err_t						modalDisplay				(::dry::SApplication & app, MODAL modal);

	::llc::err_t						updateProgramDisplay		(::dry::SApplication & app);
	::llc::err_t						updateCatalogDisplay		(::dry::SApplication & app);

#define USE_3D_CONTROLS

#if defined USE_3D_CONTROLS
#	define DRY_MENU_COLOR_MODE	::llc::GUI_COLOR_MODE_3D
#	define BACKGROUND_3D_ONLY	false
#else
#	define DRY_MENU_COLOR_MODE ::llc::GUI_COLOR_MODE_FLAT
#	define BACKGROUND_3D_ONLY	true
#endif
}

//#define SINGLE_GAUGE

#endif // DRYER_APP_H_092743982
