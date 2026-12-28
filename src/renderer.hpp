#pragma once
#include "fidelity.hpp"
#include "hud.hpp"
#include "scheduler.hpp"
#include <mutex>

namespace ks {
using Res = Ptr<ID3D12Resource>;
using PSO = Ptr<ID3D12PipelineState>;
using Queue = Ptr<ID3D12CommandQueue>;
using State = D3D12_RESOURCE_STATES;
using CPU = D3D12_CPU_DESCRIPTOR_HANDLE;
using GPU = D3D12_GPU_DESCRIPTOR_HANDLE;
constexpr State read = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
constexpr State readAll = read | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
constexpr State write = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
constexpr State accel = D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
constexpr State target = D3D12_RESOURCE_STATE_RENDER_TARGET;
constexpr State copySrc = D3D12_RESOURCE_STATE_COPY_SOURCE;
constexpr State copyDst = D3D12_RESOURCE_STATE_COPY_DEST;
constexpr DXGI_FORMAT half4 = DXGI_FORMAT_R16G16B16A16_FLOAT, half2 = DXGI_FORMAT_R16G16_FLOAT,
                      byte1 = DXGI_FORMAT_R8_UNORM;

enum MapIndex {
    Base,
    Normal,
    Motion,
    Depth,
    Reflection,
    Indirect,
    Additive,
    Distortion,
    Hdr,
    Upscaled,
    Bloom,
    Signs,
    Fonts,
    HudMap,
    Reactive,
    Composition,
    MapCount
};

struct Image {
    Res res;
    CPU rtv{};
    State state = D3D12_RESOURCE_STATE_COMMON;
    UINT w = 0, h = 0;
    DXGI_FORMAT format{};
    void transition(ID3D12GraphicsCommandList* cmd, State to);
};

struct FrameData {
    DirectX::XMFLOAT4X4 vp, previous, inverse;
    F4 eye, look, up, right, size, jitter, blade, tip, thermal, spark, options, effects, selection;
};

static_assert(sizeof(FrameData) == 400);

struct Acceleration {
    Res data, scratch;
    bool built = false;
};

struct Command {
    Ptr<ID3D12CommandAllocator> alloc;
    Ptr<List> list;
    void init(Device* device, D3D12_COMMAND_LIST_TYPE type);
    List* begin();
    void submit(ID3D12CommandQueue* queue);
};

constexpr UINT StampCount = 10;

struct Frame {
    Command early, main, skin, inlineSkin;
    Res upload, animated, readback, computeReadback;
    uint8_t* mapped = nullptr;
    Ptr<ID3D12QueryHeap> stamps, computeStamps;
    Acceleration bottom;
    int pair = -1;
    UINT visible = 0, refits = 0;
    uint64_t fence = 0, number = 0;
    double hostMs = 0;
    bool recorded = false, usedCompute = false;
};

struct Settings {
    UINT width = 3840, height = 2160, rtDiv = 2;
    bool fg = false, strict = false, force3 = false, debug = false, rt = true, antiLag = true,
         vsync = false;
    bool ser = true, asyncSkin = true, strictDxr = false, adaptive = false;
};

struct Timing {
    uint64_t id;
    bool usedCompute = false;
    double host = 0, gpu = 0, skin = 0, refit = 0;
    std::array<double, StampCount - 1> pass{};
};

struct Capture {
    Res buffer;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
    std::string file;
    UINT width = 0, height = 0;
    DXGI_FORMAT format{};
    void enqueue(Device* d, ID3D12GraphicsCommandList* cmd, Image& image, std::string name);
    void save() const;
};

struct Render {
    Adapter adapter;
    Fidelity sdk;
    QueuePolicy policy;
    Settings config{};
    Device* d = nullptr;
    Queue direct, async;
    Ptr<IDXGISwapChain4> swap;
    Ptr<ID3D12Fence> complete, skinned;
    HANDLE event = nullptr, latency = nullptr;
    uint64_t tick = 0, frameId = 0, gpuFreq = 0, asyncFreq = 0;
    Ptr<ID3D12RootSignature> root;
    Ptr<ID3D12DescriptorHeap> views, rtvs, dsv;
    UINT srvSize = 0, rtvSize = 0, usedRTV = 0;
    PSO opaque, transparent, lighting, bloom, post, ui, skin, compose;
    Ptr<ID3D12DescriptorHeap> compViews, compTargets;

    struct CompositePair {
        ID3D12Resource* scene = nullptr;
        ID3D12Resource* ui = nullptr;
    };

    std::array<CompositePair, 32> compImages{};
    std::mutex compositionLock;
    uint64_t realCompositions = 0, generatedCompositions = 0;
    uint64_t auditFrame = UINT64_MAX;
    string auditPrefix;
    std::vector<Capture> auditBuffers;
    std::string presentationError;
    Ptr<ID3D12StateObject> rayState;
    Res shaderTable, statics, bindPose;
    Acceleration staticBLAS, top;
    std::array<Image, MapCount> maps;
    std::array<Image, 2> back;
    std::array<Frame, 2> frames;
    std::array<Bone, MaxBones> priorPose{};
    DirectX::XMFLOAT4X4 priorVP{};
    Camera previousCamera{};
    UINT staticCount = 0, dynamicCount = 0;
    UINT rw = 0, rh = 0, ow = 0, oh = 0;
    bool tearing = false, ended = false, wasTitle = false;
    std::ostream* log = nullptr;
    std::vector<Timing> results;
    std::vector<Capture> captures;
    int debugErrors = 0;
    void start(HWND hwnd, const Scene& s, const Hud& hud, const Settings& settings, std::ostream& out);
    void begin(bool pace);
    void render(const Scene& scene, const Arena& g, const View& view, const Hud& hud, float ms,
                double hostMs, bool reset, const string& shot = "", bool inspect = false);
    void finish();
    ~Render();

private:
    void fence(uint64_t value);
    void idle();
    void collect(Frame& f);
    void resources(const Scene& s, const Hud& hud);
    void pipelines();
    void rayPipeline();
    void initComposition();
    static ffxReturnCode_t presentCallback(ffxCallbackDescFrameGenerationPresent* p, void* context);
    void composite(ffxCallbackDescFrameGenerationPresent& p);
    void rootSignature();
    void meshBLAS(List* cmd, Acceleration& a, ID3D12Resource* mesh, UINT count, bool dynamic);
    void instances(List* cmd, Frame& f);
    void bind(List* cmd, Frame& f, bool compute);
    void applyData(Frame& f, const Scene& scene, const Arena& g, const View& view, const Hud& hud,
                   bool reset);
    void drawScene(Frame& f, const Scene& scene, const Hud& hud, float ms, bool reset, const string& shot,
                   bool inspect);
    Res buffer(uint64_t bytes, D3D12_HEAP_TYPE type, State state, bool uav = false);
    Res uploadBlob(const void* ptr, size_t bytes);
    void texture(int id, UINT w, UINT h, DXGI_FORMAT format, State state, int uav = -1, bool rt = false);
    CPU nextRTV();
    CPU cpuAt(UINT index) const;
    GPU gpuAt(UINT index) const;
};
} // namespace ks
