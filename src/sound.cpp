#include "platform.hpp"
#include "sound.hpp"
#include <xaudio2.h>

namespace ks {
namespace {
constexpr int rate = 48000;
using Clip = std::vector<float>;

Clip effect(int index) {
    Cue c = Cue(index);
    uint32_t seed = 0x5df123u + index;
    auto noise = [&]() {
        seed = 1664525u * seed + 1013904223u;
        return (seed >> 8) / 8388608.f - 1.f;
    };
    bool rain = index == 13;
    Clip dst(rain ? rate * 5 : rate);
    float low = 0, mid = 0, prev = 0;
    for (int i = 0; i < int(dst.size()); ++i) {
        float t = float(i) / rate, n = noise();
        low += .032f * (n - low);
        mid += .26f * (n - mid);
        float high = n - prev;
        prev = n;
        float value = 0;
        auto sine = [&](float f) { return sinf(t * tau * f); };
        auto ring = [&](float f, float decay) {
            return (sine(f) * .49f + sine(f * 1.613f) * .31f + sine(f * 2.381f) * .21f) * expf(-t * decay);
        };
        float thud = sine(48 + 113 * expf(-t * 37)) * expf(-t * 15);
        float wind = mid * (.28f + .72f * sine(2.64f) * sine(2.64f)) * expf(-t * 7);
        if (rain)
            value = mid * .11f + high * .014f + low * .17f;
        else
            switch (c) {
                case Cue::Swing:
                    value = wind * 1.9f + ring(384, 21) * .17f;
                    break;
                case Cue::Parry:
                    value = ring(1330, 5.3f) * .52f + ring(2252, 11) * .23f + high * .39f * expf(-t * 43) +
                            thud * .47f;
                    break;
                case Cue::Block:
                    value = ring(839, 12) * .48f + mid * expf(-t * 26) + thud * .31f;
                    break;
                case Cue::Hit:
                    value = mid * .98f * expf(-t * 20) + thud * .67f + ring(306, 18) * .25f;
                    break;
                case Cue::Shatter:
                    value = n * .51f * expf(-t * 9) + ring(2013, 7) * .23f + thud * .66f;
                    break;
                case Cue::Dodge:
                    value = wind * 1.1f + ring(2271, 13) * .11f;
                    break;
                case Cue::Dash:
                    value = (low * 1.7f + mid * .64f) * expf(-t * 8) +
                            sine(218 - 171 * t) * expf(-t * 14) * .24f;
                    break;
                case Cue::Charge:
                    value = (sine(115 + t * 210) + sine(123 + t * 210)) * .095f * ease(t * 7) *
                            (1 - ease((t - .36f) * 5));
                    break;
                case Cue::Tell:
                    value = ring(490, 16) * .33f + mid * .28f * expf(-t * 27);
                    break;
                case Cue::Counter:
                    value = thud * .23f + ring(771, 12) * .3f;
                    break;
                case Cue::Sank:
                    value = low * .43f * expf(-t * 4);
                    break;
                case Cue::Death:
                    value = ring(146, 4) * .26f + thud * .64f + low * 1.36f * expf(-t * 5);
                    break;
                case Cue::Ready:
                    value = ring(1504, 8) * .29f;
                    break;
            }
        dst[i] = std::clamp(value, -.96f, .96f) * (rain ? 1.f : std::min(1.f, t * 700));
    }
    return dst;
}
} // namespace

struct Sound::Impl {
    Ptr<IXAudio2> engine;
    IXAudio2MasteringVoice* master = nullptr;
    std::array<IXAudio2SourceVoice*, 17> voices{};
    std::array<Clip, 14> clips;
    unsigned next = 0;

    ~Impl() {
        for (auto* v : voices)
            if (v)
                v->DestroyVoice();
        if (master)
            master->DestroyVoice();
    }
};

Sound::Sound() = default;
Sound::~Sound() = default;

bool Sound::init(bool muted) {
    auto instance = std::make_unique<Impl>();
    if (FAILED(XAudio2Create(&instance->engine)))
        return false;
    if (FAILED(instance->engine->CreateMasteringVoice(&instance->master)))
        return false;
    DX(instance->master->SetVolume(muted ? 0.f : .48f));
    WAVEFORMATEX format = {WAVE_FORMAT_IEEE_FLOAT, 1, rate, rate * 4, 4, 32, 0};
    for (auto& v : instance->voices)
        if (FAILED(instance->engine->CreateSourceVoice(&v, &format)))
            return false;
    for (int i = 0; i < 14; ++i)
        instance->clips[i] = effect(i);
    auto& ambience = instance->clips[13];
    XAUDIO2_BUFFER buf{};
    buf.AudioBytes = UINT32(ambience.size() * sizeof(float));
    buf.pAudioData = reinterpret_cast<const BYTE*>(ambience.data());
    buf.LoopCount = XAUDIO2_LOOP_INFINITE;
    DX(instance->voices[16]->SubmitSourceBuffer(&buf));
    DX(instance->voices[16]->Start());
    data = std::move(instance);
    return true;
}

uint64_t Sound::voiceSamples() const {
    if (!data)
        return 0;
    uint64_t sum = 0;
    for (size_t i = 0; i < 16; ++i) {
        XAUDIO2_VOICE_STATE state{};
        data->voices[i]->GetState(&state);
        sum += state.SamplesPlayed;
    }
    return sum;
}

void Sound::enabled(bool on) {
    if (data)
        data->master->SetVolume(on ? .48f : 0.f);
}

void Sound::play(Cue type, bool enemy) {
    if (!data)
        return;
    auto* v = data->voices[data->next++ % 16];
    const auto& clip = data->clips[int(type)];
    v->Stop();
    v->FlushSourceBuffers();
    XAUDIO2_BUFFER b{};
    b.Flags = XAUDIO2_END_OF_STREAM;
    b.pAudioData = reinterpret_cast<const BYTE*>(clip.data());
    b.AudioBytes = UINT32(clip.size() * sizeof(float));
    v->SetFrequencyRatio(enemy ? .79f : 1.f);
    if (SUCCEEDED(v->SubmitSourceBuffer(&b)))
        v->Start();
}

void Sound::exportDuel(const std::string& path, const std::vector<Strike>& events, int frames) {
    // Render the live effect bank on the scripted timeline without opening an
    // audio device. This never records the user's microphone or desktop.
    std::array<Clip, 14> bank;
    for (int i = 0; i < 14; ++i)
        bank[i] = effect(i);
    auto& rain = bank[13];
    Clip mixdown(size_t(frames) * (rate / 60));
    for (size_t i = 0; i < mixdown.size(); ++i)
        mixdown[i] = rain[i % rain.size()];
    for (auto& step : events) {
        const auto& clip = bank[size_t(step.type)];
        double scale = step.fromEnemy ? .79 : 1.;
        size_t first = size_t(step.time) * (rate / 1000);
        for (size_t i = first; i < mixdown.size(); ++i) {
            double offset = double(i - first) * scale;
            size_t j = size_t(offset);
            if (j + 1 >= clip.size())
                break;
            mixdown[i] += mix(clip[j], clip[j + 1], float(offset - double(j)));
        }
    }
    std::ofstream out(path, std::ios::binary);
    auto u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
    auto u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    auto bytes = uint32_t(mixdown.size() * 2);
    out.write("RIFF", 4);
    u32(36 + bytes);
    out.write("WAVEfmt ", 8);
    u32(16);
    u16(1);
    u16(1);
    u32(rate);
    u32(2 * rate);
    u16(2);
    u16(16);
    out.write("data", 4);
    u32(bytes);
    for (size_t i = 0; i < mixdown.size(); ++i) {
        float fade = unit(float(mixdown.size() - i) / 7200.f) * unit(float(i) / 2200.f);
        u16(uint16_t(int16_t(32400 * std::tanh(mixdown[i] * .72f) * fade)));
    }
    out.close();
    if (!out)
        throw std::runtime_error("Failed to finish offline sound effects");
}
} // namespace ks
