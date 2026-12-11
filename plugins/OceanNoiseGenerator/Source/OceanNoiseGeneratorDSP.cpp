#import "OceanNoiseGeneratorDSP.hpp"

#include <cmath>
#include <cstring>

static const float kSmoothCoeff = 0.02f;
static const float kCloseLpfDefault = 4000.0f;
static const float kPinkPoleFreqs[3] = { 35.0f, 350.0f, 3500.0f };

OceanDSPKernel::OceanDSPKernel()
    : m_state{}
    , m_paramMode((float)OceanModeOcean)
    , m_paramCore(0.5f)
    , m_paramFar(0.4f)
    , m_paramClose(0.3f)
    , m_paramAir(0.2f)
    , m_paramRate(0.6f)
    , m_paramDepth(0.8f)
    , m_paramCloseCutoff(kCloseLpfDefault)
{
    std::memset(&m_state, 0, sizeof(m_state));
}

OceanDSPKernel::~OceanDSPKernel() = default;

void OceanDSPKernel::init(double sampleRate)
{
    m_state.sampleRate = sampleRate;
    m_state.invSampleRate = (float)(1.0 / sampleRate);
    reset();
}

void OceanDSPKernel::reset()
{
    m_state.noiseState[0] = 123456789.0;
    m_state.noiseState[1] = 987654321.0;
    std::memset(m_state.closeLpfState, 0, sizeof(m_state.closeLpfState));
    m_state.pinkPole1L = 0.0f; m_state.pinkPole2L = 0.0f; m_state.pinkPole3L = 0.0f;
    m_state.pinkPole1R = 0.0f; m_state.pinkPole2R = 0.0f; m_state.pinkPole3R = 0.0f;
    m_state.dcBlockerX[0] = 0.0f; m_state.dcBlockerY[0] = 0.0f;
    m_state.dcBlockerX[1] = 0.0f; m_state.dcBlockerY[1] = 0.0f;
    m_state.peakLevelL = 0.0f; m_state.peakLevelR = 0.0f;
    m_state.rmsLevelL = 0.0f; m_state.rmsLevelR = 0.0f;
    std::memset(m_state.lfoPhase, 0, sizeof(m_state.lfoPhase));

    m_state.smoothCore = m_paramCore;
    m_state.smoothFar = m_paramFar;
    m_state.smoothClose = m_paramClose;
    m_state.smoothAir = m_paramAir;
    m_state.smoothRate = m_paramRate;
    m_state.smoothDepth = m_paramDepth;
    m_state.smoothCloseCutoff = m_paramCloseCutoff;

    for (int i = 0; i < 4; ++i) {
        m_state.lfoFreq[i] = (float)(m_paramRate * m_state.invSampleRate);
    }
}

float OceanDSPKernel::getParameter(OceanParameterAddress address) const
{
    switch (address) {
        case OceanParameterMode:           return m_paramMode;
        case OceanParameterCoreMix:        return m_paramCore;
        case OceanParameterFarMix:         return m_paramFar;
        case OceanParameterCloseMix:       return m_paramClose;
        case OceanParameterAirMix:         return m_paramAir;
        case OceanParameterLFORate:        return m_paramRate;
        case OceanParameterLFODepth:       return m_paramDepth;
        case OceanParameterCloseLPFCutoff: return m_paramCloseCutoff;
        default: return 0.0f;
    }
}

void OceanDSPKernel::setParameter(OceanParameterAddress address, float value)
{
    switch (address) {
        case OceanParameterMode:           m_paramMode = value; break;
        case OceanParameterCoreMix:        m_paramCore = value; break;
        case OceanParameterFarMix:         m_paramFar = value; break;
        case OceanParameterCloseMix:       m_paramClose = value; break;
        case OceanParameterAirMix:         m_paramAir = value; break;
        case OceanParameterLFORate:        m_paramRate = value; break;
        case OceanParameterLFODepth:       m_paramDepth = value; break;
        case OceanParameterCloseLPFCutoff: m_paramCloseCutoff = value; break;
        default: break;
    }
}

float OceanDSPKernel::whiteNoise(int channel)
{
    m_state.noiseState[channel] = fmod(m_state.noiseState[channel] * 196314165.0 + 907633515.0, 4294967296.0);
    return (float)(m_state.noiseState[channel] / 4294967296.0 * 2.0 - 1.0);
}

float OceanDSPKernel::pinkPole(float input, float &state, float freq)
{
    float a = expf(-2.0f * (float)M_PI * freq * m_state.invSampleRate);
    float y = input * (1.0f - a) + state * a;
    state = y;
    return y;
}

float OceanDSPKernel::dcBlocker(float input, int channel)
{
    float y = input - m_state.dcBlockerX[channel] + 0.995f * m_state.dcBlockerY[channel];
    m_state.dcBlockerX[channel] = input;
    m_state.dcBlockerY[channel] = y;
    return y;
}

float OceanDSPKernel::pinkNoise(float input, int channel)
{
    float out = input;
    if (channel == 0) {
        out = pinkPole(out, m_state.pinkPole1L, kPinkPoleFreqs[0]);
        out = pinkPole(out, m_state.pinkPole2L, kPinkPoleFreqs[1]);
        out = pinkPole(out, m_state.pinkPole3L, kPinkPoleFreqs[2]);
    } else {
        out = pinkPole(out, m_state.pinkPole1R, kPinkPoleFreqs[0]);
        out = pinkPole(out, m_state.pinkPole2R, kPinkPoleFreqs[1]);
        out = pinkPole(out, m_state.pinkPole3R, kPinkPoleFreqs[2]);
    }
    return out;
}

float OceanDSPKernel::closeLowpass(float input, int channel)
{
    float c = m_state.closeLpfCoeff[channel];
    float y = input * (1.0f - c) + m_state.closeLpfState[channel] * c;
    m_state.closeLpfState[channel] = y;
    return y;
}

float OceanDSPKernel::triangleLfo(int index)
{
    float &phase = m_state.lfoPhase[index];
    float freq = m_state.lfoFreq[index];
    phase += freq;
    if (phase >= 1.0f) phase -= 1.0f;
    return 1.0f - 2.0f * fabsf(phase - 0.5f);
}

float OceanDSPKernel::renderModeOcean(float wL, float wR,
                                       float core, float far, float close, float air,
                                       float depth, float rate)
{
    // Air: straight white noise
    float airL = wL * air;
    float airR = wR * air;

    // Close waves: band-limited, LFO-modulated
    float closeLpfL = closeLowpass(wL, 0);
    float closeLpfR = closeLowpass(wR, 1);
    float closeLfoL = triangleLfo(0);
    float closeLfoR = triangleLfo(1);
    float closeL = closeLpfL * closeLfoL * depth * close;
    float closeR = closeLpfR * closeLfoR * depth * close;
    float closeLmixed = closeL * 0.75f + closeR * 0.25f;
    float closeRmixed = closeR * 0.75f + closeL * 0.25f;

    // Core / Far waves: pink noise
    float pinkL = pinkNoise(wL, 0);
    float pinkR = pinkNoise(wR, 1);
    pinkL = dcBlocker(pinkL, 0);
    pinkR = dcBlocker(pinkR, 1);
    float coreL = pinkL * core;
    float coreR = pinkR * core;
    float farLfoL = triangleLfo(2);
    float farLfoR = triangleLfo(3);
    float farL = pinkL * farLfoL * depth * far;
    float farR = pinkR * farLfoR * depth * far;

    return coreL + farL + closeLmixed + airL; // L
    // R computed separately below
}

float OceanDSPKernel::renderModeRain(float wL, float wR, float rate, float depth)
{
    // Rain: high-frequency noise with fast amplitude modulation
    float pinkL = pinkNoise(wL, 0);
    float pinkR = pinkNoise(wR, 1);
    pinkL = dcBlocker(pinkL, 0);
    pinkR = dcBlocker(pinkR, 1);

    // Fast LFO for pitter-patter
    float lfoL = triangleLfo(0);
    float lfoR = triangleLfo(1);

    float outL = pinkL * lfoL * depth * 0.5f;
    float outR = pinkR * lfoR * depth * 0.5f;
    return outL; // R computed separately
}

float OceanDSPKernel::renderModeWind(float wL, float wR, float rate, float depth)
{
    // Wind: low-frequency rumble with slow modulation
    float pinkL = pinkNoise(wL, 0);
    float pinkR = pinkNoise(wR, 1);
    pinkL = dcBlocker(pinkL, 0);
    pinkR = dcBlocker(pinkR, 1);

    // Lowpass the pink noise for wind rumble
    float c = expf(-2.0f * (float)M_PI * 200.0f * m_state.invSampleRate);
    static float windStateL = 0.0f, windStateR = 0.0f;
    windStateL = pinkL * (1.0f - c) + windStateL * c;
    windStateR = pinkR * (1.0f - c) + windStateR * c;

    // Slow LFO for wind gusts
    float lfoL = triangleLfo(2);
    float lfoR = triangleLfo(3);

    float outL = windStateL * lfoL * depth * 0.6f;
    float outR = windStateR * lfoR * depth * 0.6f;
    return outL;
}

float OceanDSPKernel::renderModeWhite(float wL, float wR)
{
    return wL * 0.5f;
}

float OceanDSPKernel::renderModePink(float wL, float wR)
{
    float pinkL = pinkNoise(wL, 0);
    float pinkR = pinkNoise(wR, 1);
    pinkL = dcBlocker(pinkL, 0);
    pinkR = dcBlocker(pinkR, 1);
    return pinkL * 0.5f;
}

void OceanDSPKernel::render(uint32_t frameCount,
                            const float *sourceL, const float *sourceR,
                            float *destL, float *destR)
{
    auto smooth = [&](float &cur, float target) {
        cur += (target - cur) * kSmoothCoeff;
        return cur;
    };

    OceanMode mode = (OceanMode)(int)m_paramMode;

    for (uint32_t i = 0; i < frameCount; ++i) {
        float core = smooth(m_state.smoothCore, m_paramCore);
        float far = smooth(m_state.smoothFar, m_paramFar);
        float close = smooth(m_state.smoothClose, m_paramClose);
        float air = smooth(m_state.smoothAir, m_paramAir);
        float depth = smooth(m_state.smoothDepth, m_paramDepth);
        float rate = smooth(m_state.smoothRate, m_paramRate);
        float cutoff = smooth(m_state.smoothCloseCutoff, m_paramCloseCutoff);

        float lfoStep = (float)(rate * m_state.invSampleRate);
        for (int k = 0; k < 4; ++k) m_state.lfoFreq[k] = lfoStep;

        float c = expf(-2.0f * (float)M_PI * cutoff * m_state.invSampleRate);
        m_state.closeLpfCoeff[0] = c;
        m_state.closeLpfCoeff[1] = c;

        float wL = whiteNoise(0);
        float wR = whiteNoise(1);

        float outL = 0.0f, outR = 0.0f;

        switch (mode) {
            case OceanModeOcean: {
                // Air
                float airL = wL * air;
                float airR = wR * air;

                // Close waves
                float closeLpfL = closeLowpass(wL, 0);
                float closeLpfR = closeLowpass(wR, 1);
                float closeLfoL = triangleLfo(0);
                float closeLfoR = triangleLfo(1);
                float closeL = closeLpfL * closeLfoL * depth * close;
                float closeR = closeLpfR * closeLfoR * depth * close;
                float closeLmixed = closeL * 0.75f + closeR * 0.25f;
                float closeRmixed = closeR * 0.75f + closeL * 0.25f;

                // Core / Far waves: pink noise
                float pinkL = pinkNoise(wL, 0);
                float pinkR = pinkNoise(wR, 1);
                pinkL = dcBlocker(pinkL, 0);
                pinkR = dcBlocker(pinkR, 1);
                float coreL = pinkL * core;
                float coreR = pinkR * core;
                float farLfoL = triangleLfo(2);
                float farLfoR = triangleLfo(3);
                float farL = pinkL * farLfoL * depth * far;
                float farR = pinkR * farLfoR * depth * far;

                outL = coreL + farL + closeLmixed + airL;
                outR = coreR + farR + closeRmixed + airR;
                break;
            }
            case OceanModeRain: {
                float pinkL = pinkNoise(wL, 0);
                float pinkR = pinkNoise(wR, 1);
                pinkL = dcBlocker(pinkL, 0);
                pinkR = dcBlocker(pinkR, 1);
                float lfoL = triangleLfo(0);
                float lfoR = triangleLfo(1);
                outL = pinkL * lfoL * depth * 0.5f;
                outR = pinkR * lfoR * depth * 0.5f;
                break;
            }
            case OceanModeWind: {
                float pinkL = pinkNoise(wL, 0);
                float pinkR = pinkNoise(wR, 1);
                pinkL = dcBlocker(pinkL, 0);
                pinkR = dcBlocker(pinkR, 1);
                float cWind = expf(-2.0f * (float)M_PI * 200.0f * m_state.invSampleRate);
                // Static state for wind lowpass (not ideal but works)
                // Use closeLpfState as wind state
                m_state.closeLpfState[0] = pinkL * (1.0f - cWind) + m_state.closeLpfState[0] * cWind;
                m_state.closeLpfState[1] = pinkR * (1.0f - cWind) + m_state.closeLpfState[1] * cWind;
                float lfoL = triangleLfo(2);
                float lfoR = triangleLfo(3);
                outL = m_state.closeLpfState[0] * lfoL * depth * 0.6f;
                outR = m_state.closeLpfState[1] * lfoR * depth * 0.6f;
                break;
            }
            case OceanModeWhiteNoise:
                outL = wL * 0.5f;
                outR = wR * 0.5f;
                break;
            case OceanModePinkNoise: {
                float pinkL = pinkNoise(wL, 0);
                float pinkR = pinkNoise(wR, 1);
                pinkL = dcBlocker(pinkL, 0);
                pinkR = dcBlocker(pinkR, 1);
                outL = pinkL * 0.5f;
                outR = pinkR * 0.5f;
                break;
            }
            default:
                outL = wL * 0.5f;
                outR = wR * 0.5f;
                break;
        }

        // Output gain staging
        outL *= 0.3f;
        outR *= 0.3f;

        // Gentle output slew
        outL = 0.9f * m_state.lastOutputL + 0.1f * outL;
        outR = 0.9f * m_state.lastOutputR + 0.1f * outR;
        m_state.lastOutputL = outL;
        m_state.lastOutputR = outR;

        // Track levels for visual meters
        float absL = fabsf(outL);
        float absR = fabsf(outR);
        m_state.peakLevelL = fmaxf(m_state.peakLevelL * 0.95f, absL);
        m_state.peakLevelR = fmaxf(m_state.peakLevelR * 0.95f, absR);
        m_state.rmsLevelL = m_state.rmsLevelL * 0.99f + absL * absL * 0.01f;
        m_state.rmsLevelR = m_state.rmsLevelR * 0.99f + absR * absR * 0.01f;

        // Soft clip
        destL[i] = tanhf(outL);
        destR[i] = tanhf(outR);
    }
}
