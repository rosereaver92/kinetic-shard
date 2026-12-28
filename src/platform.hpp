#pragma once
#include <windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <amd/api/include/dx12/ffx_api_dx12.hpp>
#include <amd/upscalers/include/ffx_upscale.hpp>
#include <amd/framegeneration/include/ffx_framegeneration.hpp>
#include <amd/framegeneration/include/dx12/ffx_api_framegeneration_dx12.hpp>
#include <amd/antilag2/ffx_antilag2_dx12.h>

namespace ks {
using Microsoft::WRL::ComPtr;
using std::string;
using std::vector;
using Device = ID3D12Device5;
using List = ID3D12GraphicsCommandList4;
template <typename T> using Ptr = ComPtr<T>;

inline void check(HRESULT h, const char* operation) {
    if (FAILED(h)) {
        std::ostringstream s;
        s << operation << " failed, HRESULT 0x" << std::hex << uint32_t(h);
        throw std::runtime_error(s.str());
    }
}

#define DX(call) ::ks::check((call), #call)

inline void fxCheck(ffxReturnCode_t c, const char* operation) {
    if (c != FFX_API_RETURN_OK)
        throw std::runtime_error(string(operation) + " FSR API return " + std::to_string(c));
}

#define FX(call) ::ks::fxCheck((ffxReturnCode_t)(call), #call)

inline string narrow(std::wstring_view s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    string result(n, ' ');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), result.data(), n, nullptr, nullptr);
    return result;
}

struct Provider {
    uint64_t id;
    string name;

    bool exact413() const {
        auto p = name.find("4.1.3");
        return p != string::npos && (p == 0 || !isdigit((unsigned char)name[p - 1])) &&
               (p + 5 == name.size() || !isdigit((unsigned char)name[p + 5]));
    }
};

inline vector<Provider> available(Device* d, uint64_t type, const char* effect, std::ostream& log) {
    ffxQueryDescGetVersions q{};
    q.header.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS;
    q.createDescType = type;
    q.device = d;
    uint64_t n = 0;
    q.outputCount = &n;
    FX(ffxQuery(nullptr, &q.header));
    vector<uint64_t> ids(n);
    vector<const char*> names(n);
    q.versionIds = ids.data();
    q.versionNames = names.data();
    if (n)
        FX(ffxQuery(nullptr, &q.header));
    vector<Provider> result;
    for (size_t i = 0; i < n; ++i) {
        result.push_back({ids[i], names[i] ? names[i] : ""});
        log << effect << " available: " << result.back().name << " (0x" << std::hex << ids[i] << std::dec
            << ")\n";
    }
    return result;
}

inline Provider active(ffxContext& c, const char* effect, std::ostream& log) {
    ffxQueryGetProviderVersion q{};
    q.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
    FX(ffxQuery(&c, &q.header));
    if (!q.versionName || !q.versionId)
        throw std::runtime_error(string(effect) + " provider query returned no result");
    log << effect << " active: " << q.versionName << " (0x" << std::hex << q.versionId << std::dec << ")\n";
    return {q.versionId, q.versionName};
}

struct Adapter {
    Ptr<IDXGIFactory6> factory;
    Ptr<IDXGIAdapter1> gpu;
    Ptr<Device> device;
    Ptr<ID3D12InfoQueue> info;
    DXGI_ADAPTER_DESC1 desc{};
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 ray{};
    D3D12_FEATURE_DATA_SHADER_MODEL shaders{D3D_SHADER_MODEL_6_9};

    void start(std::ostream& log, bool debug) {
        Ptr<ID3D12DeviceFactory> devFactory;
        if (debug) {
            Ptr<ID3D12Debug> layer;
#if defined(KS_AGILITY_620)
            Ptr<ID3D12SDKConfiguration1> sdk;
            DX(D3D12GetInterface(CLSID_D3D12SDKConfiguration, IID_PPV_ARGS(&sdk)));
            DX(sdk->CreateDeviceFactory(620, ".\\D3D12\\", IID_PPV_ARGS(&devFactory)));
            DX(devFactory->GetConfigurationInterface(CLSID_D3D12Debug, IID_PPV_ARGS(&layer)));
#else
            DX(D3D12GetDebugInterface(IID_PPV_ARGS(&layer)));
#endif
            layer->EnableDebugLayer();
        }
        DX(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)));
        for (UINT i = 0;; ++i) {
            auto result = factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                                              IID_PPV_ARGS(&gpu));
            if (result == DXGI_ERROR_NOT_FOUND)
                throw std::runtime_error("No hardware DXR adapter available");
            DX(result);
            DX(gpu->GetDesc1(&desc));
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                continue;
            HRESULT created =
                devFactory
                    ? devFactory->CreateDevice(gpu.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device))
                    : D3D12CreateDevice(gpu.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device));
            if (FAILED(created))
                continue;
            DX(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &ray, sizeof(ray)));
            if (ray.RaytracingTier >= D3D12_RAYTRACING_TIER_1_0)
                break;
            device.Reset();
        }
        while (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaders, sizeof(shaders)))) {
            if (shaders.HighestShaderModel <= D3D_SHADER_MODEL_6_0)
                throw std::runtime_error("Cannot query SM6");
            shaders.HighestShaderModel = D3D_SHADER_MODEL(int(shaders.HighestShaderModel) - 1);
        }
        log << "Adapter: " << narrow(desc.Description) << " / " << (desc.DedicatedVideoMemory >> 20)
            << " MiB\n"
            << "Hardware DXR " << ray.RaytracingTier / 10 << "." << ray.RaytracingTier % 10 << " / SM "
            << (shaders.HighestShaderModel >> 4) << "." << (shaders.HighestShaderModel & 15) << "\n";
        if (shaders.HighestShaderModel < D3D_SHADER_MODEL_6_6)
            throw std::runtime_error("Shader Model 6.6 required");
        if (debug)
            DX(device.As(&info));
    }

    int messages(std::ostream& log) {
        int errors = 0;
        if (!info)
            return 0;
        for (uint64_t i = 0; i < info->GetNumStoredMessagesAllowedByRetrievalFilter(); ++i) {
            SIZE_T bytes = 0;
            info->GetMessage(i, nullptr, &bytes);
            vector<char> buf(bytes);
            auto* m = reinterpret_cast<D3D12_MESSAGE*>(buf.data());
            if (SUCCEEDED(info->GetMessage(i, m, &bytes)) &&
                m->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) {
                if (m->Severity <= D3D12_MESSAGE_SEVERITY_ERROR)
                    ++errors;
                log << "D3D12 " << m->ID << " " << m->pDescription << '\n';
            }
        }
        info->ClearStoredMessages();
        return errors;
    }
};
} // namespace ks
