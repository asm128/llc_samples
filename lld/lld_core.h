#include "llc_aobj_pobj.h"
#include "llc_string.h"

#ifndef LLD_CORE_H
#define LLD_CORE_H

namespace lld {
    struct SProject {
        llc::string Name;
        llc::aobj<llc::string> Files;
        llc::aobj<llc::string> Dependencies;
    };
    struct SPackage {
        llc::string Name;
        llc::aobj<SProject> Projects;
    };
    struct SBundle {
        llc::string Name;
        llc::aobj<SPackage> Packages;
    };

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
    llc::err_t bundleLoad(llc::vcst_t filename, SBundle & bundle);
    llc::err_t stepRun(const SStep & step, llc::s2_t & exitCode);
}

#endif
