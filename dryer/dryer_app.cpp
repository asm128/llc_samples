#include "dryer_app.h"
#include "llc_app_impl.h"

#if defined(LLC_DRYER_TACTICAL)
LLC_DEFINE_APPLICATION_ENTRY_POINT(::dry::SApplication, "LLC Tactical GUI v0.1");
#else
LLC_DEFINE_APPLICATION_ENTRY_POINT(::dry::SApplication, "Dryer v0.1");
#endif

usns llc;

::llc::err_t					cleanup						(::dry::SApplication & app) {
	::llc::mainWindowDestroy(app.Framework.RootWindow);
	info_printf("%s", "bye");
	return 0;
}

::llc::err_t					setup						(::dry::SApplication & app) {
	auto								& framework					= app.Framework;
	framework.RootWindow.Size		= {640, 480};//{720, 576};
	{ if_fail_fef(::llc::mainWindowCreate(framework.RootWindow, framework.RuntimeValues.PlatformDetail, framework.RootWindow.Input), "%s", "Failed to initialize framework."); }
	framework.RootWindow.BackBuffer->resize(framework.RootWindow.Size.u2(), 0xFFFFFFFFU, 0xFFFFFFFFU);
	if_fail_ef(::llc::failed(::dry::catalogLoad(app.Catalog, "./filaments.json")), "%s", "Failed to load filament catalog.");
	if_fail_e(::llc::failed(::dry::dryerSetup(app.Dryer)));
	if_fail_e(::llc::failed(::dry::setupGUI(app)));
	return 0;
}

::llc::err_t					update						(::dry::SApplication & app, b8_t requestedExit) {
	if_true_vif(::llc::APPLICATION_STATE_EXIT, requestedExit, "%s", "Exit requested by system.");
	if_true_vif(::llc::APPLICATION_STATE_EXIT, ::llc::APPLICATION_STATE_EXIT == ::llc::updateFramework(app.Framework), "%s", "Exit requested by framework update.");
	b8_c							running						= ::dry::updateApp(app) ? false : true;
	::llc::sleep(10);
	return running ? 0 : 1;
}

::llc::err_t					draw						(::dry::SApplication & app) {
	auto								& framework					= app.Framework;
	if(framework.RootWindow.Repaint) {
		verbose_printf("%s", "Repainting...");
		::llc::SGUI							& gui						= *framework.GUI;
		::llc::pobj<::llc::rt<::llc::bgra, u2_t >>
											& guiRenderTarget			= framework.RootWindow.BackBuffer;
		{ if_fail_fef(guiRenderTarget->resize(framework.RootWindow.Size.u2(), ::llc::bgra{0x10, 0x04, 0x08, 0xFF}, 0xFFFFFFFFU), "Failed to resize render target to display size: [%u x %u]", framework.RootWindow.Size.x, framework.RootWindow.Size.y); }
		::llc::guiDraw(gui, guiRenderTarget->Color.View);
	}
	return 0;
}
