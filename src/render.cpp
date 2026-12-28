#include "renderer.hpp"

namespace ks {
namespace {
constexpr int boneOffset = 1024, historyOffset = boneOffset + sizeof(Bone) * MaxBones;
constexpr int particleOffset = 16384, hudOffset = 2 * 1024 * 1024;
static_assert(historyOffset + sizeof(Bone) * MaxBones <= particleOffset);
static_assert(sizeof(FxVertex) == 40 && sizeof(UiVertex) == 32);

void viewport(List* list, UINT w, UINT h) {
    D3D12_VIEWPORT vp{0, 0, float(w), float(h), 0, 1};
    D3D12_RECT rect{0, 0, LONG(w), LONG(h)};
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &rect);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

void stepResource(List* cmd, Res& r, State from, State to) {
    D3D12_RESOURCE_BARRIER b{};
    b.Transition = {r.Get(), 0, from, to};
    cmd->ResourceBarrier(1, &b);
}
} // namespace

void Render::bind(List* cmd, Frame& f, bool compute) {
    ID3D12DescriptorHeap* heaps[] = {views.Get()};
    cmd->SetDescriptorHeaps(1, heaps);
    auto cb = f.upload->GetGPUVirtualAddress();
    uint64_t addresses[] = {statics->GetGPUVirtualAddress(),
                            f.animated->GetGPUVirtualAddress(),
                            bindPose->GetGPUVirtualAddress(),
                            cb + boneOffset,
                            cb + historyOffset,
                            top.data ? top.data->GetGPUVirtualAddress() : statics->GetGPUVirtualAddress()};
    if (compute) {
        cmd->SetComputeRootSignature(root.Get());
        cmd->SetComputeRootConstantBufferView(0, cb);
        cmd->SetComputeRoot32BitConstant(1, 0, 0);
        cmd->SetComputeRootDescriptorTable(2, gpuAt(0));
        cmd->SetComputeRootDescriptorTable(3, gpuAt(16));
        for (UINT i = 0; i < 6; ++i)
            cmd->SetComputeRootShaderResourceView(4 + i, addresses[i]);
        cmd->SetComputeRootUnorderedAccessView(10, addresses[1]);
    } else {
        cmd->SetGraphicsRootSignature(root.Get());
        cmd->SetGraphicsRootConstantBufferView(0, cb);
        cmd->SetGraphicsRoot32BitConstant(1, 0, 0);
        cmd->SetGraphicsRootDescriptorTable(2, gpuAt(0));
        cmd->SetGraphicsRootDescriptorTable(3, gpuAt(16));
        for (UINT i = 0; i < 6; ++i)
            cmd->SetGraphicsRootShaderResourceView(4 + i, addresses[i]);
    }
}

void Render::applyData(Frame& f, const Scene& s, const Arena& g, const View& view, const Hud& hud,
                       bool reset) {
    using namespace DirectX;
    auto& c = s.camera;
    auto vec = [](V3 v) { return XMVectorSet(v.x, v.y, v.z, 0); };
    XMMATRIX viewMatrix = XMMatrixLookToLH(vec(c.pos), vec(c.look), vec(c.up));
    XMMATRIX projection = XMMatrixPerspectiveFovLH(c.fov, float(rw) / rh, cameraNear, cameraFar);
    auto vp = XMMatrixMultiply(viewMatrix, projection);
    FrameData data{};
    XMStoreFloat4x4(&data.vp, vp);
    XMStoreFloat4x4(&data.inverse, XMMatrixInverse(nullptr, vp));
    data.previous = reset ? data.vp : priorVP;
    priorVP = data.vp;
    sdk.offset(frameId);
    float t = view.title ? view.time : g.now * .001f;
    data.eye = f4(c.pos, t);
    data.look = f4(c.look, cameraNear);
    data.up = f4(c.up, cameraFar);
    data.right = f4(c.right, c.fov);
    data.size = {float(rw), float(rh), float(ow), float(oh)};
    data.jitter = {sdk.jitter.x, sdk.jitter.y, float(maps[Reflection].w), float(maps[Reflection].h)};
    data.blade = f4(s.blade, g.kelvin());
    data.tip = f4(s.bladeTip, float(g.heat) / Arena::heatMax);
    data.thermal = f4(s.heatColor, s.flashPower);
    data.spark = f4(s.flash);
    const int group = view.title ? 0 : g.index() + 1;
    const int opponent = g.index() + 1;
    const UINT playerCount = view.title ? 0 : s.vertexOffset[1];
    f.visible = playerCount + s.vertexOffset[opponent + 1] - s.vertexOffset[opponent];
    if (f.pair != group) {
        // The owning frame fence has retired. Changing the active mesh
        // changes its primitive count, which precludes an in-place refit.
        f.bottom = {};
        f.refits = 0;
        f.pair = group;
        *log << "Active actor set " << group << ", triangles " << f.visible / 3 << ", base frame "
             << frameId << "\n";
    } else if (f.refits >= 60) {
        // Keep a long wall dive or a repeated draw from stretching BVH leaves.
        f.bottom.built = false;
        f.refits = 0;
    }
    data.selection = {float(playerCount), float(s.vertexOffset[opponent]), 0, 0};
    data.options = {config.rt ? 1.f : 0, reset ? 1.f : 0, float(frameId % 4096), float(f.visible)};
    data.effects = {1 - ease(float(g.now - g.hitAt) / 390.f), g.hero.state == Move::Dash ? 1.f : 0,
                    g.hero.state == Move::Draw ? unit(g.hero.age(g.now) / 550.f) : 0, view.title ? 1.f : 0};
    memcpy(f.mapped, &data, sizeof(data));
    memcpy(f.mapped + boneOffset, s.pose.data(), sizeof(s.pose));
    memcpy(f.mapped + historyOffset, reset ? s.pose.data() : priorPose.data(), sizeof(s.pose));
    priorPose = s.pose;
    if (s.fx.size() * sizeof(FxVertex) > hudOffset - particleOffset ||
        hud.vertices.size() * sizeof(UiVertex) > 3 * 1024 * 1024)
        throw std::runtime_error("Frame upload capacity exceeded");
    if (!s.fx.empty())
        memcpy(f.mapped + particleOffset, s.fx.data(), s.fx.size() * sizeof(FxVertex));
    if (!hud.vertices.empty())
        memcpy(f.mapped + hudOffset, hud.vertices.data(), hud.vertices.size() * sizeof(UiVertex));
}

void Render::drawScene(Frame& f, const Scene& s, const Hud& hud, float ms, bool reset, const string& shot,
                       bool inspect) {
    auto* a = f.early.begin();
    f.usedCompute = config.asyncSkin;
    auto* b = (f.usedCompute ? f.skin : f.inlineSkin).begin();
    auto* l = f.main.begin();
    auto timestamp = [&](List* cmd, UINT i) {
        cmd->EndQuery(f.stamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, i);
    };
    auto image = [&](int i) { return maps[i].res.Get(); };
    auto screen = [&](List* list, std::initializer_list<int> ids, bool clear, bool depth) {
        CPU targets[8]{};
        UINT count = 0;
        float empty[4] = {};
        for (auto id : ids) {
            maps[id].transition(list, target);
            targets[count++] = maps[id].rtv;
            if (clear)
                list->ClearRenderTargetView(maps[id].rtv, empty, 0, nullptr);
        }
        CPU z = dsv->GetCPUDescriptorHandleForHeapStart();
        list->OMSetRenderTargets(count, targets, FALSE, depth ? &z : nullptr);
    };
    timestamp(a, 0);
    bind(a, f, false);
    viewport(a, rw, rh);
    // Both branches of the shared vertex shader see only immutable memory
    // during the period in which async compute is writing the other buffer.
    a->SetGraphicsRootShaderResourceView(5, statics->GetGPUVirtualAddress());
    maps[Depth].transition(a, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    a->ClearDepthStencilView(dsv->GetCPUDescriptorHandleForHeapStart(), D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0,
                             nullptr);
    screen(a, {Base, Normal, Motion}, true, true);
    a->SetPipelineState(opaque.Get());
    a->DrawInstanced(staticCount, 1, 0, 0);
    timestamp(a, 1);
    // Only the static subset is consumed by this draw. The other queue writes the animated subset.
    b->EndQuery(f.computeStamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
    bind(b, f, true);
    stepResource(b, f.animated, read, write);
    b->SetPipelineState(skin.Get());
    b->Dispatch((f.visible + 127) / 128, 1, 1);
    stepResource(b, f.animated, write, read);
    b->EndQuery(f.computeStamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
    if (config.rt) {
        meshBLAS(b, f.bottom, f.animated.Get(), f.visible, true);
        ++f.refits;
    }
    b->EndQuery(f.computeStamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2);
    b->ResolveQueryData(f.computeStamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 3, f.computeReadback.Get(),
                        0);
    bind(l, f, false);
    viewport(l, rw, rh);
    screen(l, {Base, Normal, Motion}, false, true);
    l->SetGraphicsRoot32BitConstant(1, 1, 0);
    l->SetPipelineState(opaque.Get());
    l->DrawInstanced(f.visible, 1, 0, 0);
    if (config.rt)
        instances(l, f);
    timestamp(l, 2);
    screen(l, {Additive, Distortion, Reactive, Composition}, true, true);
    if (!s.fx.empty()) {
        D3D12_VERTEX_BUFFER_VIEW vb = {f.upload->GetGPUVirtualAddress() + particleOffset,
                                       UINT(s.fx.size() * sizeof(FxVertex)), sizeof(FxVertex)};
        l->IASetVertexBuffers(0, 1, &vb);
        l->SetPipelineState(transparent.Get());
        l->DrawInstanced(UINT(s.fx.size()), 1, 0, 0);
    }
    for (int id : {Base, Normal, Motion, Depth, Additive, Distortion, Reactive, Composition})
        maps[id].transition(l, read);
    timestamp(l, 3);
    bind(l, f, true);
    if (config.rt) {
        maps[Reflection].transition(l, write);
        maps[Indirect].transition(l, write);
        l->SetPipelineState1(rayState.Get());
        D3D12_DISPATCH_RAYS_DESC r{};
        auto addr = shaderTable->GetGPUVirtualAddress();
        r.RayGenerationShaderRecord = {addr, 32};
        r.MissShaderTable = {addr + 64, 32, 32};
        r.HitGroupTable = {addr + 128, 32, 32};
        r.Width = maps[Reflection].w;
        r.Height = maps[Reflection].h;
        r.Depth = 1;
        l->DispatchRays(&r);
    }
    maps[Reflection].transition(l, read);
    maps[Indirect].transition(l, read);
    timestamp(l, 4);
    maps[Hdr].transition(l, write);
    l->SetPipelineState(lighting.Get());
    l->Dispatch((rw + 7) / 8, (rh + 7) / 8, 1);
    maps[Hdr].transition(l, read);
    maps[Bloom].transition(l, write);
    l->SetPipelineState(bloom.Get());
    l->Dispatch((rw / 4 + 7) / 8, (rh / 4 + 7) / 8, 1);
    maps[Bloom].transition(l, readAll);
    timestamp(l, 5);
    FsrInputs in{image(Hdr),         image(Depth),    image(Motion), image(Reactive),
                 image(Composition), image(Upscaled), image(HudMap)};
    maps[Upscaled].transition(l, write);
    sdk.upscale(l, in, ms, reset, s.camera);
    maps[Upscaled].transition(l, readAll);
    timestamp(l, 6);
    bind(l, f, false);
    viewport(l, ow, oh);
    screen(l, {HudMap}, true, false);
    if (!hud.vertices.empty()) {
        D3D12_VERTEX_BUFFER_VIEW vb = {f.upload->GetGPUVirtualAddress() + hudOffset,
                                       UINT(hud.vertices.size() * sizeof(UiVertex)), sizeof(UiVertex)};
        l->IASetVertexBuffers(0, 1, &vb);
        l->SetPipelineState(ui.Get());
        l->DrawInstanced(UINT(hud.vertices.size()), 1, 0, 0);
    }
    maps[HudMap].transition(l, readAll);
    timestamp(l, 7);
    sdk.prepare(l, swap.Get(), in, s.camera, frameId, ms, reset);
    timestamp(l, 8);
    bind(l, f, false);
    viewport(l, ow, oh);
    Image& dest = back[swap->GetCurrentBackBufferIndex()];
    dest.transition(l, target);
    l->OMSetRenderTargets(1, &dest.rtv, FALSE, nullptr);
    l->SetGraphicsRoot32BitConstant(1, sdk.fg ? 1 : 0, 0);
    l->SetPipelineState(post.Get());
    l->DrawInstanced(3, 1, 0, 0);
    dest.transition(l, D3D12_RESOURCE_STATE_PRESENT);
    timestamp(l, 9);
    l->ResolveQueryData(f.stamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, StampCount, f.readback.Get(), 0);
    if (!shot.empty()) {
        captures.emplace_back().enqueue(d, l, dest, shot == "pipe:rgba" ? shot : shot + ".png");
        if (inspect) {
            static const std::pair<int, const char*> raw[] = {
                {Base, "albedo"},       {Normal, "normal"},
                {Motion, "motion"},     {Depth, "depth"},
                {Reactive, "reactive"}, {Composition, "transparency"},
                {HudMap, "hud"},        {Hdr, "color"},
                {Upscaled, "upscaled"}, {Reflection, "reflection"},
                {Indirect, "indirect"}, {Distortion, "refraction"}};
            for (auto [index, name] : raw)
                captures.emplace_back().enqueue(d, l, maps[index], shot + "-" + name);
        }
    }
    if (config.asyncSkin) {
        f.skin.submit(async.Get());
        DX(async->Signal(skinned.Get(), frameId + 1));
        f.early.submit(direct.Get());
        DX(direct->Wait(skinned.Get(), frameId + 1));
        f.main.submit(direct.Get());
    } else {
        // One submission avoids a cross-queue wait on heavily contended
        // machines. The animated UAV and BLAS barriers remain in force.
        DX(a->Close());
        DX(b->Close());
        DX(l->Close());
        ID3D12CommandList* batch[] = {a, b, l};
        direct->ExecuteCommandLists(UINT(std::size(batch)), batch);
    }
    sdk.beforePresent(swap.Get());
    HRESULT result =
        swap->Present(config.vsync ? 1 : 0, tearing && !config.vsync ? DXGI_PRESENT_ALLOW_TEARING : 0);
    if (FAILED(result)) {
        DX(d->GetDeviceRemovedReason());
        DX(result);
    }
    f.fence = ++tick;
    DX(direct->Signal(complete.Get(), f.fence));
    if (!captures.empty()) {
        fence(f.fence);
        for (const auto& c : captures)
            c.save();
        captures.clear();
    }
}

void Render::render(const Scene& scene, const Arena& g, const View& v, const Hud& hud, float ms,
                    double hostMs, bool reset, const string& shot, bool inspect) {
    Frame& f = frames[frameId % 2];
    reset = reset || !frameId || wasTitle != v.title ||
            dot(previousCamera.look, scene.camera.look) < .53f ||
            (previousCamera.pos - scene.camera.pos).length() > 2.2f;
    previousCamera = scene.camera;
    wasTitle = v.title;
    f.number = frameId;
    f.hostMs = hostMs;
    applyData(f, scene, g, v, hud, reset);
    drawScene(f, scene, hud, ms, reset, shot, inspect);
    f.recorded = true;
    if (adapter.info)
        debugErrors += adapter.messages(*log);
    ++frameId;
}
} // namespace ks
