#include "fidelity.hpp"

namespace ks {
void CallbackClock::init(Device* d, UINT count) {
    if (!count)
        return;
    D3D12_QUERY_HEAP_DESC q{};
    q.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    q.Count = count * 2;
    DX(d->CreateQueryHeap(&q, IID_PPV_ARGS(&heap)));
    D3D12_HEAP_PROPERTIES heapInfo{};
    heapInfo.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = uint64_t(count) * 16;
    desc.Height = 1;
    desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    DX(d->CreateCommittedResource(&heapInfo, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
                                  nullptr, IID_PPV_ARGS(&buffer)));
    types.resize(count);
}

void CallbackClock::begin(ID3D12GraphicsCommandList* list, uint64_t id) {
    if (id >= types.size() || !list)
        return;
    if (list->GetType() == D3D12_COMMAND_LIST_TYPE_DIRECT)
        types[id] = 1;
    else if (list->GetType() == D3D12_COMMAND_LIST_TYPE_COMPUTE)
        types[id] = 2;
    else
        return;
    list->EndQuery(heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(id * 2));
}

void CallbackClock::end(ID3D12GraphicsCommandList* list, uint64_t id) {
    if (id >= types.size() || !list || !types[id])
        return;
    list->EndQuery(heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(id * 2 + 1));
    list->ResolveQueryData(heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, UINT(id * 2), 2, buffer.Get(), id * 16);
}

std::vector<double> CallbackClock::read(uint64_t graphicsHz, uint64_t computeHz) const {
    std::vector<double> result(types.size(), -1.);
    if (!buffer)
        return result;
    void* memory = nullptr;
    DX(buffer->Map(0, nullptr, &memory));
    auto* stamps = static_cast<uint64_t*>(memory);
    for (size_t i = 0; i < types.size(); ++i) {
        if (!types[i])
            continue;
        auto first = stamps[i * 2], last = stamps[i * 2 + 1];
        if (last >= first && first)
            result[i] = double(last - first) * 1000. / double(types[i] == 1 ? graphicsHz : computeHz);
    }
    D3D12_RANGE noWrites{};
    buffer->Unmap(0, &noWrites);
    return result;
}

void Fidelity::init(Device* device, UINT width, UINT height, bool strict, bool fallback,
                    std::ostream& log) {
    display = {width, height};
    auto choices = available(device, FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, "Upscaling", log);
    auto fgChoices =
        available(device, FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION, "Frame Generation", log);
    available(device, FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_VERSION_DX12, "Swapchain",
              log);
    auto exact = std::ranges::find_if(choices, &Provider::exact413);
    auto exactFG = std::ranges::find_if(fgChoices, &Provider::exact413);
    if (strict && (exact == choices.end() || exactFG == fgChoices.end()))
        throw std::runtime_error(
            "Strict 4.1.3 request rejected. The adapter does not expose both requested AMD providers.");
    ffx::CreateBackendDX12Desc backend{};
    backend.device = device;
    ffx::CreateContextDescUpscaleVersion abi{};
    abi.version = FFX_UPSCALER_VERSION;
    ffx::CreateContextDescUpscale create{};
    create.flags = FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE | FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
    create.maxRenderSize = {width * 2 / 3, height * 2 / 3};
    create.maxUpscaleSize = display;
    if (fallback || exact != choices.end()) {
        auto selected =
            fallback
                ? std::ranges::find_if(choices, [](const Provider& p) { return p.name.starts_with("3."); })
                : exact;
        if (selected == choices.end())
            throw std::runtime_error("Requested compatibility upscaler unavailable");
        ffx::CreateContextDescOverrideVersion overrideDesc{};
        overrideDesc.versionId = selected->id;
        FX(ffx::CreateContext(up, nullptr, create, backend, abi, overrideDesc));
    } else {
        FX(ffx::CreateContext(up, nullptr, create, backend, abi));
    }
    scaler = active(up, "Upscaling", log);
    if (strict && !scaler.exact413())
        throw std::runtime_error("Upscaler provider did not match 4.1.3");
    ffx::QueryDescUpscaleGetRenderResolutionFromQualityMode resolution{};
    resolution.displayWidth = width;
    resolution.displayHeight = height;
    resolution.qualityMode = FFX_UPSCALE_QUALITY_MODE_QUALITY;
    resolution.pOutRenderWidth = &render.width;
    resolution.pOutRenderHeight = &render.height;
    FX(ffx::Query(up, resolution));
    if (render.width != create.maxRenderSize.width || render.height != create.maxRenderSize.height)
        throw std::runtime_error("AMD Quality resolution differs from requested 1.5x ratio");
    ffx::QueryDescUpscaleGetJitterPhaseCount count{};
    count.displayWidth = width;
    count.renderWidth = render.width;
    count.pOutPhaseCount = &phases;
    FX(ffx::Query(up, count));
    if (phases < 1)
        throw std::runtime_error("Invalid AMD jitter phase count");
    ffxQueryDescUpscaleGetResourceRequirements req{};
    req.header.type = FFX_API_QUERY_DESC_TYPE_UPSCALE_GET_RESOURCE_REQUIREMENTS;
    FX(ffxQuery(&up, &req.header));
    required = req.required_resources;
    optional = req.optional_resources;
    log << "Quality: " << render.width << "x" << render.height << " -> " << width << "x" << height
        << ", jitter phases " << phases << ", resource flags required 0x" << std::hex << required
        << ", optional 0x" << optional << std::dec << "\n";
    HRESULT hr = AMD::AntiLag2DX12::Initialize(&lag, device);
    lagReady = hr == S_OK;
    log << "Anti-Lag 2 init 0x" << std::hex << uint32_t(hr) << std::dec << " enabled "
        << (lagReady && lagOn) << "\n";
}

void Fidelity::makeSwapChain(HWND hwnd, Adapter& a, ID3D12CommandQueue* queue, DXGI_SWAP_CHAIN_DESC1 desc,
                             Ptr<IDXGISwapChain4>& swap, bool generate, std::ostream& log) {
    if (generate) {
        ffx::CreateContextDescFrameGenerationSwapChainForHwndDX12 make{};
        DXGI_SWAP_CHAIN_FULLSCREEN_DESC fs{};
        fs.Windowed = TRUE;
        make.swapchain = swap.ReleaseAndGetAddressOf();
        make.hwnd = hwnd;
        make.dxgiFactory = a.factory.Get();
        make.gameQueue = queue;
        make.desc = &desc;
        make.fullscreenDesc = &fs;
        ffx::CreateContextDescFrameGenerationSwapChainVersionDX12 version{};
        version.version = FFX_FRAMEGENERATION_SWAPCHAIN_DX12_VERSION;
        FX(ffx::CreateContext(proxy, nullptr, make, version));
        swapVersion = active(proxy, "Swapchain", log);
        ffx::CreateContextDescFrameGeneration create{};
        create.flags = 0; // keep interpolation on the graphics queue, skinning uses compute
        create.displaySize = display;
        create.maxRenderSize = render;
        create.backBufferFormat = ffxApiGetSurfaceFormatDX12(sdr);
        ffx::CreateBackendDX12Desc backend{};
        backend.device = a.device.Get();
        ffx::CreateContextDescFrameGenerationVersion abi{};
        abi.version = FFX_FRAMEGENERATION_VERSION;
        auto list = available(a.device.Get(), FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION,
                              "Frame Generation", log);
        auto exact = std::ranges::find_if(list, &Provider::exact413);
        if (exact != list.end()) {
            ffx::CreateContextDescOverrideVersion choose{};
            choose.versionId = exact->id;
            FX(ffx::CreateContext(fg, nullptr, create, backend, abi, choose));
        } else
            FX(ffx::CreateContext(fg, nullptr, create, backend, abi));
        generator = active(fg, "Frame Generation", log);
    } else {
        Ptr<IDXGISwapChain1> chain;
        DX(a.factory->CreateSwapChainForHwnd(queue, hwnd, &desc, nullptr, nullptr, &chain));
        DX(chain.As(&swap));
    }
    DX(a.factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER));
}

void Fidelity::pollInput() {
    if (lagReady)
        DX(AMD::AntiLag2DX12::Update(&lag, lagOn, 0));
}

void Fidelity::offset(uint64_t frame) {
    ffx::QueryDescUpscaleGetJitterOffset q{};
    q.index = int32_t(frame % phases);
    q.phaseCount = phases;
    q.pOutX = &jitter.x;
    q.pOutY = &jitter.y;
    FX(ffx::Query(up, q));
}

void Fidelity::upscale(List* list, const FsrInputs& in, float ms, bool reset, const Camera& camera) {
    ffx::DispatchDescUpscale p{};
    p.commandList = list;
    p.color = ffxApiGetResourceDX12(in.color);
    p.depth = ffxApiGetResourceDX12(in.depth);
    p.motionVectors = ffxApiGetResourceDX12(in.motion);
    p.reactive = ffxApiGetResourceDX12(in.reactive);
    p.transparencyAndComposition = ffxApiGetResourceDX12(in.composition);
    p.output = ffxApiGetResourceDX12(in.output, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
    p.renderSize = render;
    p.upscaleSize = display;
    p.jitterOffset = jitter;
    p.motionVectorScale = {1, 1};
    p.enableSharpening = true;
    p.sharpness = .21f;
    p.frameTimeDelta = ms;
    p.preExposure = 1;
    p.reset = reset;
    p.cameraNear = cameraNear;
    p.cameraFar = cameraFar;
    p.cameraFovAngleVertical = camera.fov;
    p.viewSpaceToMetersFactor = 1;
    FX(ffx::Dispatch(up, p));
}

ffxReturnCode_t Fidelity::interpolate(ffxDispatchDescFrameGeneration* p, void* context) {
    auto* f = static_cast<Fidelity*>(context);
    ++f->callbacks;
    auto* list = static_cast<ID3D12GraphicsCommandList*>(p->commandList);
    f->interpolationClock.begin(list, p->frameID);
    auto rc = ffxDispatch(&f->fg, &p->header);
    f->interpolationClock.end(list, p->frameID);
    if (rc == FFX_API_RETURN_OK)
        f->interpolations += p->numGeneratedFrames;
    else
        ++f->errors;
    return rc;
}

void Fidelity::prepare(List* list, IDXGISwapChain4* swap, const FsrInputs& in, const Camera& c,
                       uint64_t frame, float ms, bool reset) {
    if (!fg)
        return;
    ffx::ConfigureDescFrameGeneration config{};
    config.swapChain = swap;
    config.frameGenerationEnabled = true;
    config.presentCallback = compose;
    config.presentCallbackUserContext = compositor;
    config.frameGenerationCallback = interpolate;
    config.frameGenerationCallbackUserContext = this;
    config.frameID = frame;
    config.generationRect = {0, 0, int(display.width), int(display.height)};
    FX(ffx::Configure(fg, config));
    ffx::DispatchDescFrameGenerationPrepareV2 p{};
    p.commandList = list;
    p.frameID = frame;
    p.renderSize = render;
    p.jitterOffset = jitter;
    p.motionVectorScale = {1, 1};
    p.frameTimeDelta = ms;
    p.reset = reset;
    p.cameraNear = cameraNear;
    p.cameraFar = cameraFar;
    p.cameraFovAngleVertical = c.fov;
    p.viewSpaceToMetersFactor = 1;
    auto set = [](float* out, V3 value) {
        out[0] = value.x;
        out[1] = value.y;
        out[2] = value.z;
    };
    set(p.cameraPosition, c.pos);
    set(p.cameraUp, c.up);
    set(p.cameraRight, c.right);
    set(p.cameraForward, c.look);
    p.depth = ffxApiGetResourceDX12(in.depth);
    p.motionVectors = ffxApiGetResourceDX12(in.motion);
    FX(ffx::Dispatch(fg, p));
    ffx::ConfigureDescFrameGenerationSwapChainRegisterUiResourceDX12 ui{};
    ui.uiResource = ffxApiGetResourceDX12(in.ui, FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ);
    ui.flags = FFX_FRAMEGENERATION_UI_COMPOSITION_FLAG_USE_PREMUL_ALPHA |
               FFX_FRAMEGENERATION_UI_COMPOSITION_FLAG_ENABLE_INTERNAL_UI_DOUBLE_BUFFERING;
    FX(ffx::Configure(proxy, ui));
}

void Fidelity::beforePresent(IDXGISwapChain4* swap) {
    if (lagReady && fg) {
        static const GUID id = {
            0x5083ae5b, 0x8070, 0x4fca, {0x8e, 0xe5, 0x35, 0x82, 0xdd, 0x36, 0x7d, 0x13}};

        struct Data {
            AMD::AntiLag2DX12::Context* context;
            bool enabled;
        } data{&lag, lagOn};

        DX(swap->SetPrivateData(id, sizeof(data), &data));
        DX(AMD::AntiLag2DX12::MarkEndOfFrameRendering(&lag));
    }
}

void Fidelity::shutdown(IDXGISwapChain4* swap) {
    if (fg && swap) {
        // The proxy presents on its own schedule. Drain the active callbacks
        // before clearing them, including the final frame's HUD pair. Disabling
        // interpolation also flushes provider work during context release.
        ffx::DispatchDescFrameGenerationSwapChainWaitForPresentsDX12 wait{};
        FX(ffx::Dispatch(proxy, wait));
        ffx::ConfigureDescFrameGeneration off{};
        off.swapChain = swap;
        off.frameGenerationEnabled = false;
        FX(ffx::Configure(fg, off));
    }
    if (fg) {
        FX(ffx::DestroyContext(fg));
        fg = nullptr;
    }
    if (proxy) {
        FX(ffx::DestroyContext(proxy));
        proxy = nullptr;
    }
    if (up) {
        FX(ffx::DestroyContext(up));
        up = nullptr;
    }
    if (lagReady) {
        AMD::AntiLag2DX12::DeInitialize(&lag);
        lagReady = false;
    }
}

Fidelity::~Fidelity() {
    if (fg)
        ffxDestroyContext(&fg, nullptr);
    if (proxy)
        ffxDestroyContext(&proxy, nullptr);
    if (up)
        ffxDestroyContext(&up, nullptr);
    if (lagReady)
        AMD::AntiLag2DX12::DeInitialize(&lag);
}
} // namespace ks
