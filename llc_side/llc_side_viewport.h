#include "llc_side.h"

#ifndef LLC_SIDE_VIEWPORT_H_23627
#define LLC_SIDE_VIEWPORT_H_23627

::llc::cid_t sideViewportControl(cnst ::llc::SGUI & gui, ::llc::cid_t idViewport, ::llc::VIEWPORT_CONTROL control);
::llc::err_t sideViewportCreate(SSideApp & app, ::llc::cid_t & idViewport, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area, ::llc::u0_t theme);
::llc::err_t sideViewportAreaSet(SSideApp & app, ::llc::cid_t idViewport, cnst ::llc::rect2s1_t & area);
::llc::err_t sideViewportUpdate(SSideApp & app, ::llc::cid_t idViewport);

#endif // LLC_SIDE_VIEWPORT_H_23627
