#include "platform.hpp"
#include <wincodec.h>
#include <cmath>

using namespace ks;

namespace {
struct RGBA {
    uint8_t r, g, b, a;
};

struct Pixels {
    UINT w{}, h{};
    vector<RGBA> pixels;

    Pixels(IWICImagingFactory* factory, const string& name) {
        Ptr<IWICBitmapDecoder> file;
        Ptr<IWICBitmapFrameDecode> frame;
        Ptr<IWICFormatConverter> convert;
        DX(factory->CreateDecoderFromFilename(std::filesystem::path(name).c_str(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad, &file));
        DX(file->GetFrame(0, &frame));
        DX(frame->GetSize(&w, &h));
        DX(factory->CreateFormatConverter(&convert));
        DX(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr,
                               0, WICBitmapPaletteTypeCustom));
        pixels.resize(size_t(w) * h);
        DX(convert->CopyPixels(nullptr, w * 4, UINT(pixels.size() * 4),
                               reinterpret_cast<BYTE*>(pixels.data())));
    }
};

void require(bool test, const string& msg) {
    if (!test)
        throw std::runtime_error(msg);
}

int delta(int src, int ui, int alpha, int finalValue) {
    return std::abs(std::min(255, ui + (src * (255 - alpha) + 127) / 255) - finalValue);
}

void compare(IWICImagingFactory* wic, const string& stem) {
    Pixels clean(wic, stem + "-clean.png"), layer(wic, stem + "-ui.png"), out(wic, stem + "-final.png");
    require(clean.w == layer.w && clean.h == layer.h && clean.w == out.w && clean.h == out.h,
            "Extent mismatch");
    size_t offLayer = 0, onLayer = 0, covered = 0, reticle = 0, thermal = 0, transparent = 0, lit = 0;
    int peak = 0;
    for (size_t i = 0; i < clean.pixels.size(); ++i) {
        auto c = clean.pixels[i], h = layer.pixels[i], v = out.pixels[i];
        transparent += v.a != 255;
        lit += h.a == 0 && v.r + v.g + v.b > 90;
        int e = std::max({delta(c.r, h.r, h.a, v.r), delta(c.g, h.g, h.a, v.g), delta(c.b, h.b, h.a, v.b)});
        peak = std::max(peak, e);
        if (h.a) {
            ++covered;
            onLayer += e > 1;
            float x = float(i % clean.w) / clean.w, y = float(i / clean.w) / clean.h;
            if (x > .446f && x < .554f && y > .398f && y < .604f)
                ++reticle;
            if (x < .25f && y > .81f)
                ++thermal;
        } else
            offLayer += e != 0;
    }
    std::cout << std::filesystem::path(stem).filename().string() << " " << clean.w << "x" << clean.h
              << " pixels=" << clean.pixels.size() << " covered=" << covered << " reticle=" << reticle
              << " thermal=" << thermal << " peak=" << peak << " outside_changed=" << offLayer
              << " blend_errors_gt_1=" << onLayer << " nonopaque=" << transparent
              << " lit_background=" << lit << "\n";
    require(transparent == 0 && lit > out.pixels.size() / 5, "Transparent or blank presentation");
    require(covered > 2000 && reticle > 50 && thermal > 80, "Insufficient visible HUD coverage");
    require(offLayer == 0 && onLayer == 0, "HUD blend mismatch");
}

void turnover(IWICImagingFactory* wic, const string& prefix, int frame) {
    auto label = [&](int i) { return prefix + "-" + std::to_string(i); };
    Pixels old(wic, label(frame - 1) + "-real-ui.png"), now(wic, label(frame) + "-real-ui.png"),
        generated(wic, label(frame) + "-gen-ui.png");
    require(old.w == now.w && old.h == now.h && old.w == generated.w && old.h == generated.h,
            "Changed UI dimensions");
    int replaced = 0, thermal = 0, mismatches = 0;
    for (size_t i = 0; i < old.pixels.size(); ++i) {
        float x = float(i % old.w) / old.w, y = float(i / old.w) / old.h;
        auto a = old.pixels[i], b = now.pixels[i];
        if (x > .44f && x < .56f && y > .397f && y < .604f)
            replaced += a.a > 128 && b.a == 0;
        if (x < .25f && y > .81f)
            thermal += a.a > 128 && b.a == 0;
        mismatches += std::memcmp(&b, &generated.pixels[i], sizeof(b)) != 0;
    }
    std::cout << "Retired reticle pixels=" << replaced << ", thermal pixels=" << thermal
              << ", current real/generated HUD disagreements=" << mismatches << "\n";
    require(replaced > 25 && thermal > 30 && mismatches == 0,
            "Stale HUD or insufficient HUD changes during turn");
}

void ab(IWICImagingFactory* wic, const string& a, const string& b) {
    Pixels on(wic, a), off(wic, b);
    require(on.w == off.w && on.h == off.h, "Different frame sizes");
    size_t affected = 0, floor = 0, material = 0;
    uint64_t error = 0;
    for (size_t i = 0; i < on.pixels.size(); ++i) {
        auto p = on.pixels[i], q = off.pixels[i];
        int d = std::abs(p.r - q.r) + std::abs(p.g - q.g) + std::abs(p.b - q.b);
        float x = float(i % on.w) / on.w, y = float(i / on.w) / on.h;
        error += d;
        if (d > 15) {
            ++affected;
            floor += y > .61f && y < .8f && x < .28f;
            material += y > .35f && y < .58f && x > .45f && x < .55f;
        }
    }
    std::cout << "DXR A/B pixels=" << on.pixels.size() << " changed_by_gt_15_rgb=" << affected
              << " floor_region=" << floor << " center_region=" << material
              << " mean_abs_channel_delta=" << double(error) / (3 * on.pixels.size()) << "\n";
    require(affected > on.pixels.size() / 50 && floor > 300 && material > 300,
            "Insufficient RT contribution");
}
} // namespace

int main(int argc, char** argv) try {
    bool paired = argc == 4 && std::string(argv[1]) == "--compare";
    if (argc != 3 && !paired)
        throw std::runtime_error(
            "Usage: LayerTests path-to-prefix center-frame-number | --compare rt.png off.png");
    DX(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    Ptr<IWICImagingFactory> factory;
    DX(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    if (paired) {
        ab(factory.Get(), argv[2], argv[3]);
        factory.Reset();
        CoUninitialize();
        return 0;
    }
    int center = std::stoi(argv[2]);
    for (int id = center - 1; id <= center + 1; ++id) {
        for (string kind : {"real", "gen"})
            compare(factory.Get(), string(argv[1]) + "-" + std::to_string(id) + "-" + kind);
    }
    turnover(factory.Get(), argv[1], center);
    std::cout << "PASS: 6 complete pre-present composites and changing overlay.\n";
    factory.Reset();
    CoUninitialize();
    return 0;
} catch (const std::exception& e) {

    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
}
