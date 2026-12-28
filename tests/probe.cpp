#include "platform.hpp"
using namespace ks;

int main(int argc, char** argv) try {
    std::cout << std::unitbuf;
    Adapter a;
    a.start(std::cout, argc > 1 && string(argv[1]) == "--debug");
    auto up = available(a.device.Get(), FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, "Upscaling", std::cout);
    auto fg = available(a.device.Get(), FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION,
                        "Frame Generation", std::cout);
    available(a.device.Get(), FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_VERSION_DX12,
              "Swapchain", std::cout);
    AMD::AntiLag2DX12::Context al{};
    HRESULT hr = AMD::AntiLag2DX12::Initialize(&al, a.device.Get());
    std::cout << "Anti-Lag 2 init: 0x" << std::hex << (uint32_t)hr << '\n';
    if (SUCCEEDED(hr))
        AMD::AntiLag2DX12::DeInitialize(&al);
    bool exact = std::ranges::any_of(up, &Provider::exact413);
    std::cout << "4.1.3 upscaler: " << (exact ? "present" : "absent") << '\n'
              << "4.1.3 frame generation: "
              << (std::ranges::any_of(fg, &Provider::exact413) ? "present" : "absent") << '\n';
    return a.messages(std::cout) || up.empty() || fg.empty() ? 1 : 0;
} catch (const std::exception& e) {

    std::cerr << e.what() << '\n';
    return 1;
}
