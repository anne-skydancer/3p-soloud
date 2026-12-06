// SPDX-License-Identifier: Zlib
// Vulkanstorm change (3p-soloud r6): table test of the speaker layout choice,
// (requested count, device channel map) -> (SoLoud channel count, route, speaker positions).
#include "soloud_miniaudio_plan.h"
#include <cstdio>
#include <vector>

namespace
{
    const ma_channel FL = MA_CHANNEL_FRONT_LEFT, FR = MA_CHANNEL_FRONT_RIGHT, FC = MA_CHANNEL_FRONT_CENTER,
        LFE = MA_CHANNEL_LFE, BL = MA_CHANNEL_BACK_LEFT, BR = MA_CHANNEL_BACK_RIGHT,
        SL = MA_CHANNEL_SIDE_LEFT, SR = MA_CHANNEL_SIDE_RIGHT, MONO = MA_CHANNEL_MONO, NONE = MA_CHANNEL_NONE,
        TFL = MA_CHANNEL_TOP_FRONT_LEFT, TFR = MA_CHANNEL_TOP_FRONT_RIGHT,
        TBL = MA_CHANNEL_TOP_BACK_LEFT, TBR = MA_CHANNEL_TOP_BACK_RIGHT, BC = MA_CHANNEL_BACK_CENTER,
        AUX0 = MA_CHANNEL_AUX_0, AUX1 = MA_CHANNEL_AUX_1, AUX2 = MA_CHANNEL_AUX_2;

    typedef std::vector<ma_channel> Map;
    const Map S2 = { FL, FR };
    const Map S21 = { FL, FR, LFE };
    const Map S30 = { FL, FR, FC };
    const Map SQ = { FL, FR, BL, BR };
    const Map S41 = { FL, FR, LFE, BL, BR };
    const Map S50 = { FL, FR, FC, BL, BR };
    const Map S51B = { FL, FR, FC, LFE, BL, BR };
    const Map S51S = { FL, FR, FC, LFE, SL, SR };
    const Map S71 = { FL, FR, FC, LFE, BL, BR, SL, SR };     // Windows order
    const Map S71A = { FL, FR, FC, LFE, SL, SR, BL, BR };    // SoLoud's own order
    const Map S714 = { FL, FR, FC, LFE, BL, BR, SL, SR, TFL, TFR, TBL, TBR };
    const Map MONO1 = { MONO };
    const Map FC1 = { FC };
    const Map AUX3 = { AUX0, AUX1, AUX2 };
    const Map AUX1M = { AUX0 };
    const Map BLANK2 = { NONE, NONE };
    const Map BLANK4 = { NONE, NONE, NONE, NONE };
    const Map BLANK6 = { NONE, NONE, NONE, NONE, NONE, NONE };

    // Speaker vectors of SoLoud's channels: front z = 1, LFE null, side z = 0, back z = -1
    struct Vec3 { float x, y, z; };
    typedef std::vector<Vec3> Pos;
    const Vec3 vFL = { 2, 0, 1 }, vFR = { -2, 0, 1 }, vFC = { 0, 0, 1 }, vLFE = { 0, 0, 0 },
        vSL = { 2, 0, 0 }, vSR = { -2, 0, 0 }, vBL = { 2, 0, -1 }, vBR = { -2, 0, -1 };
    const Pos Z1 = { vFC }, Z2 = { vFL, vFR }, Z3 = { vFL, vFR, vLFE },
        Z4B = { vFL, vFR, vBL, vBR }, Z4S = { vFL, vFR, vSL, vSR },
        Z5B = { vFL, vFR, vLFE, vBL, vBR }, Z5S = { vFL, vFR, vLFE, vSL, vSR },
        Z6B = { vFL, vFR, vFC, vLFE, vBL, vBR }, Z6S = { vFL, vFR, vFC, vLFE, vSL, vSR },
        Z8 = { vFL, vFR, vFC, vLFE, vSL, vSR, vBL, vBR };

    struct Case
    {
        const char *name;
        unsigned int requested;
        const Map *map;          // null: pass a null map pointer with mapChannels channels
        unsigned int mapChannels;
        unsigned int channels;   // expected N
        std::vector<unsigned int> route;
        Pos z;                   // expected speaker vector per SoLoud channel
        bool identity;
    };

    const Case cases[] = {
        // Automatic (0): the largest layout the device has
        { "auto stereo",            0, &S2,   0, 2, { 0, 1 },                  Z2,  true },
        { "auto 2.1",               0, &S21,  0, 3, { 0, 1, 2 },               Z3,  true },
        { "auto FL FR FC",          0, &S30,  0, 2, { 0, 1 },                  Z2,  false },
        { "auto quad",              0, &SQ,   0, 4, { 0, 1, 2, 3 },            Z4B, true },
        { "auto 4.1",               0, &S41,  0, 5, { 0, 1, 2, 3, 4 },         Z5B, true },
        { "auto 5.0 (no LFE)",      0, &S50,  0, 4, { 0, 1, 3, 4 },            Z4B, false },
        { "auto 5.1 back",          0, &S51B, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6B, true },
        { "auto 5.1 side",          0, &S51S, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6S, true },
        { "auto 7.1 Windows order", 0, &S71,  0, 8, { 0, 1, 2, 3, 6, 7, 4, 5 }, Z8, false },
        { "auto 7.1 SoLoud order",  0, &S71A, 0, 8, { 0, 1, 2, 3, 4, 5, 6, 7 }, Z8, true },
        { "auto 7.1.4",             0, &S714, 0, 8, { 0, 1, 2, 3, 6, 7, 4, 5 }, Z8, false },
        // The owner's cases: 2.1 and 4.1 without a subwoofer, 7.1 on a 5.1 device
        { "2.1 on 2.1",             3, &S21,  0, 3, { 0, 1, 2 },               Z3,  true },
        { "2.1 on 5.1",             3, &S51B, 0, 3, { 0, 1, 3 },               Z3,  false },
        { "2.1 on stereo",          3, &S2,   0, 2, { 0, 1 },                  Z2,  true },
        { "4.1 on 5.1",             5, &S51B, 0, 5, { 0, 1, 3, 4, 5 },         Z5B, false },
        { "4.1 on 7.1",             5, &S71,  0, 5, { 0, 1, 3, 4, 5 },         Z5B, false },
        { "4.1 on 5.1 side",        5, &S51S, 0, 5, { 0, 1, 3, 4, 5 },         Z5S, false },
        { "4.1 on quad",            5, &SQ,   0, 4, { 0, 1, 2, 3 },            Z4B, true },
        { "4.1 on stereo",          5, &S2,   0, 2, { 0, 1 },                  Z2,  true },
        { "quad on 5.1",            4, &S51B, 0, 4, { 0, 1, 4, 5 },            Z4B, false },
        { "quad on 5.1 side",       4, &S51S, 0, 4, { 0, 1, 4, 5 },            Z4S, false },
        { "quad on 2.1",            4, &S21,  0, 3, { 0, 1, 2 },               Z3,  true },
        { "5.1 on 7.1",             6, &S71,  0, 6, { 0, 1, 2, 3, 4, 5 },      Z6B, false },
        { "5.1 on 7.1.4",           6, &S714, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6B, false },
        { "5.1 on 5.1 side",        6, &S51S, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6S, true },
        { "5.1 on stereo",          6, &S2,   0, 2, { 0, 1 },                  Z2,  true },
        { "7.1 on 7.1",             8, &S71,  0, 8, { 0, 1, 2, 3, 6, 7, 4, 5 }, Z8, false },
        { "7.1 on 5.1",             8, &S51B, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6B, true },
        { "7.1 on 5.1 side",        8, &S51S, 0, 6, { 0, 1, 2, 3, 4, 5 },      Z6S, true },
        { "7.1 on 4.1",             8, &S41,  0, 5, { 0, 1, 2, 3, 4 },         Z5B, true },
        { "stereo on 7.1",          2, &S71,  0, 2, { 0, 1 },                  Z2,  false },
        { "request above 8",       20, &S71,  0, 8, { 0, 1, 2, 3, 6, 7, 4, 5 }, Z8, false },
        // Mono devices and a request below every layout the device has
        { "auto mono",              0, &MONO1, 0, 1, { 0 },                    Z1,  true },
        { "auto centre only",       0, &FC1,  0, 1, { 0 },                     Z1,  true },
        { "stereo on mono",         2, &MONO1, 0, 1, { 0 },                    Z1,  true },
        { "mono requested on stereo", 1, &S2, 0, 2, { 0, 1 },                  Z2,  true },
        // Blank maps become miniaudio's standard map for the count (5.1 = FL FR FC LFE SL SR)
        { "blank 2",                0, &BLANK2, 0, 2, { 0, 1 },                Z2,  true },
        { "blank 4 (FL FR FC BC)",  0, &BLANK4, 0, 2, { 0, 1 },                Z2,  false },
        { "blank 6",                0, &BLANK6, 0, 6, { 0, 1, 2, 3, 4, 5 },    Z6S, true },
        { "null map, 2",            0, nullptr, 2, 2, { 0, 1 },                Z2,  true },
        { "null map, 6",            0, nullptr, 6, 6, { 0, 1, 2, 3, 4, 5 },    Z6S, true },
        // A blank 4-channel map is FL FR FC BC (miniaudio's default) unless Quad or 4.1 was requested
        { "blank 4, quad requested", 4, &BLANK4, 0, 4, { 0, 1, 2, 3 },         Z4B, true },
        { "blank 4, 4.1 requested", 5, &BLANK4, 0, 4, { 0, 1, 2, 3 },          Z4B, true },
        { "blank 4, 5.1 requested", 6, &BLANK4, 0, 2, { 0, 1 },                Z2,  false },
        { "blank 4, stereo requested", 2, &BLANK4, 0, 2, { 0, 1 },             Z2,  false },
        { "null map, 4, quad",      4, nullptr, 4, 4, { 0, 1, 2, 3 },          Z4B, true },
        { "blank 6, quad requested", 4, &BLANK6, 0, 4, { 0, 1, 4, 5 },         Z4S, false },
        // Devices without speaker positions: the first channels, in order
        { "unlabelled 3",           0, &AUX3, 0, 2, { 0, 1 },                  Z2,  false },
        { "unlabelled 1",           0, &AUX1M, 0, 1, { 0 },                    Z1,  true },
    };
}

int main()
{
    int failures = 0;
    for (const Case &c : cases)
    {
        const unsigned int deviceChannels = c.map ? (unsigned int)c.map->size() : c.mapChannels;
        SoLoud::SoloudMiniaudioPlan plan = {};
        SoLoud::soloud_miniaudio_plan(c.requested, deviceChannels, c.map ? c.map->data() : nullptr, &plan);
        bool ok = plan.channels == c.channels && plan.identity == c.identity;
        for (unsigned int i = 0; ok && i < c.channels; i++)
            ok = plan.route[i] == c.route[i] && plan.positions[i][0] == c.z[i].x &&
                plan.positions[i][1] == c.z[i].y && plan.positions[i][2] == c.z[i].z;
        if (!ok)
        {
            std::fprintf(stderr, "Layout failed: %s: got N=%u identity=%d route", c.name, plan.channels, (int)plan.identity);
            for (unsigned int i = 0; i < plan.channels; i++)
                std::fprintf(stderr, " %u", plan.route[i]);
            std::fprintf(stderr, " positions");
            for (unsigned int i = 0; i < plan.channels; i++)
                std::fprintf(stderr, " (%g,%g,%g)", plan.positions[i][0], plan.positions[i][1], plan.positions[i][2]);
            std::fprintf(stderr, "; expected N=%u identity=%d\n", c.channels, (int)c.identity);
            failures++;
        }
        // Routes never repeat a device channel and stay inside the device
        for (unsigned int i = 0; i < plan.channels; i++)
            for (unsigned int j = i + 1; j < plan.channels; j++)
                if (plan.route[i] == plan.route[j])
                {
                    std::fprintf(stderr, "Layout failed: %s: device channel %u used twice\n", c.name, plan.route[i]);
                    failures++;
                }
    }
    if (failures)
        return 1;
    std::puts("PASS: speaker layout table.");
    return 0;
}
