#include "lld_core.h"
#include "llc_app_impl.h"
#include "llc_cstring.h"
#include "llc_file.h"
#include "llc_framework.h"
#include "llc_gui.h"
#include "llc_runtime.h"
#include "llc_window.h"
#include <atomic>
#include <thread>

static constexpr llc::u2_t VISIBLE_STEPS = 12;

struct SApplication {
    llc::SFramework Framework;
    lld::SPlan Plan;
    llc::astcid<VISIBLE_STEPS> StepControls = {};
    llc::cid_t Title = llc::CID_INVALID;
    llc::cid_t Status = llc::CID_INVALID;
    llc::cid_t Preview = llc::CID_INVALID;
    llc::cid_t Run = llc::CID_INVALID;
    llc::cid_t Exit = llc::CID_INVALID;
    llc::astsc_t<256> StatusText = {};
    std::thread Worker;
    std::atomic<bool> Running = false;
    std::atomic<llc::err_t> RunResult = -1;
    std::atomic<llc::s2_t> ExitCode = -1;

    SApplication(llc::SRuntimeValues & runtime) : Framework(runtime, {}) {}
};

static llc::err_t controlAdd(SApplication & app, llc::cid_t & id, llc::vcst_t label, llc::rect2s1_t area) {
    id = llc::controlCreate(*app.Framework.GUI);
    if_true_fe(id < 0);
    llc::SGUI & gui = *app.Framework.GUI;
    gui.Controls.Placement[id].Area = area;
    gui.Controls.Placement[id].Border = {2, 2, 2, 2};
    gui.Controls.Placement[id].Margin = {2, 2, 2, 2};
    gui.Controls.Text[id].Text = label;
    gui.Controls.Text[id].FontSelected = 7;
    gui.Controls.Text[id].Align = llc::ALIGN_CENTER_LEFT;
    return 0;
}

static llc::err_t statusSet(SApplication & app, llc::vcst_t message) {
    return llc::controlTextSet(*app.Framework.GUI, app.Status, message);
}

static llc::err_t stepsRefresh(SApplication & app) {
    llc::SGUI & gui = *app.Framework.GUI;
    const llc::u2_t visibleStep = app.Plan.NextStep == app.Plan.Steps.size() && app.Plan.NextStep
        ? app.Plan.NextStep - 1 : app.Plan.NextStep;
    const llc::u2_t first = (visibleStep / VISIBLE_STEPS) * VISIBLE_STEPS;
    for(llc::u2_t i = 0; i < VISIBLE_STEPS; ++i) {
        const llc::u2_t index = first + i;
        if_fail_fe(llc::controlTextSet(gui, app.StepControls[i], index < app.Plan.Steps.size() ? llc::vcst_t{app.Plan.Steps[index].Name} : llc::vcst_t{}));
        gui.Controls.SetSelected(app.StepControls[i], index < app.Plan.NextStep);
    }
    return 0;
}

llc::err_t setup(SApplication & app) {
    llc::SWindow & window = app.Framework.RootWindow;
    window.Size = {1100, 700};
    if_null_ve(-1, window.BackBuffer.create());
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
    llc::SRasterFontManager fonts = {};
    if_fail_fe(llc::rasterFontDefaults(fonts));
    app.Framework.GUI->Fonts = fonts.Fonts;
    if_fail_fe(controlAdd(app, app.Title, "LLD | DIRECT TOOL STEPS", {{24, 20}, {800, 42}}));
    if_fail_fe(controlAdd(app, app.Status, "Loading lld_plan.json", {{24, 76}, {1030, 54}}));
    if_fail_fe(controlAdd(app, app.Preview, "Tool output will appear here", {{24, 580}, {1030, 28}}));
    if_fail_fe(controlAdd(app, app.Run, "RUN NEXT", {{24, 610}, {180, 52}}));
    if_fail_fe(controlAdd(app, app.Exit, "EXIT", {{220, 610}, {140, 52}}));
    for(llc::u2_t i = 0; i < VISIBLE_STEPS; ++i)
        if_fail_fe(controlAdd(app, app.StepControls[i], "", {{24, (llc::s1_t)(146 + i * 36)}, {1030, 32}}));
    if(0 > lld::planLoad("lld_plan.json", app.Plan)) {
        if_fail_fe(statusSet(app, "No valid lld_plan.json in the working directory"));
    }
    else {
        if_fail_fe(statusSet(app, app.Plan.Steps.size() ? llc::vcst_t{"Ready. Select RUN NEXT to execute one tool."} : llc::vcst_t{"Plan has no steps."}));
        if_fail_fe(stepsRefresh(app));
    }
    return llc::guiUpdateMetrics(*app.Framework.GUI, window.Size, false);
}

llc::err_t cleanup(SApplication & app) {
    if(app.Worker.joinable()) app.Worker.join();
    return llc::mainWindowDestroy(app.Framework.RootWindow);
}

llc::err_t update(SApplication & app, bool systemRequestedExit) {
    if(systemRequestedExit || app.Framework.RootWindow.Closed)
        return llc::APPLICATION_STATE_EXIT;
    const llc::err_t frameworkResult = llc::updateFramework(app.Framework);
    if(frameworkResult) return frameworkResult;
    llc::SGUI & gui = *app.Framework.GUI;
    if(gui.Controls.IsAction(app.Exit)) return llc::APPLICATION_STATE_EXIT;
    if(gui.Controls.IsAction(app.Run) && !app.Worker.joinable() && app.Plan.NextStep < app.Plan.Steps.size()) {
        const llc::u2_t stepIndex = app.Plan.NextStep;
        const lld::SStep & step = app.Plan.Steps[stepIndex];
        app.Running = true;
        app.RunResult = -1;
        app.ExitCode = -1;
        app.Worker = std::thread([&app, stepIndex] {
            llc::s2_t code = -1;
            app.RunResult = lld::stepRun(app.Plan.Steps[stepIndex], code);
            app.ExitCode = code;
            app.Running = false;
        });
        if_fail_fe(statusSet(app, step.Name));
    }
    if(app.Worker.joinable() && !app.Running) {
        app.Worker.join();
        const lld::SStep & step = app.Plan.Steps[app.Plan.NextStep];
        const llc::err_t runResult = app.RunResult;
        const llc::s2_t exitCode = app.ExitCode;
        app.Plan.LastExitCode = exitCode;
        llc::string output = {};
        if(0 <= llc::fileToMemory(step.OutputLog, output, 240) && output.size()) {
            if_fail_fe(llc::controlTextSet(gui, app.Preview, output));
        }
        else {
            if_fail_fe(llc::controlTextSet(gui, app.Preview, step.OutputLog));
        }
        if(0 > runResult) {
            if_fail_fe(statusSet(app, "Tool launch failed. Check tool path and output log."));
        }
        else if(exitCode) {
            const llc::err_t length = llc::sprintf_s(app.StatusText.Storage, "Tool failed with exit code %d. Next step is stopped.", exitCode);
            if_fail_fe(length);
            if_fail_fe(statusSet(app, {app.StatusText.Storage, (llc::u2_t)length}));
        }
        else {
            ++app.Plan.NextStep;
            if_fail_fe(stepsRefresh(app));
            if_fail_fe(statusSet(app, app.Plan.NextStep == app.Plan.Steps.size() ? llc::vcst_t{"All steps succeeded."} : llc::vcst_t{"Step succeeded. Run the next tool."}));
        }
    }
    llc::sleep(1);
    return 0;
}

llc::err_t draw(SApplication & app) {
    llc::SWindow & window = app.Framework.RootWindow;
    if(window.NoDraw) return 0;
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(window.BackBuffer->Color.View.fill(llc::SColorBGRA{20, 20, 24}));
    return llc::guiDraw(*app.Framework.GUI, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLD")
