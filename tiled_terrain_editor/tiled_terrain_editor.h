#include "llc_client_app.h"
#include "llc_engine.h"
#include "llc_framework.h"
#include "llc_gui_composite.h"
#include "llc_gui_inputbox.h"
#include "llc_ro_gnd.h"
#include "llc_server_app.h"

#include <mutex>

#ifndef LLC_TILED_TERRAIN_EDITOR_H_23627
#define LLC_TILED_TERRAIN_EDITOR_H_23627

namespace gme {
	stxp ::llc::u0_t GND_EDITOR_VIEWPORT_COUNT = 4;

	enum GND_EDITOR_VIEWPORT : ::llc::u0_t
		{ GND_EDITOR_VIEWPORT_TERRAIN
		, GND_EDITOR_VIEWPORT_MINIMAP
		, GND_EDITOR_VIEWPORT_CONSOLE
		, GND_EDITOR_VIEWPORT_NETWORK
		};

	struct SApplication {
		::llc::SFramework		Framework;
		::llc::pobj<::llc::SEngine>	Engine			= {};
		::llc::SROGND			GND				= {};
		::llc::SModelGND		GNDModel			= {};
		::llc::string			GNDPath			= {};
		::llc::aobj<::llc::img8bgra>	Textures			= {};
		::llc::SWindow::TOffscreen	TerrainTarget		= {};
		::llc::img8bgra		MinimapSource		= {};
		::llc::img8bgra		Minimap			= {};
		::llc::SCameraPoints		Camera			= {{15, 24, -12}, {15, 0, 15}};
		::llc::minmaxf2_t		NearFar			= {.01f, 1000.f};
		::llc::n3f2_t			LightPosition		= {-10, 30, -10};

		::llc::cid_t			Desktop			= ::llc::CID_INVALID;
		::llc::cid_t			Help				= ::llc::CID_INVALID;
		::llc::cid_t			SelectionStatus		= ::llc::CID_INVALID;
		::llc::astatic<::llc::SViewport, GND_EDITOR_VIEWPORT_COUNT>
						Viewports			= {};
		::llc::astatic<::llc::astcid<::llc::GUI_VIEWPORT_ACTION_COUNT>, GND_EDITOR_VIEWPORT_COUNT>
						ViewportActions		= {};
		::llc::acid			EditorControls		= {};
		::llc::acid			ConsoleControls		= {};
		::llc::aobj<::llc::string>	ConsoleLines		= {};
		::llc::string			SelectionText		= {};
		::llc::SInputBox		PathInput			= {};
		::llc::u2_t			SelectedTile		= 0;
		::llc::u0_t			SelectedCorner		= 0;

		::llc::SClient			Client			= {};
		::llc::SServer			Server			= {};
		bool				NetworkInitialized	= false;
		::std::mutex			Lock				= {};

		SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues) {
			if_null_e(Engine.create());
			if_fail_e(::llc::rasterFontDefaults(Engine->Scene->Graphics->Fonts));
		}
	};
}

#endif // LLC_TILED_TERRAIN_EDITOR_H_23627
