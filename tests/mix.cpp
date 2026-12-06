// SPDX-License-Identifier: Zlib
// Vulkanstorm change (3p-soloud r6): mixing at 3 (2.1), 5 (4.1) and 8 output channels on the null
// backend, and positioned (3D) sounds never reaching the LFE.
#include "test_source.h"
#include "soloud_miniaudio_plan.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    const unsigned int kFrames = 512;
    const float kScale = 0.95f; // SoLoud's post-clip scaler

    // Mixes two blocks and returns the last frame of the second: the first one ramps the channel volumes.
    std::vector<float> mixSettled(SoLoud::Soloud &engine, unsigned int channels)
    {
        std::vector<float> out(static_cast<size_t>(kFrames) * channels);
        engine.mix(out.data(), kFrames);
        engine.mix(out.data(), kFrames);
        return out;
    }

    bool same(float a, float b) { return std::memcmp(&a, &b, sizeof(float)) == 0; }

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
        engine.setPanAbsolute(h, 1.0f, 1.0f); // every channel volume is 1
        engine.setPause(h, false);
        const std::vector<float> out = mixSettled(engine, channels);
        for (unsigned int f = 0; f < kFrames; f++)
            for (unsigned int c = 0; c < channels; c++)
            {
                const float want = expected[c] * kScale;
                const float got = out[static_cast<size_t>(f) * channels + c];
                if (!same(got, want))
                {
                    std::fprintf(stderr, "2D mix failed: %u output channels, %u-channel source, frame %u channel %u: got %.9g want %.9g\n",
                        channels, sourceChannels, f, c, got, want);
                    return false;
                }
            }
        return true;
    }

    // The mixing rules of the added output cases, written out as a specification. Same operations, same
    // order as patches/soloud-lfe-layouts.patch, so the comparison is bit for bit.
    void expectedMix(unsigned int out, unsigned int in, const float *v, float *e)
    {
        const float s1 = v[0], s2 = in > 1 ? v[1] : 0, s3 = in > 2 ? v[2] : 0, s4 = in > 3 ? v[3] : 0;
        const float s5 = in > 4 ? v[4] : 0, s6 = in > 5 ? v[5] : 0, s7 = in > 6 ? v[6] : 0, s8 = in > 7 ? v[7] : 0;
        if (out == 3)
        {
            if (in == 8)
            {
                const float c = s3 * 0.7f;
                e[0] = (s1 + (s5 + s7) * 0.25f) * 1.0f + c;
                e[1] = (s2 + (s6 + s8) * 0.25f) * 1.0f + c;
                e[2] = s4 * 1.0f;
            }
            else if (in == 6)
            {
                const float c = s3 * 0.7f;
                e[0] = (s1 + s5 * 0.5f) * 1.0f + c;
                e[1] = (s2 + s6 * 0.5f) * 1.0f + c;
                e[2] = s4 * 1.0f;
            }
            else // 4
            {
                e[0] = (s1 + s3 * 0.5f) * 1.0f;
                e[1] = (s2 + s4 * 0.5f) * 1.0f;
                e[2] = 0.25f * (s1 + s2 + s3 + s4) * 1.0f;
            }
        }
        else if (out == 5)
        {
            if (in == 8)
            {
                const float c = s3 * 0.7f;
                e[0] = s1 * 1.0f + c;
                e[1] = s2 * 1.0f + c;
                e[2] = s4 * 1.0f;
                e[3] = 0.5f * (s5 + s7) * 1.0f;
                e[4] = 0.5f * (s6 + s8) * 1.0f;
            }
            else if (in == 6)
            {
                const float c = s3 * 0.7f;
                e[0] = s1 * 1.0f + c;
                e[1] = s2 * 1.0f + c;
                e[2] = s4 * 1.0f;
                e[3] = s5 * 1.0f;
                e[4] = s6 * 1.0f;
            }
            else // 4
            {
                e[0] = s1 * 1.0f;
                e[1] = s2 * 1.0f;
                e[2] = 0.25f * (s1 + s2 + s3 + s4) * 1.0f;
                e[3] = s3 * 1.0f;
                e[4] = s4 * 1.0f;
            }
        }
        else // 8 <- 4
        {
            e[0] = s1 * 1.0f;
            e[1] = s2 * 1.0f;
            e[2] = 0.5f * (s1 + s2) * 1.0f;
            e[3] = 0.25f * (s1 + s2 + s3 + s4) * 1.0f;
            e[4] = 0.5f * (s1 + s3) * 1.0f;
            e[5] = 0.5f * (s2 + s4) * 1.0f;
            e[6] = s3 * 1.0f;
            e[7] = s4 * 1.0f;
        }
    }

    // A 3D voice (the source channel count and position are given); returns the last frame.
    bool mix3d(unsigned int channels, unsigned int sourceChannels, float value, float x, float y, float z,
        const SoLoud::SoloudMiniaudioPlan *plan, std::vector<float> &last)
    {
        SoLoud::Soloud engine;
        if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, channels) != SoLoud::SO_NO_ERROR)
        {
            std::fprintf(stderr, "Null backend refused %u channels\n", channels);
            return false;
        }
        if (plan)
            for (unsigned int i = 0; i < plan->channels; i++)
                engine.setSpeakerPosition(i, plan->positions[i][0], plan->positions[i][1], plan->positions[i][2]);
        const float values[8] = { value, value, value, value, value, value, value, value };
        ConstSource source(sourceChannels, values);
        source.set3dMinMaxDistance(1.0f, 100.0f);
        engine.play3d(source, x, y, z);
        engine.update3dAudio();
        const std::vector<float> out = mixSettled(engine, channels);
        last.assign(out.end() - channels, out.end());
        // every frame is the same constant
        for (unsigned int f = 0; f < kFrames; f++)
            for (unsigned int c = 0; c < channels; c++)
                if (!same(out[static_cast<size_t>(f) * channels + c], last[c]))
                {
                    std::fprintf(stderr, "3D mix failed: %u channels, frame %u channel %u is not steady\n", channels, f, c);
                    return false;
                }
        return true;
    }

    // Positioned mono voice, with the speaker vectors the backend's plan gives for the layout.
    bool check3dLfe(unsigned int channels, unsigned int lfe, const ma_channel *deviceMap, unsigned int deviceChannels)
    {
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(0, deviceChannels, deviceMap, &plan);
        if (plan.channels != channels || plan.positions[lfe][0] != 0 || plan.positions[lfe][1] != 0 || plan.positions[lfe][2] != 0)
        {
            std::fprintf(stderr, "3D mix failed: the plan for %u channels is not the expected layout with a null LFE vector\n", channels);
            return false;
        }
        std::vector<float> last;
        if (!mix3d(channels, 1, 0.5f, 3.0f, 0.0f, 4.0f, &plan, last))
            return false;
        float others = 0;
        for (unsigned int c = 0; c < channels; c++)
        {
            if (c == lfe)
            {
                if (last[c] != 0.0f)
                {
                    std::fprintf(stderr, "3D mix failed: %u channels, LFE (channel %u) = %.9g, expected exactly 0\n", channels, lfe, last[c]);
                    return false;
                }
            }
            else
                others += last[c] < 0 ? -last[c] : last[c];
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
    const ma_channel FL = MA_CHANNEL_FRONT_LEFT, FR = MA_CHANNEL_FRONT_RIGHT, FC = MA_CHANNEL_FRONT_CENTER,
        LFE = MA_CHANNEL_LFE, BL = MA_CHANNEL_BACK_LEFT, BR = MA_CHANNEL_BACK_RIGHT,
        SL = MA_CHANNEL_SIDE_LEFT, SR = MA_CHANNEL_SIDE_RIGHT;
    const float stereo[2] = { 0.5f, 0.25f };
    const float mono[1] = { 0.5f };
    // 2.1: FL FR LFE; stereo gives LFE = 0.5 (L + R), as SoLoud fills it for 5.1
    const float s3[3] = { 0.5f, 0.25f, 0.375f };
    const float s5[5] = { 0.5f, 0.25f, 0.375f, 0.5f, 0.25f };
    const float m3[3] = { 0.5f, 0.5f, 0.5f };
    const float m5[5] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    bool ok = check2d(3, 2, stereo, s3) && check2d(5, 2, stereo, s5) && check2d(3, 1, mono, m3) && check2d(5, 1, mono, m5);

    // 4, 6 and 8-channel sources into 3 and 5 outputs, and 4 into 8: distinct dyadic values, bit for bit
    const float dyadic[8] = { 0.5f, 0.25f, 0.125f, 0.0625f, 0.03125f, 0.015625f, 0.0078125f, 0.00390625f };
    struct Pair { unsigned int out, in; };
    for (const Pair &p : { Pair{ 3, 4 }, Pair{ 3, 6 }, Pair{ 3, 8 }, Pair{ 5, 4 }, Pair{ 5, 6 }, Pair{ 5, 8 }, Pair{ 8, 4 } })
    {
        float e[8] = {};
        expectedMix(p.out, p.in, dyadic, e);
        ok = ok && check2d(p.out, p.in, dyadic, e);
    }

    // Positioned mono voice: exactly 0 on the LFE, with the plan's speaker vectors, at 3, 5, 6 and 8 channels
    const ma_channel d21[] = { FL, FR, LFE };
    const ma_channel d41[] = { FL, FR, LFE, BL, BR };
    const ma_channel d51[] = { FL, FR, FC, LFE, BL, BR };
    const ma_channel d71[] = { FL, FR, FC, LFE, SL, SR, BL, BR };
    ok = ok && check3dLfe(3, 2, d21, 3) && check3dLfe(5, 2, d41, 5) && check3dLfe(6, 3, d51, 6) && check3dLfe(8, 3, d71, 8);

    // The "4 to 8" slip: a positioned 4-channel source behind the listener must give the back pair
    // (channels 6, 7) their own pan volumes, not those of the side pair (channels 4, 5)
    std::vector<float> last;
    ok = ok && mix3d(8, 4, 0.4f, 3.0f, 0.0f, -4.0f, nullptr, last);
    if (ok && (same(last[6], last[4]) || same(last[7], last[5])))
    {
        std::fprintf(stderr, "3D mix failed: 4 to 8: back channels equal the side channels (%.9g %.9g / %.9g %.9g)\n",
            last[6], last[4], last[7], last[5]);
        ok = false;
    }
    if (!ok)
        return 1;
    std::puts("PASS: 2D mixing at 3, 5 and 8 channels is exact; positioned sounds give 0 on the LFE at 3, 5, 6 and 8.");
    return 0;
}
