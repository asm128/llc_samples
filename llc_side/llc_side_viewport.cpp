#include "llc_side_viewport.h"

::llc::cid_t sideViewportControl(cnst ::llc::SGUI & gui, ::llc::cid_t idViewport, ::llc::VIEWPORT_CONTROL control) {
	rtrn ::llc::viewportControl(gui, idViewport, control);
}

::llc::err_t sideViewportCreate(SSideApp & app, ::llc::cid_t & idViewport, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area, ::llc::u0_t theme) {
	if_true_fe((idViewport = ::llc::controlCreateChild(app.GUI, app.Desktop)) < 0);
	::llc::SControlPlacement & root = app.GUI.Controls.Placement[idViewport];
	root.Area = area;
	root.Border = {2, 2, 2, 2};
	root.Margin = {1, 1, 1, 1};
	sideThemeApply(app.GUI, idViewport, theme);
	for(::llc::u0_t iControl = ::llc::VIEWPORT_CONTROL_RESIZE_LEFT; iControl < ::llc::VIEWPORT_CONTROL_COUNT; ++iControl) {
		const ::llc::cid_t idControl = ::llc::controlCreateChild(app.GUI, idViewport);
		if_true_fe(idControl < 0);
		app.GUI.Controls.Constraints[idControl].AttachSizeToControl.x = idControl;
		sideThemeApply(app.GUI, idControl, theme);
	}
	for(::llc::u0_t iControl = ::llc::VIEWPORT_CONTROL_RESIZE_LEFT; iControl < ::llc::VIEWPORT_CONTROL_TITLE; ++iControl) {
		const ::llc::cid_t idControl = ::sideViewportControl(app.GUI, idViewport, (::llc::VIEWPORT_CONTROL)iControl);
		if_true_fe(idControl < 0);
		app.GUI.Controls.Placement[idControl].Area.Size = {16, 16};
		app.GUI.Controls.Placement[idControl].Area.Offset = {-2, -2};
		app.GUI.Controls.Constraints[idControl].AttachSizeToControl = {-1, -1};
	}
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_LEFT)].Align = ::llc::ALIGN_CENTER_LEFT;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_TOP)].Align = ::llc::ALIGN_CENTER_TOP;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_RIGHT)].Align = ::llc::ALIGN_CENTER_RIGHT;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM)].Align = ::llc::ALIGN_CENTER_BOTTOM;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_TOP_LEFT)].Align = ::llc::ALIGN_TOP_LEFT;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_TOP_RIGHT)].Align = ::llc::ALIGN_TOP_RIGHT;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_LEFT)].Align = ::llc::ALIGN_BOTTOM_LEFT;
	app.GUI.Controls.Placement[::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_RIGHT)].Align = ::llc::ALIGN_BOTTOM_RIGHT;
	const ::llc::cid_t close = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_CLOSE);
	const ::llc::cid_t titleId = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TITLE);
	const ::llc::cid_t client = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	const ::llc::s1_t titleHeight = (::llc::s1_t)(app.GUI.Fonts[app.GUI.SelectedFont]->CharSize.y + 4);
	app.GUI.Controls.Placement[close].Area.Size = {titleHeight, titleHeight};
	app.GUI.Controls.Placement[close].Align = ::llc::ALIGN_TOP_RIGHT;
	app.GUI.Controls.Text[close].Text = "X";
	app.GUI.Controls.Text[close].Align = ::llc::ALIGN_CENTER;
	app.GUI.Controls.Constraints[close].AttachSizeToControl = {-1, -1};
	app.GUI.Controls.Placement[titleId].Area.Size.y = titleHeight;
	app.GUI.Controls.Placement[titleId].Area.Offset.x = titleHeight;
	app.GUI.Controls.Placement[titleId].Align = ::llc::ALIGN_TOP_RIGHT;
	app.GUI.Controls.Placement[titleId].Border = {1, 1, 1, 1};
	app.GUI.Controls.Text[titleId].Text = title;
	app.GUI.Controls.Text[titleId].Align = ::llc::ALIGN_CENTER;
	app.GUI.Controls.Constraints[titleId].DockToControl.Right = close;
	app.GUI.Controls.Placement[client].Area.Size = {
		(::llc::s1_t)::llc::max((::llc::s1_t)1, (::llc::s1_t)(area.Size.x - 8)),
		(::llc::s1_t)::llc::max((::llc::s1_t)1, (::llc::s1_t)(area.Size.y - titleHeight - 8))
	};
	app.GUI.Controls.Placement[client].Border = {1, 1, 1, 1};
	app.GUI.Controls.Placement[client].Margin = {};
	app.GUI.Controls.Constraints[client].DockToControl.Bottom = titleId;
	const ::llc::rectcid locks[] = {
		{idViewport, -1, -1, -1}, {-1, idViewport, -1, -1}, {-1, -1, idViewport, -1}, {-1, -1, -1, idViewport},
		{idViewport, idViewport, -1, -1}, {-1, idViewport, idViewport, -1}, {idViewport, -1, -1, idViewport}, {-1, -1, idViewport, idViewport},
		{idViewport, idViewport, idViewport, idViewport},
	};
	for(::llc::u0_t iResize = 0; iResize < ::llc::VIEWPORT_CONTROL_TITLE; ++iResize)
		app.GUI.Controls.Constraints[::sideViewportControl(app.GUI, idViewport, (::llc::VIEWPORT_CONTROL)(::llc::VIEWPORT_CONTROL_RESIZE_LEFT + iResize))].LockToControl = locks[iResize];
	return ::llc::controlMetricsInvalidate(app.GUI, idViewport);
}

::llc::err_t sideViewportAreaSet(SSideApp & app, ::llc::cid_t idViewport, cnst ::llc::rect2s1_t & area) {
	const ::llc::cid_t client = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_true_fe(client < 0);
	app.GUI.Controls.Placement[idViewport].Area = area;
	app.GUI.Controls.Placement[client].Area.Size = {
		(::llc::s1_t)::llc::max((::llc::s1_t)1, (::llc::s1_t)(area.Size.x - 8)),
		(::llc::s1_t)::llc::max((::llc::s1_t)1, (::llc::s1_t)(area.Size.y - 32))
	};
	return ::llc::controlMetricsInvalidate(app.GUI, idViewport);
}

sttc ::llc::err_t sideViewportResize(SSideApp & app, ::llc::cid_t idViewport, cnst ::llc::SInput & input, ::llc::VIEWPORT_CONTROL resizeControl) {
	const ::llc::cid_t client = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TARGET);
	if_true_fe(client < 0);
	::llc::n2s1_t delta = (input.MouseCurrent.Position - input.MousePrevious.Position).s1();
	if(delta.x == 0 && delta.y == 0)
		return 0;
	::llc::SControlPlacement & viewport = app.GUI.Controls.Placement[idViewport];
	::llc::SControlPlacement & target = app.GUI.Controls.Placement[client];
	const bool left = resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_LEFT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_TOP_LEFT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_LEFT;
	const bool right = resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_RIGHT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_TOP_RIGHT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_RIGHT;
	const bool top = resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_TOP || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_TOP_LEFT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_TOP_RIGHT;
	const bool bottom = resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_LEFT || resizeControl == ::llc::VIEWPORT_CONTROL_RESIZE_BOTTOM_RIGHT;
	if(left) {
		delta.x = ::llc::min(delta.x, target.Area.Size.x);
		viewport.Area.Offset.x += delta.x;
		viewport.Area.Size.x -= delta.x;
		target.Area.Size.x -= delta.x;
	}
	else if(right) {
		delta.x = ::llc::max(delta.x, (::llc::s1_t)-target.Area.Size.x);
		viewport.Area.Size.x += delta.x;
		target.Area.Size.x += delta.x;
	}
	if(top) {
		delta.y = ::llc::min(delta.y, target.Area.Size.y);
		viewport.Area.Offset.y += delta.y;
		viewport.Area.Size.y -= delta.y;
		target.Area.Size.y -= delta.y;
	}
	else if(bottom) {
		delta.y = ::llc::max(delta.y, (::llc::s1_t)-target.Area.Size.y);
		viewport.Area.Size.y += delta.y;
		target.Area.Size.y += delta.y;
	}
	return ::llc::controlMetricsInvalidate(app.GUI, idViewport);
}

::llc::err_t sideViewportUpdate(SSideApp & app, ::llc::cid_t idViewport) {
	if(::llc::controlInvalid(app.GUI, idViewport) || app.GUI.Controls.IsHidden(idViewport))
		return 0;
	if(!app.Framework.RootWindow.Input.get_ref())
		return 0;
	const ::llc::SInput & input = *app.Framework.RootWindow.Input;
	const ::llc::cid_t title = ::sideViewportControl(app.GUI, idViewport, ::llc::VIEWPORT_CONTROL_TITLE);
	if(title < 0)
		return -1;
	if(input.ButtonDown(0) && app.GUI.Controls.IsPressed(title))
		if_fail_fe(::llc::controlToFront(app.GUI, idViewport));
	const ::llc::SControlState & titleState = app.GUI.Controls.States[title];
	if(titleState.IsDragging()) {
		const ::llc::n2s1_t delta = (input.MouseCurrent.Position - input.MousePrevious.Position).s1();
		if(delta.x || delta.y) {
			app.GUI.Controls.Placement[idViewport].Area.Offset += delta;
			if_fail_fe(::llc::controlMetricsInvalidate(app.GUI, idViewport));
		}
		return 0;
	}
	for(::llc::u0_t iResize = 0; iResize < ::llc::VIEWPORT_CONTROL_TITLE; ++iResize) {
		const ::llc::VIEWPORT_CONTROL resizeControl = (::llc::VIEWPORT_CONTROL)(::llc::VIEWPORT_CONTROL_RESIZE_LEFT + iResize);
		const ::llc::cid_t idResize = ::sideViewportControl(app.GUI, idViewport, resizeControl);
		if(idResize >= 0 && app.GUI.Controls.IsDragging(idResize))
			return ::sideViewportResize(app, idViewport, input, resizeControl);
	}
	return 0;
}
