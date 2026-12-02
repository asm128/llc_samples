#include "lld_core.h"
#include "llc_json.h"
#include "llc_string_compose.h"

#if defined(LLC_WINDOWS)
#include <Windows.h>
#elif defined(LLC_LINUX)
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wordexp.h>
#endif

llc::err_t lld::planLoad(llc::vcst_t filename, SPlan & plan) {
    llc::SJSONFile document = {};
    if_fail_fe(llc::jsonFileRead(document, filename));
    const llc::SJSONReader & reader = document.Reader;
    const llc::err_t stepsNode = llc::jsonObjectValueGet(reader, 0, "steps");
    if_true_fe(stepsNode < 0);
    const llc::err_t count = llc::jsonArraySize(reader, (llc::u2_t)stepsNode);
    if_true_fe(count < 0);
    plan.Steps.clear();
    plan.NextStep = 0;
    plan.LastExitCode = 0;
    for(llc::u2_t i = 0; i < (llc::u2_t)count; ++i) {
        const llc::err_t node = llc::jsonArrayValueGet(reader, (llc::u2_t)stepsNode, i);
        if_true_fe(node < 0);
        llc::vcst_t name = {}, tool = {}, arguments = {}, directory = {}, output = {};
        if_fail_fe(llc::jsonObjectGetAsString(reader, (llc::u2_t)node, "name", name));
        if_fail_fe(llc::jsonObjectGetAsString(reader, (llc::u2_t)node, "tool", tool));
        if_fail_fe(llc::jsonObjectGetAsString(reader, (llc::u2_t)node, "arguments", arguments));
        if_fail_fe(llc::jsonObjectGetAsString(reader, (llc::u2_t)node, "working_directory", directory));
        if_fail_fe(llc::jsonObjectGetAsString(reader, (llc::u2_t)node, "output_log", output));
        if_true_fe(0 == tool.size() || 0 == output.size());
        SStep step = {};
        step.Name = name;
        step.Tool = tool;
        step.Arguments = arguments;
        step.WorkingDirectory = directory;
        step.OutputLog = output;
        if_fail_fe(plan.Steps.push_back(step));
    }
    return 0;
}

llc::err_t lld::stepRun(const SStep & step, llc::s2_t & exitCode) {
    exitCode = -1;
#if defined(LLC_WINDOWS)
    SECURITY_ATTRIBUTES attributes = {sizeof(attributes), nullptr, TRUE};
    HANDLE output = CreateFileA(step.OutputLog.begin(), GENERIC_WRITE, FILE_SHARE_READ, &attributes, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if_true_fe(INVALID_HANDLE_VALUE == output);
    STARTUPINFOA startup = {sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = output;
    startup.hStdError = output;
    PROCESS_INFORMATION process = {};
    llc::string command = {};
    llc::err_t result = llc::append_strings(command, "\"", step.Tool, "\" ", step.Arguments);
    if(0 <= result) {
        const BOOL created = CreateProcessA(step.Tool.begin(), command.begin(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
            step.WorkingDirectory.size() ? step.WorkingDirectory.begin() : nullptr, &startup, &process);
        if(created) {
            const DWORD waited = WaitForSingleObject(process.hProcess, INFINITE);
            DWORD code = 0;
            if(WAIT_OBJECT_0 == waited && GetExitCodeProcess(process.hProcess, &code)) {
                exitCode = (llc::s2_t)code;
                result = 0;
            }
            else result = -1;
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        else result = -1;
    }
    CloseHandle(output);
    return result;
#elif defined(LLC_LINUX)
    wordexp_t words = {};
    if(0 != wordexp(step.Arguments.begin(), &words, WRDE_NOCMD))
        return -1;
    llc::apod<char*> argv = {};
    llc::err_t result = argv.push_back((char*)step.Tool.begin());
    for(size_t i = 0; 0 <= result && i < words.we_wordc; ++i)
        result = argv.push_back(words.we_wordv[i]);
    if(0 <= result) result = argv.push_back(nullptr);
    if(result < 0) {
        wordfree(&words);
        return result;
    }
    const pid_t child = fork();
    if(0 == child) {
        if(step.WorkingDirectory.size() && 0 != chdir(step.WorkingDirectory.begin())) _exit(126);
        const int output = open(step.OutputLog.begin(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if(output < 0 || dup2(output, STDOUT_FILENO) < 0 || dup2(output, STDERR_FILENO) < 0) _exit(126);
        close(output);
        execv(step.Tool.begin(), argv.begin());
        _exit(127);
    }
    wordfree(&words);
    if(child < 0) return -1;
    int status = 0;
    pid_t waited = 0;
    do waited = waitpid(child, &status, 0); while(waited < 0 && errno == EINTR);
    if(waited < 0) return -1;
    exitCode = WIFEXITED(status) ? (llc::s2_t)WEXITSTATUS(status) : (llc::s2_t)(128 + WTERMSIG(status));
    return 0;
#else
    (void)step;
    return -1;
#endif
}
