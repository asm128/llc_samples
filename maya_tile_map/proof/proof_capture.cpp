#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {
    struct WindowSearch { DWORD processId; HWND window = nullptr; };

    BOOL CALLBACK findWindow(HWND window, LPARAM parameter) {
        auto & search = *reinterpret_cast<WindowSearch *>(parameter);
        DWORD owner = 0;
        GetWindowThreadProcessId(window, &owner);
        if(owner == search.processId && GetWindow(window, GW_OWNER) == nullptr
        && IsWindowVisible(window)) {
            search.window = window;
            return FALSE;
        }
        return TRUE;
    }

    struct Frame {
        int width = 0;
        int height = 0;
        std::vector<std::uint32_t> pixels;
        bool printWindowSucceeded = false;
        COLORREF sampleBefore = CLR_INVALID;
        COLORREF sampleAfterPrint = CLR_INVALID;
        COLORREF sampleAfterClient = CLR_INVALID;
        std::size_t differentPixels(const Frame & other) const {
            if(width != other.width || height != other.height) return 0;
            std::size_t changed = 0;
            for(std::size_t i = 0; i < pixels.size(); ++i)
                changed += pixels[i] != other.pixels[i];
            return changed;
        }
        bool hasVisibleStructure() const {
            if(pixels.empty()) return false;
            const auto first = pixels.front();
            std::size_t unlike = 0;
            for(auto pixel : pixels) unlike += pixel != first;
            return unlike > pixels.size() / 100;
        }
    };

    Frame capture(HWND window) {
        Frame frame;
        RECT bounds{};
        GetClientRect(window, &bounds);
        frame.width = bounds.right;
        frame.height = bounds.bottom;
        if(frame.width <= 0 || frame.height <= 0) return frame;
        HDC windowDc = GetDC(window);
        HDC memory = CreateCompatibleDC(windowDc);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = frame.width;
        info.bmiHeader.biHeight = -frame.height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void * raw = nullptr;
        HBITMAP bitmap = CreateDIBSection(memory, &info, DIB_RGB_COLORS, &raw, nullptr, 0);
        if(bitmap && raw) {
            HGDIOBJ old = SelectObject(memory, bitmap);
            PatBlt(memory, 0, 0, frame.width, frame.height, WHITENESS);
            GdiFlush();
            frame.sampleBefore = GetPixel(memory, 10, 10);
            frame.printWindowSucceeded = PrintWindow(window, memory, PW_CLIENTONLY) != FALSE;
            GdiFlush();
            frame.sampleAfterPrint = GetPixel(memory, 10, 10);
            if(!frame.printWindowSucceeded)
                SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memory), PRF_CLIENT);
            const auto count = static_cast<std::size_t>(frame.width) * frame.height;
            frame.pixels.assign(static_cast<std::uint32_t *>(raw), static_cast<std::uint32_t *>(raw) + count);
            if(!frame.hasVisibleStructure()) {
                SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memory), PRF_CLIENT);
                GdiFlush();
                frame.sampleAfterClient = GetPixel(memory, 10, 10);
                frame.pixels.assign(static_cast<std::uint32_t *>(raw), static_cast<std::uint32_t *>(raw) + count);
            }
            SelectObject(memory, old);
            DeleteObject(bitmap);
        }
        DeleteDC(memory);
        ReleaseDC(window, windowDc);
        return frame;
    }

    bool saveBmp(const Frame & frame, const std::filesystem::path & path) {
        if(frame.pixels.empty()) return false;
        BITMAPFILEHEADER file{};
        BITMAPINFOHEADER image{};
        image.biSize = sizeof(image);
        image.biWidth = frame.width;
        image.biHeight = -frame.height;
        image.biPlanes = 1;
        image.biBitCount = 32;
        image.biCompression = BI_RGB;
        image.biSizeImage = static_cast<DWORD>(frame.pixels.size() * sizeof(std::uint32_t));
        file.bfType = 0x4D42;
        file.bfOffBits = sizeof(file) + sizeof(image);
        file.bfSize = file.bfOffBits + image.biSizeImage;
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char *>(&file), sizeof(file));
        out.write(reinterpret_cast<const char *>(&image), sizeof(image));
        out.write(reinterpret_cast<const char *>(frame.pixels.data()), image.biSizeImage);
        return static_cast<bool>(out);
    }

    Frame loadBmp(const std::filesystem::path & path) {
        Frame frame;
        std::ifstream in(path, std::ios::binary);
        if(!in) return frame;
        BITMAPFILEHEADER file{};
        BITMAPINFOHEADER image{};
        in.read(reinterpret_cast<char *>(&file), sizeof(file));
        in.read(reinterpret_cast<char *>(&image), sizeof(image));
        if(!in || file.bfType != 0x4D42 || image.biSize != sizeof(image)
        || image.biBitCount != 32 || image.biCompression != BI_RGB
        || image.biWidth <= 0 || image.biWidth > 8192 || image.biHeight == 0
        || image.biHeight > 8192 || image.biHeight < -8192)
            return frame;
        frame.width = image.biWidth;
        frame.height = image.biHeight < 0 ? -image.biHeight : image.biHeight;
        frame.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height);
        in.seekg(file.bfOffBits);
        in.read(reinterpret_cast<char *>(frame.pixels.data()),
            static_cast<std::streamsize>(frame.pixels.size() * sizeof(std::uint32_t)));
        if(!in) return {};
        if(image.biHeight > 0)
            for(int y = 0; y < frame.height / 2; ++y)
                std::swap_ranges(frame.pixels.begin() + static_cast<std::size_t>(y) * frame.width,
                    frame.pixels.begin() + static_cast<std::size_t>(y + 1) * frame.width,
                    frame.pixels.begin() + static_cast<std::size_t>(frame.height - 1 - y) * frame.width);
        return frame;
    }

    Frame waitForFrame(const std::filesystem::path & path) {
        for(int i = 0; i < 100; ++i) {
            Frame frame = loadBmp(path);
            if(frame.hasVisibleStructure()) return frame;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        return loadBmp(path);
    }
}

int wmain(int argc, wchar_t ** argv) {
    if(argc < 3) {
        std::wcerr << L"Usage: proof_capture.exe <maya_tile_map.exe> <output-directory> [--proof-camera] [--proof-toggle] [app arguments...]\n";
        return 2;
    }
    const std::filesystem::path executable = std::filesystem::absolute(argv[1]);
    const std::filesystem::path output = std::filesystem::absolute(argv[2]);
    if(!std::filesystem::exists(executable)) return 3;
    std::filesystem::create_directories(output);
    std::filesystem::path appInitialPath, appChangedPath, editedObjPath;
    bool proofCamera = false;
    bool proofToggle = false;
    for(int i = 3; i + 1 < argc; ++i) {
        if(std::wstring(argv[i]) == L"--proof-camera") proofCamera = true;
        if(std::wstring(argv[i]) == L"--proof-toggle") proofToggle = true;
        if(std::wstring(argv[i]) == L"--capture-initial") appInitialPath = argv[i + 1];
        if(std::wstring(argv[i]) == L"--capture-on-edit") appChangedPath = argv[i + 1];
        if(std::wstring(argv[i]) == L"--export-on-edit") editedObjPath = argv[i + 1];
    }
    if(argc > 3 && std::wstring(argv[argc - 1]) == L"--proof-camera") proofCamera = true;
    if(argc > 3 && std::wstring(argv[argc - 1]) == L"--proof-toggle") proofToggle = true;
    if(!appInitialPath.empty() && appInitialPath.is_relative()) appInitialPath = executable.parent_path() / appInitialPath;
    if(!appChangedPath.empty() && appChangedPath.is_relative()) appChangedPath = executable.parent_path() / appChangedPath;
    if(!editedObjPath.empty() && editedObjPath.is_relative()) editedObjPath = executable.parent_path() / editedObjPath;
    if(!appInitialPath.empty()) std::filesystem::remove(appInitialPath);
    if(!appChangedPath.empty()) std::filesystem::remove(appChangedPath);
    if(!editedObjPath.empty()) std::filesystem::remove(editedObjPath);
    const std::wstring desktopName = L"MayaTileMapProof_" + std::to_wstring(GetCurrentProcessId());
    HDESK desktop = CreateDesktopW(desktopName.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if(!desktop) {
        std::wcerr << L"CreateDesktop failed: " << GetLastError() << L'\n';
        return 4;
    }
    std::wstring command = L"\"" + executable.wstring() + L"\"";
    for(int i = 3; i < argc; ++i)
        if(std::wstring(argv[i]) != L"--proof-camera" && std::wstring(argv[i]) != L"--proof-toggle")
            command += L" \"" + std::wstring(argv[i]) + L"\"";
    std::wstring workdir = executable.parent_path().wstring();
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.lpDesktop = const_cast<LPWSTR>(desktopName.c_str());
    PROCESS_INFORMATION process{};
    const BOOL started = CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr,
        FALSE, 0, nullptr, workdir.c_str(), &startup, &process);
    if(!started) {
        std::wcerr << L"CreateProcess failed: " << GetLastError() << L'\n';
        CloseDesktop(desktop);
        return 5;
    }
    WindowSearch search{process.dwProcessId};
    for(int i = 0; i < 100 && !search.window; ++i) {
        EnumDesktopWindows(desktop, findWindow, reinterpret_cast<LPARAM>(&search));
        if(WaitForSingleObject(process.hProcess, 0) != WAIT_TIMEOUT) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    int result = 0;
    if(!search.window) {
        std::wcerr << L"No application window found on the isolated desktop.\n";
        result = 6;
    }
    else {
        char className[128]{};
        char windowTitle[128]{};
        GetClassNameA(search.window, className, sizeof(className));
        GetWindowTextA(search.window, windowTitle, sizeof(windowTitle));
        std::cout << "WindowClass=" << className << " WindowTitle=" << windowTitle << '\n';
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        Frame initialPrint = capture(search.window);
        if(!initialPrint.hasVisibleStructure()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            initialPrint = capture(search.window);
        }
        const auto initialPrintPath = output / "maya_tile_map_printwindow_initial.bmp";
        saveBmp(initialPrint, initialPrintPath);
        const Frame initial = appInitialPath.empty() ? initialPrint : waitForFrame(appInitialPath);
        if(!initial.hasVisibleStructure()) result = 7;
        if(proofToggle) {
            PostMessageW(search.window, WM_MOUSEMOVE, 0, MAKELPARAM(720, 30));
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            PostMessageW(search.window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(720, 30));
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            PostMessageW(search.window, WM_LBUTTONUP, 0, MAKELPARAM(720, 30));
            std::this_thread::sleep_for(std::chrono::milliseconds(750));
        }
        if(proofCamera) {
            PostMessageW(search.window, WM_MOUSEMOVE, 0, MAKELPARAM(500, 400));
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            PostMessageW(search.window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(500, 400));
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            for(int step = 1; step <= 4; ++step) {
                PostMessageW(search.window, WM_MOUSEMOVE, MK_RBUTTON,
                    MAKELPARAM(500 + step * 40, 400));
                std::this_thread::sleep_for(std::chrono::milliseconds(750));
            }
            PostMessageW(search.window, WM_RBUTTONUP, 0, MAKELPARAM(660, 400));
            PostMessageW(search.window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA),
                MAKELPARAM(660, 400));
            std::this_thread::sleep_for(std::chrono::milliseconds(750));
            saveBmp(capture(search.window), output / "maya_tile_map_printwindow_camera.bmp");
        }
        PostMessageW(search.window, WM_KEYDOWN, 'E', 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(750));
        PostMessageW(search.window, WM_KEYUP, 'E', 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        Frame changedPrint = capture(search.window);
        if(!changedPrint.hasVisibleStructure()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            changedPrint = capture(search.window);
        }
        const auto changedPrintPath = output / "maya_tile_map_printwindow_raised_tile.bmp";
        saveBmp(changedPrint, changedPrintPath);
        const Frame changed = appChangedPath.empty() ? changedPrint : waitForFrame(appChangedPath);
        if(!changed.hasVisibleStructure()) result = 8;
        const auto changedPixels = initial.differentPixels(changed);
        DWORD_PTR messageResult = 0;
        const bool responsive = WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT
            && SendMessageTimeoutW(search.window, WM_NULL, 0, 0,
                SMTO_ABORTIFHUNG, 1500, &messageResult) != 0;
        if(changedPixels < 100 || !responsive) result = 9;
        bool editedObjValid = editedObjPath.empty();
        std::size_t objVertices = 0, objFaces = 0;
        if(!editedObjPath.empty()) {
            std::ifstream obj(editedObjPath);
            std::string line;
            bool oneEdit = false;
            while(std::getline(obj, line)) {
                oneEdit |= line == "# edits_in_session 1";
                objVertices += line.starts_with("v ");
                objFaces += line.starts_with("f ");
            }
            editedObjValid = oneEdit && objVertices >= 4 && objFaces >= 2;
            if(!editedObjValid) result = 10;
        }
        std::cout << "InitialPrintWindow=" << initialPrint.printWindowSucceeded
                  << " InitialVisibleStructure=" << initial.hasVisibleStructure()
                  << " InitialPrintWindowVisible=" << initialPrint.hasVisibleStructure()
                  << " InitialSamples=" << initialPrint.sampleBefore << ',' << initialPrint.sampleAfterPrint << ',' << initialPrint.sampleAfterClient
                  << " ChangedPrintWindow=" << changedPrint.printWindowSucceeded
                  << " ChangedVisibleStructure=" << changed.hasVisibleStructure()
                  << " ChangedPrintWindowVisible=" << changedPrint.hasVisibleStructure()
                  << " ChangedSamples=" << changedPrint.sampleBefore << ',' << changedPrint.sampleAfterPrint << ',' << changedPrint.sampleAfterClient
                  << " ChangedPixels=" << changedPixels
                  << " CameraInputPosted=" << proofCamera
                  << " RendererTogglePosted=" << proofToggle
                  << " ProcessResponsive=" << responsive
                  << " EditedObjValid=" << editedObjValid
                  << " ObjVertices=" << objVertices << " ObjFaces=" << objFaces << '\n';
        std::wcout << L"InitialImage=" << (appInitialPath.empty() ? initialPrintPath : appInitialPath).wstring() << L'\n'
                   << L"ChangedImage=" << (appChangedPath.empty() ? changedPrintPath : appChangedPath).wstring() << L'\n';
        PostMessageW(search.window, WM_CLOSE, 0, 0);
    }
    if(WaitForSingleObject(process.hProcess, 2000) == WAIT_TIMEOUT) TerminateProcess(process.hProcess, 1);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CloseDesktop(desktop);
    return result;
}
