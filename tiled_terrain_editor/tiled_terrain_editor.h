#include "llc_client_app.h"
#include "llc_engine.h"
#if defined(LLC_WINDOWS)
#include "llc_engine_d3d_app.h"
#endif
#include "llc_enum.h"
#include "llc_framework.h"
#include "llc_gui_viewport.h"
#include "llc_gnd_geometry.h"
#include "llc_path.h"
#include "llc_server_app.h"

#include <mutex>

#ifndef LLC_TILED_TERRAIN_EDITOR_H_23627
#define LLC_TILED_TERRAIN_EDITOR_H_23627

namespace gme {
	GDEFINE_ENUM_TYPE(GUI_VIEWPORT, ::llc::u0_t);
	GDEFINE_ENUM_VALUE(GUI_VIEWPORT, Scene, 0);
	GDEFINE_ENUM_VALUE(GUI_VIEWPORT, GND, 1);
	GDEFINE_ENUM_VALUE(GUI_VIEWPORT, Folder, 2);
	GDEFINE_ENUM_VALUE(GUI_VIEWPORT, Network, 3);
	GDEFINE_ENUM_VALUE(GUI_VIEWPORT, Count, 4);

	struct SEntityManager : ::llc::SEngine {};

	struct SScene {
		::llc::pobj<::gme::SEntityManager>	EntityManager	= {};
		::llc::SROGND				GND			= {};
		::llc::SModelGeometryGND		GNDModel		= {};
		::llc::aobj<::llc::img8bgra>	Textures		= {};
		::llc::SCameraPoints			Camera			= {{15, 24, -12}, {15, 0, 15}};
		::llc::minmaxf2_t			NearFar			= {.01f, 1000.f};
		::llc::n3f2_t				LightPosition	= {-10, 30, -10};

		SScene() {
			if_null_e(EntityManager.create());
			if_fail_e(::llc::rasterFontDefaults(EntityManager->Scene->Graphics->Fonts));
		}
	};

	struct SSceneEditorGUI {
		::llc::cid_t			Parent			= ::llc::CID_INVALID;
		::llc::cid_t			SelectionStatus	= ::llc::CID_INVALID;
		::llc::cid_t			FolderStatus		= ::llc::CID_INVALID;
		::llc::astatic<::llc::cid_t, GUI_VIEWPORT_Count>
						Viewports		= {};
		::llc::acid			EditorControls	= {};
		::llc::string			FolderPath		= {};
		::llc::SPathTree		FolderEntries	= {};
		::llc::acid			FolderControls	= {};
		::llc::u2_t			FolderVisibleRows = 20;
		::llc::u2_t			FolderOffset		= 0;
		::llc::string			FolderStatusText	= {};
		::llc::string			SceneTitle		= {};
		::llc::string			SelectionText	= {};
	};

	struct SSceneEditor {
		::gme::SScene			Scene			= {};
		::gme::SSceneEditorGUI	GUI				= {};
		::llc::string			ScenePath		= {};
		::llc::img8bgra		MinimapSource	= {};
		::llc::img8bgra		Minimap			= {};
		::llc::u2_t			SelectedTile	= 0;
		::llc::u0_t			SelectedCorner	= 0;
#if defined(LLC_WINDOWS)
		::llc::pobj<::llc::SD3DApplication>	D3D				= {};
		bool						COMInitialized	= false;
#endif
	};

	struct SApplication {
		::llc::SFramework		Framework;
		::gme::SSceneEditor		SceneEditor		= {};

		::llc::cid_t			GUIRoot			= ::llc::CID_INVALID;
		::llc::SClient			Client			= {};
		::llc::SServer			Server			= {};
		bool				NetworkInitialized	= false;
		::std::mutex			Lock				= {};

		SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues) {}
	};

	::llc::err_t sceneEditorGUISetup(::gme::SApplication & app, ::llc::cid_t parent);
}

#endif // LLC_TILED_TERRAIN_EDITOR_H_23627
