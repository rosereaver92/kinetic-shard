#include "platform.hpp"
#include <DirectXPackedVector.h>
#include <wincodec.h>
#include <cmath>

using namespace ks;

namespace {
void require(bool ok, const string& name) {
    if (!ok)
        throw std::runtime_error(name);
}

struct Mask {
    UINT w = 0, h = 0;
    vector<uint8_t> v;

    Mask(IWICImagingFactory* factory, const string& path) {
        Ptr<IWICBitmapDecoder> file;
        Ptr<IWICBitmapFrameDecode> frame;
        DX(factory->CreateDecoderFromFilename(std::filesystem::path(path).c_str(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad, &file));
        DX(file->GetFrame(0, &frame));
        DX(frame->GetSize(&w, &h));
        WICPixelFormatGUID fmt{};
        DX(frame->GetPixelFormat(&fmt));
        require(fmt == GUID_WICPixelFormat8bppGray, "Expected R8 UNORM file");
        v.resize(size_t(w) * h);
        DX(frame->CopyPixels(nullptr, w, UINT(v.size()), v.data()));
    }
};

struct Range {
    float lo = FLT_MAX, hi = -FLT_MAX;
    uint64_t active = 0, invalid = 0;

    void add(float value) {
        invalid += !std::isfinite(value);
        active += std::abs(value) > .0005f;
        lo = std::min(lo, value);
        hi = std::max(hi, value);
    }
};

std::array<Range, 4> readback(const string& prefix, const string& name, UINT w, UINT h, int channels) {
    string ext = channels == 4 ? ".rgba16f" : channels == 2 ? ".rg16f" : ".r32f";
    string file = prefix + "-" + name + "-" + std::to_string(w) + "x" + std::to_string(h) + ext;
    std::ifstream in(file, std::ios::binary);
    require(bool(in), "Missing resource " + file);
    std::array<Range, 4> info;
    vector<uint16_t> half(size_t(w) * channels);
    vector<float> depth(w);
    for (UINT y = 0; y < h; ++y) {
        if (channels == 1) {
            in.read(reinterpret_cast<char*>(depth.data()), 4 * w);
            for (float z : depth)
                info[0].add(z);
        } else {
            in.read(reinterpret_cast<char*>(half.data()), std::streamsize(half.size() * 2));
            for (size_t n = 0; n < half.size(); ++n)
                info[n % channels].add(DirectX::PackedVector::XMConvertHalfToFloat(half[n]));
        }
        require(bool(in), "Truncated " + file);
    }
    require(in.peek() == EOF, "Unexpected bytes " + file);
    std::cout << name << " " << w << "x" << h;
    for (int i = 0; i < channels; ++i) {
        auto& s = info[i];
        require(s.invalid == 0, "Non-finite samples in " + name);
        std::cout << " [" << s.lo << "," << s.hi << "] active=" << s.active;
    }
    std::cout << "\n";
    return info;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 3)
        throw std::runtime_error("Usage: Signals path-to-prefix draw|clash|turn");
    const string stem = argv[1], kind = argv[2];
    require(kind == "draw" || kind == "clash" || kind == "turn", "Unknown scenario");
    DX(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    Ptr<IWICImagingFactory> wic;
    DX(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
    Mask mask(wic.Get(), stem + "-reactive.png"), alpha(wic.Get(), stem + "-transparency.png");
    UINT w = mask.w, h = mask.h;
    require(w == alpha.w && h == alpha.h, "Mismatched mask extents");
    std::array<uint32_t, 256> histogram{};
    size_t mismatch = 0;
    for (size_t i = 0; i < mask.v.size(); ++i) {
        ++histogram[mask.v[i]];
        mismatch += (mask.v[i] != 0) != (alpha.v[i] != 0);
    }
    std::cout << std::filesystem::path(stem).filename().string() << " mask " << w << "x" << h
              << " rain=" << histogram[217] << " sword=" << histogram[245] << " spark=" << histogram[255]
              << " inconsistent_coverage=" << mismatch << "\n";
    require(histogram[0] + histogram[217] + histogram[245] + histogram[255] == w * h && !mismatch,
            "Unexpected reactive or alpha values");
    require(histogram[217] > 0, "No rain mask");
    if (kind == "clash")
        require(histogram[255] > 0, "No spark mask");
    if (kind == "draw")
        require(histogram[245] > 0, "No blade mask");
    auto z = readback(stem, "depth", w, h, 1)[0];
    require(z.hi <= 1 && z.lo >= 0 && z.hi > z.lo, "Depth bounds");
    auto mv = readback(stem, "motion", w, h, 2);
    require(mv[0].lo >= -float(w) && mv[0].hi <= float(w) && mv[1].lo >= -float(h) && mv[1].hi <= float(h),
            "Motion bounds");
    auto offset = readback(stem, "refraction", w, h, 2);
    if (kind == "draw")
        require(offset[0].active + offset[1].active > 0, "No distortion");
    auto r = readback(stem, "reflection", w / 2, h / 2, 4);
    auto gi = readback(stem, "indirect", w / 2, h / 2, 4);
    require(r[0].active && gi[0].active && r[3].lo == 0 && r[3].hi == 1,
            "Missing reflections, GI or area occlusion");
    if (kind == "clash")
        require(gi[3].lo == 0 && gi[3].hi == 1, "No spark occlusion");
    auto hdr = readback(stem, "color", w, h, 4);
    auto ups = readback(stem, "upscaled", w * 3 / 2, h * 3 / 2, 4);
    require(hdr[0].hi > 1 && ups[0].hi > 1, "No HDR energy");
    wic.Reset();
    CoUninitialize();
    std::cout << "PASS: temporal and ray-traced inputs checked\n";
    return 0;
} catch (const std::exception& e) {

    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
