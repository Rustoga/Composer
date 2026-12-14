import type { SynthParams } from './synth'
import { randomParams, renderBatch } from './synth'
import { SpectralFeatures, featureDistance, spectralFeatures } from './fft'

export type Individual = {
  params: SynthParams
  features: SpectralFeatures
  fitness: number
}

export type GAConfig = {
  populationSize: number
  generations: number
  mutationRate: number
  elitism: number
  targetFeatures: SpectralFeatures
  duration: number
  sampleRate: number
}

export type GAProgress = {
  generation: number
  bestFitness: number
  bestParams: SynthParams | null
}

function cloneParams(p: SynthParams): SynthParams {
  return { ...p }
}

function mutateParams(p: SynthParams, rate: number): SynthParams {
  const c = cloneParams(p)
  if (Math.random() < rate) c.oscType = Math.random() < 0.2 ? 'sine' : Math.random() < 0.4 ? 'square' : Math.random() < 0.6 ? 'sawtooth' : Math.random() < 0.8 ? 'triangle' : 'noise'
  if (Math.random() < rate) c.freq = c.freq * (0.5 + Math.random())
  if (Math.random() < rate) c.detune = c.detune + (Math.random() - 0.5) * 20
  if (Math.random() < rate) c.attack = c.attack * (0.5 + Math.random())
  if (Math.random() < rate) c.decay = c.decay * (0.5 + Math.random())
  if (Math.random() < rate) c.sustain = Math.random()
  if (Math.random() < rate) c.release = c.release * (0.5 + Math.random())
  if (Math.random() < rate) c.filterCutoff = c.filterCutoff * (0.5 + Math.random())
  if (Math.random() < rate) c.filterResonance = c.filterResonance * (0.5 + Math.random())
  if (Math.random() < rate) c.amplitude = c.amplitude * (0.5 + Math.random())
  return c
}

function crossover(a: SynthParams, b: SynthParams): SynthParams {
  return {
    oscType: Math.random() < 0.5 ? a.oscType : b.oscType,
    freq: Math.random() < 0.5 ? a.freq : b.freq,
    detune: Math.random() < 0.5 ? a.detune : b.detune,
    attack: Math.random() < 0.5 ? a.attack : b.attack,
    decay: Math.random() < 0.5 ? a.decay : b.decay,
    sustain: Math.random() < 0.5 ? a.sustain : b.sustain,
    release: Math.random() < 0.5 ? a.release : b.release,
    filterCutoff: Math.random() < 0.5 ? a.filterCutoff : b.filterCutoff,
    filterResonance: Math.random() < 0.5 ? a.filterResonance : b.filterResonance,
    amplitude: Math.random() < 0.5 ? a.amplitude : b.amplitude,
  }
}

function tournamentSelect(population: Individual[], k: number = 3): Individual {
  let best: Individual | null = null
  for (let i = 0; i < k; i++) {
    const idx = Math.floor(Math.random() * population.length)
    const cand = population[idx]
    if (!best || cand.fitness < best.fitness) {
      best = cand
    }
  }
  return best!
}

export async function runGA(
  config: GAConfig,
  onProgress?: (progress: GAProgress) => void,
  onCancel?: () => boolean,
): Promise<Individual> {
  const { populationSize, generations, mutationRate, elitism, targetFeatures, duration, sampleRate } = config

  // initialize population
  let population: Individual[] = []
  for (let i = 0; i < populationSize; i++) {
    population.push({
      params: randomParams(),
      features: { centroid: 0, rolloff: 0, peakFreq: 0, rms: 0, zcr: 0, flux: 0 },
      fitness: Infinity,
    })
  }

  let best: Individual = population[0]

  for (let gen = 0; gen < generations; gen++) {
    if (onCancel?.()) {
      break
    }

    // evaluate fitness
    const paramsList = population.map((ind) => ind.params)
    const rendered = await renderBatch(paramsList, duration, sampleRate)

    for (let i = 0; i < population.length; i++) {
      const features = spectralFeatures(rendered[i], sampleRate)
      population[i].features = features
      population[i].fitness = featureDistance(features, targetFeatures)
      if (population[i].fitness < best.fitness) {
        best = { ...population[i] }
      }
    }

    onProgress?.({
      generation: gen + 1,
      bestFitness: best.fitness,
      bestParams: best.params,
    })

    // next generation
    const next: Individual[] = []

    // elitism
    const sorted = [...population].sort((a, b) => a.fitness - b.fitness)
    for (let i = 0; i < elitism && i < sorted.length; i++) {
      next.push({ ...sorted[i] })
    }

    while (next.length < populationSize) {
      const parentA = tournamentSelect(population)
      const parentB = tournamentSelect(population)
      let childParams = crossover(parentA.params, parentB.params)
      childParams = mutateParams(childParams, mutationRate)
      next.push({
        params: childParams,
        features: { centroid: 0, rolloff: 0, peakFreq: 0, rms: 0, zcr: 0, flux: 0 },
        fitness: Infinity,
      })
    }

    population = next
  }

  return best
}
