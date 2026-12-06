// Vulkanstorm change (3p-soloud r6): mixing at 3 (2.1) and 5 (4.1) output channels on the null
// backend, and positioned (3D) sounds never reaching the LFE.
#include "test_source.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    const unsigned int kFrames = 512;
    const float kScale = 0.95f; // SoLoud's post-clip scaler

    // Mixes two blocks and returns the second: the first one ramps the channel volumes.
    std::vector<float> mixSettled(SoLoud::Soloud &engine, unsigned int channels)
    {
        std::vector<float> out(static_cast<size_t>(kFrames) * channels);
        engine.mix(out.data(), kFrames);
        engine.mix(out.data(), kFrames);
        return out;
    }

    bool check2d(unsigned int channels, unsigned int sourceChannels, const float *values, const float *expected)
    {
        SoLoud::Soloud engine;
        if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, channels) != SoLoud::SO_NO_ERROR)
        {
            std::fprintf(stderr, "Null backend refused %u channels\n", channels);
            return false;
        }
        ConstSource source(sourceChannels, values);
        const SoLoud::handle h = engine.play(source, 1.0f, 0.0f, true);
        engine.setPanAbsolute(h, 1.0f, 1.0f);
        engine.setPause(h, false);
        const std::vector<float> out = mixSettled(engine, channels);
        for (unsigned int f = 0; f < kFrames; f++)
            for (unsigned int c = 0; c < channels; c++)
            {
                const float want = expected[c] * kScale;
                if (std::memcmp(&out[static_cast<size_t>(f) * channels + c], &want, sizeof(float)) != 0)
                {
                    std::fprintf(stderr, "2D mix failed: %u output channels, %u-channel source, frame %u channel %u: got %.9g want %.9g\n",
                        channels, sourceChannels, f, c, out[static_cast<size_t>(f) * channels + c], want);
                    return false;
                }
            }
        return true;
    }

    bool check3d(unsigned int channels, unsigned int lfe)
    {
        SoLoud::Soloud engine;
        if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, channels) != SoLoud::SO_NO_ERROR)
        {
            std::fprintf(stderr, "Null backend refused %u channels\n", channels);
            return false;
        }
        const float value = 0.5f;
        ConstSource source(1, &value);
        source.set3dMinMaxDistance(1.0f, 100.0f);
        engine.play3d(source, 3.0f, 0.0f, 4.0f);
        engine.update3dAudio();
        const std::vector<float> out = mixSettled(engine, channels);
        float others = 0;
        for (unsigned int f = 0; f < kFrames; f++)
            for (unsigned int c = 0; c < channels; c++)
            {
                const float s = out[static_cast<size_t>(f) * channels + c];
                if (c == lfe)
                {
                    if (s != 0.0f)
                    {
                        std::fprintf(stderr, "3D mix failed: %u channels, LFE (channel %u) = %.9g, expected exactly 0\n", channels, lfe, s);
                        return false;
                    }
                }
                else
                    others += s < 0 ? -s : s;
            }
        if (!(others > 0.0f))
        {
            std::fprintf(stderr, "3D mix failed: %u channels, the positioned voice is silent\n", channels);
            return false;
        }
        return true;
    }
}

int main()
{
    const float stereo[2] = { 0.5f, 0.25f };
    const float mono[1] = { 0.5f };
    // 2.1: FL FR LFE; stereo gives LFE = 0.5 (L + R), as SoLoud fills it for 5.1
    const float s3[3] = { 0.5f, 0.25f, 0.375f };
    const float s5[5] = { 0.5f, 0.25f, 0.375f, 0.5f, 0.25f };
    const float m3[3] = { 0.5f, 0.5f, 0.5f };
    const float m5[5] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    bool ok = check2d(3, 2, stereo, s3) && check2d(5, 2, stereo, s5) && check2d(3, 1, mono, m3) && check2d(5, 1, mono, m5);
    ok = ok && check3d(3, 2) && check3d(5, 2) && check3d(6, 3) && check3d(8, 3);
    if (!ok)
        return 1;
    std::puts("PASS: 2D mixing at 3 and 5 channels is exact; positioned sounds give 0 on the LFE at 3, 5, 6 and 8.");
    return 0;
}
