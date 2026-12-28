#include "renderer.hpp"
#include <wincodec.h>

namespace ks {
namespace {
void png(const string& path, UINT w, UINT h, const uint8_t* src, UINT stride, bool mono) {
    Ptr<IWICImagingFactory> factory;
    Ptr<IWICStream> stream;
    Ptr<IWICBitmapEncoder> encoder;
    Ptr<IWICBitmapFrameEncode> frame;
    Ptr<IPropertyBag2> bag;
    DX(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    DX(factory->CreateStream(&stream));
    DX(stream->InitializeFromFilename(std::filesystem::path(path).c_str(), GENERIC_WRITE));
    DX(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    DX(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    DX(encoder->CreateNewFrame(&frame, &bag));
    DX(frame->Initialize(bag.Get()));
    DX(frame->SetSize(w, h));
    WICPixelFormatGUID fmt = mono ? GUID_WICPixelFormat8bppGray : GUID_WICPixelFormat32bppBGRA;
    auto requested = fmt;
    DX(frame->SetPixelFormat(&fmt));
    if (requested != fmt)
        throw std::runtime_error("PNG format conversion unavailable");
    if (mono)
        DX(frame->WritePixels(h, stride, h * stride, const_cast<BYTE*>(src)));
    else {
        std::vector<uint8_t> bgra(size_t(w) * h * 4);
        for (UINT row = 0; row < h; ++row) {
            for (UINT x = 0; x < w; ++x) {
                auto p = src + row * stride + x * 4;
                auto out = bgra.data() + (row * w + x) * 4;
                out[0] = p[2];
                out[1] = p[1];
                out[2] = p[0];
                out[3] = p[3];
            }
        }
        DX(frame->WritePixels(h, 4 * w, UINT(bgra.size()), bgra.data()));
    }
    DX(frame->Commit());
    DX(encoder->Commit());
}
} // namespace

void Capture::enqueue(Device* d, ID3D12GraphicsCommandList* cmd, Image& image, string name) {
    file = std::move(name);
    width = image.w;
    height = image.h;
    format = image.format;
    auto desc = image.res->GetDesc();
    UINT64 bytes = 0;
    d->GetCopyableFootprints(&desc, 0, 1, 0, &layout, nullptr, nullptr, &bytes);
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC raw{};
    raw.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    raw.Height = raw.SampleDesc.Count = 1;
    raw.DepthOrArraySize = raw.MipLevels = 1;
    raw.Width = bytes;
    raw.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    DX(d->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &raw, copyDst, nullptr,
                                  IID_PPV_ARGS(&buffer)));
    State before = image.state;
    image.transition(cmd, copySrc);
    D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
    dst.pResource = buffer.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint = layout;
    src.pResource = image.res.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    image.transition(cmd, before);
}

void Capture::save() const {
    void* data = nullptr;
    DX(buffer->Map(0, nullptr, &data));
    auto* p = static_cast<uint8_t*>(data);
    UINT stride = layout.Footprint.RowPitch;
    if (format == sdr && file == "pipe:rgba") {
        HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
        if (GetFileType(output) != FILE_TYPE_PIPE)
            throw std::runtime_error("Record-Duel requires a binary pipe");
        auto send = [&](uint8_t* src, DWORD count) {
            while (count) {
                DWORD sent = 0;
                if (!WriteFile(output, src, count, &sent, nullptr) || sent == 0)
                    throw std::runtime_error("Video encoder disconnected");
                src += sent;
                count -= sent;
            }
        };
        if (stride == width * 4)
            send(p, height * stride);
        else
            for (UINT row = 0; row < height; ++row)
                send(p + stride * row, width * 4);
    } else if (format == sdr || format == byte1) {
        png(file.ends_with(".png") ? file : file + ".png", width, height, p, stride, format == byte1);
    } else {
        const char* ext = format == half4 ? ".rgba16f" : format == half2 ? ".rg16f" : ".r32f";
        std::ofstream out(file + "-" + std::to_string(width) + "x" + std::to_string(height) + ext,
                          std::ios::binary);
        UINT n = width * (format == half4 ? 8 : 4);
        for (UINT row = 0; row < height; ++row)
            out.write(reinterpret_cast<char*>(p + stride * row), n);
        if (!out)
            throw std::runtime_error("Cannot write readback: " + file);
    }
    D3D12_RANGE empty{};
    buffer->Unmap(0, &empty);
}
} // namespace ks
