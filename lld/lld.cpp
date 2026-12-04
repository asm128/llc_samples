#include "lld_core.h"
#include "llc_ide.h"
#include "llc_app_impl.h"
#include "llc_cstring.h"
#include "llc_file.h"
#include "llc_framework.h"
#include "llc_gui.h"
#include "llc_runtime.h"
#include "llc_window.h"
#include "llc_args.h"
#include "llc_gui_control_list.h"
#include "llc_process_broker.h"
#include "llc_string_compose.h"
#include <atomic>
#include <thread>
#include <climits>

static constexpr llc::u2_t VISIBLE_STEPS = 12;
static constexpr llc::u2_t CONSOLE_ROWS = 9;

struct SConsoleWork {
    llc::SProcessBrokerJob Job = {};
    std::atomic<int> Status = 0;
};

struct SApplication {
    llc::SFramework Framework;
    SSampleGUIViewport Browser;
    llc::img8bgra ClientImages[SAMPLE_GUI_VIEWPORT_COUNT] = {};
    llc::u2_t FrameIndex = 0;
    lld::SPlan Plan;
    lld::SBundle Bundle;
    llc::aobj<llc::string> TreeRows = {};
    llc::u2_t TreeOffset = 0;
    llc::astcid<VISIBLE_STEPS> FileControls = {};
    llc::astcid<VISIBLE_STEPS> StepControls = {};
    llc::cid_t Title = llc::CID_INVALID;
    llc::cid_t Status = llc::CID_INVALID;
    llc::cid_t Preview = llc::CID_INVALID;
    llc::cid_t Run = llc::CID_INVALID;
    llc::cid_t TreePrevious = llc::CID_INVALID;
    llc::cid_t TreeNext = llc::CID_INVALID;
    llc::cid_t Exit = llc::CID_INVALID;
    llc::astsc_t<256> StatusText = {};
    llc::string OutputPreview = {};
    llc::SInputBox ConsoleInput = {};
    llc::astcid<CONSOLE_ROWS> ConsoleControls = {};
    llc::aobj<llc::string> ConsoleLines = {};
    std::shared_ptr<SConsoleWork> PendingConsole = {};
    std::thread Worker;
    std::atomic<bool> Running = false;
    std::atomic<llc::err_t> RunResult = -1;
    std::atomic<llc::s2_t> ExitCode = -1;
    bool BuildRequested = false;

    SApplication(llc::SRuntimeValues & runtime) : Framework(runtime, {}), Browser(Framework.RootWindow, *Framework.GUI) {
        if_fail_e(llc::rasterFontDefaults(Browser.Engine.Scene->Graphics->Fonts));
    }
};

static llc::err_t consoleRowsRefresh(SApplication & app) {
    const llc::u2_t first = app.ConsoleLines.size() > app.ConsoleControls.size() ? app.ConsoleLines.size() - app.ConsoleControls.size() : 0;
    return llc::view<llc::cid_t>{app.ConsoleControls}.enumerate([&app, first](llc::u2_t i, llc::cid_t & id) -> llc::err_t {
        const bool visible = first + i < app.ConsoleLines.size();
        app.Framework.GUI->Controls.SetHidden(id, !visible);
        if(visible) {
            llc::vcst_t line = app.ConsoleLines[first + i];
            const llc::u2_t columns = llc::guiViewportTextColumns(*app.Framework.GUI, id);
            if_fail_fe(line.slice(line, 0, llc::min(line.size(), columns)));
            if_fail_fe(llc::controlTextSet(*app.Framework.GUI, id, line));
            if_fail_fe(app.Framework.GUI->Controls.TextState[id].resize(line.size(), llc::STextState{}));
        }
        return 0;
    });
}

static llc::err_t consoleWrite(SApplication & app, llc::vcst_t message) {
    llc::string & line = app.ConsoleLines[app.ConsoleLines.push_back({})];
    if_fail_fe(llc::append_strings(line, message));
    if(app.ConsoleLines.size() > 512)
        if_fail_fe(app.ConsoleLines.remove(0));
    return consoleRowsRefresh(app);
}

static llc::err_t consoleOutputAppend(SApplication & app, llc::vcu0_t output) {
    llc::vcst_t remaining = {(const char*)output.begin(), llc::min(output.size(), (llc::u2_t)(64 * 1024))};
    while(remaining.size()) {
        llc::vcst_t line = {}, next = {};
        const llc::err_t found = llc::split('\n', remaining, line, next);
        if(line.size() && line[line.size() - 1] == '\r')
            if_fail_fe(line.slice(line, 0, line.size() - 1));
        if_fail_fe(consoleWrite(app, line));
        remaining = found < 0 ? llc::vcst_t{} : next;
    }
    return 0;
}

static llc::err_t consoleBrokerRun(SApplication & app, llc::vcst_t command) {
    if(app.PendingConsole) return consoleWrite(app, "Previous command is still running.");
    app.PendingConsole = std::make_shared<SConsoleWork>();
    llc::SProcessBrokerJob & job = app.PendingConsole->Job;
#if defined(_WIN32)
    char systemDirectory[MAX_PATH] = {};
    const UINT directoryLength = ::GetSystemDirectoryA(systemDirectory, llc::size(systemDirectory));
    if_zero_fe(directoryLength && directoryLength < llc::size(systemDirectory));
    if_fail_fe(llc::pathNameCompose(llc::vcst_t{systemDirectory, directoryLength}, "cmd.exe", job.CommandLineApp));
    job.CommandLine = "cmd.exe /Q /D";
#else
    job.CommandLineApp = "/bin/sh";
    job.CommandLine = "sh -s";
#endif
    llc::as0_t environment = {};
    llc::aobj<llc::vcst_t> environmentViews = {};
    if_fail_fe(llc::viewsFromEnvp(environmentViews, environ));
    if_fail_fe(llc::environmentBlock(environment, environmentViews));
    if_fail_fe(job.Request.append(llc::vcu0_t{(const llc::u0_t*)environment.begin(), environment.size()}));
#if defined(_WIN32)
    llc::string directoryCommand = {};
    if_fail_fe(llc::append_strings(directoryCommand, "cd /D \"", app.Browser.FolderPath, "\"\r\n"));
    if_fail_fe(job.Request.append(llc::vcu0_t{(const llc::u0_t*)directoryCommand.begin(), directoryCommand.size()}));
#endif
    if_fail_fe(job.Request.append(llc::vcu0_t{(const llc::u0_t*)command.begin(), command.size()}));
#if defined(_WIN32)
    static constexpr char tail[] = "\r\nexit\r\n";
#else
    static constexpr char tail[] = "\nexit\n";
#endif
    if_fail_fe(job.Request.append(llc::vcu0_t{(const llc::u0_t*)tail, llc::size(tail) - 1}));
    std::shared_ptr<SConsoleWork> work = app.PendingConsole;
    std::thread([work] {
        const llc::err_t result = llc::processBrokerRun(work->Job);
        work->Status.store(llc::failed(result) ? -1 : 1, std::memory_order_release);
    }).detach();
    llc::string prompt = {};
    if_fail_fe(llc::append_strings(prompt, app.Browser.FolderPath, "> ", command));
    if_fail_fe(consoleWrite(app, prompt));
    return consoleWrite(app, "Command running...");
}

static llc::err_t consoleUpdate(SApplication & app) {
    if(app.PendingConsole && app.PendingConsole->Status.load(std::memory_order_acquire)) {
        std::shared_ptr<SConsoleWork> completed = app.PendingConsole;
        app.PendingConsole.reset();
        if_fail_fe(consoleOutputAppend(app, completed->Job.Response));
        if_fail_fe(consoleOutputAppend(app, completed->Job.ErrorOutput));
        if(completed->Status.load(std::memory_order_relaxed) < 0) {
            if_fail_fe(consoleWrite(app, "Process launch failed."));
        }
        else {
            if_fail_fe(consoleWrite(app, "Command complete."));
        }
    }
    return 0;
}

static llc::err_t consoleSetup(SApplication & app) {
    llc::SGUI & gui = *app.Framework.GUI;
    llc::vcst_t labels[CONSOLE_ROWS] = {};
    llc::SControlPlacement row = {};
    row.Area.Size = {0, 21};
    row.Margin = {3, 1, 3, 1};
    const llc::cid_t target = app.Browser.Viewports[2].IdControls[llc::VIEWPORT_CONTROL_TARGET];
    if_fail_fe(llc::guiCreateControlList(gui, llc::DIRECTION_DOWN, {labels, llc::size(labels)}, target, row, llc::ALIGN_CENTER_LEFT, app.ConsoleControls));
    if_fail_fe(llc::view<llc::cid_t>{app.ConsoleControls}.for_each([&gui](const llc::cid_t & id) -> llc::err_t {
        gui.Controls.Text[id].FontSelected = 7;
        gui.Controls.Draw[id].UseNewPalettes = true;
        return 0;
    }));
    if_fail_fe(llc::inputBoxCreate(app.ConsoleInput, gui, target));
    app.ConsoleInput.MaxLength = 4096;
    app.ConsoleInput.Edit(gui, true);
    gui.Controls.SetHidden(app.ConsoleInput.VirtualKeyboard.IdRoot, true);
    gui.Controls.Placement[app.ConsoleInput.IdRoot].Area = {{5, 395}, {340, 26}};
    gui.Controls.Placement[app.ConsoleInput.IdText].Area.Size = {334, 22};
    gui.Controls.Text[app.ConsoleInput.IdText].Align = llc::ALIGN_CENTER_LEFT;
    gui.Controls.Text[app.ConsoleInput.IdText].FontSelected = 7;
    gui.Controls.Draw[app.ConsoleInput.IdRoot].UseNewPalettes = true;
    gui.Controls.Draw[app.ConsoleInput.IdText].UseNewPalettes = true;
    return consoleWrite(app, "Console ready. Enter a command below.");
}

static llc::err_t controlAdd(SApplication & app, llc::cid_t & id, llc::vcst_t label, llc::rect2s1_t area) {
    id = llc::controlCreate(*app.Framework.GUI);
    if_true_fe(id < 0);
    llc::SGUI & gui = *app.Framework.GUI;
    gui.Controls.Draw[id].UseNewPalettes = true;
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

static llc::err_t filesRefresh(SApplication & app) {
    llc::SGUI & gui = *app.Framework.GUI;
    for(llc::u2_t i = 0; i < VISIBLE_STEPS; ++i) {
        const llc::u2_t row = app.TreeOffset + i;
        if_fail_fe(llc::controlTextSet(gui, app.FileControls[i], row < app.TreeRows.size() ? llc::vcst_t{app.TreeRows[row]} : llc::vcst_t{}));
    }
    return 0;
}

static llc::err_t treeBuild(SApplication & app) {
    app.TreeRows.clear();
    for(const lld::SPackage & package : app.Bundle.Packages) {
        llc::string row = {};
        if_fail_fe(llc::append_strings(row, package.Name));
        if_fail_fe(app.TreeRows.push_back(row));
        for(const lld::SProject & project : package.Projects) {
            row.clear();
            if_fail_fe(llc::append_strings(row, "  ", project.Name));
            if_fail_fe(app.TreeRows.push_back(row));
            for(const llc::string & file : project.Files) {
                row.clear();
                if_fail_fe(llc::append_strings(row, "    ", file));
                if_fail_fe(app.TreeRows.push_back(row));
            }
            for(const llc::string & dependency : project.Dependencies) {
                row.clear();
                if_fail_fe(llc::append_strings(row, "    depends: ", dependency));
                if_fail_fe(app.TreeRows.push_back(row));
            }
        }
    }
    return filesRefresh(app);
}

llc::err_t setup(SApplication & app) {
    llc::SWindow & window = app.Framework.RootWindow;
    window.Size = {1920, 900};
    if_null_ve(-1, window.BackBuffer.create());
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    if_fail_fe(llc::mainWindowCreate(window, app.Framework.RuntimeValues.PlatformDetail, window.Input));
    if_fail_fe(sampleGUIViewportSetup(app.Browser));
    if_fail_fe(consoleSetup(app));
    llc::SRasterFontManager fonts = {};
    if_fail_fe(llc::rasterFontDefaults(fonts));
    app.Framework.GUI->Fonts = fonts.Fonts;
    if_fail_fe(controlAdd(app, app.Title, "LLD | PROJECT / DEBUG / BUILD", {{1280, 20}, {600, 42}}));
    if_fail_fe(controlAdd(app, app.Status, "Loading lld_plan.json", {{1280, 76}, {600, 54}}));
    if_fail_fe(controlAdd(app, app.Preview, "Tool output will appear here", {{24, 740}, {1230, 40}}));
    if_fail_fe(controlAdd(app, app.Run, "RUN BUILD", {{1280, 620}, {180, 52}}));
    if_fail_fe(controlAdd(app, app.Exit, "EXIT", {{1480, 620}, {140, 52}}));
    if_fail_fe(controlAdd(app, app.TreePrevious, "FILES UP", {{1280, 580}, {135, 32}}));
    if_fail_fe(controlAdd(app, app.TreeNext, "FILES DOWN", {{1430, 580}, {150, 32}}));
    for(llc::u2_t i = 0; i < VISIBLE_STEPS; ++i) {
        if_fail_fe(controlAdd(app, app.FileControls[i], "", {{1280, (llc::s1_t)(146 + i * 36)}, {280, 32}}));
        if_fail_fe(controlAdd(app, app.StepControls[i], "", {{1580, (llc::s1_t)(146 + i * 36)}, {300, 32}}));
    }
    if(0 > lld::bundleLoad("lld_bundle.json", app.Bundle)) {
        if_fail_fe(llc::controlTextSet(*app.Framework.GUI, app.FileControls[0], "No valid lld_bundle.json"));
    }
    else {
        if_fail_fe(llc::controlTextSet(*app.Framework.GUI, app.Title, app.Bundle.Name));
        if_fail_fe(treeBuild(app));
    }
    if(0 > lld::planLoad("lld_plan.json", app.Plan)) {
        if_fail_fe(statusSet(app, "No valid lld_plan.json in the working directory"));
    }
    else {
        if_fail_fe(statusSet(app, app.Plan.Steps.size() ? llc::vcst_t{"Ready. Select RUN BUILD to execute the plan."} : llc::vcst_t{"Plan has no steps."}));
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
    const llc::err_t browserResult = sampleGUIViewportUpdate(app.Browser, false, app.Framework.FrameInfo.Seconds.LastFrame);
    if(browserResult) return browserResult;
    llc::SGUI & gui = *app.Framework.GUI;
    if_fail_fe(consoleUpdate(app));
    if(!app.Browser.RenameInput.Editing) {
        llc::acid controls = {};
        if_fail_fe(llc::guiGetProcessableControls(gui, controls));
        const llc::err_t consoleInput = app.ConsoleInput.Update(gui, app.ConsoleInput.VirtualKeyboard, app.Framework.RootWindow.EventQueue, controls);
        if_fail_fe(consoleInput);
        if(consoleInput == INT_MAX && app.ConsoleInput.Text.size()) {
            llc::string command = app.ConsoleInput.Text;
            if(command == "clear") {
                if_fail_fe(app.ConsoleLines.clear());
                if_fail_fe(consoleRowsRefresh(app));
            }
            else if(command == "pwd") {
                if_fail_fe(consoleWrite(app, app.Browser.FolderPath));
            }
            else {
                if_fail_fe(consoleBrokerRun(app, command));
            }
            if_fail_fe(app.ConsoleInput.SetText(gui, {}));
        }
    }
    if(gui.Controls.IsAction(app.Exit)) return llc::APPLICATION_STATE_EXIT;
    if(gui.Controls.IsAction(app.TreePrevious) && app.TreeOffset) {
        app.TreeOffset = app.TreeOffset > VISIBLE_STEPS ? app.TreeOffset - VISIBLE_STEPS : 0;
        if_fail_fe(filesRefresh(app));
    }
    if(gui.Controls.IsAction(app.TreeNext) && app.TreeOffset + VISIBLE_STEPS < app.TreeRows.size()) {
        app.TreeOffset += VISIBLE_STEPS;
        if_fail_fe(filesRefresh(app));
    }
    if(gui.Controls.IsAction(app.Run) && !app.Worker.joinable() && app.Plan.NextStep < app.Plan.Steps.size())
        app.BuildRequested = true;
    if(app.BuildRequested && !app.Worker.joinable() && app.Plan.NextStep < app.Plan.Steps.size()) {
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
        app.OutputPreview.clear();
        if(0 <= llc::fileToMemory(step.OutputLog, app.OutputPreview, 240) && app.OutputPreview.size()) {
            if_fail_fe(llc::controlTextSet(gui, app.Preview, app.OutputPreview));
        }
        else {
            if_fail_fe(llc::controlTextSet(gui, app.Preview, step.OutputLog));
        }
        if(0 > runResult) {
            app.BuildRequested = false;
            if_fail_fe(statusSet(app, "Tool launch failed. Check tool path and output log."));
        }
        else if(exitCode) {
            app.BuildRequested = false;
            const llc::err_t length = llc::sprintf_s(app.StatusText.Storage, "Tool failed with exit code %d. Next step is stopped.", exitCode);
            if_fail_fe(length);
            if_fail_fe(statusSet(app, {app.StatusText.Storage, (llc::u2_t)length}));
        }
        else {
            ++app.Plan.NextStep;
            if(app.Plan.NextStep == app.Plan.Steps.size()) app.BuildRequested = false;
            if_fail_fe(stepsRefresh(app));
            if_fail_fe(statusSet(app, app.Plan.NextStep == app.Plan.Steps.size() ? llc::vcst_t{"All steps succeeded."} : llc::vcst_t{"Step succeeded. Starting the next tool."}));
        }
    }
    llc::sleep(1);
    return 0;
}

llc::err_t draw(SApplication & app) {
    llc::SWindow & window = app.Framework.RootWindow;
    if(window.NoDraw) return 0;
    if_fail_fe(window.BackBuffer->resize(window.Size.u2()));
    return sampleGUIViewportDraw(app.Browser, app.ClientImages, app.FrameIndex++, window.BackBuffer->Color.View);
}

LLC_DEFINE_APPLICATION_ENTRY_POINT(SApplication, "LLD")
