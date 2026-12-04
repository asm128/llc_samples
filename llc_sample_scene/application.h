#include "llc_framework.h"
#include "llc_gui.h"
#include "llc_component_scene.h"

#include <mutex>

#ifndef APPLICATION_H_23627
#define APPLICATION_H_23627


namespace gme // I'm gonna use a different namespace in order to test a few things about the macros.
{

	struct SApplication {
		::llc::SFramework				Framework;

		::llc::pobj<::llc::rtbgra8d32>	Offscreen					= {};
		::llc::aobj<::llc::img8bgra>	PNGImages					= {};
		::llc::SComponentScene			Scene						= {};

		::llc::cid_t					IdModel						= -1;

		::llc::cid_t					IdExit						= -1;

		::std::mutex					LockGUI;
		::std::mutex					LockRender;

										SApplication				(::llc::SRuntimeValues& runtimeValues)	: Framework(runtimeValues, {})		{}
	};
} // namespace

#endif // APPLICATION_H_23627