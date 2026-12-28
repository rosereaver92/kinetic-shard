#include "platform.hpp"
#include "hud.hpp"

namespace ks {
namespace {
struct Canvas {
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP image = nullptr;
    HGDIOBJ previous = nullptr;
    unsigned* pixels = nullptr;

    Canvas() {
        BITMAPINFO b{};
        auto& h = b.bmiHeader;
        h.biSize = sizeof(h);
        h.biWidth = Hud::Tex;
        h.biHeight = -Hud::Tex;
        h.biPlanes = 1;
        h.biBitCount = 32;
        h.biCompression = BI_RGB;
        image = CreateDIBSection(dc, &b, DIB_RGB_COLORS, reinterpret_cast<void**>(&pixels), nullptr, 0);
        if (!image || !dc)
            throw std::runtime_error("Cannot allocate the glyph atlas");
        previous = SelectObject(dc, image);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
    }

    void clear() {
        GdiFlush();
        memset(pixels, 0, Hud::Tex * Hud::Tex * sizeof(unsigned));
    }

    void read(vector<uint8_t>& dest) {
        GdiFlush();
        dest.resize(Hud::Tex * Hud::Tex);
        for (size_t i = 0; i < dest.size(); ++i)
            dest[i] = uint8_t(pixels[i] & 255);
    }

    ~Canvas() {
        SelectObject(dc, previous);
        DeleteObject(image);
        DeleteDC(dc);
    }
};

struct Font {
    HDC dc;
    HFONT font;
    HGDIOBJ previous;

    Font(HDC c, const wchar_t* name, int size, int weight, int width = 0) : dc(c) {
        font =
            CreateFontW(-size, width, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                        OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, name);
        if (!font)
            throw std::runtime_error("Cannot select a system font");
        previous = SelectObject(dc, font);
    }

    ~Font() {
        SelectObject(dc, previous);
        DeleteObject(font);
    }
};
} // namespace

Hud::Hud() {
    vertices.reserve(10000);
    Canvas c;
    c.clear();
    int x = 4, y = 4, row = 0;
    for (int style = 0; style < 3; ++style) {
        Font font(c.dc,
                  style == 0   ? L"Bahnschrift"
                  : style == 1 ? L"Consolas"
                               : L"Segoe UI Black",
                  style == 0   ? 84
                  : style == 1 ? 60
                               : 194,
                  style == 1   ? FW_NORMAL
                  : style == 0 ? FW_BOLD
                               : FW_BLACK);
        TEXTMETRICW tm{};
        GetTextMetricsW(c.dc, &tm);
        GLYPHMETRICS gm{};
        MAT2 mat{};
        mat.eM11.value = 1;
        mat.eM22.value = 1;
        auto measured = GetGlyphOutlineW(c.dc, 'H', GGO_METRICS, &gm, 0, nullptr, &mat);
        int height = measured == GDI_ERROR ? int(tm.tmAscent * .72f) : int(gm.gmBlackBoxY);
        int top = measured == GDI_ERROR ? tm.tmAscent - height : tm.tmAscent - int(gm.gmptGlyphOrigin.y);
        if (height < 1)
            throw std::runtime_error("Invalid type metrics");
        for (int ch = 32; ch < 127; ++ch) {
            if (style == 2 && (ch > 90 || ch < 48) && ch != ' ' && ch != '/')
                continue;
            wchar_t wc = wchar_t(ch);
            SIZE sz{};
            GetTextExtentPoint32W(c.dc, &wc, 1, &sz);
            int w = sz.cx, h = height + int(height * .28f) + 2;
            if (x + w + 7 >= Tex) {
                y += row + 7;
                row = 0;
                x = 4;
            }
            if (y + h + 2 >= Tex)
                throw std::runtime_error("Font atlas overflow");
            TextOutW(c.dc, x, y - top + 1, &wc, 1);
            table[style][ch - 32] = {float(x - 1) / Tex, float(y - 1) / Tex,    float(x + w + 1) / Tex,
                                     float(y + h) / Tex, float(w + 2) / height, float(h + 1) / height,
                                     float(w) / height};
            x += w + 9;
            row = std::max(row, h + top + 4);
        }
        y += row + 10;
        row = 0;
        x = 4;
    }
    c.read(fontAtlas);
    c.clear();
    static const wchar_t* text[] = {L"赤月電機", L"夜間運行", L"雨音",   L"光速", L"高架線", L"第七区",
                                    L"未来",     L"電脳",     L"東京湾", L"疾風", L"刃",     L"道場",
                                    L"駅",       L"雨",       L"夜",     L"東"};
    for (int i = 0; i < 16; ++i) {
        int count = int(wcslen(text[i]));
        int step = 468 / count;
        int size = std::min(400, step - 4);
        Font font(c.dc, L"Yu Gothic", size, FW_BOLD, size_t(count) > 1 ? int(size * .93f) : 0);
        int ox = (i % 4) * 512, oy = (i / 4) * 512;
        for (int k = 0; k < count; ++k) {
            RECT rc{ox + 4, oy + 22 + step * k, ox + 508, oy + 22 + step * (k + 1)};
            DrawTextW(c.dc, &text[i][k], 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        }
        if (count > 1) {
            RECT r{ox + 41, oy + 10, ox + 471, oy + 14};
            FillRect(c.dc, &r, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
            r.top += 484;
            r.bottom += 484;
            FillRect(c.dc, &r, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        }
    }
    c.read(signAtlas);
}
} // namespace ks
