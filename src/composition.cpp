#include "renderer.hpp"

namespace ks {
namespace {
State original(uint32_t state) {
    switch (state) {
        case FFX_API_RESOURCE_STATE_COMMON:
        case FFX_API_RESOURCE_STATE_PRESENT:
            return D3D12_RESOURCE_STATE_COMMON;
        case FFX_API_RESOURCE_STATE_RENDER_TARGET:
            return target;
        case FFX_API_RESOURCE_STATE_COPY_SRC:
            return copySrc;
        case FFX_API_RESOURCE_STATE_COPY_DEST:
            return copyDst;
        case FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ:
            return readAll;
        case FFX_API_RESOURCE_STATE_COMPUTE_READ:
            return read;
        case FFX_API_RESOURCE_STATE_PIXEL_READ:
            return D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        case FFX_API_RESOURCE_STATE_UNORDERED_ACCESS:
            return write;
        case FFX_API_RESOURCE_STATE_GENERIC_READ:
            return read | copySrc;
        default:
            throw std::runtime_error("Unexpected FSR presentation resource state " + std::to_string(state));
    }
}

Image borrow(FfxApiResource r) {
    if (!r.resource)
        throw std::runtime_error("Missing surface in frame generation callback");
    Image a;
    a.res = static_cast<ID3D12Resource*>(r.resource);
    a.state = original(r.state);
    a.format = sdr;
    auto desc = a.res->GetDesc();
    a.w = UINT(desc.Width);
    a.h = desc.Height;
    return a;
}
} // namespace

void Render::initComposition() {
    D3D12_DESCRIPTOR_HEAP_DESC desc{};
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    desc.NumDescriptors = UINT(compImages.size() * 16);
    desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    DX(d->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&compViews)));
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    desc.NumDescriptors = 1;
    desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    DX(d->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&compTargets)));
    sdk.compose = presentCallback;
    sdk.compositor = this;
}

ffxReturnCode_t Render::presentCallback(ffxCallbackDescFrameGenerationPresent* p, void* context) {
    auto* renderer = static_cast<Render*>(context);
    if (!renderer || !p)
        return FFX_API_RETURN_ERROR_PARAMETER;
    std::lock_guard lock(renderer->compositionLock);
    try {
        renderer->composite(*p);
        return FFX_API_RETURN_OK;
    } catch (const std::exception& e) {
        renderer->presentationError = e.what();
        ++renderer->sdk.errors;
        return FFX_API_RETURN_ERROR_RUNTIME_ERROR;
    }
}

void Render::composite(ffxCallbackDescFrameGenerationPresent& p) {
    auto* l = static_cast<ID3D12GraphicsCommandList*>(p.commandList);
    Image src = borrow(p.currentBackBuffer), dst = borrow(p.outputSwapChainBuffer),
          overlay = borrow(p.currentUI);
    const auto srcBefore = src.state, dstBefore = dst.state, uiBefore = overlay.state;
    const bool generated = p.isGeneratedFrame;
    auto& timer = generated ? sdk.generatedClock : sdk.realClock;
    timer.begin(l, p.frameID);
    bool inspect = !auditPrefix.empty() && p.frameID + 1 >= auditFrame && p.frameID <= auditFrame + 1;
    auto copy = [&](Image& image, const char* layer) {
        if (!inspect)
            return;
        string stem = auditPrefix + "-" + std::to_string(p.frameID) + (generated ? "-gen-" : "-real-");
        auditBuffers.emplace_back().enqueue(d, l, image, stem + layer);
    };
    if (src.w != ow || src.h != oh || overlay.w != ow || overlay.h != oh || dst.w != ow || dst.h != oh)
        throw std::runtime_error("Presentation extent changed");
    copy(src, "clean");
    copy(overlay, "ui");
    if (src.res->GetDesc().Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE)
        throw std::runtime_error("FG input color must allow shader reads");
    src.transition(l, readAll);
    dst.transition(l, target);
    overlay.transition(l, readAll);
    // Each pair of swapchain-owned inputs receives an immutable descriptor
    // table. Access both in one full-screen pass, independent of source alpha.
    UINT slot = 0;
    for (; slot < compImages.size(); ++slot) {
        auto& pair = compImages[slot];
        if (pair.ui == overlay.res.Get() && pair.scene == src.res.Get())
            break;
        if (!pair.ui) {
            pair = {src.res.Get(), overlay.res.Get()};
            D3D12_SHADER_RESOURCE_VIEW_DESC view{};
            view.Format = sdr;
            view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            view.Texture2D.MipLevels = 1;
            view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            auto bindImage = [&](ID3D12Resource* image, int index) {
                CPU srv = compViews->GetCPUDescriptorHandleForHeapStart();
                srv.ptr += size_t(slot * 16 + index) * srvSize;
                d->CreateShaderResourceView(image, &view, srv);
            };
            bindImage(pair.scene, Upscaled);
            bindImage(pair.ui, HudMap);
            break;
        }
    }
    if (slot == compImages.size())
        throw std::runtime_error("Unexpected swapchain UI image count");
    CPU rtv = compTargets->GetCPUDescriptorHandleForHeapStart();
    D3D12_RENDER_TARGET_VIEW_DESC destination{};
    destination.Format = sdr;
    destination.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    d->CreateRenderTargetView(dst.res.Get(), &destination, rtv);
    ID3D12DescriptorHeap* heaps[] = {compViews.Get()};
    l->SetDescriptorHeaps(1, heaps);
    l->SetGraphicsRootSignature(root.Get());
    GPU handle = compViews->GetGPUDescriptorHandleForHeapStart();
    handle.ptr += uint64_t(slot * 16) * srvSize;
    l->SetGraphicsRootDescriptorTable(2, handle);
    D3D12_VIEWPORT vp{0, 0, float(ow), float(oh), 0, 1};
    D3D12_RECT rc{0, 0, LONG(ow), LONG(oh)};
    l->RSSetViewports(1, &vp);
    l->RSSetScissorRects(1, &rc);
    l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    l->SetPipelineState(compose.Get());
    l->DrawInstanced(3, 1, 0, 0);
    copy(dst, "final");
    dst.transition(l, dstBefore);
    overlay.transition(l, uiBefore);
    src.transition(l, srcBefore);
    timer.end(l, p.frameID);
    if (generated)
        ++generatedCompositions;
    else
        ++realCompositions;
}
} // namespace ks
