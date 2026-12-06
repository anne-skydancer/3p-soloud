// SPDX-License-Identifier: Zlib
// Vulkanstorm change (3p-soloud r6): a source that plays one constant value per channel,
// at the engine's sample rate, so mixed output can be compared bit for bit.
#pragma once
#include "soloud.h"
#include "soloud_audiosource.h"

class ConstInstance : public SoLoud::AudioSourceInstance
{
public:
    float mValues[8];
    ConstInstance(unsigned int aChannels, const float *aValues)
    {
        mChannels = aChannels;
        for (unsigned int i = 0; i < aChannels; i++)
            mValues[i] = aValues[i];
    }
    unsigned int getAudio(float *aBuffer, unsigned int aSamplesToRead, unsigned int aBufferSize) override
    {
        for (unsigned int c = 0; c < mChannels; c++)
            for (unsigned int i = 0; i < aSamplesToRead; i++)
                aBuffer[c * aBufferSize + i] = mValues[c];
        return aSamplesToRead;
    }
    bool hasEnded() override { return false; }
};

class ConstSource : public SoLoud::AudioSource
{
public:
    float mValues[8];
    ConstSource(unsigned int aChannels, const float *aValues, float aSamplerate = 48000.0f)
    {
        mChannels = aChannels;
        mBaseSamplerate = aSamplerate;
        for (unsigned int i = 0; i < aChannels; i++)
            mValues[i] = aValues[i];
    }
    ~ConstSource() override { stop(); }
    SoLoud::AudioSourceInstance *createInstance() override { return new ConstInstance(mChannels, mValues); }
};
