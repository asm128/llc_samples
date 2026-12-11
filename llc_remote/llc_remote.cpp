#include "llc_remote.h"
#include "llc_string_compose.h"

#include "llc_app_impl.h"
#include "llc_args.h"
#include "llc_apod_serialize.h"
#include "llc_cstring.h"
#include "llc_framework.h"
#include "llc_gui_composite.h"
#include "llc_gui_control_list.h"
#include "llc_json_expression.h"
#include "llc_parse.h"
#include "llc_path.h"
#include "llc_runtime.h"
#include "llc_system_key.h"

#include <limits.h>

#if defined(LLC_WINDOWS)
#	include <process.h>
#else
#	include <thread>
#endif



sttc ::llc::err_t sampleVirtualKeyboardUpdate(SSampleGUIComponents & app, bool & dragCanceled) {
	dragCanceled = false;
	cnst ::llc::SInput & input = *app.Window.Input;
	cnst ::llc::cid_t idKeyboard = app.InputBox.VirtualKeyboard.IdRoot;
	cnst ::llc::cid_t idInputBox = app.InputBox.IdRoot;
	::llc::SControlPlacement & placement = app.GUI.Controls.Placement[idInputBox];
	if(input.ButtonUp(0)) {
		app.InputBoxDragging = false;
		app.InputBoxDragCanceled = false;
	}
	if(app.InputBoxDragging && (input.KeyDown(::llc::SYSTEM_KEY_Escape) || input.ButtonDown(1))) {
		placement.Area.Offset = app.InputBoxDragOrigin;
		app.InputBoxDragging = false;
		app.InputBoxDragCanceled = true;
		dragCanceled = true;
		rtrn ::llc::controlMetricsInvalidate(app.GUI.Controls, idInputBox);
	}
	if(false == app.InputBoxDragging && false == app.InputBoxDragCanceled && input.MouseCurrent.ButtonState[0] && app.GUI.Controls.IsPressed(idKeyboard)) {
		app.InputBoxDragOrigin = placement.Area.Offset;
		app.InputBoxDragging = true;
	}
	rtrn 0;
}

sttc void sampleGUIComponentsImageUpdate(::llc::img8bgra & image, ::llc::u0_t theme, ::llc::u2_t frameIndex) nxpt {
	cnst ::llc::SColorBGRA tone = ::llc::sampleGUIThemeColor(theme);
	cnst ::llc::bgra background = ::llc::sampleGUIShade(tone, 14);
	cnst ::llc::bgra grid = ::llc::sampleGUIShade(tone, 9);
	cnst ::llc::bgra pulse = ::llc::sampleGUIShade(tone, 2);
	for(::llc::u2_t y = 0; y < image.metrics().y; ++y)
	for(::llc::u2_t x = 0; x < image.metrics().x; ++x) {
		cnst bool onGrid = 0 == x % 32 || 0 == y % 24;
		cnst bool onPulse = ((x + y + frameIndex) % 160) < 3;
		image[y][x] = onPulse ? pulse : onGrid ? grid : background;
	}
}

sttc ::llc::err_t sampleGUIComponentsCreate(SSampleGUIComponents & app, ::llc::u0_t iViewport, ::llc::vcst_t title, cnst ::llc::rect2s1_t & area) {
	if_true_fe(iViewport >= app.Viewports.size());
	::llc::cid_t & viewport = app.Viewports[iViewport];
	if_fail_fe(viewport = ::llc::viewportCreate(app.GUI, app.Desktop));
	::llc::SControlPlacement & root = app.GUI.Controls.Placement[viewport];
	root.Area = area;
	root.Border = {3, 3, 3, 3};
	cnst ::llc::cid_t idTitle = ::llc::viewportControl(app.GUI, viewport, ::llc::VIEWPORT_CONTROL_TITLE);
	cnst ::llc::cid_t idClient = ::llc::viewportControl(app.GUI, viewport, ::llc::VIEWPORT_CONTROL_TARGET);
	app.GUI.Controls.Text[idTitle].Text = title;
	app.GUI.Controls.Text[idTitle].FontSelected = 2;
	app.GUI.Controls.Placement[idTitle].Border = {2, 2, 2, 2};
	app.GUI.Controls.Placement[idClient].Border = {1, 1, 1, 1};
	::llc::controlColorsSampleApply(app.GUI.Controls, viewport, iViewport);
	if_fail_fe(app.GUI.Controls.Children[viewport].for_each([&](cnst ::llc::cid_t & idControl) { ::llc::controlColorsSampleApply(app.GUI.Controls, idControl, iViewport); rtrn 0; }));
	rtrn ::llc::controlMetricsInvalidate(app.GUI.Controls, viewport);
}

sttc ::llc::err_t sampleGUIComponentsPerformanceUpdate(SSampleGUIComponents & app, double secondsLastFrame) {
	if(secondsLastFrame <= 0)
		rtrn 0;
	cnst ::llc::err_t textLength = ::llc::sprintf_s(app.PerformanceText.Storage, "FPS %.2f    Frame %.2f ms", 1.0 / secondsLastFrame, secondsLastFrame * 1000.0);
	if_fail_fe(textLength);
	app.GUI.Controls.Text[app.Performance].Text = {app.PerformanceText.Storage, (::llc::u2_t)textLength};
	app.GUI.Controls.SetUpdated(app.Performance, false);
	rtrn 0;
}

sttc ::llc::cid_t sampleGUIComponentsControlCreate(SSampleGUIComponents & app, ::llc::vcst_t text, cnst ::llc::rect2s1_t & area) {
	cnst ::llc::cid_t idControl = ::llc::controlCreateChild(app.GUI, app.ComponentsPanel);
	if(idControl < 0)
		rtrn idControl;
	::llc::SControlPlacement & placement = app.GUI.Controls.Placement[idControl];
	placement.Area = area;
	placement.Margin = {1, 1, 1, 1};
	placement.Border = {2, 2, 2, 2};
	app.GUI.Controls.Text[idControl].Align = ::llc::ALIGN_CENTER;
	app.GUI.Controls.Text[idControl].FontSelected = 2;
	if(::llc::failed(::llc::controlTextSet(app.GUI.Controls, idControl, text))) {
		::llc::controlDelete(app.GUI.Controls, idControl);
		rtrn -1;
	}
	rtrn idControl;
}

sttc ::llc::err_t sampleGUIComponentsKeyboardAppend(SSampleGUIComponents & app) {
	if_fail_fe(app.ControlsKeyboard.push_back(app.CheckBox.IdControl));
	if_fail_fe(app.ControlsKeyboard.push_back(app.SliderHorizontal.IdRoot));
	if_fail_fe(app.ControlsKeyboard.push_back(app.SliderVertical.IdRoot));
	if_fail_fe(app.ControlsKeyboard.push_back(app.ControlEdit));
	if_fail_fe(app.ControlsKeyboard.push_back(app.ControlRemoteIp));
	if_fail_fe(app.ControlsKeyboard.push_back(app.ControlRemotePort));
	if_fail_fe(app.ControlsKeyboard.append(app.GUI.Controls.Children[app.InputBox.VirtualKeyboard.IdRoot]));
	rtrn app.ControlsKeyboard.push_back(app.ControlExit);
}

sttc void sampleGUIComponentsThemeApply(SSampleGUIComponents & app) nxpt {
	::llc::controlColorsSampleApply(app.GUI.Controls, app.CheckBox.IdControl, 0);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.SliderHorizontal.IdRoot, 1);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.SliderHorizontal.IdThumb, 1);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.SliderVertical.IdRoot, 2);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.SliderVertical.IdThumb, 2);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.ControlEdit, 0);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.ControlRemoteIp, 0);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.ControlRemotePort, 1);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.ControlExit, 1);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.InputBox.IdRoot, 2);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.InputBox.IdText, 2);
	::llc::controlColorsSampleApply(app.GUI.Controls, app.InputBox.VirtualKeyboard.IdRoot, 2);
	app.GUI.Controls.Children[app.InputBox.VirtualKeyboard.IdRoot].for_each([&app](cnst ::llc::cid_t & idControl) { ::llc::controlColorsSampleApply(app.GUI.Controls, idControl, 2); rtrn 0; });
}

sttc ::llc::err_t sampleGUIComponentsControlsSetup(SSampleGUIComponents & app) {
	app.ComponentsPanel = ::llc::controlCreateChild(app.GUI, app.Desktop);
	if_true_fe(app.ComponentsPanel < 0);
	::llc::SControlPlacement & panelPlacement = app.GUI.Controls.Placement[app.ComponentsPanel];
	panelPlacement.Area = {{18, 18}, {500, 152}};
	panelPlacement.Align = ::llc::ALIGN_BOTTOM_LEFT;
	panelPlacement.Margin = {};
	panelPlacement.Border = {};
	app.GUI.Controls.Draw[app.ComponentsPanel].NoBorder = true;
	app.GUI.Controls.Draw[app.ComponentsPanel].NoClient = true;
	::llc::controlColorsSampleApply(app.GUI.Controls, app.ComponentsPanel, 2);

	if_fail_fe(::llc::checkBoxCreate(app.CheckBox, app.GUI, app.ComponentsPanel, {{0, 0}, {32, 32}}));
	cnst ::llc::cid_t idCheckBoxLabel = ::sampleGUIComponentsControlCreate(app, "CMD.EXE MODE | ENTER / SPACE", {{38, 0}, {212, 32}});
	if_true_fe(idCheckBoxLabel < 0);
	app.GUI.Controls.Draw[idCheckBoxLabel].NoBorder = true;
	app.GUI.Controls.Draw[idCheckBoxLabel].NoClient = true;
	app.GUI.Controls.Text[idCheckBoxLabel].Align = ::llc::ALIGN_CENTER_LEFT;
	::llc::controlColorsSampleApply(app.GUI.Controls, idCheckBoxLabel, 0);

	if_fail_fe(::llc::sliderCreate(app.SliderHorizontal, app.GUI, app.ComponentsPanel, {{0, 40}, {250, 30}}, false, 35));
	if_fail_fe(::llc::sliderCreate(app.SliderVertical, app.GUI, app.ComponentsPanel, {{260, 0}, {40, 108}}, true, 65));

	app.ControlEdit = ::sampleGUIComponentsControlCreate(app, "EDIT TEXT / CP437 KEYBOARD", {{310, 0}, {190, 32}});
	if_true_fe(app.ControlEdit < 0);
	app.ControlRemoteIp = ::sampleGUIComponentsControlCreate(app, app.RemoteIpText, {{310, 40}, {190, 32}});
	if_true_fe(app.ControlRemoteIp < 0);
	app.ControlRemotePort = ::sampleGUIComponentsControlCreate(app, app.RemotePortText, {{310, 80}, {190, 32}});
	if_true_fe(app.ControlRemotePort < 0);
	app.ControlExit = ::sampleGUIComponentsControlCreate(app, "EXIT", {{310, 120}, {190, 32}});
	if_true_fe(app.ControlExit < 0);

	if_fail_fe(::llc::inputBoxCreate(app.InputBox, app.GUI, app.Desktop));
	app.GUI.Controls.Placement[app.InputBox.IdRoot].Align = ::llc::ALIGN_CENTER_BOTTOM;
	app.GUI.Controls.Placement[app.InputBox.IdRoot].Area.Offset.y = 70;
	app.GUI.Controls.Text[app.InputBox.IdText].FontSelected = 2;
	if_fail_fe(::sampleGUIComponentsKeyboardAppend(app));
	::sampleGUIComponentsThemeApply(app);
	rtrn 0;
}

::llc::err_t sampleGUIComponentsSetup(SSampleGUIComponents & app) {
	app.GUI.SelectedFont = 2;
	app.GUI.ColorModeDefault = ::llc::GUI_COLOR_MODE_3D;
	if_fail_fe(::llc::controlColorsSampleCreate(app.GUI.Colors));
	app.Desktop = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Desktop < 0);
	app.GUI.Controls.Draw[app.Desktop].NoBorder = true;
	app.GUI.Controls.Draw[app.Desktop].NoClient = true;
	app.GUI.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	::llc::controlColorsSampleApply(app.GUI.Controls, app.Desktop, 2);
	app.Help = ::llc::controlCreateChild(app.GUI, app.Desktop);
	if_true_fe(app.Help < 0);
	app.GUI.Controls.Placement[app.Help].Area = {{18, 18}, {1040, 42}};
	app.GUI.Controls.Placement[app.Help].Border = {2, 2, 2, 2};
	app.GUI.Controls.Placement[app.Help].Margin = {1, 1, 1, 1};
	app.GUI.Controls.Text[app.Help].Text = "DRAG / FOLD VIEWPORTS | TAB / SHIFT+TAB FOCUS | ENTER / SPACE ACTIVATE | ARROWS / PAGE / HOME / END SLIDE | ESC CLOSES / EXITS";
	app.GUI.Controls.Text[app.Help].Align = ::llc::ALIGN_CENTER_LEFT;
	app.GUI.Controls.Text[app.Help].FontSelected = 1;
	::llc::controlColorsSampleApply(app.GUI.Controls, app.Help, 2);
	if_fail_fe(::sampleGUIComponentsCreate(app, 0, "AZURE CPU SURFACE", {{80, 92}, {420, 250}}));
	if_fail_fe(::sampleGUIComponentsCreate(app, 1, "AMBER CPU SURFACE", {{408, 184}, {430, 280}}));
	if_fail_fe(::sampleGUIComponentsCreate(app, 2, "WINDOWS CONSOLE OUTPUT", {{754, 104}, {360, 230}}));
	if_fail_fe(::llc::controlToFront(app.GUI.Controls, app.Viewports[2]));
	if_fail_fe(::sampleGUIComponentsControlsSetup(app));
	app.Performance = ::llc::controlCreate(app.GUI);
	if_true_fe(app.Performance < 0);
	app.GUI.Controls.Placement[app.Performance].Area = {{0, 14}, {360, 36}};
	app.GUI.Controls.Placement[app.Performance].Align = ::llc::ALIGN_CENTER_BOTTOM;
	app.GUI.Controls.Placement[app.Performance].Border = {1, 1, 1, 1};
	app.GUI.Controls.Placement[app.Performance].Margin = {1, 1, 1, 1};
	app.GUI.Controls.Text[app.Performance].Text = "FPS --    Frame -- ms";
	app.GUI.Controls.Text[app.Performance].FontSelected = 2;
	::llc::controlColorsSampleApply(app.GUI.Controls, app.Performance, 2);
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIComponentsUpdate(SSampleGUIComponents & app, ::llc::SClient & client, bool systemRequestedExit, double secondsLastFrame) {
	if(systemRequestedExit || app.Window.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	app.InputSubmitted = false;
	cnst bool editingAtFrameStart = app.InputBox.Editing;
	if_fail_fe(::llc::checkBoxUpdate(app.CheckBox, app.GUI));
	if_fail_fe(::llc::sliderUpdate(app.SliderHorizontal, app.GUI, *app.Window.Input));
	if_fail_fe(::llc::sliderUpdate(app.SliderVertical, app.GUI, *app.Window.Input));
	if(app.GUI.Controls.IsAction(app.ControlEdit)) {
		app.InputBox.MaxLength = 4096;
		app.ControlEditing = app.ControlEdit;
		app.InputBox.Edit(app.GUI, true);
	}
	if(app.GUI.Controls.IsAction(app.ControlRemoteIp)) {
		app.InputBox.MaxLength = 15;
		if_fail_fe(app.InputBox.SetText(app.GUI, app.RemoteIp));
		app.ControlEditing = app.ControlRemoteIp;
		app.InputBox.Edit(app.GUI, true);
	}
	if(app.GUI.Controls.IsAction(app.ControlRemotePort)) {
		app.InputBox.MaxLength = 5;
		if_fail_fe(app.InputBox.SetText(app.GUI, app.RemotePort));
		app.ControlEditing = app.ControlRemotePort;
		app.InputBox.Edit(app.GUI, true);
	}
	if(editingAtFrameStart) {
		bool dragCanceled = false;
		if_fail_fe(::sampleVirtualKeyboardUpdate(app, dragCanceled));
		if(false == dragCanceled) {
			cnst ::llc::err_t inputResult = app.InputBox.Update(app.GUI, app.InputBox.VirtualKeyboard, app.Window.EventQueue, app.ControlsKeyboard);
			if_fail_fe(inputResult);
			if(INT_MAX == inputResult) {
				if(app.ControlEditing == app.ControlRemoteIp) {
					app.RemoteIp = app.InputBox.Text;
					app.RemoteIpText.clear();
					if_fail_fe(::llc::append_strings(app.RemoteIpText, "IP ADDRESS: ", app.RemoteIp));
					client.RemoteIp = app.RemoteIp;
					if_fail_fe(::llc::controlTextSet(app.GUI.Controls, app.ControlRemoteIp, app.RemoteIpText));
					if_fail_fe(app.InputBox.SetText(app.GUI, {}));
				}
				else if(app.ControlEditing == app.ControlRemotePort) {
					app.RemotePort = app.InputBox.Text;
					app.RemotePortText.clear();
					if_fail_fe(::llc::append_strings(app.RemotePortText, "PORT: ", app.RemotePort));
					client.RemotePort = app.RemotePort;
					if_fail_fe(::llc::controlTextSet(app.GUI.Controls, app.ControlRemotePort, app.RemotePortText));
					if_fail_fe(app.InputBox.SetText(app.GUI, {}));
				}
				else if(app.ControlEditing == app.ControlEdit)
					app.InputSubmitted = true;
				app.ControlEditing = ::llc::CID_INVALID;
				app.InputBox.Edit(app.GUI, false);
			}
		}
		if(false == app.InputBox.Editing)
			app.ControlEditing = ::llc::CID_INVALID;
	}
	else if(app.Window.Input->KeyDown(::llc::SYSTEM_KEY_Escape))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.GUI.Controls.IsAction(app.ControlExit))
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if_fail_fe(::sampleGUIComponentsPerformanceUpdate(app, secondsLastFrame));
	for(::llc::u0_t iViewport = 0; iViewport < app.Viewports.size(); ++iViewport) {
		::llc::cid_t & viewport = app.Viewports[iViewport];
		cnst ::llc::cid_t idClose = ::llc::viewportControl(app.GUI, viewport, ::llc::VIEWPORT_CONTROL_CLOSE);
		if(app.GUI.Controls.IsAction(idClose))
			app.GUI.Controls.SetHidden(viewport, true);
	}
	rtrn ::llc::guiUpdateMetrics(app.GUI, app.Window.Size, false);
}

::llc::err_t sampleGUIComponentsDraw(SSampleGUIComponents & app, ::llc::img8bgra (&clientImages)[SAMPLE_GUI_COMPONENTS_COUNT], ::llc::u2_t frameIndex, ::llc::g8bgra target) {
	if_fail_fe(target.fill(::llc::SColorBGRA{16, 14, 12}));
	for(::llc::u0_t iViewport = 0; iViewport < SAMPLE_GUI_COMPONENTS_COUNT - 1; ++iViewport) {
		cnst ::llc::cid_t idClient = ::llc::viewportControl(app.GUI, app.Viewports[iViewport], ::llc::VIEWPORT_CONTROL_TARGET);
		cnst ::llc::n2u2_t imageSize = app.GUI.Controls.Placement[idClient].Area.Size.u2();
		if(clientImages[iViewport].metrics() != imageSize)
			if_fail_fe(clientImages[iViewport].resize(imageSize));
		::sampleGUIComponentsImageUpdate(clientImages[iViewport], iViewport, frameIndex);
		app.GUI.Controls.Views[idClient] = clientImages[iViewport].View;
		app.GUI.Controls.Images[idClient].ImageAlign = ::llc::ALIGN_CENTER;
	}
	rtrn ::llc::guiDraw(app.GUI, target);
}

sttc ::llc::err_t consoleRowsRefresh(SApplication & app) {
	::llc::view<::llc::cid_t> controls = app.ConsoleControls;
	cnst ::llc::cid_t target = ::llc::viewportControl(app.Sample.GUI, app.Sample.Viewports[2], ::llc::VIEWPORT_CONTROL_TARGET);
	cnst ::llc::s1_t rowHeight = controls.size() ? ::llc::max((::llc::s1_t)1, app.Sample.GUI.Controls.Placement[controls[0]].Area.Size.y) : 1;
	::llc::n2s1_t clientSize = app.Sample.GUI.Controls.Area[target].Client.Global.Size;
	if(0 == clientSize.y)
		clientSize = app.Sample.GUI.Controls.Placement[target].Area.Size;
	cnst ::llc::u2_t visibleCount = (::llc::u2_t)::llc::min((::llc::s3_t)controls.size(), ::llc::max((::llc::s3_t)1, (::llc::s3_t)clientSize.y / rowHeight));
	cnst ::llc::u2_t first = app.ConsoleLines.size() > visibleCount ? app.ConsoleLines.size() - visibleCount : 0;
	rtrn controls.enumerate([&app, first, visibleCount](::llc::u2_t i, ::llc::cid_t & id) -> ::llc::err_t {
		cnst bool visible = i < visibleCount && first + i < app.ConsoleLines.size();
		::llc::vcst_t text = {};
		if(visible) {
			text = app.ConsoleLines[first + i];
			cnst ::llc::u2_t columns = ::llc::guiViewportTextColumns(app.Sample.GUI, id);
			if_fail_fe(text.slice(text, 0, ::llc::min(text.size(), columns)));
		}
		if_fail_fe(::llc::controlTextSet(app.Sample.GUI.Controls, id, text));
		if_fail_fe(app.Sample.GUI.Controls.TextState[id].resize(text.size(), ::llc::STextState{}));
		app.Sample.GUI.Controls.SetHidden(id, !visible);
		rtrn 0;
	});
}

sttc ::llc::err_t consoleWrite(SApplication & app, ::llc::vcst_t message) {
	::llc::string & line = app.ConsoleLines[app.ConsoleLines.push_back({})];
	if_fail_fe(::llc::append_strings(line, message));
	if(app.ConsoleLines.size() > 512)
		if_fail_fe(app.ConsoleLines.remove(0));
	rtrn ::consoleRowsRefresh(app);
}

sttc ::llc::err_t consoleOutputAppend(SApplication & app, ::llc::vcu0_t output) {
	::llc::vcst_t remaining = {(cnst char*)output.begin(), ::llc::min(output.size(), (::llc::u2_t)(64 * 1024))};
	while(remaining.size()) {
		::llc::vcst_t line = {}, next = {};
		cnst ::llc::err_t found = ::llc::split('\n', remaining, line, next);
		if(line.size() && line[line.size() - 1] == '\r')
			if_fail_fe(line.slice(line, 0, line.size() - 1));
		if_fail_fe(::consoleWrite(app, line));
		remaining = found < 0 ? ::llc::vcst_t{} : next;
	}
	rtrn 0;
}

sttc ::llc::err_t consoleBrokerSetup(SApplication & app) {
#if defined(LLC_WINDOWS)
	char systemDirectory[MAX_PATH] = {};
	cnst UINT directoryLength = ::GetSystemDirectoryA(systemDirectory, ::llc::size(systemDirectory));
	if_zero_fef(directoryLength && directoryLength < ::llc::size(systemDirectory), "GetSystemDirectoryA size:%u.", directoryLength);
	if_fail_fe(::llc::pathNameCompose(::llc::vcst_t{systemDirectory, directoryLength}, "cmd.exe", app.ProcessBroker.CommandLineApp));
	app.ProcessBroker.CommandLine = "cmd.exe /Q /D";
#else
	app.ProcessBroker.CommandLineApp = "/bin/sh";
	app.ProcessBroker.CommandLine = "sh -s";
#endif
	rtrn 0;
}

sttc ::llc::err_t consoleControlsSetup(SApplication & app) {
	::llc::vcst_t labels[100] = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 21};
	row.Margin = {3, 1, 3, 1};
	cnst ::llc::cid_t target = ::llc::viewportControl(app.Sample.GUI, app.Sample.Viewports[2], ::llc::VIEWPORT_CONTROL_TARGET);
	if_fail_fe(::llc::guiCreateControlList(app.Sample.GUI, ::llc::DIRECTION_DOWN, {labels, ::llc::size(labels)}, target, row, ::llc::ALIGN_CENTER_LEFT, app.ConsoleControls));
	::llc::view<::llc::cid_t> controls = app.ConsoleControls;
	if_fail_fe(controls.enumerate([&app](::llc::u2_t, ::llc::cid_t & id) -> ::llc::err_t {
		app.Sample.GUI.Controls.Text[id].FontSelected = 7;
		::llc::controlColorsSampleApply(app.Sample.GUI.Controls, id, 2);
		rtrn 0;
	}));
	app.Sample.InputBox.MaxLength = 4096;
	rtrn ::consoleWrite(app, "Console ready.");
}

sttc void consoleBrokerThread(void * workReference) {
	::llc::pobj<SConsoleWork> work = {};
	work.set_ref((::llc::gref<SConsoleWork>*)workReference);
	cnst ::llc::err_t result = ::llc::processBrokerRun(*work->Broker, work->Job);
	llc_sync_exchange(work->Status, ::llc::failed(result) ? -1 : 1);
}

sttc ::llc::err_t consoleBrokerRun(SApplication & app, ::llc::vcst_t command) {
	if(app.PendingConsole)
		rtrn ::consoleWrite(app, "Previous command is still running.");
	if_null_fe(app.PendingConsole.create());
	app.PendingConsole->Broker = &app.ProcessBroker;
	::llc::as0_t environment = {};
	if_fail_fe(::llc::environmentBlock(environment));
	::llc::au0_t request;
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)environment.begin(), environment.size()}));
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)command.begin(), command.size()}));
#if defined(LLC_WINDOWS)
	stxp char tail[] = "\r\nexit\r\n";
#else
	stxp char tail[] = "\nexit\n";
#endif
	if_fail_fe(request.append(::llc::vcu0_t{(cnst ::llc::u0_t*)tail, ::llc::size(tail) - 1}));
	if_fail_fe(app.PendingConsole->Job = ::llc::processBrokerCreate(app.ProcessBroker, request, app.ProcessBroker.CommandLineApp, app.ProcessBroker.CommandLine));
	::llc::gref<SConsoleWork> * workReference = ::llc::ref_acquire(*&app.PendingConsole);
#if defined(LLC_WINDOWS)
	if((::llc::uP_t)-1L == ::_beginthread(::consoleBrokerThread, 0, workReference)) {
		if_fail_fe(::llc::ref_release(workReference));
		if_fail_fe(::llc::processBrokerClose(app.ProcessBroker, app.PendingConsole->Job));
		if_fail_fe(app.PendingConsole.clear());
		rtrn ::consoleWrite(app, "Process launch failed.");
	}
#else
	::std::thread(::consoleBrokerThread, workReference).detach();
#endif
	::llc::string prompt = {};
	if_fail_fe(::llc::append_strings(prompt, "> ", command));
	if_fail_fe(::consoleWrite(app, prompt));
	rtrn ::consoleWrite(app, "Command running...");
}

sttc ::llc::err_t consoleUpdate(SApplication & app) {
	cnst ::llc::refcount_t status = app.PendingConsole ? llc_sync_compare_exchange(app.PendingConsole->Status, 1, 1) : 0;
	if(status) {
		::llc::pobj<SConsoleWork> completed = app.PendingConsole;
		if_fail_fe(app.PendingConsole.clear());
		::llc::vcu0_t response, errorOutput;
		if_fail_fe(::llc::processBrokerRead(app.ProcessBroker, completed->Job, response, errorOutput));
		if_fail_fe(::consoleOutputAppend(app, response));
		if(errorOutput.size())
			warning_printf("Process error: %.*s", (int)errorOutput.size(), errorOutput.begin());
		if_fail_fe(::llc::processBrokerClose(app.ProcessBroker, completed->Job));
		if(status < 0)
			if_fail_fe(::consoleWrite(app, "Process launch failed."));
	}
	rtrn 0;
}

#define LLC_REMOTE_TITLE "LLC Remote"

sttc ::llc::err_t processSystemEvent(SApplication & app, cnst ::llc::SEventSystem & sysEvent) {
	switch(sysEvent.Type) {
	default: break;
	case ::llc::EVENT_SYSTEM_GUI: rtrn ::llc::eventExtractAndHandle<::llc::EVENT_GUI_CONTROL>(sysEvent, [&app](cnst ::llc::SEventView<::llc::EVENT_GUI_CONTROL> & screenEvent) { rtrn ::llc::processGUIEvent(app.Client, *app.Framework.GUI, screenEvent); });
	}
	rtrn 0;
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	::llc::err_t appNodeIndex;
	if_fail_fe(appNodeIndex = ::llc::jsonExpressionResolve("application.test_udp_client", app.Framework.JSONConfig.Reader, 0));
	if_fail_w(::llc::loadClientConfig(app.Framework.JSONConfig.Reader, appNodeIndex, app.Client));
	app.Sample.RemoteIp = app.Client.RemoteIp;
	app.Sample.RemotePort = app.Client.RemotePort;
	if_fail_fe(::llc::append_strings(app.Sample.RemoteIpText, "IP ADDRESS: ", app.Sample.RemoteIp));
	if_fail_fe(::llc::append_strings(app.Sample.RemotePortText, "PORT: ", app.Sample.RemotePort));
	app.Client.RemoteIp = app.Sample.RemoteIp;
	app.Client.RemotePort = app.Sample.RemotePort;
	if_fail_fe(::sampleGUIComponentsSetup(app.Sample));
	if_fail_fe(::consoleBrokerSetup(app));
	if_fail_fe(::consoleControlsSetup(app));
	if_fail_fe(::llc::setupGUI(app.Client.UI, *app.Framework.GUI));
	::llc::controlColorsSampleApply(app.Sample.GUI.Controls, app.Client.UI.Root, 0);
	if_fail_fe(app.Client.UI.Input.for_each([&app](::llc::cid_t & idControl) { ::llc::controlColorsSampleApply(app.Sample.GUI.Controls, idControl, 0); rtrn 0; }));
	if_fail_fe(app.Client.UI.Info .for_each([&app](::llc::cid_t & idControl) { ::llc::controlColorsSampleApply(app.Sample.GUI.Controls, idControl, 0); rtrn 0; }));
	if_fail_fe(::llc::tcpipInitialize());
	rtrn 0;
}

::llc::err_t cleanup(SApplication & app) {
	if_fail_w(::llc::clientDisconnect(app.Client.SocketClient));
	if_fail_w(::llc::mainWindowDestroy(app.Framework.RootWindow));
	if_fail_w(::llc::tcpipShutdown());
	rtrn 0;
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	::llc::SFramework & framework = app.Framework;
	::llc::SWindow & mainWindow = app.Framework.RootWindow;
	::llc::SGUI & gui = *framework.GUI;
	bool systemExit = false;
	::llc::TQueueSystemEvent eventsToProcess = mainWindow.EventQueue;
	if_fail_fe(eventsToProcess.append(gui.Controls.EventQueue));
	if_fail_fe(eventsToProcess.for_each([&app, &systemExit](cnst ::llc::pobj<::llc::SEventSystem> & sysEvent) {
		::llc::err_t result;
		if_fail_fe(result = ::processSystemEvent(app, *sysEvent));
		if(result == 1)
			systemExit = true;
		rtrn result;
	}));
	if_true_vif(::llc::APPLICATION_STATE_EXIT, systemExit || systemRequestedExit, "%u || %u", systemExit, systemRequestedExit);
	if_fail_fe(::consoleUpdate(app));
	cnst ::llc::err_t resultSample = ::sampleGUIComponentsUpdate(app.Sample, app.Client, false, framework.FrameInfo.Seconds.LastFrame);
	if(resultSample)
		rtrn resultSample;
	if_fail_fe(::consoleRowsRefresh(app));
	if(app.Sample.InputSubmitted && app.Sample.CheckBox.Checked && app.Sample.InputBox.Text.size()) {
		::llc::string command = app.Sample.InputBox.Text;
		if_fail_fe(::consoleBrokerRun(app, command));
		if_fail_fe(app.Sample.InputBox.SetText(app.Sample.GUI, {}));
	}
	::llc::s2_t clientResult;
	if_fail_e(clientResult = ::llc::clientUpdate(app.Client, gui));
	if_true_vi(::llc::APPLICATION_STATE_EXIT, clientResult == 1);
	::llc::sleep(1);
	rtrn ::llc::updateFramework(framework);
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	rtrn ::sampleGUIComponentsDraw(app.Sample, app.ClientImages, app.FrameIndex++, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LLC_REMOTE_TITLE)
