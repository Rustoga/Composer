export type OscType = 'sine' | 'square' | 'sawtooth' | 'triangle' | 'noise'

export type SynthParams = {
  oscType: OscType
  freq: number
  detune: number
  attack: number
  decay: number
  sustain: number
  release: number
  filterCutoff: number
  filterResonance: number
  amplitude: number
}

export const DEFAULT_PARAMS: SynthParams = {
  oscType: 'sawtooth',
  freq: 440,
  detune: 0,
  attack: 0.05,
  decay: 0.2,
  sustain: 0.6,
  release: 0.4,
  filterCutoff: 2000,
  filterResonance: 1,
  amplitude: 0.5,
}

export const PARAM_RANGES = {
  freq: { min: 55, max: 1200 },
  detune: { min: -50, max: 50 },
  attack: { min: 0.001, max: 1 },
  decay: { min: 0.001, max: 2 },
  sustain: { min: 0, max: 1 },
  release: { min: 0.001, max: 2 },
  filterCutoff: { min: 100, max: 8000 },
  filterResonance: { min: 0.1, max: 10 },
  amplitude: { min: 0.1, max: 0.9 },
} as const

export function randomOscType(): OscType {
  const types: OscType[] = ['sine', 'square', 'sawtooth', 'triangle', 'noise']
  return types[Math.floor(Math.random() * types.length)]
}

export function randomInRange(min: number, max: number): number {
  return min + Math.random() * (max - min)
}

export function randomParams(): SynthParams {
  return {
    oscType: randomOscType(),
    freq: randomInRange(PARAM_RANGES.freq.min, PARAM_RANGES.freq.max),
    detune: randomInRange(PARAM_RANGES.detune.min, PARAM_RANGES.detune.max),
    attack: randomInRange(PARAM_RANGES.attack.min, PARAM_RANGES.attack.max),
    decay: randomInRange(PARAM_RANGES.decay.min, PARAM_RANGES.decay.max),
    sustain: randomInRange(PARAM_RANGES.sustain.min, PARAM_RANGES.sustain.max),
    release: randomInRange(PARAM_RANGES.release.min, PARAM_RANGES.release.max),
    filterCutoff: randomInRange(PARAM_RANGES.filterCutoff.min, PARAM_RANGES.filterCutoff.max),
    filterResonance: randomInRange(PARAM_RANGES.filterResonance.min, PARAM_RANGES.filterResonance.max),
    amplitude: randomInRange(PARAM_RANGES.amplitude.min, PARAM_RANGES.amplitude.max),
  }
}

export function renderSynth(params: SynthParams, duration: number, sampleRate: number): Promise<Float32Array> {
  const offlineCtx = new OfflineAudioContext(1, Math.ceil(duration * sampleRate), sampleRate)

  const isNoise = params.oscType === 'noise'

  let source: AudioBufferSourceNode | OscillatorNode
  if (isNoise) {
    const noiseBuffer = offlineCtx.createBuffer(1, offlineCtx.length, sampleRate)
    const data = noiseBuffer.getChannelData(0)
    for (let i = 0; i < data.length; i++) {
      data[i] = Math.random() * 2 - 1
    }
    source = offlineCtx.createBufferSource()
    source.buffer = noiseBuffer
    source.loop = true
  } else {
    const osc = offlineCtx.createOscillator()
    osc.type = params.oscType as OscillatorType
    osc.frequency.setValueAtTime(params.freq, 0)
    osc.detune.setValueAtTime(params.detune, 0)
    source = osc
  }

  const filter = offlineCtx.createBiquadFilter()
  filter.type = 'lowpass'
  filter.frequency.setValueAtTime(params.filterCutoff, 0)
  filter.Q.setValueAtTime(params.filterResonance, 0)

  const gain = offlineCtx.createGain()
  const t0 = 0
  const tAttack = t0 + params.attack
  const tDecay = tAttack + params.decay
  const tRelease = duration - params.release
  const tEnd = duration

  gain.gain.setValueAtTime(0, t0)
  gain.gain.linearRampToValueAtTime(1, tAttack)
  gain.gain.linearRampToValueAtTime(params.sustain, tDecay)
  gain.gain.setValueAtTime(params.sustain, tRelease)
  gain.gain.linearRampToValueAtTime(0, tEnd)

  source.connect(filter)
  filter.connect(gain)
  gain.connect(offlineCtx.destination)

  source.start(t0)
  source.stop(tEnd)

  return offlineCtx.startRendering().then((buffer) => {
    return buffer.getChannelData(0)
  })
}

export async function renderBatch(paramsList: SynthParams[], duration: number, sampleRate: number): Promise<Float32Array[]> {
  const results: Float32Array[] = []
  const batchSize = 8
  for (let i = 0; i < paramsList.length; i += batchSize) {
    const batch = paramsList.slice(i, i + batchSize)
    const promises = batch.map((p) => renderSynth(p, duration, sampleRate))
    const batchResults = await Promise.all(promises)
    results.push(...batchResults)
  }
  return results
}
