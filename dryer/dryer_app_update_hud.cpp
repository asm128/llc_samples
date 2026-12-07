#include "dryer_app.h"

usns llc;

sttc void							timeFormat				(::llc::vstr_t output)		{
	sttc constexpr cnst ::llc::sc_t		* month_names[]			= {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	time_t									rawtime					= {};
    time ( &rawtime );
#ifndef LLC_WINDOWS
    tm										timeInfo				= *localtime(&rawtime);
#else
	tm										timeInfo				= {};
	localtime_s(&timeInfo, &rawtime);
#endif
	memset(output.begin(), 0, output.size());
	snprintf(output.begin(), output.size() - 1, "%s %i | %i:%.2i", month_names[timeInfo.tm_mon], timeInfo.tm_mday, timeInfo.tm_hour, timeInfo.tm_min);
}

template <typename _tScreen>
sttc ::llc::err_t				updateIcon				(::llc::SGUI & gui, _tScreen & screen, ::llc::s2_t idControl, ::llc::b8_t isOn) {
	cnst ::llc::cid_t						controlIndex			= screen.ControlIds[idControl];
	::dry::SControlImages					& icons					= screen.ControlIcons[idControl];
	if(-1 != controlIndex)
		gui.Controls.Views[controlIndex] = isOn ? icons.On.View : icons.Off.View;
	return 0;
}

llc::err_t dry::updateScreenHUD	(::dry::SApplication & app) {
	::llc::SGUI								& gui					= *app.Framework.GUI;
	::llc::sc_t						bufferTime	[64]		= {};
	::timeFormat(bufferTime);
	if(::llc::vcst_t{bufferTime} != ::llc::vcst_t{app.TimeString.Storage}) {
		::llc::memcpy_s(app.TimeString.Storage, bufferTime);
		if_fail_e(::llc::failed(::llc::controlTextSet(gui.Controls, app.Screens.HUD.ControlIds[::dry::SCREEN_CONTROL_HUD_CALENDAR], app.TimeString.Storage)));
	}
	if_fail_e(::llc::failed(::updateIcon(gui, app.Screens.HUD , ::dry::SCREEN_CONTROL_HUD_DOOR		, app.Dryer.State.DoorClosed)));
	if_fail_e(::llc::failed(::updateIcon(gui, app.Screens.HUD , ::dry::SCREEN_CONTROL_HUD_ETHERNET	, app.Comms.Ethernet		)));
	if_fail_e(::llc::failed(::updateIcon(gui, app.Screens.HUD , ::dry::SCREEN_CONTROL_HUD_WIFI		, app.Comms.WiFi			)));
	if_fail_e(::llc::failed(::updateIcon(gui, app.Screens.HUD , ::dry::SCREEN_CONTROL_HUD_RFID		, app.Comms.RFID			)));
	if_fail_e(::llc::failed(::updateIcon(gui, app.Screens.HUD , ::dry::SCREEN_CONTROL_HUD_SERIAL	, false					)));
	return 0;
}
