// SPDX-License-Identifier: Zlib
// Vulkanstorm change (3p-soloud r7): the speaker layout accessor (soloud_speaker_layout.h) and its snapshot fill.
#include "soloud.h"
#include "soloud_miniaudio_plan.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    int failures = 0;

    void expect(bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "Speaker layout failed: %s\n", what);
            failures++;
        }
    }

    struct Case
    {
        const char *name;
        unsigned int requested;
        std::vector<ma_channel> map;      // the device's reported map (empty: pass a null map with mapChannels channels)
        unsigned int mapChannels;
        std::vector<ma_channel> usedMap;  // the map the plan used
        unsigned int channels;
        std::vector<unsigned int> route;
    };

    void check(const Case &c)
    {
        SoLoud::SoloudSpeakerLayout out;
        std::memset(&out, 0xAA, sizeof(out));
        const unsigned int deviceChannels = c.map.empty() ? c.mapChannels : (unsigned int)c.map.size();
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(c.requested, deviceChannels, c.map.empty() ? nullptr : c.map.data(), &plan);
        SoLoud::soloud_miniaudio_fill_layout(c.requested, deviceChannels, c.map.empty() ? nullptr : c.map.data(), plan, &out);
        bool ok = out.requested == c.requested && out.deviceChannels == deviceChannels && out.channels == c.channels;
        for (unsigned int i = 0; i < 32; i++)
            ok = ok && out.deviceMap[i] == (i < c.usedMap.size() ? c.usedMap[i] : 0);
        for (unsigned int i = 0; i < 8; i++)
            ok = ok && out.route[i] == (i < c.route.size() ? c.route[i] : 0);
        expect(ok, c.name);
    }
}

int main()
{
    const ma_channel FL = MA_CHANNEL_FRONT_LEFT, FR = MA_CHANNEL_FRONT_RIGHT, FC = MA_CHANNEL_FRONT_CENTER,
        LFE = MA_CHANNEL_LFE, BL = MA_CHANNEL_BACK_LEFT, BR = MA_CHANNEL_BACK_RIGHT,
        SL = MA_CHANNEL_SIDE_LEFT, SR = MA_CHANNEL_SIDE_RIGHT, BC = MA_CHANNEL_BACK_CENTER, NONE = MA_CHANNEL_NONE;

    // Before init, and on the Null backend, there is no device
    SoLoud::SoloudSpeakerLayout probe;
    std::memset(&probe, 0x55, sizeof(probe));
    expect(!SoLoud::soloud_get_speaker_layout(&probe), "false before init");
    expect(!SoLoud::soloud_get_speaker_layout(nullptr), "false for a null pointer");
    {
        SoLoud::Soloud engine;
        expect(engine.init(0, SoLoud::Soloud::NULLDRIVER, 48000, 1024, 2) == SoLoud::SO_NO_ERROR, "Null backend init");
        expect(!SoLoud::soloud_get_speaker_layout(&probe), "false on the Null backend");
        engine.deinit();
    }
    expect(!SoLoud::soloud_get_speaker_layout(&probe), "false after deinit");
    unsigned char untouched[sizeof(probe)];
    std::memset(untouched, 0x55, sizeof(untouched));
    expect(std::memcmp(&probe, untouched, sizeof(probe)) == 0, "a false return leaves the output unchanged");

    // 5.1 (side surrounds) with 5 requested: 4.1, rears on the side speakers
    check({ "5.1 requested 5", 5, { FL, FR, FC, LFE, SL, SR }, 0, { FL, FR, FC, LFE, SL, SR }, 5, { 0, 1, 3, 4, 5 } });
    // Blank 4-channel map with Quad requested: read as FL FR BL BR
    check({ "blank 4 requested 4", 4, { NONE, NONE, NONE, NONE }, 0, { FL, FR, BL, BR }, 4, { 0, 1, 2, 3 } });
    // ... and with 4.1 requested (still 4 device channels: Quad)
    check({ "blank 4 requested 5", 5, { NONE, NONE, NONE, NONE }, 0, { FL, FR, BL, BR }, 4, { 0, 1, 2, 3 } });
    // Blank 4-channel map, automatic: miniaudio's default FL FR FC BC, stereo
    check({ "blank 4 automatic", 0, { NONE, NONE, NONE, NONE }, 0, { FL, FR, FC, BC }, 2, { 0, 1 } });
    // Automatic on a 5.1 device (back surrounds)
    check({ "5.1 automatic", 0, { FL, FR, FC, LFE, BL, BR }, 0, { FL, FR, FC, LFE, BL, BR }, 6, { 0, 1, 2, 3, 4, 5 } });
    // A null map: miniaudio's standard map for the count (5.1 = FL FR FC LFE SL SR)
    check({ "null map 6", 0, {}, 6, { FL, FR, FC, LFE, SL, SR }, 6, { 0, 1, 2, 3, 4, 5 } });
    // More than 32 device channels: the map is cut at 32 and the count capped
    {
        std::vector<ma_channel> m(40, NONE);
        m[0] = FL; m[1] = FR;
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(0, 40, m.data(), &plan);
        SoLoud::SoloudSpeakerLayout out;
        SoLoud::soloud_miniaudio_fill_layout(0, 40, m.data(), plan, &out);
        bool ok = out.deviceChannels == MA_MAX_CHANNELS && out.deviceMap[0] == FL && out.deviceMap[1] == FR &&
            out.deviceMap[2] == NONE && out.deviceMap[31] == NONE && out.channels == 2 && out.route[0] == 0 && out.route[1] == 1;
        for (unsigned int i = 2; i < 8; i++)
            ok = ok && out.route[i] == 0;
        expect(ok, "cap at MA_MAX_CHANNELS");
    }

    // The published snapshot: what fill produced comes back, and a cleared one is gone
    {
        const std::vector<ma_channel> m = { FL, FR, FC, LFE, BL, BR };
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(6, 6, m.data(), &plan);
        SoLoud::SoloudSpeakerLayout made, got;
        SoLoud::soloud_miniaudio_fill_layout(6, 6, m.data(), plan, &made);
        SoLoud::soloud_miniaudio_publish_layout(made);
        std::memset(&got, 0, sizeof(got));
        expect(SoLoud::soloud_get_speaker_layout(&got), "true after publish");
        expect(got.requested == 6 && got.deviceChannels == 6 && got.channels == 6 && got.deviceMap[4] == BL, "published fields");
        expect(std::memcmp(&got, &made, sizeof(got)) == 0, "published equals filled");
        SoLoud::soloud_miniaudio_clear_layout();
        std::memset(&got, 0x33, sizeof(got));
        SoLoud::SoloudSpeakerLayout before = got;
        expect(!SoLoud::soloud_get_speaker_layout(&got), "false after clear");
        expect(std::memcmp(&got, &before, sizeof(got)) == 0, "clear leaves the output unchanged");
    }

    if (failures)
        return 1;
    std::puts("PASS: speaker layout accessor.");
    return 0;
}
