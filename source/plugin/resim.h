// Nosee Ink: turns the player's own pictures into tattoos, in the game. The same steps with the same numbers as
// arac\tasarim_hazirla.py, which makes the designs that come with the mod: white is no ink, black and grey are the
// game's black ink, what has a colour is coloured ink. Windows reads and writes the picture files.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace resim {

constexpr int kSize = 1024, kEdge = 24, kInk = 14, kCell = 168, kMost = 2048; // kMost: a picture with more points than its square is made smaller first
constexpr float kWhite = .06f, kFull = .64f, kBright = .84f, kCover = .93f, kColour = .005f;

template <class T> struct Com { // lets go of it at the end
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};
struct Picture { int w = 0, h = 0; std::vector<uint8_t> px; }; // red, green, blue (times the opacity), opacity
struct Tattoo {
    std::vector<uint8_t> ink;                    // kSize * kSize
    std::vector<std::array<uint8_t, 4>> dye;     // empty: only black
    std::vector<uint8_t> thumb;                  // kCell * kCell * 4, for the panel
    float ratio = 1;
    bool dark = false;                           // the picture has no white ground
};

inline IWICImagingFactory* factory() // one for each thread that asks; COM must be on there
{
    thread_local IWICImagingFactory* f = nullptr;
    if (!f) (void)CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    return f;
}
inline bool open(std::vector<uint8_t>& file, Picture& out)
{
    IWICImagingFactory* f = factory();
    if (!f || file.empty()) return false;
    Com<IWICStream> s;
    Com<IWICBitmapDecoder> d;
    Com<IWICBitmapFrameDecode> frame;
    if (FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromMemory(file.data(), DWORD(file.size()))) ||
        FAILED(f->CreateDecoderFromStream(s.p, nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &frame))) return false;
    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 30000 || h > 30000) return false;
    USHORT turned = 1; // how the camera was held
    Com<IWICMetadataQueryReader> meta;
    if (SUCCEEDED(frame->GetMetadataQueryReader(&meta))) for (const wchar_t* q : {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"}) {
        PROPVARIANT v;
        PropVariantInit(&v);
        if (SUCCEEDED(meta->GetMetadataByName(q, &v)) && v.vt == VT_UI2) turned = v.uiVal;
        PropVariantClear(&v);
    }
    Com<IWICFormatConverter> plain; // times the opacity: what is hidden in clear parts must not spread when it is made smaller
    if (FAILED(f->CreateFormatConverter(&plain)) || FAILED(plain->Initialize(frame.p, GUID_WICPixelFormat32bppPRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return false;
    IWICBitmapSource* src = plain.p;
    Com<IWICBitmapScaler> scaled;
    if (double(w) * h > double(kMost) * kMost) {
        const double k = kMost / std::sqrt(double(w) * h);
        w = std::max(1u, UINT(w * k + .5));
        h = std::max(1u, UINT(h * k + .5));
        if (FAILED(f->CreateBitmapScaler(&scaled)) || FAILED(scaled->Initialize(src, w, h, WICBitmapInterpolationModeFant))) return false;
        src = scaled.p;
    }
    Com<IWICBitmap> held;
    Com<IWICBitmapFlipRotator> turn;
    static constexpr int how[9] = {0, 0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical,
        WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270};
    if (turned >= 2 && turned <= 8) {
        if (FAILED(f->CreateBitmapFromSource(src, WICBitmapCacheOnLoad, &held)) || FAILED(f->CreateBitmapFlipRotator(&turn)) ||
            FAILED(turn->Initialize(held.p, WICBitmapTransformOptions(how[turned])))) return false;
        src = turn.p;
        if (turned >= 5) std::swap(w, h);
    }
    out.w = int(w), out.h = int(h);
    out.px.resize(size_t(w) * h * 4);
    return SUCCEEDED(src->CopyPixels(nullptr, w * 4, UINT(out.px.size()), out.px.data()));
}
inline bool save_png(const std::wstring& path, std::vector<uint8_t>& px, int w, int h) // red, green, blue, opacity
{
    IWICImagingFactory* f = factory();
    Com<IWICStream> s;
    Com<IWICBitmapEncoder> e;
    Com<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (!f || FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) || FAILED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e)) ||
        FAILED(e->Initialize(s.p, WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(UINT(w), UINT(h))) || FAILED(frame->SetPixelFormat(&format)) || format != GUID_WICPixelFormat32bppBGRA) return false;
    for (size_t i = 0; i + 3 < px.size(); i += 4) std::swap(px[i], px[i + 2]);
    return SUCCEEDED(frame->WritePixels(UINT(h), UINT(w) * 4, UINT(px.size()), px.data())) && SUCCEEDED(frame->Commit()) && SUCCEEDED(e->Commit());
}

// --- the picture's ink ------------------------------------------------------------------------------------------

using Plane = std::vector<float>;

inline float percentile(Plane v, double q) // like numpy: between the two nearest
{
    const double at = q * double(v.size() - 1);
    const size_t i = size_t(at);
    std::nth_element(v.begin(), v.begin() + ptrdiff_t(i), v.end());
    const float a = v[i];
    if (i + 1 >= v.size()) return a;
    return a + (*std::min_element(v.begin() + ptrdiff_t(i) + 1, v.end()) - a) * float(at - double(i));
}
inline float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }

// Small spots far from the drawing go: they would keep the edges from being cut. Parts close to each other count as one.
inline void clean(const Plane& all, int w, int h, std::vector<uint8_t>& keep)
{
    keep.assign(all.size(), 1);
    const int r = std::max(1, int(std::nearbyint(std::max(w, h) * .02)));
    std::vector<uint8_t> a(all.size()), b(all.size());
    for (size_t i = 0; i < all.size(); ++i) a[i] = all[i] > .02f;
    for (int y = 0; y < h; ++y) for (int x = 0, last = -1000000; x < w + r; ++x) { // wider by r on every side
        if (x < w && a[size_t(y) * w + x]) last = x;
        if (x >= r) b[size_t(y) * w + x - r] = last >= x - 2 * r;
    }
    for (int x = 0; x < w; ++x) for (int y = 0, last = -1000000; y < h + r; ++y) {
        if (y < h && b[size_t(y) * w + x]) last = y;
        if (y >= r) a[size_t(y - r) * w + x] = last >= y - 2 * r;
    }
    std::vector<uint32_t> part(all.size(), 0);
    std::vector<double> ink(1, 0);
    std::vector<uint32_t> todo;
    for (uint32_t i = 0; i < uint32_t(all.size()); ++i) {
        if (!a[i] || part[i]) continue;
        const uint32_t n = uint32_t(ink.size());
        ink.push_back(0);
        part[i] = n;
        todo.push_back(i);
        while (!todo.empty()) {
            const uint32_t p = todo.back();
            todo.pop_back();
            ink[n] += all[p];
            const int x = int(p % uint32_t(w)), y = int(p / uint32_t(w));
            auto go = [&](bool in, uint32_t q) { if (in && a[q] && !part[q]) part[q] = n, todo.push_back(q); };
            go(x > 0, p - 1); go(x + 1 < w, p + 1); go(y > 0, p - uint32_t(w)); go(y + 1 < h, p + uint32_t(w));
        }
    }
    if (ink.size() < 3) return;
    const double most = *std::max_element(ink.begin(), ink.end());
    for (size_t i = 0; i < all.size(); ++i) keep[i] = !part[i] || ink[part[i]] >= .005 * most;
}

// Makes a picture of 'planes' numbers per point another size (Lanczos, as Pillow does it).
inline Plane fit(const Plane& in, int w, int h, int tw, int th, int planes)
{
    auto pass = [planes](const Plane& a, int n, int lines, int to, bool across) { // n -> to; 'lines' of them
        Plane o(size_t(to) * lines * planes, 0.f);
        const double scale = double(n) / to, wide = std::max(scale, 1.0), reach = 3 * wide;
        auto lanczos = [](double x) {
            auto sinc = [](double t) { return t == 0 ? 1.0 : std::sin(t * 3.14159265358979323846) / (t * 3.14159265358979323846); };
            return x > -3 && x < 3 ? sinc(x) * sinc(x / 3) : 0.0;
        };
        std::vector<float> k;
        for (int i = 0; i < to; ++i) {
            const double c = (i + .5) * scale;
            const int lo = std::max(0, int(c - reach + .5)), hi = std::min(n, int(c + reach + .5));
            double sum = 0;
            k.resize(size_t(hi - lo));
            for (int j = lo; j < hi; ++j) sum += lanczos((j - c + .5) / wide);
            for (int j = lo; j < hi; ++j) k[size_t(j - lo)] = float(lanczos((j - c + .5) / wide) / sum);
            for (int j = lo; j < hi; ++j) {
                const float f = k[size_t(j - lo)];
                if (across) for (int l = 0; l < lines; ++l) for (int p = 0; p < planes; ++p) o[(size_t(l) * to + i) * planes + p] += f * a[(size_t(l) * n + j) * planes + p];
                else {
                    const float* s = &a[size_t(j) * lines * planes];
                    float* d = &o[size_t(i) * lines * planes];
                    for (size_t x = 0; x < size_t(lines) * planes; ++x) d[x] += f * s[x];
                }
            }
        }
        return o;
    };
    return pass(pass(in, w, h, tw, true), h, tw, th, false);
}

// False: there is nothing but white.
inline bool make(const Picture& in, Tattoo& out)
{
    const size_t n = size_t(in.w) * in.h;
    int w = in.w, h = in.h;
    Plane ink(n), dye;
    {
        Plane grey(n), c(n * 3);
        for (size_t i = 0; i < n; ++i) {
            const uint8_t* p = &in.px[i * 4];
            const float a = p[3] / 255.f;
            grey[i] = std::min(1.f, (p[0] * .2126f + p[1] * .7152f + p[2] * .0722f) / 255.f + 1 - a);
            for (size_t k = 0; k < 3; ++k) c[i * 3 + k] = std::min(1.f, p[k] / 255.f + 1 - a);
        }
        float paper = percentile(grey, .98); // slightly grey or yellow paper is white too
        out.dark = paper < .75f;
        if (out.dark) paper = 1;
        double all = 0, coloured = 0;
        for (size_t i = 0; i < n; ++i) {
            ink[i] = std::clamp((1 - std::clamp(grey[i] / paper, 0.f, 1.f) - kWhite) / (1 - kWhite), 0.f, 1.f);
            all += ink[i];
        }
        float sheet[3];
        for (size_t k = 0; k < 3; ++k) {
            for (size_t i = 0; i < n; ++i) grey[i] = c[i * 3 + k];
            sheet[k] = percentile(grey, .98);
        }
        if (std::min({sheet[0], sheet[1], sheet[2]}) >= .75f) for (size_t i = 0; i < n * 3; ++i) c[i] = std::min(1.f, c[i] / sheet[i % 3]);
        // A point is a mix of white paper and ink; how much ink there is shows in its darkest channel.
        Plane share(n);
        dye.assign(n * 4, 0.f);
        for (size_t i = 0; i < n; ++i) {
            const float* p = &c[i * 3];
            const float lo = std::min({p[0], p[1], p[2]}), hi = std::max({p[0], p[1], p[2]}), much = 1 - lo, apart = hi - lo;
            share[i] = smooth(.25f, .5f, apart / std::max(much, 1e-3f)) * smooth(.04f, .12f, apart);
            const float a = share[i] * std::clamp((much - kWhite) / (1 - kWhite), 0.f, 1.f);
            coloured += a;
            if (a <= 0) continue;
            float q[3], top = 0;
            for (size_t k = 0; k < 3; ++k) q[k] = std::clamp((p[k] - (1 - much)) / std::max(much, 1e-3f), 0.f, 1.f), top = std::max(top, q[k]);
            for (size_t k = 0; k < 3; ++k) { // the tone of ink that has been under the skin for a while
                const float t = top * kBright * (1 - (1 - q[k] / std::max(top, 1e-3f)) * kFull);
                dye[i * 4 + k] = std::clamp(t, 0.f, 1.f) * a * kCover;
            }
            dye[i * 4 + 3] = a * kCover;
        }
        if (coloured < kColour * all) dye.clear();
        else for (size_t i = 0; i < n; ++i) ink[i] *= 1 - share[i];
    }
    int x0 = w, y0 = h, x1 = 0, y1 = 0;
    {
        Plane any = ink;
        if (!dye.empty()) for (size_t i = 0; i < n; ++i) any[i] = std::max(any[i], dye[i * 4 + 3]);
        std::vector<uint8_t> keep;
        clean(any, w, h, keep);
        for (size_t i = 0; i < n; ++i) {
            if (!keep[i]) { ink[i] = 0; if (!dye.empty()) std::fill_n(&dye[i * 4], 4, 0.f); }
            else if (any[i] > .02f) {
                const int x = int(i % size_t(w)), y = int(i / size_t(w));
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x + 1), y1 = std::max(y1, y + 1);
            }
        }
    }
    if (x1 <= x0 || y1 <= y0) return false;
    auto cut = [&](const Plane& a, size_t planes) {
        Plane o;
        o.reserve(size_t(x1 - x0) * (y1 - y0) * planes);
        for (int y = y0; y < y1; ++y) o.insert(o.end(), a.begin() + ptrdiff_t((size_t(y) * w + x0) * planes), a.begin() + ptrdiff_t((size_t(y) * w + x1) * planes));
        return o;
    };
    const int cw = x1 - x0, ch = y1 - y0, inner = kSize - 2 * kEdge;
    out.ratio = std::clamp(float(cw) / float(ch), .021f, 49.f);
    auto spread = [&](const Plane& a, int planes) { // the drawing fills the square, but for the edge
        const Plane f = fit(cut(a, size_t(planes)), cw, ch, inner, inner, planes);
        Plane o(size_t(kSize) * kSize * planes, 0.f);
        for (int y = 0; y < inner; ++y) for (int x = 0; x < inner * planes; ++x) o[(size_t(y + kEdge) * kSize + kEdge) * planes + x] = std::clamp(f[size_t(y) * inner * planes + x], 0.f, 1.f);
        return o;
    };
    ink = spread(ink, 1);
    if (!dye.empty()) dye = spread(dye, 4);
    const size_t m = size_t(kSize) * kSize;
    out.ink.resize(m);
    out.dye.assign(dye.empty() ? 0 : m, {});
    Plane both(m * 4); // for the panel: coloured ink over the black, times the opacity
    for (size_t i = 0; i < m; ++i) {
        out.ink[i] = uint8_t(std::nearbyint(ink[i] * 255));
        const float a = dye.empty() ? 0 : dye[i * 4 + 3], under = ink[i] * (1 - a);
        for (size_t k = 0; k < 4 && !dye.empty(); ++k) out.dye[i][k] = uint8_t(std::nearbyint(std::min(dye[i * 4 + k], a) * 255));
        for (size_t k = 0; k < 3; ++k) both[i * 4 + k] = (dye.empty() ? 0 : std::min(dye[i * 4 + k], a)) + under * kInk / 255;
        both[i * 4 + 3] = a + under;
    }
    const int sw = out.ratio >= 1 ? kCell : std::max(1, int(std::nearbyint(kCell * out.ratio))), sh = out.ratio >= 1 ? std::max(1, int(std::nearbyint(kCell / out.ratio))) : kCell;
    both = fit(both, kSize, kSize, sw, sh, 4);
    out.thumb.assign(size_t(kCell) * kCell * 4, 0);
    for (size_t i = 0; i < out.thumb.size(); ++i) if (i % 4 != 3) out.thumb[i] = kInk;
    for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x) {
        const float* p = &both[(size_t(y) * sw + x) * 4];
        const float a = std::clamp(p[3], 0.f, 1.f);
        uint8_t* q = &out.thumb[(size_t(y + (kCell - sh) / 2) * kCell + x + (kCell - sw) / 2) * 4];
        if (a > .01f) for (size_t k = 0; k < 3; ++k) q[k] = uint8_t(std::nearbyint(std::clamp(p[k] / a, 0.f, 1.f) * 255));
        q[3] = uint8_t(std::nearbyint(a * 255));
    }
    return true;
}

} // namespace resim
