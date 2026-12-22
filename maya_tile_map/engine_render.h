#pragma once

#include "engine_scene.h"
#include "llc_engine_d3d_app.h"
#include "llc_window.h"

namespace maya_tile_map {
    enum class RenderMode { Software, Direct3D };

    // Renders the same EngineScene with LLC's CPU and D3D backends.
    // The CPU target contains only the requested viewport; compose its BGRA
    // pixels into the application's UI at viewport.Offset. D3D's guiSurface()
    // covers the whole window. Fill it with transparent UI pixels in D3D mode,
    // or a complete opaque CPU-composited frame in Software mode after D3D has
    // created a flip-model swap chain, then call presentD3D().
    class EngineRenderer {
    public:
        EngineRenderer() = default;
        EngineRenderer(const EngineRenderer &) = delete;
        EngineRenderer & operator=(const EngineRenderer &) = delete;
        ~EngineRenderer();

        llc::err_t initialize(HWND window, llc::n2u1_t windowSize);
        llc::err_t resize(llc::n2u1_t windowSize);
        llc::err_t setMode(RenderMode mode, EngineScene & scene);
        llc::err_t refreshScene(EngineScene & scene);
        llc::err_t renderScene(EngineScene & scene, llc::rect2s1_t viewport,
                               const llc::rgbaf & clearColor, const llc::n3f2_t & lightPosition,
                               llc::f3_t time = 0);

        // Caller fills guiSurface() before this call. Optional capture reads the
        // composed GPU backbuffer before Present rotates the swap chain.
        llc::err_t presentD3D(llc::img<llc::bgra> * capture = nullptr);
        llc::err_t captureBackbuffer(llc::img<llc::bgra> & capture) const;
        llc::err_t shutdown();

        bool hasD3D() const noexcept { return d3dReady_; }
        RenderMode mode() const noexcept { return mode_; }
        const llc::SWindow::TOffscreen & cpuTarget() const noexcept { return cpuTarget_; }
        llc::SWindow::TOffscreen & cpuTarget() noexcept { return cpuTarget_; }
        llc::img<llc::bgra> * guiSurface() noexcept {
            return d3dReady_ ? &d3d_.GUIStuff.RenderTarget : nullptr;
        }
        const llc::SD3DApplication * d3d() const noexcept { return d3dReady_ ? &d3d_ : nullptr; }

    private:
        llc::err_t ensureD3D(EngineScene & scene);

        llc::SWindow::TOffscreen cpuTarget_{};
        llc::SD3DApplication d3d_{};
        HWND window_ = nullptr;
        llc::n2u1_t windowSize_{};
        llc::rgbaf clearColor_ = {0.08f, 0.09f, 0.12f, 1.0f};
        RenderMode mode_ = RenderMode::Software;
        bool d3dReady_ = false;
        bool comInitialized_ = false;
    };
}
