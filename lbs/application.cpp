#include "application.h"

#include "llc_app_impl.h"

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LBS")

::llc::err_t setup(SApplication &) {
	rtn0;
}

::llc::err_t cleanup(SApplication &) {
	rtn0;
}

::llc::err_t update(SApplication &, bool systemRequestedExit) {
	rtrn systemRequestedExit ? ::llc::APPLICATION_STATE_EXIT : 0;
}

::llc::err_t draw(SApplication &) {
	rtn0;
}
