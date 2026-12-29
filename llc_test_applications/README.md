# LLC application test runner

One application name, one script, one generic runner. Registered in llc_samples.slnx. Process lifecycle and streams use LLC SProcessBroker, with LLC environmentBlock for the existing environment request contract. No environment values are logged or changed. The existing processBrokerProcessId interface exposes the broker-owned PID; no process enumeration or duplicate process implementation.

From common x64.Debug solution output:

    llc_test_applications.exe --list
    llc_test_applications.exe --self-test
    llc_test_applications.exe --case llc_sample_gui_viewport --allow-windows
    llc_test_applications.exe --case llc_sample_gui_viewport --script viewport.txt --allow-windows
    llc_test_applications.exe --all --allow-windows
    llc_test_applications.exe --all --scripts-dir D:\my-test-scripts --allow-windows

Any executable name (with or without .exe) is accepted. --bin optionally selects a different common output and working directory. No app-specific setup or adapters. --all runs the remaining 19 executable/module entries (18 EXEs and one DLL) in sequence. A DLL requires an executable host; run that host by name.

viewport.txt example (choose actual client coordinates for the current layout):

    # drag a title, then click and press keys
    wait 300
    move 100 100
    down left
    wait 80
    move 150 130
    wait 100
    up left
    wait 300
    move 400 250
    click left
    wait 100
    key TAB
    key_down SHIFT
    key TAB
    key_up SHIFT
    wait 200
    key ESC

Commands: wait MILLISECONDS, move X Y (client pixels), down/up/click left|right|middle, key NAME, key_down NAME, key_up NAME. Click and key hold 80 ms; explicit down/up and wait control longer timing. Names: A-Z, 0-9, ESC, ENTER, TAB, SPACE, arrow keys, HOME/END, PAGEUP/PAGEDOWN, BACKSPACE, DELETE, INSERT, CTRL, SHIFT, ALT, F1-F12. # starts a comment. Coordinates must be inside the discovered window; buttons/keys must be released. For --all --scripts-dir, use NAME.txt (optional); absent file means no-script smoke. Scripts are data only, not shell commands.

The runner waits for a responsive visible window belonging to the broker PID when a GUI step is needed; it queues actual Win32 mouse and keyboard messages directly to that HWND, not the physical cursor, foreground window or global keyboard. LLC's window procedure consumes those messages. Message-level interaction is not physical hardware input; applications using raw input or foreground polling may differ. Dispatch is not proof of rendering, business assertions or the application having acted on a queued message. No-script smoke waits for a responsive window or zero process exit, requests WM_CLOSE for a GUI, and requires zero exit. A script can close the app itself. The runner checks broker completion before each input and will not send to a vanished window. A zero exit with only the terminal key/button release or its implicit hold remaining is a successful terminal exit; those steps are explicitly unexecuted, not dispatched. A premature exit with later commands remaining is a failed script even if the application exits zero. Startup, script and shutdown are bounded; broker forced close targets its primary child only, not descendant trees. If completion/cleanup cannot be confirmed, further launches stop. GUI execution is opt-in to protect the desktop.

Each run writes results.json and broker stdout/stderr logs to llc_test_applications_results (or --report-dir). Outcomes include PID, completed planned steps (including completed waits), actual input messages posted, unexecuted steps, and broker/exit results. The legacy steps_dispatched count is the completed planned-step count, not an application delivery assertion. Missing EXE, host required, invalid script, launch denied, timeout and failure are never passes. Exit 0 only for successful selected runs; 1 for nonpass; 2 for usage/runner error.

Build registered target:

    MSBuild ..\llc_samples.slnx /t:llc_test_applications /p:Configuration=Debug /p:Platform=x64 /m:1

Self-test uses runner-owned console children and never-shown owned windows through the actual broker. It verifies both a clean terminal key-down exit with no subsequent release and a premature exit with further commands pending, plus an interrupted wait. It verifies live PID against child's independently reported PID, stdin/stdout/stderr bytes, nonzero exit, timeout/close, invalid/pre-run/closed/failed-start PID rejection, script parsing, targeted window messages, missing EXE and DLL host requirement. No existing samples are launched. Windows Debug x64 is verified. The process broker PID accessor supports Windows and Linux; this application runner uses Win32 window messages and does not implement Linux UI input.

## Process events over one connection

With [LLC #255](https://github.com/asm128/llc/pull/255) at `d147376`, run this opt-in Windows fixture from the solution output directory.

    llc_test_applications.exe --fixture process_events

The runner opens UDP port 39867 on adapter 0 and connects to itself. Use an isolated test host with this port free. The fixture accepts only its own expected requests and launches two copies of its existing echo child. It waits for each successful Created token, retains busy Input across Run, and checks per-token output, error, completion and Close. A final withheld Created reply must time out without replay. The runner closes that unstarted job locally. Exit code zero means all checks passed.
