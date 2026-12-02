#include "llc_aobj_pobj.h"
#include "llc_string.h"

#ifndef LLD_CORE_H
#define LLD_CORE_H

namespace lld {
    struct SStep {
        llc::string Name;
        llc::string Tool;
        llc::string Arguments;
        llc::string WorkingDirectory;
        llc::string OutputLog;
    };

    struct SPlan {
        llc::aobj<SStep> Steps;
        llc::u2_t NextStep = 0;
        llc::s2_t LastExitCode = 0;
    };

    llc::err_t planLoad(llc::vcst_t filename, SPlan & plan);
    llc::err_t stepRun(const SStep & step, llc::s2_t & exitCode);
}

#endif
