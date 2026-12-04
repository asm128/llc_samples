#include "llc_framework.h"
#include "llc_gui.h"
#include "llc_engine.h"
#include "llc_gui_viewport.h"
#include "llc_path.h"

#include <mutex>

#ifndef APPLICATION_H_23627
#define APPLICATION_H_23627


namespace gme // I'm gonna use a different namespace in order to test a few things about the macros.
{

	struct SApplication {
		::llc::SViewport Folder;
		::llc::SPathTree FolderEntries;
		::llc::string FolderPath, ModelPath;
		::llc::acid FolderRows, FolderOpen;
		::llc::u2_t FolderOffset = 0;
		::llc::cid_t Open = -1, Status = -1, Previous = -1, Next = -1;
		::llc::SFramework				Framework;

		::llc::pobj<::llc::rtbgra8d32>	Offscreen					= {};
		::llc::aobj<::llc::img8bgra>	PNGImages					= {};
		::llc::pobj<::llc::SEngine> Engine = {};
        ::llc::n3f2_t CameraPosition = {200, 75, 200};

		::llc::cid_t					IdModel						= -1;

		::llc::cid_t					IdExit						= -1;

		::std::mutex					LockGUI;
		::std::mutex					LockRender;

										SApplication				(::llc::SRuntimeValues& runtimeValues)	: Framework(runtimeValues, {})		{}
	};
} // namespace

#endif // APPLICATION_H_23627
