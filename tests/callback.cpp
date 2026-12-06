// SPDX-License-Identifier: Zlib
#include "soloud.h"
#include "miniaudio.h"
#include "soloud_miniaudio_plan.h"
#include "test_source.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace SoLoud
{
    extern ma_device_id gSoloudRequestedDeviceId;
    extern bool gSoloudUseRequestedDeviceId;
}

namespace
{
    const float kScale = 0.95f; // SoLoud's post-clip scaler

    // Calls the callback with several frame counts. The output must be filled and nothing else touched
    // (guard samples). Without 'expected' every sample must be 0; with it, device channel
    // route[i] must carry expected[i] and every other device channel exactly 0 (after the first block).
    bool callbackFills(SoLoud::Soloud &engine, unsigned int channels, const SoLoud::SoloudMiniaudioPlan &plan, const float *expected)
    {
        ma_device device = {};
        device.pUserData = &engine;
        device.playback.channels = channels;
        for (ma_uint32 frames : {0u, 1u, 1024u, 1025u, 32769u})
        {
            std::vector<float> output(static_cast<size_t>(frames) * channels + 32, 1234.0f);
            SoLoud::soloud_miniaudio_audiomixer(&device, output.data() + 16, nullptr, frames);
            const auto begin = output.begin() + 16;
            const auto end = output.end() - 16;
            const bool guards = std::all_of(output.begin(), begin, [](float value) { return value == 1234.0f; }) &&
                std::all_of(end, output.end(), [](float value) { return value == 1234.0f; });
            if (!guards)
            {
                std::fprintf(stderr, "Callback failed: %u channels, %u frames: guard samples were written\n", channels, frames);
                return false;
            }
            if (!expected)
            {
                if (!std::all_of(begin, end, [](float value) { return value == 0.0f; }))
                {
                    std::fprintf(stderr, "Callback failed: %u channels, %u frames: not silent\n", channels, frames);
                    return false;
                }
                continue;
            }
            // The first block of the first calls ramps the channel volumes, so only frames after it count.
            for (ma_uint32 f = 1024; f < frames; f++)
                for (unsigned int c = 0; c < channels; c++)
                {
                    float want = 0.0f;
                    for (unsigned int i = 0; i < plan.channels; i++)
                        if (plan.route[i] == c)
                            want = expected[i] * kScale;
                    const float got = output[16 + static_cast<size_t>(f) * channels + c];
                    if (got != want)
                    {
                        std::fprintf(stderr, "Callback failed: %u device channels, N=%u, frame %u device channel %u: got %.9g want %.9g\n",
                            channels, plan.channels, f, c, got, want);
                        return false;
                    }
                }
        }
        return true;
    }

    // Plays distinct per-channel values 0.1 * (i + 1) at full channel volume and checks that SoLoud
    // channel i arrives at device channel route[i]. N = 1, 2, 4, 6 and 8 use an N-channel source (N to N is a
    // copy); 3 and 5 use a stereo source against the known 2 to 3 and 2 to 5 rules.
    bool routesCorrectly(unsigned int deviceChannels, const ma_channel *map, unsigned int requested, const char *name)
    {
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(requested, deviceChannels, map, &plan);
        SoLoud::gSoloudPlan = plan;
        SoLoud::Soloud engine;
        if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, plan.channels) != SoLoud::SO_NO_ERROR)
        {
            std::fprintf(stderr, "Offline mixer initialization failed for %u channels (%s)\n", plan.channels, name);
            return false;
        }
        bool ok = callbackFills(engine, deviceChannels, plan, nullptr);
        const unsigned int n = plan.channels;
        float v[8], expected[8];
        for (unsigned int i = 0; i < 8; i++)
            v[i] = 0.1f * (float)(i + 1);
        unsigned int sourceChannels = n;
        for (unsigned int i = 0; i < n; i++)
            expected[i] = v[i];
        if (n == 3 || n == 5)
        {
            sourceChannels = 2;
            expected[0] = v[0];
            expected[1] = v[1];
            expected[2] = 0.5f * (v[0] + v[1]);
            expected[3] = v[0];
            expected[4] = v[1];
        }
        {
            ConstSource source(sourceChannels, v);
            const SoLoud::handle h = engine.play(source, 1.0f, 0.0f, true);
            engine.setPanAbsolute(h, 1.0f, 1.0f);
            engine.setPause(h, false);
            ok = ok && callbackFills(engine, deviceChannels, plan, expected);
        }
        if (!ok)
            std::fprintf(stderr, "  (case: %s)\n", name);
        engine.deinit();
        return ok;
    }
}

int main()
{
    SoLoud::gSoloudRequestedDeviceId = {};
    if (SoLoud::gSoloudUseRequestedDeviceId)
    {
        return 1;
    }
    // Plain device order: the engine mixes straight into the output (the identity path)
    for (unsigned int channels : {2u, 6u, 8u})
    {
        SoLoud::Soloud engine;
        if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, channels) != SoLoud::SO_NO_ERROR)
        {
            std::fprintf(stderr, "Offline mixer initialization failed\n");
            return 1;
        }
        SoLoud::gSoloudPlan.channels = channels;
        SoLoud::gSoloudPlan.identity = true;
        for (unsigned int i = 0; i < 8; i++)
            SoLoud::gSoloudPlan.route[i] = i;
        if (!callbackFills(engine, channels, SoLoud::gSoloudPlan, nullptr))
            return 1;
        engine.deinit();
    }
    // Routes that are not their own inverse, and a device with extra speakers
    const ma_channel FL = MA_CHANNEL_FRONT_LEFT, FR = MA_CHANNEL_FRONT_RIGHT, FC = MA_CHANNEL_FRONT_CENTER,
        LFE = MA_CHANNEL_LFE, BL = MA_CHANNEL_BACK_LEFT, BR = MA_CHANNEL_BACK_RIGHT,
        SL = MA_CHANNEL_SIDE_LEFT, SR = MA_CHANNEL_SIDE_RIGHT,
        TFL = MA_CHANNEL_TOP_FRONT_LEFT, TFR = MA_CHANNEL_TOP_FRONT_RIGHT, TBL = MA_CHANNEL_TOP_BACK_LEFT, TBR = MA_CHANNEL_TOP_BACK_RIGHT;
    const ma_channel d51[] = { FL, FR, FC, LFE, BL, BR };
    const ma_channel d51s[] = { FL, FR, FC, LFE, SL, SR };
    const ma_channel d71[] = { FL, FR, FC, LFE, BL, BR, SL, SR };
    const ma_channel d714[] = { FL, FR, FC, LFE, BL, BR, SL, SR, TFL, TFR, TBL, TBR };
    const ma_channel d21d[] = { FL, FR, LFE };
    if (!routesCorrectly(6, d51, 5, "4.1 on 5.1 (route 0 1 3 4 5)") ||
        !routesCorrectly(6, d51, 4, "Quad on 5.1 (route 0 1 4 5)") ||
        !routesCorrectly(6, d51, 3, "2.1 on 5.1 (route 0 1 3)") ||
        !routesCorrectly(6, d51s, 4, "Quad on 5.1 side (route 0 1 4 5)") ||
        !routesCorrectly(8, d71, 0, "automatic 7.1 (route 0 1 2 3 6 7 4 5)") ||
        !routesCorrectly(8, d71, 6, "5.1 on 7.1") ||
        !routesCorrectly(8, d71, 2, "stereo on 7.1") ||
        !routesCorrectly(12, d714, 0, "automatic 7.1.4") ||
        !routesCorrectly(3, d21d, 0, "2.1 on 2.1"))
        return 1;
    // Scatter into 2 to 12 device channels and into the 32 channels miniaudio allows (Windows order)
    for (unsigned int deviceChannels = 2; deviceChannels <= 32; deviceChannels += (deviceChannels < 12 ? 1 : (deviceChannels == 12 ? 20 : 1)))
    {
        for (unsigned int requested : {0u, 2u, 3u, 4u, 5u, 6u, 8u})
        {
            ma_channel map[MA_MAX_CHANNELS];
            ma_get_standard_channel_map(ma_standard_channel_map_microsoft, deviceChannels, map);
            if (!routesCorrectly(deviceChannels, map, requested, "microsoft standard map"))
                return 1;
        }
    }
    std::puts("PASS: callback fills 2 to 32 device channels, routes each SoLoud channel to its device speaker and preserves guard samples.");
    return 0;
}
