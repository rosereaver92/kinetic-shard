#include "renderer.hpp"

namespace ks {
namespace {
constexpr auto fast = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
constexpr auto changeable = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE;
constexpr auto refit = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;

void ordered(List* cmd, Res& r) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    b.UAV.pResource = r.Get();
    cmd->ResourceBarrier(1, &b);
}
} // namespace

void Render::meshBLAS(List* cmd, Acceleration& a, ID3D12Resource* mesh, UINT count, bool dynamic) {
    D3D12_RAYTRACING_GEOMETRY_DESC geo{};
    geo.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
    geo.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    geo.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
    geo.Triangles.VertexCount = count;
    geo.Triangles.VertexBuffer = {mesh->GetGPUVirtualAddress(), sizeof(Vertex)};
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC build{};
    auto& inputs = build.Inputs;
    inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    inputs.Flags = dynamic
                       ? (changeable | D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD)
                       : fast;
    inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    inputs.NumDescs = 1;
    inputs.pGeometryDescs = &geo;
    if (!a.data) {
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
        d->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
        if (!info.ResultDataMaxSizeInBytes)
            throw std::runtime_error("BLAS prebuild failed");
        a.data = buffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, accel, true);
        a.scratch = buffer(std::max(info.ScratchDataSizeInBytes, info.UpdateScratchDataSizeInBytes),
                           D3D12_HEAP_TYPE_DEFAULT, write, true);
    }
    build.DestAccelerationStructureData = a.data->GetGPUVirtualAddress();
    build.ScratchAccelerationStructureData = a.scratch->GetGPUVirtualAddress();
    if (dynamic && a.built) {
        inputs.Flags |= refit;
        build.SourceAccelerationStructureData = build.DestAccelerationStructureData;
    }
    cmd->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
    ordered(cmd, a.data);
    a.built = true;
}

void Render::instances(List* cmd, Frame& f) {
    D3D12_RAYTRACING_INSTANCE_DESC inst[2]{};
    for (UINT i = 0; i < 2; ++i) {
        auto& dst = inst[i];
        dst.Transform[0][0] = dst.Transform[1][1] = dst.Transform[2][2] = 1;
        dst.InstanceID = i;
        dst.InstanceMask = 255;
        dst.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE;
        dst.AccelerationStructure = (i == 0 ? staticBLAS.data : f.bottom.data)->GetGPUVirtualAddress();
    }
    memcpy(f.mapped + 512, inst, sizeof(inst));
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC build{};
    auto& inputs = build.Inputs;
    inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    inputs.Flags = changeable | fast;
    inputs.NumDescs = 2;
    inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    inputs.InstanceDescs = f.upload->GetGPUVirtualAddress() + 512;
    if (!top.data) {
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
        d->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
        top.data = buffer(info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, accel, true);
        top.scratch = buffer(std::max(info.ScratchDataSizeInBytes, info.UpdateScratchDataSizeInBytes),
                             D3D12_HEAP_TYPE_DEFAULT, write, true);
    }
    build.DestAccelerationStructureData = top.data->GetGPUVirtualAddress();
    build.ScratchAccelerationStructureData = top.scratch->GetGPUVirtualAddress();
    if (top.built) {
        ordered(cmd, top.data);
        ordered(cmd, top.scratch);
        inputs.Flags |= refit;
        build.SourceAccelerationStructureData = build.DestAccelerationStructureData;
    }
    cmd->BuildRaytracingAccelerationStructure(&build, 0, nullptr);
    ordered(cmd, top.data);
    top.built = true;
}

void Render::resources(const Scene& scene, const Hud& uiAtlas) {
    auto heap = [&](D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, Ptr<ID3D12DescriptorHeap>& result,
                    bool visible = false) {
        D3D12_DESCRIPTOR_HEAP_DESC desc{};
        desc.Type = type;
        desc.NumDescriptors = count;
        if (visible)
            desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        DX(d->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&result)));
    };
    heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 20, views, true);
    heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 16, rtvs);
    heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, dsv);
    srvSize = d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    rtvSize = d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    for (UINT i = 0; i < 2; ++i) {
        Image& im = back[i];
        im.rtv = nextRTV();
        im.w = ow;
        im.h = oh;
        im.format = sdr;
        DX(swap->GetBuffer(i, IID_PPV_ARGS(&im.res)));
        d->CreateRenderTargetView(im.res.Get(), nullptr, im.rtv);
    }
    texture(Base, rw, rh, sdr, target, -1, true);
    texture(Normal, rw, rh, half4, target, -1, true);
    texture(Motion, rw, rh, half2, target, -1, true);
    texture(Depth, rw, rh, DXGI_FORMAT_R32_TYPELESS, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    texture(Reflection, rw / config.rtDiv, rh / config.rtDiv, half4, write, 0);
    texture(Indirect, rw / config.rtDiv, rh / config.rtDiv, half4, write, 1);
    texture(Additive, rw, rh, half4, target, -1, true);
    texture(Distortion, rw, rh, half2, target, -1, true);
    texture(Hdr, rw, rh, half4, write, 2);
    texture(Upscaled, ow, oh, half4, write);
    texture(Bloom, rw / 4, rh / 4, half4, write, 3);
    texture(Signs, Hud::Tex, Hud::Tex, byte1, copyDst);
    texture(Fonts, Hud::Tex, Hud::Tex, byte1, copyDst);
    texture(HudMap, ow, oh, sdr, target, -1, true);
    texture(Reactive, rw, rh, byte1, target, -1, true);
    texture(Composition, rw, rh, byte1, target, -1, true);
    static const wchar_t* labels[] = {L"Albedo.Roughness",
                                      L"Normal.Emissive",
                                      L"MotionPx",
                                      L"Depth",
                                      L"Gloss.Visibility",
                                      L"Diffuse.SparkVisibility",
                                      L"FX.Additive",
                                      L"FX.Refraction",
                                      L"Scene.HDR",
                                      L"FSR.Output",
                                      L"Bloom",
                                      L"Signs",
                                      L"Type",
                                      L"UI",
                                      L"Reactive",
                                      L"Transparency"};
    for (int i = 0; i < MapCount; ++i)
        maps[i].res->SetName(labels[i]);
    auto query = [&](UINT size, Ptr<ID3D12QueryHeap>& h) {
        D3D12_QUERY_HEAP_DESC q{};
        q.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        q.Count = size;
        DX(d->CreateQueryHeap(&q, IID_PPV_ARGS(&h)));
    };
    staticCount = UINT(scene.city.vertices.size());
    dynamicCount = UINT(scene.characters.vertices.size());
    *log << "Triangles: city " << staticCount / 3 << ", fighters " << dynamicCount / 3 << ", RT dispatch "
         << maps[Reflection].w << "x" << maps[Reflection].h << "\n";
    for (auto& f : frames) {
        f.early.init(d, D3D12_COMMAND_LIST_TYPE_DIRECT);
        f.main.init(d, D3D12_COMMAND_LIST_TYPE_DIRECT);
        if (config.asyncSkin)
            f.skin.init(d, D3D12_COMMAND_LIST_TYPE_COMPUTE);
        if (!config.asyncSkin || config.adaptive)
            f.inlineSkin.init(d, D3D12_COMMAND_LIST_TYPE_DIRECT);
        f.upload = buffer(5 * 1024 * 1024, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        D3D12_RANGE empty{};
        DX(f.upload->Map(0, &empty, reinterpret_cast<void**>(&f.mapped)));
        f.animated = buffer(uint64_t(dynamicCount) * sizeof(Vertex), D3D12_HEAP_TYPE_DEFAULT, read, true);
        query(StampCount, f.stamps);
        query(3, f.computeStamps);
        f.readback = buffer(StampCount * sizeof(uint64_t), D3D12_HEAP_TYPE_READBACK, copyDst);
        f.computeReadback = buffer(3 * sizeof(uint64_t), D3D12_HEAP_TYPE_READBACK, copyDst);
    }
    Command setup;
    setup.init(d, D3D12_COMMAND_LIST_TYPE_DIRECT);
    auto* list = setup.begin();
    vector<Res> hold;
    auto mesh = [&](const Mesh& m, Res& dst) {
        size_t bytes = m.vertices.size() * sizeof(Vertex);
        auto src = uploadBlob(m.vertices.data(), bytes);
        dst = buffer(bytes, D3D12_HEAP_TYPE_DEFAULT, copyDst);
        list->CopyBufferRegion(dst.Get(), 0, src.Get(), 0, bytes);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition = {dst.Get(), 0, copyDst, read};
        list->ResourceBarrier(1, &barrier);
        hold.push_back(src);
    };
    mesh(scene.city, statics);
    mesh(scene.characters, bindPose);
    for (int id : {Signs, Fonts}) {
        auto& im = maps[id];
        const auto& data = id == Signs ? uiAtlas.signAtlas : uiAtlas.fontAtlas;
        if (data.size() != im.w * im.h)
            throw std::runtime_error("Atlas dimensions mismatch");
        auto src = uploadBlob(data.data(), data.size());
        D3D12_TEXTURE_COPY_LOCATION to{}, from{};
        to.pResource = im.res.Get();
        to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        from.pResource = src.Get();
        from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        from.PlacedFootprint.Footprint = {byte1, im.w, im.h, 1, im.w};
        list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
        im.transition(list, readAll);
        hold.push_back(src);
    }
    if (config.rt)
        meshBLAS(list, staticBLAS, statics.Get(), staticCount, false);
    setup.submit(direct.Get());
    idle();
    staticBLAS.scratch.Reset();
}

void Render::start(HWND hwnd, const Scene& s, const Hud& hud, const Settings& settings, std::ostream& out) {
    log = &out;
    config = settings;
    ow = config.width;
    oh = config.height;
    adapter.start(out, config.debug);
    d = adapter.device.Get();
    if (config.strictDxr && adapter.ray.RaytracingTier < D3D12_RAYTRACING_TIER_1_2)
        throw std::runtime_error(
            "Strict DXR 1.2 request rejected. Check the hardware tier in the adapter log.");
    auto queue = [&](D3D12_COMMAND_LIST_TYPE type, Queue& q, uint64_t& freq) {
        D3D12_COMMAND_QUEUE_DESC desc{};
        desc.Type = type;
        DX(d->CreateCommandQueue(&desc, IID_PPV_ARGS(&q)));
        DX(q->GetTimestampFrequency(&freq));
    };
    queue(D3D12_COMMAND_LIST_TYPE_DIRECT, direct, gpuFreq);
    queue(D3D12_COMMAND_LIST_TYPE_COMPUTE, async, asyncFreq);
    DX(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&complete)));
    DX(d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&skinned)));
    event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!event)
        throw std::runtime_error("Cannot create fence event");
    sdk.lagOn = config.antiLag;
    sdk.init(d, ow, oh, config.strict, config.force3, out);
    rw = sdk.render.width;
    rh = sdk.render.height;
    BOOL support = FALSE;
    tearing = SUCCEEDED(adapter.factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &support,
                                                             sizeof(support))) &&
              support;
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = ow;
    desc.Height = oh;
    desc.Format = sdr;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    if (tearing)
        desc.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    sdk.makeSwapChain(hwnd, adapter, direct.Get(), desc, swap, config.fg, out);
    if (config.strict && !sdk.generator.exact413())
        throw std::runtime_error("Frame Generation provider did not match 4.1.3");
    DX(swap->SetMaximumFrameLatency(1));
    latency = swap->GetFrameLatencyWaitableObject();
    pipelines();
    resources(s, hud);
    if (config.fg)
        initComposition();
    out << "Graphics clock " << gpuFreq << ", compute clock " << asyncFreq << " ticks/s; tearing "
        << tearing << ", RT " << config.rt << ", VSync " << config.vsync << "\n";
    out << "Skinning and dynamic BLAS queue: " << (config.asyncSkin ? "async compute" : "direct")
        << (config.adaptive ? " with monitored waits" : "") << "\n";
}

void Render::fence(uint64_t value) {
    if (complete->GetCompletedValue() < value) {
        DX(complete->SetEventOnCompletion(value, event));
        if (WaitForSingleObject(event, 15000) != WAIT_OBJECT_0) {
            DX(d->GetDeviceRemovedReason());
            throw std::runtime_error("GPU completion timeout");
        }
    }
    if (complete->GetCompletedValue() == UINT64_MAX)
        DX(d->GetDeviceRemovedReason());
}

void Render::idle() {
    DX(direct->Signal(complete.Get(), ++tick));
    fence(tick);
}

void Render::collect(Frame& f) {
    if (!f.recorded)
        return;
    const uint64_t *a = nullptr, *b = nullptr;
    auto get = [](Res& r, const uint64_t*& ptr) {
        void* p = nullptr;
        DX(r->Map(0, nullptr, &p));
        ptr = static_cast<const uint64_t*>(p);
    };
    get(f.readback, a);
    get(f.computeReadback, b);
    Timing tm{};
    tm.id = f.number;
    tm.host = f.hostMs;
    for (UINT i = 0; i < StampCount - 1; ++i)
        tm.pass[i] = double(a[i + 1] - a[i]) * 1000. / double(gpuFreq);
    tm.gpu = double(a[StampCount - 1] - a[0]) * 1000. / double(gpuFreq);
    tm.usedCompute = f.usedCompute;
    auto skinFreq = f.usedCompute ? asyncFreq : gpuFreq;
    tm.skin = double(b[1] - b[0]) * 1000. / double(skinFreq);
    tm.refit = double(b[2] - b[1]) * 1000. / double(skinFreq);
    D3D12_RANGE none{};
    f.readback->Unmap(0, &none);
    f.computeReadback->Unmap(0, &none);
    results.push_back(tm);
    f.recorded = false;
}

void Render::begin(bool pace) {
    Frame& f = frames[frameId % 2];
    fence(f.fence);
    collect(f);
    if (config.adaptive && config.asyncSkin && !results.empty()) {
        const auto& last = results.back();
        if (last.usedCompute && policy.observe(last.pass[1], last.skin, last.refit)) {
            config.asyncSkin = false;
            *log << "Repeated long actor waits. Using the direct queue starting at base frame " << frameId
                 << ".\n";
        }
    }
    if (pace && latency)
        WaitForSingleObject(latency, 80);
    sdk.pollInput();
}

void Render::finish() {
    if (ended)
        return;
    if (complete && direct && event && SUCCEEDED(d->GetDeviceRemovedReason())) {
        idle();
        for (auto& f : frames)
            collect(f);
        std::ranges::sort(results, {}, &Timing::id);
        for (auto& im : back)
            im.res.Reset();
        sdk.shutdown(swap.Get());
        swap.Reset();
        for (const auto& c : auditBuffers)
            c.save();
        auditBuffers.clear();
        if (log) {
            *log << "FSR FG callback count " << sdk.callbacks << ", successful generated output requests "
                 << sdk.interpolations << ", callback failures " << sdk.errors << "\n";
            debugErrors += adapter.messages(*log);
            if (config.fg)
                *log << "HUD compositions: rendered " << realCompositions << ", generated "
                     << generatedCompositions << "\n";
            if (!presentationError.empty())
                *log << "Compositor failure: " << presentationError << "\n";
        }
    }
    ended = true;
    if (latency) {
        CloseHandle(latency);
        latency = nullptr;
    }
    if (event) {
        CloseHandle(event);
        event = nullptr;
    }
}

Render::~Render() {
    try {
        finish();
    } catch (const std::exception& e) {
        if (log)
            *log << e.what() << "\n";
    }
}
} // namespace ks
