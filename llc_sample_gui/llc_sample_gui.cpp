#include "llc_app_impl.h"
#include "llc_framework.h"

#define LLC_SAMPLE_GUI_TITLE "LLC GUI Lab"

stct SApplication {
	::llc::SFramework Framework;

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 540};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	rtrn ::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input);
}

::llc::err_t cleanup(SApplication & app) {
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	rtrn ::llc::updateFramework(app.Framework);
}

::llc::err_t draw(SApplication &) {
	rtrn 0;
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_SAMPLE_GUI_TITLE)
