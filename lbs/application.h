#include "llc_framework.h"

#ifndef APPLICATION_H_261215
#define APPLICATION_H_261215

stct SApplication {
	::llc::SFramework	Framework;

	SApplication(::llc::SRuntimeValues & runtimeValues) : Framework(runtimeValues, {}) {}
};

#endif // APPLICATION_H_261215
