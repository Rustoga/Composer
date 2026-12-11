#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum OceanParameterAddress : uint32_t {
    OceanParameterMode = 0,
    OceanParameterCoreMix = 1,
    OceanParameterFarMix,
    OceanParameterCloseMix,
    OceanParameterAirMix,
    OceanParameterLFORate,
    OceanParameterLFODepth,
    OceanParameterCloseLPFCutoff,
    OceanParameterCount
};

enum OceanMode : uint32_t {
    OceanModeOcean = 0,
    OceanModeRain,
    OceanModeWind,
    OceanModeWhiteNoise,
    OceanModePinkNoise,
    OceanModeCount
};

struct OceanDSPState {
    double sampleRate;
    float invSampleRate;

    // White noise PRNG state per channel
    float noiseState[2];

    // 1-pole lowpass for close waves (per channel)
    float closeLpfState[2];
    float closeLpfCoeff[2];

    // Pinking filter state (3-pole cascade, 3 floats each) per channel
    float pinkPole1L, pinkPole2L, pinkPole3L;
    float pinkPole1R, pinkPole2R, pinkPole3R;

    // DC blocker state per channel
    float dcBlockerX[2];
    float dcBlockerY[2];

    // Triangle LFOs (4 of them)
    float lfoPhase[4];
    float lfoFreq[4];

    // Output level tracking for visual meters
    float peakLevelL;
    float peakLevelR;
    float rmsLevelL;
    float rmsLevelR;

    // Parameter smoothing
    float smoothCore;
    float smoothFar;
    float smoothClose;
    float smoothAir;
    float smoothRate;
    float smoothDepth;
    float smoothCloseCutoff;

    // Output slew
    float lastOutputL;
    float lastOutputR;
};

class OceanDSPKernel {
public:
    OceanDSPKernel();
    ~OceanDSPKernel();

    void init(double sampleRate);
    void reset();

    void setParameter(OceanParameterAddress address, float value);
    float getParameter(OceanParameterAddress address) const;

    void render(uint32_t frameCount,
                const float *sourceL, const float *sourceR,
                float *destL, float *destR);

    // Level accessors for visual meters
    float getPeakLevelL() const { return m_state.peakLevelL; }
    float getPeakLevelR() const { return m_state.peakLevelR; }
    float getRmsLevelL() const { return m_state.rmsLevelL; }
    float getRmsLevelR() const { return m_state.rmsLevelR; }

private:
    float whiteNoise(int channel);
    float pinkPole(float input, float &state, float freq);
    float dcBlocker(float input, int channel);
    float pinkNoise(float input, int channel);
    float closeLowpass(float input, int channel);
    float triangleLfo(int index);
    float renderModeOcean(float wL, float wR, float core, float far, float close, float air, float depth, float rate);
    float renderModeRain(float wL, float wR, float rate, float depth);
    float renderModeWind(float wL, float wR, float rate, float depth);
    float renderModeWhite(float wL, float wR);
    float renderModePink(float wL, float wR);

    OceanDSPState m_state;

    // Parameter values (smoothed targets)
    float m_paramMode;
    float m_paramCore;
    float m_paramFar;
    float m_paramClose;
    float m_paramAir;
    float m_paramRate;
    float m_paramDepth;
    float m_paramCloseCutoff;
};
