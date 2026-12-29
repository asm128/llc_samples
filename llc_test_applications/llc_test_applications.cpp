// Application runner: one roster, one broker, one data-only input language.
// No per-application code. All process and stream ownership belongs to LLC.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include <string>
#include <optional>
#include <stdexcept>
#include <iterator>
#include <utility>
#include "llc_process_broker.h"
#include "llc_io.h"
#include "llc_args.h"

namespace fs = std::filesystem;
static const wchar_t* Applications[] = {
    L"llc_sample_gui", L"llc_sample_gui_viewport",
    L"llc_sample_geometry", L"llc_sample_solar_system", L"llc_file_event_test",
    L"galaxy_hell_win32", L"llc_blitter_dashboard", L"llc_blitter_search",
    L"llc_ide", L"llc_side", L"llc_file_send", L"llc_terminal",
    L"llc_remote", L"ssiege.client.win32", L"ssiege.server.win32", L"ssiege.win32",
    L"tiled_terrain_editor.dll", L"mineback", L"minefront"
};

enum class Op { Wait, Move, ButtonDown, ButtonUp, KeyDown, KeyUp };
struct Step { Op op; int a; int b; size_t line; };
struct Options {
    fs::path bin, report, script, scriptsDir;
    std::wstring selected;
    DWORD startupMs = 15000, scriptMs = 120000, closeMs = 5000;
    bool all = false, allowWindows = false;
};
struct Result {
    std::wstring id, binary, work, scope, script, status = L"not_run", detail, expected, out, err;
    std::optional<llc::u2_t> exitCode;
    std::optional<llc::err_t> brokerResult;
    llc::u2_t pid = 0;
    ULONGLONG elapsed = 0;
    size_t steps = 0, dispatched = 0, inputsPosted = 0, releaseOmitted = 0, holdOmitted = 0;
    bool livePid = false, requested = false, window = false, responsive = false, closeRequested = false;
    bool stopped = false, brokerClosed = false, stdinSent = false, fixtureVerified = false;
};

static fs::path ownPath() {
    std::wstring p(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, p.data(), static_cast<DWORD>(p.size()));
    if (!n || n >= p.size()) throw std::runtime_error("cannot resolve runner executable");
    p.resize(n); return p;
}
static bool sameText(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}
static std::string encode(const std::wstring& s, UINT cp) {
    if (s.empty()) return {};
    BOOL substituted = FALSE;
    const DWORD flags = cp == CP_UTF8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
    BOOL* used = cp == CP_UTF8 ? nullptr : &substituted;
    int n = WideCharToMultiByte(cp, flags, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, used);
    if (!n || substituted) throw std::runtime_error("path cannot be represented by broker's Windows ANSI API");
    std::string out(static_cast<size_t>(n), '\0');
    if (!WideCharToMultiByte(cp, flags, s.data(), static_cast<int>(s.size()), out.data(), n, nullptr, used) || substituted)
        throw std::runtime_error("path conversion failed");
    return out;
}
static std::string json(const std::wstring& s) {
    std::string out = "\"";
    for (char c : encode(s, CP_UTF8)) {
        const unsigned char u = static_cast<unsigned char>(c);
        switch (c) {
        case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
        default: if (u < 32) { const char* h = "0123456789abcdef"; out += "\\u00"; out += h[u>>4]; out += h[u&15]; } else out += c;
        }
    }
    return out + '"';
}
static const char* b(bool v) { return v ? "true" : "false"; }
static fs::path uniqueDirectory(const fs::path& base) {
    fs::create_directories(base);
    SYSTEMTIME t{}; GetSystemTime(&t); wchar_t name[100];
    swprintf_s(name, L"%04u%02u%02uT%02u%02u%02u.%03uZ-%lu", t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,GetCurrentProcessId());
    const fs::path dir=base/name;
    if (!fs::create_directory(dir)) throw std::runtime_error("report directory collision");
    return dir;
}
static void report(const fs::path& file, const std::vector<Result>& results, bool self) {
    std::ofstream o(file, std::ios::binary|std::ios::trunc);
    size_t passed=0; for (const auto& r:results) passed += r.status==(self?r.expected:L"passed");
    o << "{\"schema\":2,\"self_test\":"<<b(self)<<",\"total\":"<<results.size()<<",\"passed\":"<<passed<<",\"failed\":"<<results.size()-passed<<",\"results\":[\n";
    bool first=true;
    for(const auto& r:results) {
        if(!first) o<<",\n"; first=false;
        o<<"{\"id\":"<<json(r.id)<<",\"binary\":"<<json(r.binary)<<",\"working_directory\":"<<json(r.work)<<",\"scope\":"<<json(r.scope)
         <<",\"status\":"<<json(r.status)<<",\"detail\":"<<json(r.detail)<<",\"script\":"<<json(r.script)<<",\"expected_status\":"<<json(r.expected)
         <<",\"stdout\":"<<json(r.out)<<",\"stderr\":"<<json(r.err)<<",\"elapsed_ms\":"<<r.elapsed<<",\"process_id\":"<<r.pid
         <<",\"exit_code\":"; if(r.exitCode)o<<*r.exitCode;else o<<"null";
        o<<",\"broker_result\":";if(r.brokerResult)o<<*r.brokerResult;else o<<"null";
        o<<",\"steps\":"<<r.steps<<",\"steps_dispatched\":"<<r.dispatched<<",\"steps_completed\":"<<r.dispatched<<",\"input_messages_posted\":"<<r.inputsPosted<<",\"steps_unexecuted\":"<<(r.steps-r.dispatched)<<",\"final_release_steps_unneeded\":"<<r.releaseOmitted<<",\"final_hold_steps_unneeded\":"<<r.holdOmitted
         <<",\"live_pid_observed\":"<<b(r.livePid)<<",\"broker_run_requested\":"<<b(r.requested)<<",\"visible_window_found\":"<<b(r.window)
         <<",\"message_responsive\":"<<b(r.responsive)<<",\"close_requested\":"<<b(r.closeRequested)
         <<",\"forced_stop_requested\":"<<b(r.stopped)<<",\"broker_closed\":"<<b(r.brokerClosed)
         <<",\"stdin_sent\":"<<b(r.stdinSent)<<",\"fixture_verified\":"<<b(r.fixtureVerified)
         <<",\"render_content\":\"not_tested\",\"first_frame\":\"not_tested\",\"application_assertions\":\"not_tested\"}";
    }
    o<<"\n]}\n"; o.flush(); if(!o)throw std::runtime_error("report write failed");
}
static int number(const std::string& text, int max) {
    size_t n=0; const long v=std::stol(text,&n);
    if(n!=text.size() || v<0 || v>max)throw std::runtime_error("invalid number");
    return static_cast<int>(v);
}
static int keyCode(std::string s) {
    for(char& c:s)if(c>='a'&&c<='z')c-=32;
    if(s.size()==1 && ((s[0]>='A'&&s[0]<='Z')||(s[0]>='0'&&s[0]<='9')))return s[0];
    struct K{const char* label;int code;};
    const K keys[]={{"ESC",VK_ESCAPE},{"ENTER",VK_RETURN},{"TAB",VK_TAB},{"SPACE",VK_SPACE},{"LEFT",VK_LEFT},{"RIGHT",VK_RIGHT},
        {"UP",VK_UP},{"DOWN",VK_DOWN},{"HOME",VK_HOME},{"END",VK_END},{"PAGEUP",VK_PRIOR},{"PAGEDOWN",VK_NEXT},
        {"BACKSPACE",VK_BACK},{"DELETE",VK_DELETE},{"INSERT",VK_INSERT},{"CTRL",VK_CONTROL},{"SHIFT",VK_SHIFT},{"ALT",VK_MENU}};
    for(const auto& k:keys)if(s==k.label)return k.code;
    if(s.size()>1&&s[0]=='F'){int f=number(s.substr(1),12);if(f>=1)return VK_F1+f-1;}
    throw std::runtime_error("unknown key");
}
static int button(const std::string& s) {
    if(s=="left")return 0;if(s=="right")return 1;if(s=="middle")return 2;
    throw std::runtime_error("unknown mouse button");
}
static std::vector<Step> parse(std::istream& input, DWORD maxWait) {
    std::vector<Step> steps;
    std::string line; size_t lineNo=0; ULONGLONG wait=0; bool heldButtons[3]={}, heldKeys[256]={};
    while(std::getline(input,line)) {
        ++lineNo; if(line.size()>256)throw std::runtime_error("script line too long");
        if(const auto p=line.find('#');p!=std::string::npos)line.resize(p);
        std::istringstream words(line);std::string op,a,c,tail;
        if(!(words>>op))continue;
        auto required=[&](){std::string x;if(!(words>>x))throw std::runtime_error("missing operand");return x;};
        auto add=[&](Op action,int x,int y){steps.push_back({action,x,y,lineNo});if(steps.size()>4096)throw std::runtime_error("too many script steps");};
        auto delay=[&](int t){wait+=static_cast<ULONGLONG>(t);if(wait>maxWait)throw std::runtime_error("script wait budget exceeded");add(Op::Wait,t,0);};
        try {
            if(op=="wait")delay(number(required(),600000));
            else if(op=="move"){a=required();c=required();add(Op::Move,number(a,32767),number(c,32767));}
            else if(op=="down"||op=="up"||op=="click"){
                const int k=button(required());
                if(op=="click"){if(heldButtons[k])throw std::runtime_error("button already held");add(Op::ButtonDown,k,0);delay(80);add(Op::ButtonUp,k,0);}
                else{const bool isDown=op=="down";if(heldButtons[k]==isDown)throw std::runtime_error("unbalanced button");heldButtons[k]=isDown;add(isDown?Op::ButtonDown:Op::ButtonUp,k,0);}
            }else if(op=="key"||op=="key_down"||op=="key_up"){
                const int k=keyCode(required());
                if(op=="key"){if(heldKeys[k])throw std::runtime_error("key already held");add(Op::KeyDown,k,0);delay(80);add(Op::KeyUp,k,0);}
                else{const bool isDown=op=="key_down";if(heldKeys[k]==isDown)throw std::runtime_error("unbalanced key");heldKeys[k]=isDown;add(isDown?Op::KeyDown:Op::KeyUp,k,0);}
            }else throw std::runtime_error("unknown command");
            if(words>>tail)throw std::runtime_error("extra operand");
        }catch(const std::exception& e){throw std::runtime_error("script line "+std::to_string(lineNo)+": "+e.what());}
    }
    for(bool held:heldButtons)if(held)throw std::runtime_error("script leaves a mouse button held");
    for(bool held:heldKeys)if(held)throw std::runtime_error("script leaves a key held");
    return steps;
}
static bool needsWindow(const std::vector<Step>& steps){for(const auto& s:steps)if(s.op!=Op::Wait)return true;return false;}

// Only a release tail after a dispatched press can be unnecessary. The implicit
// hold between key/click press and release has the same source line.
static bool terminalReleaseTail(const std::vector<Step>& steps,size_t from,size_t& releases,size_t& holds){
    releases=holds=0;
    if(!from||from>=steps.size())return false;
    for(size_t i=from;i<steps.size();++i){
        const auto& s=steps[i];
        if(s.op==Op::KeyUp||s.op==Op::ButtonUp){++releases;continue;}
        if(s.op==Op::Wait&&i+1<steps.size()){
            const auto& press=steps[i-1];const auto& release=steps[i+1];
            if(s.line==press.line&&s.line==release.line&&
                ((press.op==Op::KeyDown&&release.op==Op::KeyUp)||(press.op==Op::ButtonDown&&release.op==Op::ButtonUp))&&press.a==release.a){++holds;continue;}
        }
        releases=holds=0;return false;
    }
    return releases!=0;
}

struct WindowSearch{DWORD pid;bool includeHidden=false;HWND window=nullptr;};
static BOOL CALLBACK enumWindow(HWND hwnd, LPARAM param){
    auto& s=*reinterpret_cast<WindowSearch*>(param);DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);RECT r{};
    if(pid==s.pid&&(s.includeHidden||IsWindowVisible(hwnd))&&!GetWindow(hwnd,GW_OWNER)&&GetClientRect(hwnd,&r)&&r.right>r.left&&r.bottom>r.top){
        s.window=hwnd;return FALSE;
    }return TRUE;
}
static HWND windowFor(DWORD pid,bool includeHidden=false){WindowSearch s{pid,includeHidden};EnumWindows(enumWindow,reinterpret_cast<LPARAM>(&s));return s.window;}
static bool ownsWindow(HWND hwnd,DWORD pid){DWORD actual=0;return hwnd&&IsWindow(hwnd)&&GetWindowThreadProcessId(hwnd,&actual)&&actual==pid;}
static bool responsive(HWND hwnd){DWORD_PTR result=0;return SendMessageTimeoutW(hwnd,WM_NULL,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,250,&result)!=0;}
struct Pointer {int x=0,y=0; bool moved=false;WPARAM mask=0;};
static bool dispatch(HWND hwnd,DWORD pid,Pointer& pointer,const Step& s){
    if(!ownsWindow(hwnd,pid))return false;
    const UINT downs[]={WM_LBUTTONDOWN,WM_RBUTTONDOWN,WM_MBUTTONDOWN}, ups[]={WM_LBUTTONUP,WM_RBUTTONUP,WM_MBUTTONUP};
    const WPARAM masks[]={MK_LBUTTON,MK_RBUTTON,MK_MBUTTON};
    UINT msg=0;WPARAM w=0;LPARAM l=0;
    if(s.op==Op::Move){
        RECT r{};if(!GetClientRect(hwnd,&r)||s.a<0||s.b<0||s.a>=r.right||s.b>=r.bottom)return false;
        pointer.x=s.a;pointer.y=s.b;pointer.moved=true;msg=WM_MOUSEMOVE;w=pointer.mask;l=MAKELPARAM(pointer.x,pointer.y);
    }else if(s.op==Op::ButtonDown||s.op==Op::ButtonUp){
        RECT r{};if(!pointer.moved||s.a<0||s.a>2||!GetClientRect(hwnd,&r)||pointer.x>=r.right||pointer.y>=r.bottom)return false;
        const bool down=s.op==Op::ButtonDown;
        if(down)pointer.mask|=masks[s.a];else pointer.mask&=~masks[s.a];
        msg=down?downs[s.a]:ups[s.a];w=pointer.mask;l=MAKELPARAM(pointer.x,pointer.y);
    }else if(s.op==Op::KeyDown||s.op==Op::KeyUp){
        const bool down=s.op==Op::KeyDown;const UINT vk=static_cast<UINT>(s.a);msg=down?WM_KEYDOWN:WM_KEYUP;w=vk;
        const UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX);
        l=static_cast<LPARAM>(1u|((scan&0xFFu)<<16)|((scan&0xFF00u)?0x01000000u:0u)|(down?0u:0xC0000000u));
        if(vk==VK_SHIFT){if(down)pointer.mask|=MK_SHIFT;else pointer.mask&=~WPARAM(MK_SHIFT);}
        if(vk==VK_CONTROL){if(down)pointer.mask|=MK_CONTROL;else pointer.mask&=~WPARAM(MK_CONTROL);}
    }else return false;
    // Direct application-window messages, never SendInput/global cursor injection.
    return !!PostMessageW(hwnd,msg,w,l);
}

static bool collect(llc::SProcessBroker& broker,llc::err_t handle,Result& r,std::ofstream& out,std::ofstream& err){
    llc::TProcessEventQueue events;
    if(llc::failed(llc::processBrokerCollect(broker,events)))return false;
    for(llc::u2_t i=0;i<events.size();++i){
        const auto& event=events[i];if(!event)return false;
        llc::vcu0_t data=event->Data;llc::err_t owner;
        if(llc::failed(llc::loadPOD(data,owner))||owner!=handle)return false;
        switch(event->Type){
        case llc::PROCESS_EVENT_Output:out.write(reinterpret_cast<const char*>(data.begin()),data.size());break;
        case llc::PROCESS_EVENT_Error:err.write(reinterpret_cast<const char*>(data.begin()),data.size());break;
        case llc::PROCESS_EVENT_Complete:{llc::err_t result;if(llc::failed(llc::loadPOD(data,result))||data.size())return false;r.brokerResult=result;break;}
        default:return false;
        }
    }return bool(out)&&bool(err);
}
struct WorkingDirectory{
    fs::path previous=fs::current_path();
    explicit WorkingDirectory(const fs::path& next){fs::current_path(next);}
    ~WorkingDirectory(){std::error_code ec;fs::current_path(previous,ec);}
};

static Result execute(Result r,const fs::path& dir,const Options& opts,const std::vector<Step>& steps,const std::wstring& args=L"",const std::string& stdinData="",bool hiddenFixture=false){
    const ULONGLONG start=GetTickCount64();r.steps=steps.size();r.scope=steps.empty()?L"launch_smoke":L"script_dispatch";
    fs::create_directories(dir);r.out=(dir/L"stdout.log").wstring();r.err=(dir/L"stderr.log").wstring();
    std::ofstream out(fs::path(r.out),std::ios::binary),err(fs::path(r.err),std::ios::binary);
    auto finish=[&](const wchar_t* text,const std::wstring& detail){r.status=text;r.detail=detail;r.elapsed=GetTickCount64()-start;return r;};
    if(!out||!err)return finish(L"runner_error",L"cannot create logs");
    const auto app=encode(r.binary,CP_ACP),cmd=encode(L"\""+r.binary+L"\""+args,CP_ACP);
    WorkingDirectory cwd(r.work);llc::SProcessBroker broker;
    llc::asc_t packet;
    if(llc::failed(llc::environmentBlock(packet)))return finish(L"runner_error",L"LLC environmentBlock failed");
    if(packet.size()==1&&llc::failed(packet.push_back(0)))return finish(L"runner_error",L"empty broker environment allocation failed");
    if(packet.size()<2)return finish(L"runner_error",L"invalid broker environment block");
    const llc::err_t handle=llc::processBrokerCreate(broker,{reinterpret_cast<const llc::u0_t*>(packet.begin()),packet.size()},{app.c_str(),static_cast<llc::u2_t>(app.size())},{cmd.c_str(),static_cast<llc::u2_t>(cmd.size())});
    if(llc::failed(handle))return finish(L"launch_failed",L"processBrokerCreate failed");
    if(llc::failed(llc::processBrokerRun(broker,handle))){r.brokerClosed=llc::succeeded(llc::processBrokerClose(broker,handle));return finish(L"launch_failed",L"processBrokerRun failed");}
    r.requested=true;
    bool done=false,broken=false,handleClosed=false;
    auto poll=[&](){
        if(!collect(broker,handle,r,out,err)){broken=true;return;}
        if(handleClosed){done=true;return;}
        llc::u2_t pid=0,code=0;const auto info=llc::processBrokerInfo(broker,handle,pid,code);
        if(llc::failed(info)){broken=true;return;}
        if(info==0){done=true;r.exitCode=code;if(pid){if(r.pid&&r.pid!=pid)broken=true;r.pid=pid;}}
        else if(!r.pid){llc::u2_t live=0;const auto idResult=llc::processBrokerProcessId(broker,handle,live);if(idResult==0&&live){r.pid=live;r.livePid=true;}}
        if(!done&&r.livePid&&!stdinData.empty()&&!r.stdinSent){
            if(llc::failed(llc::processBrokerWrite(broker,handle,{reinterpret_cast<const llc::u0_t*>(stdinData.data()),static_cast<llc::u2_t>(stdinData.size())})))broken=true;
            else r.stdinSent=true;
        }
    };
    auto waitUntil=[&](ULONGLONG deadline){while(!done&&!broken&&GetTickCount64()<deadline){poll();if(!done&&!broken)Sleep(10);}poll();};
    auto close=[&](bool force){
        poll();
        if(!done&&force){
            r.stopped=true;
            const auto closed=llc::processBrokerClose(broker,handle,true);
            if(closed==0){handleClosed=true;r.brokerClosed=true;done=true;}
            else if(llc::failed(closed))broken=true;
            waitUntil(GetTickCount64()+10000);
        }
        // Completion event is posted just after Done; collect it before releasing the handle.
        const auto eventDeadline=GetTickCount64()+1000;
        while(done&&!r.brokerResult&&!broken&&GetTickCount64()<eventDeadline){poll();if(!r.brokerResult)Sleep(10);}
        if(done&&!handleClosed)r.brokerClosed=llc::processBrokerClose(broker,handle)==0;
        out.flush();err.flush();
        if(!out||!err)broken=true;
    };
    HWND hwnd=nullptr;Pointer pointer;std::wstring failure;
    if(needsWindow(steps)||steps.empty()){
        const auto deadline=GetTickCount64()+opts.startupMs;
        while(!done&&!broken&&GetTickCount64()<deadline){
            poll();if(done||broken)break;
            if(r.pid&&(hwnd=windowFor(r.pid,hiddenFixture))){r.window=!!IsWindowVisible(hwnd);if(responsive(hwnd)){r.responsive=true;break;}}
            Sleep(25);
        }
        poll();
        if(needsWindow(steps)&&!r.responsive)failure=done?L"process exited before script window was ready":L"script requires a responsive visible application window";
        if(steps.empty()&&!done&&!r.responsive)failure=L"no window or process exit before startup deadline";
    }
    const auto scriptDeadline=GetTickCount64()+opts.scriptMs;
    auto exitedBefore=[&](size_t i){
        if(!r.exitCode||*r.exitCode||!terminalReleaseTail(steps,i,r.releaseOmitted,r.holdOmitted))
            failure=L"process exited before script line "+std::to_wstring(steps[i].line)+L"; "+std::to_wstring(steps.size()-i)+L" steps unexecuted";
    };
    if(failure.empty()&&!broken)for(size_t i=0;i<steps.size();++i){
        const auto& s=steps[i];
        poll();
        if(broken)break;
        if(done){exitedBefore(i);break;}
        if(GetTickCount64()>=scriptDeadline){failure=L"script deadline reached";break;}
        if(s.op==Op::Wait){
            const auto until=GetTickCount64()+static_cast<ULONGLONG>(s.a);
            if(until>scriptDeadline){failure=L"script deadline reached";break;}
            waitUntil(until);
            if(broken)break;
            if(done&&GetTickCount64()<until){exitedBefore(i);break;}
        }else{
            // Window teardown can precede broker completion. Do not send to a
            // vanished HWND or retry an input if the app is already exiting.
            if(!ownsWindow(hwnd,r.pid)){
                waitUntil((std::min)(scriptDeadline,GetTickCount64()+opts.closeMs));
                if(broken)break;
                if(done){exitedBefore(i);break;}
                failure=L"identified window disappeared before script line "+std::to_wstring(s.line);break;
            }
            poll();
            if(broken)break;
            if(done){exitedBefore(i);break;}
            if(!dispatch(hwnd,r.pid,pointer,s)){
                poll();
                if(!done&&!broken&&!ownsWindow(hwnd,r.pid))waitUntil((std::min)(scriptDeadline,GetTickCount64()+opts.closeMs));
                if(broken)break;
                if(done){exitedBefore(i);break;}
                failure=L"input not dispatched to identified window, script line "+std::to_wstring(s.line);break;
            }
            ++r.inputsPosted;
        }
        ++r.dispatched;
    }
    poll();
    if(failure.empty()&&!broken&&!done){
        if(!hwnd&&r.pid){hwnd=windowFor(r.pid,hiddenFixture);r.window=hwnd&&IsWindowVisible(hwnd);r.responsive=hwnd&&responsive(hwnd);}
        poll();
        if(!done&&!broken&&hwnd&&ownsWindow(hwnd,r.pid)){
            r.closeRequested=!!PostMessageW(hwnd,WM_CLOSE,0,0);
            if(!r.closeRequested){poll();if(!done&&!broken&&ownsWindow(hwnd,r.pid))failure=L"WM_CLOSE not queued";}
        }
        // A wait-only script may run a console process or GUI; do not invent its outcome.
        waitUntil(GetTickCount64()+opts.closeMs);
        if(!done&&!broken)failure=L"application did not exit by deadline";
    }
    close(!done);
    if(!r.brokerClosed||broken||!r.brokerResult)return finish(L"broker_error",L"broker completion/cleanup or stream capture not confirmed");
    if(!failure.empty())return finish(r.stopped?L"timeout":L"failed",failure);
    if(!r.exitCode||*r.exitCode||llc::failed(*r.brokerResult))return finish(L"failed",L"nonzero exit or broker failure");
    return finish(L"passed",steps.empty()?(r.window?L"responsive window and exit zero":L"process exited zero"):(r.releaseOmitted?L"process exited zero after dispatch; final hold/release steps unexecuted and unnecessary; application behavior not asserted":L"script steps dispatched and process exited zero; application behavior not asserted"));
}
static bool validName(const std::wstring& name){
    if(name.empty()||name==L"."||name==L"..")return false;
    return name.find_first_of(L"\\/:*?\"<>|")==std::wstring::npos;
}
static Result run(const std::wstring& name,const Options& opts,const fs::path& dir){
    Result r;r.id=name;r.work=opts.bin.wstring();
    if(!validName(name)){r.status=L"invalid_name";r.detail=L"application name only, no path";return r;}
    auto binary=opts.bin/name;
    if(!sameText(binary.extension().wstring(),L".exe")&&!sameText(binary.extension().wstring(),L".dll")){
        binary=opts.bin/(name+L".exe");
        if(!fs::is_regular_file(binary)&&fs::is_regular_file(opts.bin/(name+L".dll")))binary=opts.bin/(name+L".dll");
    }
    r.binary=binary.wstring();
    if(sameText(binary.extension().wstring(),L".dll")){r.status=L"host_required";r.detail=L"DLL is not an executable; run its host by executable name";return r;}
    if(!fs::is_regular_file(binary)){r.status=L"not_built";r.detail=L"executable absent";return r;}
    if(!opts.allowWindows){r.status=L"launch_not_authorized";r.detail=L"--allow-windows explicitly permits launching applications on this desktop";return r;}
    fs::path script=opts.script;
    if(script.empty()&&!opts.scriptsDir.empty()){script=opts.scriptsDir/(name+L".txt");if(!fs::is_regular_file(script))script.clear();}
    std::vector<Step> steps;
    if(!script.empty()){r.script=script.wstring();std::ifstream in(script);try{if(!in)throw std::runtime_error("script file missing");steps=parse(in,opts.scriptMs);}catch(const std::exception& e){r.status=L"invalid_script";const std::string error=e.what();r.detail.assign(error.begin(),error.end());return r;}}
    return execute(std::move(r),dir,opts,steps);
}
static bool fileEquals(const fs::path& path,const std::string& expected){std::ifstream in(path,std::ios::binary);return in&&std::string(std::istreambuf_iterator<char>(in),{})==expected;}
static LRESULT CALLBACK exitFixtureWindow(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_KEYDOWN&&w==VK_ESCAPE){std::cout<<"key_down ESC\n";DestroyWindow(hwnd);return 0;}
    if(msg==WM_KEYUP&&w==VK_ESCAPE){std::cout<<"key_up ESC\n";return 0;}
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(hwnd,msg,w,l);
}
static int exitWindowFixture(){
    if(llc::failed(llc::standardStreamsBinary()))return 19;
    WNDCLASSW wc{};wc.lpfnWndProc=exitFixtureWindow;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"LLC_ApplicationRunnerExitFixture";
    if(!RegisterClassW(&wc))return 20;
    const HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"",WS_OVERLAPPEDWINDOW,0,0,400,300,nullptr,nullptr,wc.hInstance,nullptr);
    if(!hwnd||IsWindowVisible(hwnd))return 21;
    MSG msg{};BOOL result;while((result=GetMessageW(&msg,nullptr,0,0))>0)DispatchMessageW(&msg);
    return result<0?22:0;
}
static int fixture(const std::wstring& mode){
    if(mode==L"exit_window")return exitWindowFixture();
    if(mode==L"early_exit"){Sleep(150);return 0;}
    if(mode==L"hang"){Sleep(60000);return 0;}
    if(mode==L"fail"){std::cerr<<"intentional nonzero exit\n";return 7;}
    if(mode!=L"echo")return 9;
    if(llc::failed(llc::standardStreamsBinary()))return 10;
    llc::u0_t data[7]={};llc::u2_t read=0;Sleep(150);
    if(llc::failed(llc::standardInputRead({data,7},read))||read!=7)return 11;
    const std::string identity="PID="+std::to_string(GetCurrentProcessId())+"\n";
    if(llc::failed(llc::standardOutputWrite({reinterpret_cast<const llc::u0_t*>(identity.data()),static_cast<llc::u2_t>(identity.size())}))||llc::failed(llc::standardOutputWrite({data,read})))return 12;
    const llc::u0_t marker[]={'e','r','r','\n'};
    return llc::failed(llc::standardErrorWrite(marker))?13:0;
}
struct Received {std::vector<UINT> messages;std::vector<WPARAM> w;std::vector<LPARAM> l;};
static LRESULT CALLBACK fixtureWindow(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCCREATE)SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
    auto* received=reinterpret_cast<Received*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(received&&(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_KEYDOWN||msg==WM_KEYUP)){
        received->messages.push_back(msg);received->w.push_back(w);received->l.push_back(l);return 0;
    }return DefWindowProcW(hwnd,msg,w,l);
}
static bool windowFixture(){
    // Runner-owned hidden window only: verify native targeted messages, no desktop input.
    Received received;WNDCLASSW wc{};wc.lpfnWndProc=fixtureWindow;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"LLC_ApplicationRunnerHiddenFixture";
    if(!RegisterClassW(&wc))return false;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"",WS_OVERLAPPEDWINDOW,0,0,400,300,nullptr,nullptr,wc.hInstance,&received);
    bool ok=hwnd&&!IsWindowVisible(hwnd);
    if(ok){
        Pointer p;const Step steps[]={{Op::Move,11,19,1},{Op::ButtonDown,0,0,2},{Op::ButtonUp,0,0,3},{Op::KeyDown,'A',0,4},{Op::KeyUp,'A',0,5}};
        for(const auto& s:steps)ok=ok&&dispatch(hwnd,GetCurrentProcessId(),p,s);
        MSG msg{};while(PeekMessageW(&msg,hwnd,0,0,PM_REMOVE))DispatchMessageW(&msg);
        ok=ok&&received.messages==std::vector<UINT>{WM_MOUSEMOVE,WM_LBUTTONDOWN,WM_LBUTTONUP,WM_KEYDOWN,WM_KEYUP}
             &&received.l[0]==MAKELPARAM(11,19)&&received.w[1]==MK_LBUTTON&&received.w[2]==0&&received.w[3]=='A'&&received.w[4]=='A';
        DestroyWindow(hwnd);
    }UnregisterClassW(wc.lpszClassName,wc.hInstance);return ok;
}
static bool rejectedPidFixture(const fs::path& dir) {
    fs::create_directories(dir);
    llc::SProcessBroker broker;
    llc::u2_t pid=~llc::u2_t{0};
    if(!llc::failed(llc::processBrokerProcessId(broker,-1,pid))||pid)return false;
    const llc::u0_t emptyEnvironment[2]={};
    const auto missing=encode((dir/L"nonexistent-runner-fixture.exe").wstring(),CP_ACP);
    const llc::vcst_t app{missing.c_str(),static_cast<llc::u2_t>(missing.size())};
    const auto closed=llc::processBrokerCreate(broker,emptyEnvironment,app,app);
    if(llc::failed(closed))return false;
    pid=~llc::u2_t{0};
    if(llc::processBrokerProcessId(broker,closed,pid)!=1||pid||llc::processBrokerClose(broker,closed)!=0)return false;
    pid=~llc::u2_t{0};
    if(!llc::failed(llc::processBrokerProcessId(broker,closed,pid))||pid)return false;
    const auto failedStart=llc::processBrokerCreate(broker,emptyEnvironment,app,app);
    if(llc::failed(failedStart)||llc::failed(llc::processBrokerRun(broker,failedStart)))return false;
    Result captured;std::ofstream out(dir/L"stdout.log",std::ios::binary),err(dir/L"stderr.log",std::ios::binary);
    const auto deadline=GetTickCount64()+3000;bool done=false,neverExposed=true;
    do {
        pid=~llc::u2_t{0};const auto status=llc::processBrokerProcessId(broker,failedStart,pid);
        neverExposed=neverExposed&&status!=0&&!pid;
        llc::u2_t completedPid=0,code=0;
        done=llc::processBrokerInfo(broker,failedStart,completedPid,code)==0;
        if(!collect(broker,failedStart,captured,out,err))break;
        if(done&&captured.brokerResult)break;
        Sleep(10);
    }while(GetTickCount64()<deadline);
    // The deliberately absent file must not yield a PID usable for window input.
    if(!done){llc::processBrokerClose(broker,failedStart,true);return false;}
    const bool closedCleanly=llc::processBrokerClose(broker,failedStart)==0;
    return neverExposed&&closedCleanly&&captured.brokerResult&&llc::failed(*captured.brokerResult);
}
static int selfTest(const Options& original){
    Options opts=original;opts.startupMs=1000;opts.closeMs=1000;
    const fs::path dir=uniqueDirectory(opts.report);std::vector<Result> results;
    for(const auto* mode:{L"echo",L"fail",L"hang"}){
        Result r;r.id=mode;r.binary=ownPath().wstring();r.work=(dir/mode/L"work").wstring();fs::create_directories(r.work);
        const bool echo=std::wstring(mode)==L"echo",hang=std::wstring(mode)==L"hang";
        r.expected=echo?L"passed":hang?L"timeout":L"failed";
        std::vector<Step> steps;if(echo){std::istringstream s("wait 25\n");steps=parse(s,opts.scriptMs);}
        r=execute(std::move(r),dir/mode,opts,steps,L" --fixture "+std::wstring(mode),echo?"hello!\n":"");
        if(r.status==r.expected){
            const bool ok=echo?r.stdinSent&&r.livePid&&r.pid&&r.exitCode==llc::u2_t{0}&&r.dispatched==1&&fileEquals(r.out,"PID="+std::to_string(r.pid)+"\nhello!\n")&&fileEquals(r.err,"err\n")
                :hang?r.stopped&&r.brokerClosed&&r.exitCode==llc::u2_t{1}:r.exitCode==llc::u2_t{7}&&r.brokerClosed;
            if(!ok){r.status=L"self_test_failed";r.detail=L"expected broker evidence differs";}else r.fixtureVerified=true;
        }results.push_back(std::move(r));
    }
    for(const bool terminal : {true,false}){
        Result key;key.id=terminal?L"terminal_key_exit":L"premature_key_exit";key.expected=terminal?L"passed":L"failed";
        key.binary=ownPath().wstring();key.work=(dir/key.id/L"work").wstring();fs::create_directories(key.work);
        std::istringstream script(terminal?"key ESC\n":"key ESC\nkey TAB\n");
        const auto caseDir=dir/key.id;
        key=execute(std::move(key),caseDir,opts,parse(script,opts.scriptMs),L" --fixture exit_window","",true);
        key.fixtureVerified=key.status==key.expected&&key.brokerClosed&&key.exitCode==llc::u2_t{0}&&key.inputsPosted==1&&key.steps>key.dispatched&&
            fileEquals(key.out,"key_down ESC\n")&&(terminal?key.releaseOmitted==1:key.releaseOmitted==0);
        if(!key.fixtureVerified)key.status=L"self_test_failed";results.push_back(std::move(key));
    }
    Result early;early.id=L"early_exit_in_wait";early.expected=L"failed";early.binary=ownPath().wstring();early.work=(dir/L"early_exit"/L"work").wstring();fs::create_directories(early.work);
    {std::istringstream script("wait 1000\nwait 25\n");early=execute(std::move(early),dir/L"early_exit",opts,parse(script,opts.scriptMs),L" --fixture early_exit");}
    early.fixtureVerified=early.status==early.expected&&early.brokerClosed&&early.exitCode==llc::u2_t{0}&&early.dispatched==0&&early.inputsPosted==0&&early.steps==2;
    if(!early.fixtureVerified)early.status=L"self_test_failed";results.push_back(std::move(early));
    Result tail;tail.id=L"terminal_release_tail";tail.expected=L"passed";
    {std::istringstream terminal("key ESC\n"),nonterminal("key ESC\nkey TAB\n"),explicitWait("key_down ESC\nwait 80\nkey_up ESC\n");
        size_t releases=0,holds=0;
        auto steps=parse(terminal,opts.scriptMs);
        tail.fixtureVerified=terminalReleaseTail(steps,1,releases,holds)&&releases==1&&holds==1&&terminalReleaseTail(steps,2,releases,holds)&&releases==1&&holds==0
            && !terminalReleaseTail(parse(nonterminal,opts.scriptMs),1,releases,holds)&&!terminalReleaseTail(parse(explicitWait,opts.scriptMs),1,releases,holds);
    }tail.status=tail.fixtureVerified?L"passed":L"failed";results.push_back(std::move(tail));
    Result rejected;rejected.id=L"pid_rejections";rejected.expected=L"passed";rejected.fixtureVerified=rejectedPidFixture(dir/L"pid_rejections");rejected.status=rejected.fixtureVerified?L"passed":L"failed";rejected.detail=L"invalid, pre-run, closed and failed-start handles expose no usable PID";results.push_back(std::move(rejected));
    Result parser;parser.id=L"script_parser";parser.expected=L"passed";
    try{std::istringstream s("move 10 20\nclick left\nkey_down SHIFT\nkey A\nkey_up SHIFT\nwait 2\n");const auto steps=parse(s,1000);
        bool parserRejected=false;try{std::istringstream bad("down left\n");(void)parse(bad,1000);}catch(...){parserRejected=true;}
        parser.fixtureVerified=steps.size()==10&&parserRejected;parser.status=parser.fixtureVerified?L"passed":L"failed";
    }catch(...){parser.status=L"failed";}results.push_back(std::move(parser));
    Result window;window.id=L"hidden_message_fixture";window.expected=L"passed";window.fixtureVerified=windowFixture();window.status=window.fixtureVerified?L"passed":L"failed";results.push_back(std::move(window));
    Options missing=opts;missing.bin=dir;Result m=run(L"no-such-app",missing,dir/L"missing");m.expected=L"not_built";results.push_back(std::move(m));
    Result dll=run(L"module.dll",missing,dir/L"dll");dll.expected=L"host_required";results.push_back(std::move(dll));
    report(dir/L"results.json",results,true);bool ok=true;
    for(const auto& r:results){std::wcout<<r.id<<L": "<<r.status<<L" expected "<<r.expected<<L"\n";ok=ok&&r.status==r.expected;}
    std::wcout<<L"Report: "<<(dir/L"results.json").wstring()<<L"\n";return ok?0:1;
}
static void usage(){std::wcout<<L"llc_test_applications --list | --self-test | (--case NAME | --all) [--script FILE | --scripts-dir DIR] [--bin DIR] [--report-dir DIR] --allow-windows\n";}
static int runnerMain(int argc,wchar_t** argv){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    try{
        if(argc==3&&std::wstring(argv[1])==L"--fixture")return fixture(argv[2]);
        Options opts;opts.bin=ownPath().parent_path();opts.report=opts.bin/L"llc_test_applications_results";bool list=false,test=false;
        for(int i=1;i<argc;++i){
            const std::wstring arg=argv[i];auto value=[&](){if(++i>=argc)throw std::runtime_error("missing option value");return std::wstring(argv[i]);};
            if(arg==L"--list")list=true;else if(arg==L"--self-test")test=true;else if(arg==L"--all")opts.all=true;
            else if(arg==L"--case")opts.selected=value();else if(arg==L"--bin")opts.bin=fs::absolute(value());
            else if(arg==L"--script")opts.script=fs::absolute(value());else if(arg==L"--scripts-dir")opts.scriptsDir=fs::absolute(value());
            else if(arg==L"--report-dir")opts.report=fs::absolute(value());else if(arg==L"--allow-windows")opts.allowWindows=true;
            else if(arg==L"--help"){usage();return 0;}else throw std::runtime_error("unknown option");
        }
        if(int(list)+int(test)+int(opts.all)+int(!opts.selected.empty())!=1||(!opts.script.empty()&&!opts.scriptsDir.empty())|| (opts.all&&!opts.script.empty())){usage();return 2;}
        if(list){for(const auto* name:Applications)std::wcout<<name<<L"\n";return 0;}
        if(test)return selfTest(opts);
        if(!opts.all&&!validName(opts.selected))throw std::runtime_error("application name only");
        const auto dir=uniqueDirectory(opts.report);std::vector<Result> results;bool passed=true;
        std::vector<std::wstring> names;if(opts.all)for(const auto* app:Applications)names.emplace_back(app);else names.push_back(opts.selected);
        bool stop=false;
        for(const auto& name:names){
            Result r;
            if(stop){r.id=name;r.status=L"not_run";r.detail=L"prior broker cleanup or completion was unconfirmed";}
            else r=run(name,opts,dir/name);std::wcout<<r.id<<L": "<<r.status<<L" ("<<r.detail<<L")\n";
            passed=passed&&r.status==L"passed";results.push_back(r);report(dir/L"results.json",results,false);
            stop=stop||r.status==L"broker_error";
        }std::wcout<<L"Report: "<<(dir/L"results.json").wstring()<<L"\n";return passed?0:1;
    }catch(const std::exception& e){std::cerr<<"Runner error: "<<e.what()<<"\n";return 2;}
}

int main(int argc,char** argv){
    // The narrow CRT entry point initializes environ for LLC's existing helper.
    std::vector<std::wstring> arguments;
    for(int i=0;i<argc;++i)arguments.push_back(fs::path(argv[i]).wstring());
    std::vector<wchar_t*> pointers;
    for(auto& argument:arguments)pointers.push_back(argument.data());
    return runnerMain(argc,pointers.data());
}