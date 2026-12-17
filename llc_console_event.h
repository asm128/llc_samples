#pragma once
#include "llc_event.h"

namespace llc
{
GDEFINE_ENUM_TYPE(SAMPLE_CONSOLE_EVENT, u0_t);
GDEFINE_ENUM_VALUE(SAMPLE_CONSOLE_EVENT, Input, 5);
GDEFINE_ENUM_VALUE(SAMPLE_CONSOLE_EVENT, Output, 6);

inline err_t sampleConsoleEventSave(SEvent<SAMPLE_CONSOLE_EVENT> & event, SAMPLE_CONSOLE_EVENT type, vcu0_t data) {
	event.Type = type;
	return event.Data.append(data);
}
}
