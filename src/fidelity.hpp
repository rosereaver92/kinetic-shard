#pragma once
#include "platform.hpp"
#include "scene.hpp"
#include <atomic>

namespace ks {
constexpr float cameraNear = .065f, cameraFar = 260.f;
constexpr DXGI_FORMAT sdr = DXGI_FORMAT_R8G8B8A8_UNORM;

struct FsrInputs {
    ID3D12Resource* color;
    ID3D12Resource* depth;
    ID3D12Resource* motion;
    ID3D12Resource* reactive;
    ID3D12Resource* composition;
    ID3D12Resource* output;
    ID3D12Resource* ui;
};

// Test-only, non-wrapping timestamp storage. No GPU work or allocations
// per callback in interactive mode. Each callback uses its own query heap.
struct CallbackClock {
    Ptr<ID3D12QueryHeap> heap;
    Ptr<ID3D12Resource> buffer;
    std::vector<uint8_t> types;
    void init(Device* d, UINT count);
    void begin(ID3D12GraphicsCommandList* list, uint64_t id);
    void end(ID3D12GraphicsCommandList* list, uint64_t id);
    std::vector<double> read(uint64_t graphicsHz, uint64_t computeHz) const;
};

class Fidelity {
public:
    ffxContext up{}, fg{}, proxy{};
    Provider scaler{}, generator{}, swapVersion{};
    FfxApiDimensions2D display{}, render{};
    FfxApiFloatCoords2D jitter{};
    AMD::AntiLag2DX12::Context lag{};
    bool lagReady = false, lagOn = true;
    int32_t phases = 0;
    uint64_t required = 0, optional = 0;
    std::atomic_uint64_t interpolations{0}, callbacks{0};
    std::atomic_uint errors{0};
    CallbackClock interpolationClock, realClock, generatedClock;
    FfxApiPresentCallbackFunc compose = nullptr;
    void* compositor = nullptr;
    void init(Device* device, UINT width, UINT height, bool strict, bool fallback, std::ostream& log);
    void makeSwapChain(HWND hwnd, Adapter& adapter, ID3D12CommandQueue* graphics,
                       DXGI_SWAP_CHAIN_DESC1 desc, Ptr<IDXGISwapChain4>& swap, bool generate,
                       std::ostream& log);
    void pollInput();
    void offset(uint64_t frame);
    void upscale(List* list, const FsrInputs& in, float ms, bool reset, const Camera& camera);
    void prepare(List* list, IDXGISwapChain4* swap, const FsrInputs& in, const Camera& camera,
                 uint64_t frame, float ms, bool reset);
    void beforePresent(IDXGISwapChain4* swap);
    void shutdown(IDXGISwapChain4* swap);
    ~Fidelity();

private:
    static ffxReturnCode_t interpolate(ffxDispatchDescFrameGeneration* p, void* context);
};
} // namespace ks
