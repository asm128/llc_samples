#include "ssiege_server.h"
#include "ssiege_event_args.h"

using ::llc::get_value_namep, ::llc::get_enum_namep, ::llc::failed;
LLC_USING_TYPEINT();

llc::err_t	ssg::ssiegeServerUpdate		(::ssg::SSiegeServer & app, double lastTimeSeconds, const ::llc::pobj<::llc::SInput> & inputState, ::llc::vpobj<::llc::SEventSystem> systemEvents) { 
	if_fail_fe(::ssg::ssiegeUpdate(app, lastTimeSeconds, inputState, systemEvents, [&app](::llc::pobj<::ssg::EventSSiege> & _eventToProcess, ::llc::apobj<::ssg::EventSSiege> & outputEvents) {
		if(!_eventToProcess)
			return false;

		const ::ssg::EventSSiege	& eventToProcess		= *_eventToProcess;
		info_printf("%s", ::llc::get_value_namep(eventToProcess.Type));

		llc::err_t			result			= 0; 
		switch(eventToProcess.Type) {
		CASE_SSG_EVENT(result, app, WORLD_EVENT, outputEvents); 
		CASE_SSG_EVENT(result, app, WORLD_ADMIN, outputEvents); 
		CASE_SSG_EVENT(result, app, ACT_SAILING, outputEvents); 
		CASE_SSG_EVENT(result, app, ACTION_CHAR, outputEvents); 
		CASE_SSG_EVENT(result, app, ACT_ENGINES, outputEvents); 
		CASE_SSG_EVENT(result, app, ACT_AIRSHIP, outputEvents); 
		CASE_SSG_EVENT(result, app, ACT_WHEELED, outputEvents); 
		CASE_SSG_EVENT(result, app, CLIENT_ASKS, outputEvents); 
		CASE_SSG_EVENT(result, app, WORLD_SETUP, outputEvents); 
		CASE_SSG_EVENT(result, app, WORLD_VALUE, outputEvents); 		default: 
			llc_warning_unhandled_value(eventToProcess.Type);
			break;
		}
		return bool(result == 1);
	})); 
	return 0; 
}

llc::err_t	ssg::handleACTION_CHAR		(::ssg::SSiegeServer & app, const ::ssg::EViewMe & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)app; 
	const ::ssg::SArgsEvent	& eventArgs		= *(const ::ssg::SArgsEvent*)gameEvent.Data.begin();
	::ssg::printArgsEvent(eventArgs);
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Walk	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Turn	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Rush	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Hide	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Dash	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Jump	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Duck	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Warp	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Pick	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Grab	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Wear	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Use		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Spawn	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Shoot	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Throw	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::ACTION_CHAR_Sleep	: llc_enum_valued_warning(gameEvent.Type); break;
	} 
	return 0; 
}

llc::err_t	ssg::handleWORLD_ADMIN		(::ssg::SSiegeServer & app, const ::ssg::EViewAdminWorld & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)app; 
	const ::ssg::SArgsEvent	& eventArgs		= *(const ::ssg::SArgsEvent*)gameEvent.Data.begin();
	::ssg::printArgsEvent(eventArgs);
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Create	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Rename	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Delete	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Locate	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Rotate	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Resize	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Reskin	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Relocate: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_ADMIN_Generate: llc_enum_valued_warning(gameEvent.Type); break;
	} 
	return 0; 
}

llc::err_t	ssg::handleWORLD_EVENT		(::ssg::SSiegeServer & app, const ::ssg::EViewWorld & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)app; 
	const ::ssg::SArgsEvent	& eventArgs		= *(const ::ssg::SArgsEvent*)gameEvent.Data.begin();
	::ssg::printArgsEvent(eventArgs);
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Rain			: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Thunderstorm	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Earthquake		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Tornado			: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Wave			: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Lightning		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Wildfire		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_EVENT_Flood			: llc_enum_valued_warning(gameEvent.Type); break;
	} 
	return 0; 
}

llc::err_t	ssg::handleCLIENT_ASKS		(::ssg::SSiegeServer & app, const ::ssg::EViewClient & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)app; 
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::CLIENT_ASKS_Quit: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::CLIENT_ASKS_Join: llc_enum_valued_warning(gameEvent.Type);
		info_printf("gameEvent.Data(%u)=:%.*s.", gameEvent.Data.size(), LLC_VIEW_ARGS(gameEvent.Data));
		break;
	} 
	return 0; 
}

llc::err_t	ssg::handleWORLD_SETUP		(::ssg::SSiegeServer & world, const ::ssg::EViewWorldSetup & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)world; 
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::WORLD_SETUP_Seed		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_SETUP_MaxPlayers	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_SETUP_BlockSize	: llc_enum_valued_warning(gameEvent.Type); break;
	}
	return 0;
}

llc::err_t	ssg::handleWORLD_VALUE		(::ssg::SSiegeServer & world, const ::ssg::EViewWorldValue & gameEvent, ::llc::apobj<::ssg::EventSSiege> & outputEvents) { 
	(void)outputEvents; (void)world; 
	switch(gameEvent.Type) { 
	default: llc_warning_unhandled_value(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_TimeCreated				: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_TimeOffset				: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_DaylightOffsetMinutes	: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_DaylightRatioExtra		: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_TimeLastSaved			: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_WorldSize				: llc_enum_valued_warning(gameEvent.Type); break;
	case ::ssg::WORLD_VALUE_TimeScale				: llc_enum_valued_warning(gameEvent.Type); break;
	}
	return 0;
}
