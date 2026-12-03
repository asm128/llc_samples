#include "llc_remote.h"

#ifdef LLC_WINDOWS
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

namespace {

stct SDesktop {
	WNDPROC Previous = 0;
	NOTIFYICONDATAA Icon = {sizeof(NOTIFYICONDATAA)};
	UINT TaskbarCreated = 0;
	bool Added = false;
} Desktop;

cnst UINT TrayMessage = WM_APP + 42;
cnst UINT ToggleRemote = 1001, Quit = 1002;
cnst char AppProperty[] = "LLC.Remote.Application";
cnst char WindowTitle[] = "LLC Remote";

void showRemote(HWND window) {
	ShowWindow(window, SW_RESTORE);
	SetForegroundWindow(window);
}

void requestShutdown(SApplication & app, HWND window) {
	app.Closing = true;
	SetWindowTextA(window, "LLC Remote - Closing");
}

LRESULT CALLBACK desktopWindow(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
	auto * app = (SApplication*)GetPropA(window, AppProperty);
	if(message == WM_SHOWWINDOW && app)
		app->Framework.RootWindow.NoDraw = !wparam;
	if(message == WM_CLOSE || (message == WM_SIZE && wparam == SIZE_MINIMIZED)) {
		ShowWindow(window, SW_HIDE);
		rtrn 0;
	}
	if(message == Desktop.TaskbarCreated) {
		Desktop.Added = Shell_NotifyIconA(NIM_ADD, &Desktop.Icon) != FALSE;
		rtrn 0;
	}
	if(message == WM_COMMAND && HIWORD(wparam) == 0) {
		if(LOWORD(wparam) == ToggleRemote) {
			if(IsWindowVisible(window)) ShowWindow(window, SW_HIDE);
			else showRemote(window);
			rtrn 0;
		}
		if(LOWORD(wparam) == Quit && app) {
			requestShutdown(*app, window);
			rtrn 0;
		}
	}
	if(message == TrayMessage) {
		if(lparam == WM_LBUTTONUP || lparam == WM_LBUTTONDBLCLK)
			showRemote(window);
		if(lparam == WM_RBUTTONUP) {
			HMENU menu = CreatePopupMenu();
			if(!menu) rtrn 0;
			AppendMenuA(menu, MF_STRING, ToggleRemote, IsWindowVisible(window) ? "Hide LLC Remote" : "Show LLC Remote");
			AppendMenuA(menu, MF_SEPARATOR, 0, 0);
			AppendMenuA(menu, MF_STRING, Quit, "Exit LLC Remote");
			POINT point = {};
			GetCursorPos(&point);
			SetForegroundWindow(window);
			cnst UINT selected = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, window, 0);
			DestroyMenu(menu);
			PostMessageA(window, WM_NULL, 0, 0);
			if(selected) PostMessageA(window, WM_COMMAND, selected, 0);
		}
		rtrn 0;
	}
	rtrn CallWindowProcA(Desktop.Previous, window, message, wparam, lparam);
}
}

llc::err_t remoteDesktopAttach(SApplication & app) {
	HWND window = app.Framework.RootWindow.PlatformDetail.WindowHandle;
	if_zero_ve(-1, SetPropA(window, AppProperty, &app));
	Desktop.Previous = (WNDPROC)SetWindowLongPtrA(window, GWLP_WNDPROC, (LONG_PTR)desktopWindow);
	if_null_ve(-1, Desktop.Previous);
	Desktop.TaskbarCreated = RegisterWindowMessageA("TaskbarCreated");
	Desktop.Icon.hWnd = window;
	Desktop.Icon.uID = 1;
	Desktop.Icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
	Desktop.Icon.uCallbackMessage = TrayMessage;
	Desktop.Icon.hIcon = LoadIconA(0, IDI_APPLICATION);
	lstrcpynA(Desktop.Icon.szTip, WindowTitle, sizeof(Desktop.Icon.szTip));
	Desktop.Added = Shell_NotifyIconA(NIM_ADD, &Desktop.Icon) != FALSE;
	if(!Desktop.Added)
		warning_printf("LLC Remote notification icon unavailable; continuing without the shell integration.");
	rtrn 0;
}

llc::err_t remoteDesktopClose(SApplication & app) {
	if(Desktop.Added) Shell_NotifyIconA(NIM_DELETE, &Desktop.Icon);
	Desktop.Added = false;
	HWND window = app.Framework.RootWindow.PlatformDetail.WindowHandle;
	if(window && Desktop.Previous) SetWindowLongPtrA(window, GWLP_WNDPROC, (LONG_PTR)Desktop.Previous);
	if(window) RemovePropA(window, AppProperty);
	Desktop.Previous = 0;
	rtrn 0;
}
#else
llc::err_t remoteDesktopAttach(SApplication &) { rtrn 0; }
llc::err_t remoteDesktopClose(SApplication &) { rtrn 0; }
#endif

