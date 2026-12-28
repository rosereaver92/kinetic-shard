#include "renderer.hpp"

namespace ks {
namespace {
vector<uint8_t> module(const string& name) {
    std::ifstream file(std::filesystem::path("shaders") / (name + ".dxil"),
                       std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Shader module missing: " + name);
    vector<uint8_t> result(size_t(file.tellg()));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(result.data()), result.size()))
        throw std::runtime_error("Shader read failed: " + name);
    return result;
}

D3D12_SHADER_BYTECODE code(const vector<uint8_t>& b) {
    return {b.data(), b.size()};
}
} // namespace

void Image::transition(ID3D12GraphicsCommandList* list, State to) {
    if (state == to)
        return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = {res.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, state, to};
    list->ResourceBarrier(1, &b);
    state = to;
}

void Command::init(Device* d, D3D12_COMMAND_LIST_TYPE type) {
    DX(d->CreateCommandAllocator(type, IID_PPV_ARGS(&alloc)));
    DX(d->CreateCommandList(0, type, alloc.Get(), nullptr, IID_PPV_ARGS(&list)));
    DX(list->Close());
}

List* Command::begin() {
    DX(alloc->Reset());
    DX(list->Reset(alloc.Get(), nullptr));
    return list.Get();
}

void Command::submit(ID3D12CommandQueue* queue) {
    DX(list->Close());
    ID3D12CommandList* l[] = {list.Get()};
    queue->ExecuteCommandLists(1, l);
}

CPU Render::cpuAt(UINT index) const {
    return {views->GetCPUDescriptorHandleForHeapStart().ptr + index * srvSize};
}

GPU Render::gpuAt(UINT index) const {
    return {views->GetGPUDescriptorHandleForHeapStart().ptr + index * srvSize};
}

CPU Render::nextRTV() {
    return {rtvs->GetCPUDescriptorHandleForHeapStart().ptr + (usedRTV++) * rtvSize};
}

void Render::rootSignature() {
    D3D12_DESCRIPTOR_RANGE ranges[] = {{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 16, 0, 0, 0},
                                       {D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 4, 0, 0, 0}};
    D3D12_ROOT_PARAMETER p[11]{};
    p[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    p[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    p[1].Constants = {1, 0, 1};
    for (UINT i = 0; i < 2; ++i) {
        p[i + 2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        p[i + 2].DescriptorTable = {1, &ranges[i]};
    }
    for (UINT i = 0; i < 6; ++i) {
        p[4 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
        p[4 + i].Descriptor = {17 + i, 0};
    }
    p[10].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    p[10].Descriptor = {7, 0};
    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = samp.AddressV = samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    samp.MaxAnisotropy = 1;
    samp.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    D3D12_ROOT_SIGNATURE_DESC desc = {UINT(std::size(p)), p, 1, &samp,
                                      D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    Ptr<ID3DBlob> blob, error;
    HRESULT hr = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error);
    if (error)
        *log << static_cast<const char*>(error->GetBufferPointer()) << "\n";
    DX(hr);
    DX(d->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
}

void Render::rayPipeline() {
    bool use69 = config.ser && adapter.shaders.HighestShaderModel >= D3D_SHADER_MODEL_6_9;
    vector<uint8_t> dxil = module(use69 ? "rays69" : "rays66");
    *log << "DXR shader library " << (use69 ? "6.9 with SER hint" : "6.6") << "\n";
    D3D12_DXIL_LIBRARY_DESC lib = {code(dxil), 0, nullptr};
    D3D12_HIT_GROUP_DESC hit{};
    hit.HitGroupExport = L"Surface";
    hit.Type = D3D12_HIT_GROUP_TYPE_TRIANGLES;
    hit.ClosestHitShaderImport = L"SurfaceHit";
    D3D12_RAYTRACING_SHADER_CONFIG payload{32, 8};
    D3D12_GLOBAL_ROOT_SIGNATURE global{root.Get()};
    D3D12_RAYTRACING_PIPELINE_CONFIG depth{1}; // both bounces are iterative in raygen
    D3D12_STATE_SUBOBJECT parts[] = {{D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY, &lib},
                                     {D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP, &hit},
                                     {D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG, &payload},
                                     {D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE, &global},
                                     {D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG, &depth}};
    D3D12_STATE_OBJECT_DESC state{D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE, UINT(std::size(parts)),
                                  parts};
    DX(d->CreateStateObject(&state, IID_PPV_ARGS(&rayState)));
    Ptr<ID3D12StateObjectProperties> props;
    DX(rayState.As(&props));
    std::array<uint8_t, 192> table{};
    const wchar_t* labels[] = {L"GlossyRayGen", L"Miss", L"Surface"};
    for (int i = 0; i < 3; ++i) {
        auto id = props->GetShaderIdentifier(labels[i]);
        if (!id)
            throw std::runtime_error("Missing mapped DXR export");
        memcpy(table.data() + 64 * i, id, D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES);
    }
    shaderTable = uploadBlob(table.data(), table.size());
}

void Render::pipelines() {
    rootSignature();
    auto cs = [&](PSO& p, const char* name) {
        auto blob = module(name);
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature = root.Get();
        desc.CS = code(blob);
        DX(d->CreateComputePipelineState(&desc, IID_PPV_ARGS(&p)));
    };
    cs(skin, "Skin");
    cs(lighting, "Shade");
    cs(bloom, "Bloom");
    auto graphics = [&](PSO& p, const char* vs, const char* ps, bool z, bool fx, bool isUI,
                        std::initializer_list<DXGI_FORMAT> buffers) {
        auto vertex = module(vs), pixel = module(ps);
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
        state.pRootSignature = root.Get();
        state.VS = code(vertex);
        state.PS = code(pixel);
        state.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        state.SampleMask = UINT_MAX;
        state.SampleDesc.Count = 1;
        state.NumRenderTargets = UINT(buffers.size());
        std::copy(buffers.begin(), buffers.end(), state.RTVFormats);
        state.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        state.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        state.RasterizerState.DepthClipEnable = TRUE;
        state.DepthStencilState.DepthEnable = z;
        state.DepthStencilState.DepthWriteMask =
            z && !fx ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        state.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        state.DSVFormat = z ? DXGI_FORMAT_D32_FLOAT : DXGI_FORMAT_UNKNOWN;
        state.BlendState.IndependentBlendEnable = fx;
        for (UINT i = 0; i < state.NumRenderTargets; ++i) {
            auto& rt = state.BlendState.RenderTarget[i];
            rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            rt.BlendEnable = fx || (isUI && std::strcmp(vs, "UIVS") == 0);
            rt.SrcBlend = rt.SrcBlendAlpha = D3D12_BLEND_ONE;
            rt.DestBlend = rt.DestBlendAlpha = isUI ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ONE;
            rt.BlendOp = rt.BlendOpAlpha = (fx && i >= 2) ? D3D12_BLEND_OP_MAX : D3D12_BLEND_OP_ADD;
            rt.LogicOp = D3D12_LOGIC_OP_NOOP;
        }
        const D3D12_INPUT_ELEMENT_DESC effectsLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
             0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
             0},
            {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
             0}};
        const D3D12_INPUT_ELEMENT_DESC hudLayout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
             0}};
        if (fx)
            state.InputLayout = {effectsLayout, 4};
        if (isUI && std::strcmp(vs, "UIVS") == 0)
            state.InputLayout = {hudLayout, 3};
        DX(d->CreateGraphicsPipelineState(&state, IID_PPV_ARGS(&p)));
    };
    graphics(opaque, "GVS", "GPS", true, false, false, {sdr, half4, half2});
    graphics(transparent, "FxVS", "FxPS", true, true, false, {half4, half2, byte1, byte1});
    graphics(post, "FullVS", "FinalPS", false, false, false, {sdr});
    graphics(ui, "UIVS", "UIPS", false, false, true, {sdr});
    if (config.fg)
        graphics(compose, "FullVS", "ComposePS", false, false, true, {sdr});
    if (config.rt)
        rayPipeline();
}

Res Render::buffer(uint64_t bytes, D3D12_HEAP_TYPE type, State state, bool uav) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = type;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = 1;
    desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (uav)
        desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    Res r;
    DX(d->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state, nullptr, IID_PPV_ARGS(&r)));
    return r;
}

Res Render::uploadBlob(const void* ptr, size_t bytes) {
    auto r = buffer(bytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    void* cpu = nullptr;
    D3D12_RANGE empty{};
    DX(r->Map(0, &empty, &cpu));
    memcpy(cpu, ptr, bytes);
    r->Unmap(0, nullptr);
    return r;
}

void Render::texture(int id, UINT w, UINT h, DXGI_FORMAT format, State state, int uav, bool rt) {
    auto& t = maps[id];
    t.w = w;
    t.h = h;
    t.format = format;
    t.state = state;
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = w;
    desc.Height = h;
    desc.DepthOrArraySize = desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Format = format;
    if (rt)
        desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (uav >= 0 || id == Upscaled)
        desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    if (id == Depth)
        desc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = id == Depth ? DXGI_FORMAT_D32_FLOAT : format;
    if (id == Depth)
        clear.DepthStencil.Depth = 1;
    DX(d->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, state,
                                  (rt || id == Depth) ? &clear : nullptr, IID_PPV_ARGS(&t.res)));
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv.Format = id == Depth ? DXGI_FORMAT_R32_FLOAT : format;
    srv.Texture2D.MipLevels = 1;
    d->CreateShaderResourceView(t.res.Get(), &srv, cpuAt(id));
    if (rt) {
        t.rtv = nextRTV();
        d->CreateRenderTargetView(t.res.Get(), nullptr, t.rtv);
    }
    if (uav >= 0)
        d->CreateUnorderedAccessView(t.res.Get(), nullptr, nullptr, cpuAt(16 + uav));
    if (id == Depth) {
        D3D12_DEPTH_STENCIL_VIEW_DESC z{};
        z.Format = DXGI_FORMAT_D32_FLOAT;
        z.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        d->CreateDepthStencilView(t.res.Get(), &z, dsv->GetCPUDescriptorHandleForHeapStart());
    }
}
} // namespace ks
