#include "application.h"

#include "llc_app_impl.h"
#include "llc_file.h"
#include "llc_gui_control_list.h"
#include "llc_label.h"
#include "llc_runtime.h"
#include "llc_string_compose.h"
#include "llc_system_key.h"

#define LNN_TITLE "Lightning Neural Network"

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, LNN_TITLE)

sttc ::llc::err_t lnnFolderRowsRefresh(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	rtrn app.FolderRows.enumerate([&](::llc::u2_t iRow, ::llc::cid_t & row) -> ::llc::err_t {
		cnst ::llc::cid_t check = app.FolderChecks[iRow];
		cnst ::llc::u2_t iEntry = iRow ? app.FolderOffset + iRow - 1 : 0;
		cnst bool visible = 0 == iRow || iEntry < app.FolderEntries.Name.size();
		cnst bool folder = visible && iRow && app.FolderEntries.Info[iEntry].Folder;
		cnst bool selected = visible && iRow && !folder && app.FolderSelection[iEntry];
		gui.Controls.SetHidden(row, !visible);
		gui.Controls.SetHidden(check, !visible || !iRow || folder);
		gui.Controls.SetSelected(row, selected);
		gui.Controls.SetSelected(check, selected);
		if_fail_fe(::llc::controlTextSet(gui, check, selected ? ::llc::vcst_t{"X"} : ::llc::vcst_t{}));
		if(!visible)
			rtrn 0;
		::llc::vcst_t label = iRow ? app.FolderEntries.Name[iEntry] : ::llc::vcst_t{".."};
		if_fail_fe(label.slice(label, 0, ::llc::min(label.size(), (::llc::u2_t)48)));
		rtrn ::llc::controlTextSet(gui, row, ::llc::label{label});
	});
}

sttc ::llc::err_t lnnFolderOpen(SApplication & app, ::llc::vcst_t path) {
	::llc::string absolute = {};
	if_fail_fe(::llc::pathAbsolute(path, absolute));
	app.FolderPath = absolute;
	if_fail_fe(::llc::pathList(app.FolderEntries, app.FolderPath, [] (bool folder, ::llc::vcst_c &) -> ::llc::err_t { rtrn folder ? 2 : 0; }));
	if_fail_fe(app.FolderSelection.resize(app.FolderEntries.Name.size()));
	app.FolderSelection.fill(0);
	app.FolderOffset = 0;
	if_fail_fe(::llc::controlTextSet(*app.Framework.GUI, app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TITLE], ::llc::label{app.FolderPath}));
	rtrn ::lnnFolderRowsRefresh(app);
}

sttc ::llc::err_t lnnStateOpen(SApplication & app, ::llc::vcst_t path) {
	::llc::SGUI & gui = *app.Framework.GUI;
	cnst ::llc::err_t existing = app.StateFiles.find([&](cnst SNeuralStateFile & state) { rtrn state.Path == path; });
	if(existing >= 0) {
		gui.Controls.SetHidden(app.StateViewports[existing].IdControl, false);
		rtrn ::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)existing);
	}
	SNeuralStateFile state = {};
	state.Path = path;
	if_fail_fef(::llc::fileToMemory(state.Path, state.Bytes), "Failed to load neural state: %.*s.", LLC_VIEW_ARGS(path));
	cnst ::llc::err_t iState = app.StateFiles.push_back(state);
	if_fail_fe(iState);
	cnst ::llc::err_t iViewport = app.StateViewports.push_back({});
	if(iViewport < 0) {
		app.StateFiles.pop_back();
		rtrn iViewport;
	}
	::llc::SViewport & viewport = app.StateViewports[iViewport];
	if_fail_fe(::llc::viewportInitialize(gui, viewport));
	if_fail_fe(::llc::controlSetParent(gui, viewport.IdControl, app.Desktop));
	::llc::SControlPlacement & placement = gui.Controls.Placement[viewport.IdControl];
	cnst ::llc::u2_t column = (::llc::u2_t)iViewport % 3;
	cnst ::llc::u2_t row = ((::llc::u2_t)iViewport / 3) % 3;
	placement.Area = {{(::llc::s1_t)(32 + column * 360), (::llc::s1_t)(88 + row * 220)}, {340, 206}};
	gui.Controls.Placement[viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Area.Size = {336, 174};
	viewport.UnfoldedSize = placement.Area.Size;
	::llc::vcst_t filename = {};
	if_fail_fe(::llc::pathFilename(path, filename));
	if_fail_fe(::llc::controlTextSet(gui, viewport.IdControls[::llc::VIEWPORT_CONTROL_TITLE], ::llc::label{filename}));
	cnst ::llc::cid_t client = viewport.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	SNeuralStateFile & stored = app.StateFiles[iState];
	stored.Message = ::llc::controlCreateChild(gui, client);
	if_true_fe(stored.Message < 0);
	gui.Controls.Placement[stored.Message].Area = {{8, 8}, {320, 120}};
	gui.Controls.Text[stored.Message].Align = ::llc::ALIGN_CENTER;
	::llc::astsc_t<128> message = {};
	cnst ::llc::err_t messageLength = ::llc::sprintf_s(message.Storage, "NEURAL STATE\n%u BYTES\nLAYER DECODER REQUIRES THE STATE CONTRACT", stored.Bytes.size());
	if_fail_fe(messageLength);
	if_fail_fe(::llc::controlTextSet(gui, stored.Message, ::llc::label{{message.Storage, (::llc::u2_t)messageLength}}));
	if_fail_fe(::llc::controlMetricsInvalidate(gui, viewport.IdControl));
	rtrn ::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)iViewport);
}

sttc ::llc::err_t lnnOpenSelected(SApplication & app) {
	::llc::u2_t opened = 0;
	if_fail_fe(app.FolderSelection.enumerate([&](::llc::u2_t iEntry, ::llc::u0_t & selected) -> ::llc::err_t {
		if(!selected || app.FolderEntries.Info[iEntry].Folder)
			rtrn 0;
		::llc::string path = {};
		if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[iEntry], path));
		if_fail_fe(::lnnStateOpen(app, path));
		++opened;
		rtrn 0;
	}));
	if(!opened)
		rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, "Select one or more neural-state files.");
	app.Framework.GUI->Controls.SetHidden(app.Folder.IdControl, true);
	::llc::astsc_t<96> status = {};
	cnst ::llc::err_t statusLength = ::llc::sprintf_s(status.Storage, "Opened %u neural-state file%s.", opened, 1 == opened ? "" : "s");
	if_fail_fe(statusLength);
	rtrn ::llc::controlTextSet(*app.Framework.GUI, app.Status, ::llc::label{{status.Storage, (::llc::u2_t)statusLength}});
}

sttc ::llc::err_t lnnFolderSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if_fail_fe(::llc::viewportInitialize(gui, app.Folder));
	if_fail_fe(::llc::controlSetParent(gui, app.Folder.IdControl, app.Desktop));
	gui.Controls.Placement[app.Folder.IdControl].Area = {{24, 76}, {620, 570}};
	gui.Controls.Placement[app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Area.Size = {616, 538};
	app.Folder.UnfoldedSize = gui.Controls.Placement[app.Folder.IdControl].Area.Size;
	cnst ::llc::cid_t client = app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET];
	::llc::vcst_t labels[LNN_FOLDER_ROW_COUNT] = {};
	::llc::SControlPlacement row = {};
	row.Area.Size = {0, 22};
	row.Border = {1, 1, 1, 1};
	row.Margin = {3, 1, 32, 1};
	if_fail_fe(::llc::guiCreateControlList(gui, ::llc::DIRECTION_DOWN, labels, client, row, ::llc::ALIGN_CENTER_LEFT, app.FolderRows));
	if_fail_fe(app.FolderRows.enumerate([&](::llc::u2_t, ::llc::cid_t & idRow) -> ::llc::err_t {
		cnst ::llc::cid_t check = ::llc::controlCreateChild(gui, idRow);
		if_true_fe(check < 0);
		gui.Controls.Placement[check].Area.Size = {24, 20};
		gui.Controls.Placement[check].Align = ::llc::ALIGN_TOP_RIGHT;
		gui.Controls.Text[check].Align = ::llc::ALIGN_CENTER;
		rtrn app.FolderChecks.push_back(check);
	}));
	app.OpenSelected = ::llc::controlCreateChild(gui, client);
	if_true_fe(app.OpenSelected < 0);
	gui.Controls.Placement[app.OpenSelected].Area = {{12, 10}, {180, 30}};
	gui.Controls.Placement[app.OpenSelected].Align = ::llc::ALIGN_BOTTOM_RIGHT;
	gui.Controls.Text[app.OpenSelected].Align = ::llc::ALIGN_CENTER;
	if_fail_fe(::llc::controlTextSet(gui, app.OpenSelected, "OPEN SELECTED"));
	::llc::string initialFolder = {};
	if_fail_fe(::llc::pathAbsolute(".", initialFolder));
	if_fail_fe(::lnnFolderOpen(app, initialFolder));
	gui.Controls.SetHidden(app.Folder.IdControl, true);
	rtrn ::llc::controlMetricsInvalidate(gui, app.Folder.IdControl);
}

sttc ::llc::err_t lnnSetup(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	app.Desktop = ::llc::controlCreate(gui);
	if_true_fe(app.Desktop < 0);
	gui.Controls.Draw[app.Desktop].NoBorder = true;
	gui.Controls.Draw[app.Desktop].NoClient = true;
	gui.Controls.Constraints[app.Desktop].AttachSizeToControl = {app.Desktop, app.Desktop};
	app.Open = ::llc::controlCreateChild(gui, app.Desktop);
	app.Exit = ::llc::controlCreateChild(gui, app.Desktop);
	app.Status = ::llc::controlCreateChild(gui, app.Desktop);
	if_true_fe(app.Open < 0 || app.Exit < 0 || app.Status < 0);
	gui.Controls.Placement[app.Open].Area = {{18, 18}, {100, 36}};
	gui.Controls.Placement[app.Exit].Area = {{18, 18}, {100, 36}};
	gui.Controls.Placement[app.Exit].Align = ::llc::ALIGN_TOP_RIGHT;
	gui.Controls.Placement[app.Status].Area = {{132, 18}, {900, 36}};
	gui.Controls.Text[app.Open].Align = gui.Controls.Text[app.Exit].Align = ::llc::ALIGN_CENTER;
	gui.Controls.Text[app.Status].Align = ::llc::ALIGN_CENTER_LEFT;
	if_fail_fe(::llc::controlTextSet(gui, app.Open, "OPEN"));
	if_fail_fe(::llc::controlTextSet(gui, app.Exit, "EXIT"));
	if_fail_fe(::llc::controlTextSet(gui, app.Status, "Open one or more neural-state files; each state gets its own viewport."));
	if_fail_fe(::lnnFolderSetup(app));
	rtrn ::llc::guiUpdateMetrics(gui, app.Framework.RootWindow.Size, false);
}

sttc ::llc::err_t lnnFolderUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsHidden(app.Folder.IdControl))
		rtrn 0;
	if_fail_fe(::llc::viewportUpdate(gui, *app.Framework.RootWindow.Input, app.Folder));
	if(gui.Controls.IsAction(app.Folder.IdControls[::llc::VIEWPORT_CONTROL_CLOSE])) {
		gui.Controls.SetHidden(app.Folder.IdControl, true);
		rtrn 0;
	}
	if(gui.Controls.IsAction(app.OpenSelected))
		rtrn ::lnnOpenSelected(app);
	cnst ::llc::s2_t wheel = app.Framework.RootWindow.Input->MouseCurrent.Deltas.z;
	if(wheel && ::llc::in_range(gui.CursorPos.s1(), gui.Controls.Area[app.Folder.IdControls[::llc::VIEWPORT_CONTROL_TARGET]].Total.Global)) {
		cnst ::llc::u2_t pageSize = LNN_FOLDER_ROW_COUNT - 1;
		cnst ::llc::u2_t maxOffset = app.FolderEntries.Name.size() > pageSize ? app.FolderEntries.Name.size() - pageSize : 0;
		app.FolderOffset = wheel > 0 ? (app.FolderOffset > 5 ? app.FolderOffset - 5 : 0) : ::llc::min(maxOffset, app.FolderOffset + 5);
		if_fail_fe(::lnnFolderRowsRefresh(app));
	}
	rtrn app.FolderRows.enumerate([&](::llc::u2_t iRow, ::llc::cid_t & row) -> ::llc::err_t {
		if(gui.Controls.IsHidden(row))
			rtrn 0;
		cnst bool rowAction = gui.Controls.IsAction(row);
		if(!iRow) {
			if(!rowAction)
				rtrn 0;
			::llc::string path = {}, parent = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, "..", path));
			if_fail_fe(::llc::pathAbsolute(path, parent));
			rtrn ::lnnFolderOpen(app, parent);
		}
		cnst ::llc::u2_t iEntry = app.FolderOffset + iRow - 1;
		cnst bool checkAction = gui.Controls.IsAction(app.FolderChecks[iRow]);
		if(app.FolderEntries.Info[iEntry].Folder) {
			if(!rowAction)
				rtrn 0;
			::llc::string path = {};
			if_fail_fe(::llc::pathNameCompose(app.FolderPath, app.FolderEntries.Name[iEntry], path));
			rtrn ::lnnFolderOpen(app, path);
		}
		if(rowAction || checkAction) {
			app.FolderSelection[iEntry] = !app.FolderSelection[iEntry];
			rtrn ::lnnFolderRowsRefresh(app);
		}
		rtrn 0;
	});
}

sttc ::llc::err_t lnnStateViewportsUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	rtrn app.StateViewports.enumerate([&](::llc::u2_t iViewport, ::llc::SViewport & viewport) -> ::llc::err_t {
		if_fail_fe(::llc::viewportUpdate(gui, *app.Framework.RootWindow.Input, viewport));
		if(gui.Controls.IsAction(viewport.IdControls[::llc::VIEWPORT_CONTROL_CLOSE]))
			gui.Controls.SetHidden(viewport.IdControl, true);
		if(::llc::viewportIsPressed(gui, viewport))
			if_fail_fe(::llc::viewportActivate(gui, app.Desktop, app.StateViewports, (::llc::u0_t)iViewport));
		rtrn 0;
	});
}

sttc ::llc::err_t lnnUpdate(SApplication & app) {
	::llc::SGUI & gui = *app.Framework.GUI;
	if(gui.Controls.IsAction(app.Exit) || app.Framework.RootWindow.Closed)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	if(app.Framework.RootWindow.Input->KeyDown(::llc::SYSTEM_KEY_Escape)) {
		if(!gui.Controls.IsHidden(app.Folder.IdControl)) {
			gui.Controls.SetHidden(app.Folder.IdControl, true);
			rtrn 0;
		}
		rtrn ::llc::APPLICATION_STATE_EXIT;
	}
	if(gui.Controls.IsAction(app.Open)) {
		gui.Controls.SetHidden(app.Folder.IdControl, false);
		if_fail_fe(::llc::controlToFront(gui, app.Folder.IdControl));
	}
	if_fail_fe(::lnnFolderUpdate(app));
	rtrn ::lnnStateViewportsUpdate(app);
}

::llc::err_t setup(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	window.Size = {1280, 720};
	if_null_ve(-1, window.BackBuffer.create());
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(::llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
	rtrn ::lnnSetup(app);
}

::llc::err_t cleanup(SApplication & app) {
	rtrn ::llc::mainWindowDestroy(app.Framework.RootWindow);
}

::llc::err_t update(SApplication & app, bool systemRequestedExit) {
	if(systemRequestedExit)
		rtrn ::llc::APPLICATION_STATE_EXIT;
	cnst ::llc::err_t result = ::llc::updateFramework(app.Framework);
	if(result)
		rtrn result;
	cnst ::llc::err_t resultApp = ::lnnUpdate(app);
	::llc::sleep(1);
	rtrn resultApp;
}

::llc::err_t draw(SApplication & app) {
	::llc::SWindow & window = app.Framework.RootWindow;
	if(window.NoDraw)
		rtrn 0;
	if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
	if_fail_fe(window.BackBuffer->Color.View.fill(::llc::SColorBGRA{16, 14, 12}));
	rtrn ::llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}
