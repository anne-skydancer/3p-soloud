// Vulkanstorm change (3p-soloud r6): the plan function and globals added by
// patches/miniaudio-position-routing.patch. This declaration must match the patch.
#pragma once
#include "miniaudio.h"

namespace SoLoud
{
    struct SoloudMiniaudioPlan
    {
        unsigned int channels;
        unsigned int route[8];
        float positions[8][3];
        bool identity;
    };
    extern SoloudMiniaudioPlan gSoloudPlan;
    void soloud_miniaudio_plan(unsigned int aRequested, unsigned int aDeviceChannels, const ma_channel *aDeviceMap, SoloudMiniaudioPlan *aPlan);
    void soloud_miniaudio_audiomixer(ma_device *, void *, const void *, ma_uint32);
}
