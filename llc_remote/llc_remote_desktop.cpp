#include "llc_remote.h"
#include "llc_base64.h"
#include "llc_encoding.h"

#ifdef LLC_WINDOWS
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

namespace {

stct SDesktop {
	WNDPROC Previous = 0;
	NOTIFYICONDATAA Icon = {sizeof(NOTIFYICONDATAA)};
	HICON OwnedIcon = 0;
	UINT TaskbarCreated = 0;
	bool Added = false;
} Desktop;

cnst UINT TrayMessage = WM_APP + 42;
cnst UINT ToggleRemote = 1001, Quit = 1002;
cnst char AppProperty[] = "LLC.Remote.Application";
cnst char WindowTitle[] = "LLC Remote";
stxp ::llc::n2u2_c RemoteIconMetrics = {32, 32};
stxp ::llc::vcst_c RemoteIconBase64 =
	"IR4T/wAiHQ3/ACEcDP8AJSAQ/wAfGgn/ABMREP8VEA4M/wQeGQj/AR8aCf8BHhkI/wBHR0f/AFFRUf8AWFhY/wBERET/AFRUVP8AUFBQ/wBsbGz/AD8/P/8A"
	"PT09/wBERET/AFdXV/8AUVFR/wAdHR3/CRAODP8EFRIK/wAXFAz/ABgVDf8BFxQM/wAXFxb/FRAODP8EDw0L/wAQDgz/Hg8NC/8AEA4M/wAeGQr/AB8aCf8C"
	"SEQ2/wBFQDP/AGNfVP8AHxoJ/wIhHAz/ABAODP8FJCIh/wAoJyb/ASgmJf8AJiQj/wAoJiX/ACgnJv8CEA4M/wMPDQv/ABAODP8AHhkK/wAnIQv/ACAbCf8B"
	"RDkU/wAjHgr/ACAbCf8BPjQS/wAgGwn/ARAODP8FKSkp/wA0NDT/ACQkJP8AICAg/wUQDgz/Aw8NC/8AEA4M/wAdGQr/ACYgC/8AHxoJ/wEqIwz/ACIdCv8A"
	"HxoJ/wEtJg3/ACAbCf8AHxoJ/wAQDgz/BR0dHf8IEA4M/wMPDQv/ABAODP8AHRkK/wAmIAv/AB8aCf8ANy4Q/wAqIwz/ACIdCv8AHxoJ/wAuJw3/AC0mDf8A"
	"IBsJ/wAfGgn/ABAODP8FHR0d/wgQDgz/Aw8NC/8AEA4M/wAdGQr/ACYgC/8AIh0K/wAfGgn/ACojDP8AIh0K/wAkHgr/AB8aCf8AKyYP/wAFGCH/AAQYIf8B"
	"DB8n/wAPISr/ACU2Pv8ABBgh/wEdHR3/CBAODP8DDw0L/wAQDgz/AB0ZCv8AJiAL/wAfGgn/ASojDP8AIh0K/wAfGgn/ASsmEP8ABBkj/wAEFh//AQYjMf8A"
	"BRsm/wAEFh//AQgtQP8AHR0d/wgQDgz/Aw8NC/8AEA4M/wAeGQr/ACskDf8AIBsJ/wErJA3/ACkiDP8AIBsJ/wEsJg//AAUZI/8ABBcg/wEEGCH/AAUcJ/8A"
	"BBcg/wEEGCL/AB0dHf8IEA4M/wMPDQv/ABAODP8AHhoK/wAyKg//ACgiDP8BMioP/wAuJw3/ACgiDP8BMywR/wAFGiX/AAQYIf8AByY1/wAEGSP/AAUdKf8A"
	"BBgh/wAIL0L/AAQZI/8AHR0d/wgQDgz/Aw8NC/8AEA4M/wApIg7/ADsxEf8ANi0Q/wFnVh7/ADkvEP8ANi0Q/wFuXiL/AAUbJv8ABBkj/wAFGST/AAUaJP8A"
	"BR4q/wAEGSP/AQUaJf8AHR0d/wgQDgz/Aw8NC/8AEA4M/wAgGwv/ADkwEP8AMysP/wE7MhH/ADYtD/8AMysP/wE7MxP/AAYiMf8ADENe/wAGIC7/AAYhL/8A"
	"ByU0/wALPFT/AAYgLv8ABiEv/wAdHR3/CBAODP8DDw0L/wAQDgz/AB4ZCv8ALSYN/wAmIAv/AFZIGf8AMCgO/wApIwz/ACYgC/8AZlYd/wAwKhD/AAgqPP8A"
	"Byk5/wEIKTr/AAgsPv8AByk5/wEIKTv/AB0dHf8AU1NT/wI8PDz/AFNTU/8DEA4M/wMPDQv/ABAODP8AFBEL/wAUEQr/BhMRDP8ADEZj/wAGIzH/AQYjMv8A"
	"DENe/wAGIzH/AQYkMv8ACz9Z/wAGIzH/ABAODP8KDw0L/wAQDgz/CA8PDv8ABR4q/wAFHCf/AQcpOv8ABiAt/wAFHCf/AQo0Sv8ABiMw/wAFHCf/ABAODP8K"
	"Dw0L/wAQDgz/CA8PDf8AByY2/wAHJDP/AQclNf8AByg5/wAHJDP/AQclNf8ACCo7/wAHJDP/ABAODP8KDw0L/wAQDgz/CA8PDf8ACCk5/wAHJzb/AAo0Sf8A"
	"Byc3/wAIKjv/AAcnNv8ACzxU/wAHKDj/AAgsPf8AByc2/wAQDgz/Cg8NC/8AEA4M/wgPDw3/AAYfLP8ABR0o/wAFHSn/AAUeKv8ABiIv/wAFHSj/AQUeKv8A"
	"ByQy/wAFHSj/ABAODP8KDw0L/wAQDgz/CA8ODf8ABBQd/wkQDgz/Cg8NC/8AEA4M/x4PDQv/ABAODP8eDw0L/wAQDgz/Hg8NC/8AGxcK/wAQDgz/BBgXFv8A"
	"EA4M/wAbFwr/AxAODP8SDw0L/wAfGgn/ABMRD/8AFBIQ/wATEQ//ARAODP8AGxsa/wARDwz/ACEcDP8AHxoJ/wAiHQz/ACMeDf8AEQ8M/wAQDgz/EQ8NC/8A"
	"BRYe/wEGFh7/AAUWHv8CHBwb/wARDgz/AB4ZCf8DEQ4M/wAQDgz/EQ8NC/8ABhQc/wEFExv/AAYUHP8CGxsa/wARDgz/AB0ZCf8DEQ4M/wAQDgz/EQ8NC/8A"
	"EA4M/wUbGxr/ABAODf8ABBYf/wAGGCH/AQQWH/8ADw4N/wAQDgz/EQ8NC/8AEA4M/wURDw3/ABAODP8ABhMY/wMQDgz/EhQTEv8AEA4M/wYQDg3/AAQWH/8A"
	"Bhcg/wAGGCD/AB0dHf8BJiYm/wAhISH/ASMjI/8AHR0d/wIQDgz/ACEbC/8AHhkJ/wAfGgr/AB4ZCf8AFBEK/wAeGQn/ASEcDP8AHhkJ/wEYGBj/ABAODP8H"
	"DQ8P/wIbGxv/CBAODP8AGhYI/wAaFgn/AhMRCv8AGxYI/wAdGAj/AB4ZCv8AHRgI/wE=";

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
	::llc::au0_t iconRLE = {};
	if_fail_fe(::llc::base64Decode(RemoteIconBase64, iconRLE));
	::llc::apod<::llc::bgra> iconPixels = {};
	if_fail_fe(::llc::rleDecode(iconRLE.as<::llc::u0_c>(), iconPixels));
	if_true_fef(iconPixels.size() != RemoteIconMetrics.x * RemoteIconMetrics.y
		, "Decoded LLC Remote icon has %u pixels; expected %u."
		, iconPixels.size(), RemoteIconMetrics.x * RemoteIconMetrics.y
		);
	BITMAPINFO bitmapInfo = {};
	bitmapInfo.bmiHeader = {sizeof(BITMAPINFOHEADER)};
	bitmapInfo.bmiHeader.biWidth = RemoteIconMetrics.x;
	bitmapInfo.bmiHeader.biHeight = -(LONG)RemoteIconMetrics.y;
	bitmapInfo.bmiHeader.biPlanes = 1;
	bitmapInfo.bmiHeader.biBitCount = 32;
	bitmapInfo.bmiHeader.biCompression = BI_RGB;
	bitmapInfo.bmiHeader.biSizeImage = iconPixels.byte_count();
	void * iconBits = {};
	HBITMAP iconColor = CreateDIBSection(0, &bitmapInfo, DIB_RGB_COLORS, &iconBits, 0, 0);
	if_null_ve(-1, iconColor);
	memcpy(iconBits, iconPixels.begin(), iconPixels.byte_count());
	::llc::astatic<::llc::u0_t, 128> iconMaskBits = {};
	HBITMAP iconMask = CreateBitmap(RemoteIconMetrics.x, RemoteIconMetrics.y, 1, 1, iconMaskBits.begin());
	if(!iconMask) {
		DeleteObject(iconColor);
		rtrn -1;
	}
	ICONINFO iconInfo = {TRUE, 0, 0, iconMask, iconColor};
	Desktop.OwnedIcon = CreateIconIndirect(&iconInfo);
	DeleteObject(iconMask);
	DeleteObject(iconColor);
	if_null_ve(-1, Desktop.OwnedIcon);
	Desktop.Icon.hIcon = Desktop.OwnedIcon;
	SendMessageA(window, WM_SETICON, ICON_SMALL, (LPARAM)Desktop.OwnedIcon);
	SendMessageA(window, WM_SETICON, ICON_BIG, (LPARAM)Desktop.OwnedIcon);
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
	if(window && Desktop.OwnedIcon) {
		SendMessageA(window, WM_SETICON, ICON_SMALL, 0);
		SendMessageA(window, WM_SETICON, ICON_BIG, 0);
	}
	if(Desktop.OwnedIcon) DestroyIcon(Desktop.OwnedIcon);
	Desktop.OwnedIcon = 0;
	Desktop.Icon.hIcon = 0;
	if(window && Desktop.Previous) SetWindowLongPtrA(window, GWLP_WNDPROC, (LONG_PTR)Desktop.Previous);
	if(window) RemovePropA(window, AppProperty);
	Desktop.Previous = 0;
	rtrn 0;
}
#else
llc::err_t remoteDesktopAttach(SApplication &) { rtrn 0; }
llc::err_t remoteDesktopClose(SApplication &) { rtrn 0; }
#endif

