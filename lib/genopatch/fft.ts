export type SpectralFeatures = {
  centroid: number
  rolloff: number
  peakFreq: number
  rms: number
  zcr: number
  flux: number
}

export function fftReal(real: Float32Array): { real: Float32Array; imag: Float32Array } {
  const n = real.length
  const imag = new Float32Array(n)

  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1
    for (; j & bit; bit >>= 1) {
      j ^= bit
    }
    j ^= bit
    if (i < j) {
      const t = real[i]
      real[i] = real[j]
      real[j] = t
      const ti = imag[i]
      imag[i] = imag[j]
      imag[j] = ti
    }
  }

  for (let len = 2; len <= n; len <<= 1) {
    const angle = (-2 * Math.PI) / len
    const wlenReal = Math.cos(angle)
    const wlenImag = Math.sin(angle)
    for (let i = 0; i < n; i += len) {
      let wReal = 1
      let wImag = 0
      for (let j = 0; j < len / 2; j++) {
        const uReal = real[i + j]
        const uImag = imag[i + j]
        const vReal = real[i + j + len / 2] * wReal - imag[i + j + len / 2] * wImag
        const vImag = real[i + j + len / 2] * wImag + imag[i + j + len / 2] * wReal
        real[i + j] = uReal + vReal
        imag[i + j] = uImag + vImag
        real[i + j + len / 2] = uReal - vReal
        imag[i + j + len / 2] = uImag - vImag
        const tr = wReal * wlenReal - wImag * wlenImag
        wImag = wReal * wlenImag + wImag * wlenReal
        wReal = tr
      }
    }
  }

  return { real, imag }
}

export function magnitudeSpectrum(real: Float32Array, imag: Float32Array): Float32Array {
  const n = real.length
  const mag = new Float32Array(n / 2 + 1)
  for (let i = 0; i <= n / 2; i++) {
    mag[i] = Math.sqrt(real[i] * real[i] + imag[i] * imag[i])
  }
  return mag
}

export function spectralFeatures(samples: Float32Array, sampleRate: number): SpectralFeatures {
  const n = samples.length
  const windowed = new Float32Array(n)
  for (let i = 0; i < n; i++) {
    windowed[i] = samples[i] * (0.54 - 0.46 * Math.cos((2 * Math.PI * i) / (n - 1)))
  }

  const { real, imag } = fftReal(windowed)
  const mag = magnitudeSpectrum(real, imag)

  const nyquist = sampleRate / 2
  const numBins = mag.length

  let totalMag = 0
  let weightedFreq = 0
  for (let i = 0; i < numBins; i++) {
    const freq = (i / (numBins - 1)) * nyquist
    totalMag += mag[i]
    weightedFreq += freq * mag[i]
  }
  const centroid = totalMag > 0 ? weightedFreq / totalMag : 0

  let cumulative = 0
  let rolloff = 0
  const target = totalMag * 0.85
  for (let i = 0; i < numBins; i++) {
    cumulative += mag[i]
    if (cumulative >= target) {
      rolloff = (i / (numBins - 1)) * nyquist
      break
    }
  }

  let rms = 0
  for (let i = 0; i < n; i++) {
    rms += samples[i] * samples[i]
  }
  rms = Math.sqrt(rms / n)

  let zcr = 0
  for (let i = 1; i < n; i++) {
    if ((samples[i - 1] >= 0) !== (samples[i] >= 0)) {
      zcr++
    }
  }
  zcr /= n - 1

  let flux = 0
  for (let i = 0; i < numBins; i++) {
    flux += mag[i]
  }
  flux /= numBins

  let peakIdx = 0
  for (let i = 1; i < numBins; i++) {
    if (mag[i] > mag[peakIdx]) {
      peakIdx = i
    }
  }
  const peakFreq = (peakIdx / (numBins - 1)) * nyquist

  return {
    centroid: centroid / nyquist,
    rolloff: rolloff / nyquist,
    peakFreq: peakFreq / nyquist,
    rms,
    zcr,
    flux: flux / numBins,
  }
}

export function featureDistance(a: SpectralFeatures, b: SpectralFeatures): number {
  const weights = {
    centroid: 0.2,
    rolloff: 0.15,
    peakFreq: 0.25,
    rms: 0.1,
    zcr: 0.1,
    flux: 0.2,
  }

  let dist = 0
  let totalW = 0
  for (const key of Object.keys(weights) as (keyof SpectralFeatures)[]) {
    const w = weights[key]
    dist += w * Math.abs(a[key] - b[key])
    totalW += w
  }
  return dist / totalW
}
