#include "soloud.h"
#include "miniaudio.h"
#include "plan.h"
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
    // The callback must fill 'frames' frames of 'channels' channels and touch nothing else.
    bool callbackFills(SoLoud::Soloud &engine, unsigned int channels, bool expectSound, const SoLoud::SoloudMiniaudioPlan &plan)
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
            if (!expectSound)
            {
                if (!std::all_of(begin, end, [](float value) { return value == 0.0f; }))
                {
                    std::fprintf(stderr, "Callback failed: %u channels, %u frames: not silent\n", channels, frames);
                    return false;
                }
                continue;
            }
            // A mono voice at full pan: every routed device channel carries 0.5 * 0.95, the others exactly 0.
            // The first frames of the very first call ramp, so only the frames after the first block count.
            const float want = 0.5f * 0.95f;
            for (ma_uint32 f = 1024; f < frames; f++)
                for (unsigned int c = 0; c < channels; c++)
                {
                    bool routed = false;
                    for (unsigned int i = 0; i < plan.channels; i++)
                        routed = routed || plan.route[i] == c;
                    const float got = output[16 + static_cast<size_t>(f) * channels + c];
                    if (got != (routed ? want : 0.0f))
                    {
                        std::fprintf(stderr, "Callback failed: %u device channels, frame %u channel %u: got %.9g want %.9g\n",
                            channels, f, c, got, routed ? want : 0.0f);
                        return false;
                    }
                }
        }
        return true;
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
        if (!callbackFills(engine, channels, false, SoLoud::gSoloudPlan))
            return 1;
        engine.deinit();
    }
    // Scatter into 2 to 12 device channels, in the Windows order, automatic and Stereo requested
    for (unsigned int deviceChannels = 2; deviceChannels <= 12; deviceChannels++)
    {
        for (unsigned int requested : {0u, 2u, 3u, 5u})
        {
            ma_channel map[MA_MAX_CHANNELS];
            ma_get_standard_channel_map(ma_standard_channel_map_microsoft, deviceChannels, map);
            SoLoud::SoloudMiniaudioPlan plan = {};
            SoLoud::soloud_miniaudio_plan(requested, deviceChannels, map, &plan);
            SoLoud::gSoloudPlan = plan;
            SoLoud::Soloud engine;
            if (engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, plan.channels) != SoLoud::SO_NO_ERROR)
            {
                std::fprintf(stderr, "Offline mixer initialization failed for %u channels\n", plan.channels);
                return 1;
            }
            if (!callbackFills(engine, deviceChannels, false, plan))
                return 1;
            {
                const float value = 0.5f;
                ConstSource source(1, &value);
                const SoLoud::handle h = engine.play(source, 1.0f, 0.0f, true);
                engine.setPanAbsolute(h, 1.0f, 1.0f);
                engine.setPause(h, false);
                if (!callbackFills(engine, deviceChannels, true, plan))
                    return 1;
            }
            engine.deinit();
        }
    }
    std::puts("PASS: callback fills 2 to 12 device channels, routes by position and preserves guard samples.");
    return 0;
}
