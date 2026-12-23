#include "engine_render.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include <wrl/client.h>

namespace maya_tile_map {
namespace {
    class ExecutableDirectory {
    public:
        ExecutableDirectory() {
            const DWORD oldLength = ::GetCurrentDirectoryW(0, nullptr);
            if(!oldLength) return;
            std::vector<wchar_t> oldDirectory(oldLength);
            const DWORD copied = ::GetCurrentDirectoryW(oldLength, oldDirectory.data());
            if(!copied || copied >= oldLength) return;
            previous_.assign(oldDirectory.data(), copied);

            std::vector<wchar_t> executable(260);
            DWORD length = 0;
            for(;;) {
                length = ::GetModuleFileNameW(nullptr, executable.data(),
                                              static_cast<DWORD>(executable.size()));
                if(!length) return;
                if(length < executable.size() - 1) break;
                if(executable.size() >= 32768) return;
                executable.resize(executable.size() * 2);
            }
            const std::wstring path(executable.data(), length);
            const std::size_t slash = path.find_last_of(L"\\/");
            if(slash == std::wstring::npos) return;
            const std::wstring directory = path.substr(0, slash + 1);
            active_ = ::SetCurrentDirectoryW(directory.c_str()) != 0;
        }

        ExecutableDirectory(const ExecutableDirectory &) = delete;
        ExecutableDirectory & operator=(const ExecutableDirectory &) = delete;
        ~ExecutableDirectory() {
            if(active_) ::SetCurrentDirectoryW(previous_.c_str());
        }
        explicit operator bool() const noexcept { return active_; }

    private:
        std::wstring previous_;
        bool active_ = false;
    };

    llc::bgra pixel(const llc::rgbaf & color) {
        const auto channel = [](float value) {
            return static_cast<llc::u0_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f);
        };
        return {channel(color.b), channel(color.g), channel(color.r), channel(color.a)};
    }
}

EngineRenderer::~EngineRenderer() {
    shutdown();
}

llc::err_t EngineRenderer::initialize(HWND window, llc::n2u1_t windowSize) {
    if(!window || !windowSize.x || !windowSize.y) return -1;
    if(d3dReady_ && window_ != window) return -1;
    window_ = window;
    return resize(windowSize);
}

llc::err_t EngineRenderer::resize(llc::n2u1_t windowSize) {
    if(windowSize_.x == windowSize.x && windowSize_.y == windowSize.y) return 0;
    if(d3dReady_ && windowSize.x && windowSize.y) {
        const llc::err_t resized = d3d_.SetWindowSize(windowSize);
        if(resized < 0) return resized;
    }
    windowSize_ = windowSize;
    return 0;
}

llc::err_t EngineRenderer::ensureD3D(EngineScene & scene) {
    if(d3dReady_) return 0;
    if(!window_ || !windowSize_.x || !windowSize_.y
    || !scene.Engine.Scene || !scene.Engine.Scene->Graphics) return -1;

    if(!comInitialized_) {
        const HRESULT hr = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if(FAILED(hr) && hr != RPC_E_CHANGED_MODE) return -1;
        comInitialized_ = SUCCEEDED(hr);
    }
    const ExecutableDirectory shaderDirectory;
    if(!shaderDirectory) return -1;
    llc::err_t result = d3d_.Initialize(window_, scene.Engine.Scene->Graphics);
    if(result < 0) return result;
    result = d3d_.CreateDeviceResources(*scene.Engine.Scene->Graphics);
    if(result < 0) return result;
    result = d3d_.SetWindowSize(windowSize_);
    if(result < 0) return result;
    d3dReady_ = true;
    return 0;
}

llc::err_t EngineRenderer::setMode(RenderMode mode, EngineScene & scene) {
    if(mode == RenderMode::Direct3D) {
        const llc::err_t result = ensureD3D(scene);
        if(result < 0) return result;
    }
    mode_ = mode;
    return 0;
}

llc::err_t EngineRenderer::refreshScene(EngineScene & scene) {
    if(!scene.Engine.Scene || !scene.Engine.Scene->Graphics) return -1;
    if(!d3dReady_) return 0;
    const ExecutableDirectory shaderDirectory;
    if(!shaderDirectory) return -1;
    d3d_.EngineGraphics = scene.Engine.Scene->Graphics;
    d3d_.Scene.IndexBuffer.clear();
    d3d_.Scene.VertexBuffer.clear();
    d3d_.Scene.VertexStride.clear();
    d3d_.Scene.ShaderResourceView.clear();
    d3d_.Scene.PixelShader.clear();
    return d3d_.CreateDeviceDependentEngineResources(
        d3d_.DeviceResources->GetD3DDevice(), *scene.Engine.Scene->Graphics);
}

llc::err_t EngineRenderer::renderScene(EngineScene & scene, llc::rect2s1_t viewport,
                                        const llc::rgbaf & clearColor,
                                        const llc::n3f2_t & lightPosition, llc::f3_t time) {
    if(!scene.Engine.Scene || !windowSize_.x || !windowSize_.y
    || viewport.Offset.x < 0 || viewport.Offset.y < 0
    || viewport.Size.x <= 0 || viewport.Size.y <= 0
    || static_cast<unsigned>(viewport.Offset.x) + static_cast<unsigned>(viewport.Size.x) > windowSize_.x
    || static_cast<unsigned>(viewport.Offset.y) + static_cast<unsigned>(viewport.Size.y) > windowSize_.y)
        return -1;
    const llc::SCamera * camera = activeCamera(scene);
    if(!camera) return -1;
    clearColor_ = clearColor;
    if(mode_ == RenderMode::Software) {
        const llc::err_t resized = cpuTarget_.resize(viewport.Size.u2(), pixel(clearColor), 0xFFFFFFFFu);
        if(resized < 0) return resized;
        return llc::drawScene(cpuTarget_.Color.View, cpuTarget_.DepthStencil.View,
            scene.Engine.Scene->RenderCache, *scene.Engine.Scene, camera->Position,
            camera->Target, camera->Up, camera->NearFar, lightPosition, time, false);
    }

    const llc::err_t initialized = ensureD3D(scene);
    if(initialized < 0) return initialized;
    auto & resources = *d3d_.DeviceResources;
    ID3D11DeviceContext3 * context = resources.GetD3DDeviceContext();
    ID3D11RenderTargetView * target = resources.GetBackBufferRenderTargetView();
    if(!context || !target || !resources.GetDepthStencilView()) return -1;
    context->OMSetRenderTargets(1, &target, resources.GetDepthStencilView());
    context->ClearRenderTargetView(target, &clearColor.r);
    context->ClearDepthStencilView(resources.GetDepthStencilView(),
                                   D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    const D3D11_VIEWPORT d3dViewport{
        static_cast<float>(viewport.Offset.x), static_cast<float>(viewport.Offset.y),
        static_cast<float>(viewport.Size.x), static_cast<float>(viewport.Size.y), 0.0f, 1.0f
    };
    context->RSSetViewports(1, &d3dViewport);
    const llc::err_t drawn = llc::d3dDrawEngineScene(d3d_.Scene, *scene.Engine.Scene,
        viewport.Size.u1(), lightPosition, camera->Position, camera->Target, camera->NearFar, time);
    const D3D11_VIEWPORT screen = resources.GetScreenViewport();
    context->RSSetViewports(1, &screen);
    return drawn;
}

llc::err_t EngineRenderer::presentD3D(llc::img<llc::bgra> * capture) {
    if(!d3dReady_ || !d3d_.DeviceResources) return -1;
    auto & resources = *d3d_.DeviceResources;
    ID3D11DeviceContext3 * context = resources.GetD3DDeviceContext();
    ID3D11RenderTargetView * target = resources.GetBackBufferRenderTargetView();
    if(!context || !target) return -1;
    context->OMSetRenderTargets(1, &target, resources.GetDepthStencilView());
    const D3D11_VIEWPORT screen = resources.GetScreenViewport();
    context->RSSetViewports(1, &screen);
    if(mode_ == RenderMode::Software)
        context->ClearRenderTargetView(target, &clearColor_.r);
    const llc::err_t composited = llc::d3dGUIDraw(resources, d3d_.GUIStuff);
    if(composited != 0) return composited < 0 ? composited : -1;
    if(capture) {
        const llc::err_t copied = captureBackbuffer(*capture);
        if(copied < 0) return copied;
    }
    return resources.Present();
}

llc::err_t EngineRenderer::captureBackbuffer(llc::img<llc::bgra> & capture) const {
    if(!d3dReady_ || !d3d_.DeviceResources) return -1;
    auto & resources = *d3d_.DeviceResources;
    ID3D11RenderTargetView * view = resources.GetBackBufferRenderTargetView();
    if(!view) return -1;
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    if(!resource) return -1;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
    if(FAILED(resource.As(&source))) return -1;
    D3D11_TEXTURE2D_DESC desc{};
    source->GetDesc(&desc);
    if(!desc.Width || !desc.Height || desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM
    || desc.SampleDesc.Count != 1) return -1;
    D3D11_TEXTURE2D_DESC stagingDesc = desc;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.BindFlags = 0;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stagingDesc.MiscFlags = 0;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    ID3D11Device3 * device = resources.GetD3DDevice();
    ID3D11DeviceContext3 * context = resources.GetD3DDeviceContext();
    if(!device || !context || FAILED(device->CreateTexture2D(&stagingDesc, nullptr,
                                                              staging.GetAddressOf()))) return -1;
    context->CopyResource(staging.Get(), source.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return -1;
    const std::size_t rowBytes = static_cast<std::size_t>(desc.Width) * sizeof(llc::bgra);
    llc::err_t result = 0;
    if(mapped.RowPitch < rowBytes || capture.resize(llc::n2u2_t{desc.Width, desc.Height}) < 0)
        result = -1;
    else
        for(unsigned y = 0; y < desc.Height; ++y)
            std::memcpy(capture[y].begin(),
                static_cast<const llc::u0_t *>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch,
                rowBytes);
    context->Unmap(staging.Get(), 0);
    return result;
}

llc::err_t EngineRenderer::shutdown() {
    if(d3dReady_ && d3d_.DeviceResources && d3d_.DeviceResources->m_swapChain) {
        const llc::err_t result = d3d_.Shutdown();
        if(result < 0) return result;
    }
    else if(d3d_.DeviceResources)
        d3d_.ReleaseDeviceResources();
    d3dReady_ = false;
    if(comInitialized_) {
        ::CoUninitialize();
        comInitialized_ = false;
    }
    return 0;
}
}
