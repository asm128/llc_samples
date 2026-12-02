#include "lld_core.h"
#include "llc_file.h"
#include <cstdio>

int main() {
    lld::SPlan plan = {};
    if(0 > lld::planLoad("lld_plan.json", plan) || 2 != plan.Steps.size())
        return 1;
    llc::s2_t exitCode = -1;
    if(0 > lld::stepRun(plan.Steps[0], exitCode) || 0 != exitCode)
        return 2;
    llc::string output = {};
    if(0 > llc::fileToMemory(plan.Steps[0].OutputLog, output) || 0 == output.size())
        return 3;
    if(0 > lld::stepRun(plan.Steps[1], exitCode) || 0 == exitCode)
        return 4;
    std::printf("direct-tool steps: success output=%u bytes; failure exit=%d\n", output.size(), exitCode);
    return 0;
}
