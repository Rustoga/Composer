'use client'

import { useState, useCallback, useRef, useEffect } from 'react'
import type { SynthParams } from '@/lib/genopatch/synth'
import { PARAM_RANGES, renderSynth } from '@/lib/genopatch/synth'
import type { SpectralFeatures } from '@/lib/genopatch/fft'
import { runGA, type GAConfig } from '@/lib/genopatch/ga'

const MAX_REF_SECONDS = 2
const DEFAULT_CONFIG: GAConfig = {
  populationSize: 20,
  generations: 30,
  mutationRate: 0.3,
  elitism: 2,
  targetFeatures: { centroid: 0, rolloff: 0, peakFreq: 0, rms: 0, zcr: 0, flux: 0 },
  duration: 1.5,
  sampleRate: 44100,
}

type WavePoint = { x: number; y: number }

export function Genopatch() {
  const [referenceFile, setReferenceFile] = useState<File | null>(null)
  const [referenceFeatures, setReferenceFeatures] = useState<SpectralFeatures | null>(null)
  const [referenceDuration, setReferenceDuration] = useState(0)
  const [isAnalyzing, setIsAnalyzing] = useState(false)
  const [isEvolving, setIsEvolving] = useState(false)
  const [generation, setGeneration] = useState(0)
  const [bestFitness, setBestFitness] = useState(0)
  const [bestParams, setBestParams] = useState<SynthParams | null>(null)
  const [bestBuffer, setBestBuffer] = useState<Float32Array | null>(null)
  const [error, setError] = useState<string | null>(null)
  const [config, setConfig] = useState(DEFAULT_CONFIG)
  const [isPlaying, setIsPlaying] = useState(false)

  const audioCtxRef = useRef<AudioContext | null>(null)
  const cancelRef = useRef(false)
  const animRef = useRef<number | null>(null)
  const playSourceRef = useRef<AudioBufferSourceNode | null>(null)
  const canvasRef = useRef<HTMLCanvasElement>(null)

  useEffect(() => {
    return () => {
      if (animRef.current) cancelAnimationFrame(animRef.current)
      if (playSourceRef.current) {
        try { playSourceRef.current.stop() } catch {}
      }
      if (audioCtxRef.current) {
        try { audioCtxRef.current.close() } catch {}
      }
    }
  }, [])

  const getAudioCtx = useCallback((): AudioContext => {
    if (!audioCtxRef.current) {
      const Ctx = window.AudioContext || (window as any).webkitAudioContext
      audioCtxRef.current = new Ctx()
    }
    return audioCtxRef.current
  }, [])

  const decodeAudio = useCallback(async (file: File): Promise<AudioBuffer> => {
    const ctx = getAudioCtx()
    const arrayBuffer = await file.arrayBuffer()
    return ctx.decodeAudioData(arrayBuffer)
  }, [getAudioCtx])

  const extractFeaturesFromBuffer = useCallback((buffer: AudioBuffer): SpectralFeatures => {
    const channelData = buffer.getChannelData(0)
    const sampleRate = buffer.sampleRate
    // eslint-disable-next-line @typescript-eslint/no-var-requires
    const { spectralFeatures } = require('@/lib/genopatch/fft')
    return spectralFeatures(channelData, sampleRate)
  }, [])

  const handleFileSelect = useCallback(async (e: React.ChangeEvent<HTMLInputElement>) => {
    const file = e.target.files?.[0]
    if (!file) return
    if (!file.type.startsWith('audio/')) {
      setError('Please select an audio file.')
      return
    }
    setError(null)
    setReferenceFile(file)
    setIsAnalyzing(true)
    try {
      const buffer = await decodeAudio(file)
      const duration = Math.min(buffer.duration, MAX_REF_SECONDS)
      setReferenceDuration(duration)
      // trim to first MAX_REF_SECONDS
      const trimmed = getAudioCtx().createBuffer(1, Math.ceil(duration * buffer.sampleRate), buffer.sampleRate)
      const out = trimmed.getChannelData(0)
      const inData = buffer.getChannelData(0)
      const copyLen = Math.min(inData.length, out.length)
      for (let i = 0; i < copyLen; i++) out[i] = inData[i]
      const features = extractFeaturesFromBuffer(trimmed)
      setReferenceFeatures(features)
    } catch (err) {
      setError('Failed to decode audio file.')
      console.error(err)
    } finally {
      setIsAnalyzing(false)
    }
  }, [decodeAudio, getAudioCtx, extractFeaturesFromBuffer])

  const startEvolution = useCallback(async () => {
    if (!referenceFeatures) {
      setError('Please upload a reference audio sample first.')
      return
    }
    if (isEvolving) return
    setError(null)
    setIsEvolving(true)
    setGeneration(0)
    setBestFitness(0)
    setBestParams(null)
    setBestBuffer(null)
    cancelRef.current = false

    const cfg: GAConfig = {
      ...config,
      targetFeatures: referenceFeatures,
      duration: referenceDuration,
    }

    try {
      const result = await runGA(cfg, (progress) => {
        setGeneration(progress.generation)
        setBestFitness(progress.bestFitness)
        setBestParams(progress.bestParams ?? null)
      }, () => cancelRef.current)

      setBestParams(result.params)
      // render best result for playback
      const rendered = await renderSynth(result.params, referenceDuration, cfg.sampleRate)
      setBestBuffer(rendered)
    } catch (err) {
      setError('Evolution failed.')
      console.error(err)
    } finally {
      setIsEvolving(false)
    }
  }, [referenceFeatures, isEvolving, config, referenceDuration])

  const stopEvolution = useCallback(() => {
    cancelRef.current = true
  }, [])

  const playReference = useCallback(() => {
    if (!referenceFile) return
    const ctx = getAudioCtx()
    const url = URL.createObjectURL(referenceFile)
    const audio = new Audio(url)
    audio.play().catch(() => {})
    URL.revokeObjectURL(url)
  }, [referenceFile, getAudioCtx])

  const playBest = useCallback(() => {
    if (!bestBuffer) return
    const ctx = getAudioCtx()
    if (playSourceRef.current) {
      try { playSourceRef.current.stop() } catch {}
    }
    const buffer = ctx.createBuffer(1, bestBuffer.length, ctx.sampleRate)
    const ch = buffer.getChannelData(0)
    for (let i = 0; i < bestBuffer.length; i++) ch[i] = bestBuffer[i]
    const source = ctx.createBufferSource()
    source.buffer = buffer
    source.connect(ctx.destination)
    source.start(0)
    playSourceRef.current = source
    setIsPlaying(true)
    source.onended = () => { setIsPlaying(false) }
  }, [bestBuffer, getAudioCtx])

  const stopPlayback = useCallback(() => {
    if (playSourceRef.current) {
      try { playSourceRef.current.stop() } catch {}
      playSourceRef.current = null
    }
    setIsPlaying(false)
  }, [])

  const drawWaveform = useCallback((samples: Float32Array | null) => {
    const canvas = canvasRef.current
    if (!canvas || !samples) return
    const ctx = canvas.getContext('2d')
    if (!ctx) return
    const w = canvas.width
    const h = canvas.height
    ctx.clearRect(0, 0, w, h)
    ctx.strokeStyle = '#61BEA2'
    ctx.lineWidth = 1
    ctx.beginPath()
    const step = Math.ceil(samples.length / w)
    ctx.moveTo(0, h / 2)
    for (let x = 0; x < w; x++) {
      const idx = Math.min(x * step, samples.length - 1)
      const y = (h / 2) + (samples[idx] * (h / 2) * 0.8)
      ctx.lineTo(x, y)
    }
    ctx.stroke()
  }, [])

  useEffect(() => {
    if (bestBuffer) drawWaveform(bestBuffer)
  }, [bestBuffer, drawWaveform])

  const updateConfig = useCallback((key: keyof GAConfig, value: number | string) => {
    setConfig((prev) => ({ ...prev, [key]: value }))
  }, [])

  if (!referenceFeatures) {
    return (
      <div style={pageStyle}>
        <header style={headerStyle}>
          <h1 style={titleStyle}>Genopatch</h1>
          <p style={subtitleStyle}>
            Upload a reference audio sample (up to 2 seconds). A genetic algorithm searches synth parameter
            space to find the "genes" that recreate that sound.
          </p>
        </header>

        <section style={uploadSectionStyle}>
          <input
            type="file"
            accept="audio/*"
            onChange={handleFileSelect}
            style={fileInputStyle}
          />
          {referenceFile && (
            <div style={fileSelectedStyle}>
              <strong>{referenceFile.name}</strong> ({(referenceFile.size / 1024).toFixed(1)} kB)
              <button onClick={playReference} style={playBtnStyle}>Play reference</button>
            </div>
          )}
        </section>

        {error && <div style={errorStyle}>{error}</div>}
      </div>
    )
  }

  return (
    <div style={pageStyle}>
      <header style={headerStyle}>
        <h1 style={titleStyle}>Genopatch</h1>
        <p style={subtitleStyle}>
          Reference loaded: <strong>{referenceFile?.name}</strong> · {referenceDuration.toFixed(2)}s
        </p>
      </header>

      <div style={gridStyle}>
        <section style={cardStyle}>
          <h2 style={cardTitleStyle}>Reference</h2>
          <canvas ref={canvasRef} width={400} height={120} style={canvasStyle} />
          <div style={fileSelectedStyle}>
            <strong>{referenceFile?.name}</strong> · {referenceDuration.toFixed(2)}s
            <button onClick={playReference} style={playBtnStyle}>Play</button>
          </div>
          <div style={featureListStyle}>
            {Object.entries(referenceFeatures).map(([key, val]) => (
              <div key={key} style={featureItemStyle}>
                <span style={featureLabelStyle}>{key}</span>
                <span style={featureValueStyle}>{val.toFixed(3)}</span>
              </div>
            ))}
          </div>
        </section>

        <section style={cardStyle}>
          <h2 style={cardTitleStyle}>Evolution</h2>
          <div style={controlsStyle}>
            <div style={controlGroupStyle}>
              <label style={controlLabelStyle}>Generations</label>
              <input
                type="range"
                min="5"
                max="100"
                step="5"
                value={config.generations}
                onChange={(e) => updateConfig('generations', Number(e.target.value))}
                style={rangeInputStyle}
              />
              <span style={controlValueStyle}>{config.generations}</span>
            </div>
            <div style={controlGroupStyle}>
              <label style={controlLabelStyle}>Population</label>
              <input
                type="range"
                min="8"
                max="60"
                step="4"
                value={config.populationSize}
                onChange={(e) => updateConfig('populationSize', Number(e.target.value))}
                style={rangeInputStyle}
              />
              <span style={controlValueStyle}>{config.populationSize}</span>
            </div>
            <div style={controlGroupStyle}>
              <label style={controlLabelStyle}>Mutation rate</label>
              <input
                type="range"
                min="0"
                max="1"
                step="0.05"
                value={config.mutationRate}
                onChange={(e) => updateConfig('mutationRate', Number(e.target.value))}
                style={rangeInputStyle}
              />
              <span style={controlValueStyle}>{config.mutationRate}</span>
            </div>
          </div>
          <div style={buttonGroupStyle}>
            {isEvolving ? (
              <>
                <button onClick={stopEvolution} style={stopBtnStyle}>Stop evolution</button>
                <div style={progressContainerStyle}>
                  <div style={progressBarStyle}>
                    <div
                      style={{
                        ...progressFillStyle,
                        width: `${(generation / config.generations) * 100}%`,
                      }}
                    />
                  </div>
                  <div style={progressTextStyle}>
                    Generation {generation} / {config.generations} · best fitness {bestFitness.toFixed(4)}
                  </div>
                </div>
              </>
            ) : (
              <button onClick={startEvolution} style={startBtnStyle}>Start evolution</button>
            )}
          </div>
          {error && <div style={errorStyle}>{error}</div>}
        </section>
      </div>

      {bestParams && (
        <section style={cardStyle}>
          <h2 style={cardTitleStyle}>Best match (genes)</h2>
          <div style={paramsGridStyle}>
            {Object.entries(bestParams).map(([key, val]) => {
              const range = PARAM_RANGES[key as keyof typeof PARAM_RANGES]
              const isNum = typeof val === 'number'
              const numVal = isNum ? val : 0
              const pct = range && isNum
                ? ((numVal - range.min) / (range.max - range.min)) * 100
                : 50
              return (
                <div key={key} style={paramItemStyle}>
                  <div style={paramLabelStyle}>{key}</div>
                  <div style={paramValueStyle}>{isNum ? numVal.toFixed(3) : val}</div>
                  <div style={paramBarContainerStyle}>
                    <div
                      style={{
                        ...paramBarFillStyle,
                        width: `${pct}%`,
                      }}
                    />
                  </div>
                </div>
              )
            })}
          </div>
          <div style={buttonGroupStyle}>
            <button onClick={playBest} disabled={isPlaying || !bestBuffer} style={playBtnStyle}>
              {isPlaying ? 'Playing…' : 'Play best match'}
            </button>
            <button onClick={stopPlayback} style={stopBtnStyle}>Stop</button>
          </div>
        </section>
      )}

      <style jsx>{`
        @keyframes pulse {
          0%, 100% { opacity: 1; }
          50% { opacity: 0.5; }
        }
      `}</style>
    </div>
  )
}

const pageStyle: React.CSSProperties = {
  maxWidth: 900,
  margin: '0 auto',
  padding: '32px 20px',
  fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
  background: '#0a0a0a',
  color: '#FFFFFF',
  minHeight: '100vh',
}

const headerStyle: React.CSSProperties = {
  marginBottom: '32px',
  borderBottom: '1px solid rgba(255,255,255,0.1)',
  paddingBottom: '20px',
}

const titleStyle: React.CSSProperties = {
  margin: '0 0 8px',
  fontSize: '32px',
  fontWeight: '600',
  letterSpacing: '-0.02em',
}

const subtitleStyle: React.CSSProperties = {
  margin: 0,
  fontSize: '15px',
  color: 'rgba(255,255,255,0.5)',
}

const uploadSectionStyle: React.CSSProperties = {
  marginBottom: '32px',
  padding: '32px',
  background: 'rgba(255,255,255,0.03)',
  border: '1px dashed rgba(255,255,255,0.15)',
  borderRadius: '16px',
  textAlign: 'center',
}

const fileInputStyle: React.CSSProperties = {
  marginBottom: '16px',
  color: 'rgba(255,255,255,0.7)',
}

const fileSelectedStyle: React.CSSProperties = {
  marginTop: '12px',
  fontSize: '14px',
  color: 'rgba(255,255,255,0.7)',
  display: 'flex',
  alignItems: 'center',
  gap: '12px',
  justifyContent: 'center',
  flexWrap: 'wrap',
}

const playBtnStyle: React.CSSProperties = {
  background: 'transparent',
  border: '1px solid rgba(97, 190, 162, 0.4)',
  color: '#61BEA2',
  padding: '6px 14px',
  borderRadius: '8px',
  fontSize: '13px',
  cursor: 'pointer',
  fontFamily: 'inherit',
}

const errorStyle: React.CSSProperties = {
  marginTop: '16px',
  padding: '12px',
  background: 'rgba(255, 60, 60, 0.1)',
  border: '1px solid rgba(255, 60, 60, 0.2)',
  color: '#FF6B6B',
  borderRadius: '8px',
  fontSize: '13px',
}

const gridStyle: React.CSSProperties = {
  display: 'grid',
  gridTemplateColumns: '1fr 1fr',
  gap: '24px',
}

const cardStyle: React.CSSProperties = {
  background: 'rgba(255,255,255,0.02)',
  border: '1px solid rgba(255,255,255,0.08)',
  borderRadius: '16px',
  padding: '24px',
}

const cardTitleStyle: React.CSSProperties = {
  margin: '0 0 16px',
  fontSize: '18px',
  fontWeight: '600',
  color: '#61BEA2',
}

const canvasStyle: React.CSSProperties = {
  width: '100%',
  height: '120px',
  background: 'rgba(0,0,0,0.3)',
  borderRadius: '8px',
  marginBottom: '12px',
  display: 'block',
}

const featureListStyle: React.CSSProperties = {
  display: 'grid',
  gridTemplateColumns: '1fr 1fr',
  gap: '8px',
  fontSize: '13px',
  marginTop: '16px',
  borderTop: '1px solid rgba(255,255,255,0.05)',
  paddingTop: '12px',
}

const featureItemStyle: React.CSSProperties = {
  display: 'flex',
  justifyContent: 'space-between',
  color: 'rgba(255,255,255,0.7)',
}

const featureLabelStyle: React.CSSProperties = {
  color: 'rgba(255,255,255,0.4)',
  fontSize: '11px',
  textTransform: 'uppercase',
}

const featureValueStyle: React.CSSProperties = {
  fontFamily: 'monospace',
  color: '#FFFFFF',
}

const controlsStyle: React.CSSProperties = {
  display: 'grid',
  gridTemplateColumns: '1fr 1fr 1fr',
  gap: '16px',
  marginBottom: '20px',
}

const controlGroupStyle: React.CSSProperties = {
  display: 'flex',
  flexDirection: 'column',
  gap: '6px',
}

const controlLabelStyle: React.CSSProperties = {
  fontSize: '12px',
  color: 'rgba(255,255,255,0.5)',
  textTransform: 'uppercase',
  letterSpacing: '0.5px',
}

const rangeInputStyle: React.CSSProperties = {
  width: '100%',
  accentColor: '#61BEA2',
}

const controlValueStyle: React.CSSProperties = {
  fontSize: '12px',
  fontFamily: 'monospace',
  color: '#FFFFFF',
}

const buttonGroupStyle: React.CSSProperties = {
  display: 'flex',
  gap: '12px',
}

const startBtnStyle: React.CSSProperties = {
  flex: 1,
  background: '#61BEA2',
  color: '#000',
  border: 'none',
  padding: '12px 20px',
  borderRadius: '10px',
  fontSize: '15px',
  fontWeight: '600',
  cursor: 'pointer',
  fontFamily: 'inherit',
}

const stopBtnStyle: React.CSSProperties = {
  flex: 1,
  background: 'transparent',
  border: '1px solid rgba(255, 60, 60, 0.4)',
  color: '#FF6B6B',
  padding: '12px 20px',
  borderRadius: '10px',
  fontSize: '15px',
  fontWeight: '600',
  cursor: 'pointer',
  fontFamily: 'inherit',
}

const progressContainerStyle: React.CSSProperties = {
  marginTop: '16px',
}

const progressBarStyle: React.CSSProperties = {
  width: '100%',
  height: '8px',
  background: 'rgba(255,255,255,0.1)',
  borderRadius: '4px',
  overflow: 'hidden',
}

const progressFillStyle: React.CSSProperties = {
  height: '100%',
  background: '#61BEA2',
  borderRadius: '4px',
  transition: 'width 0.2s ease',
}

const progressTextStyle: React.CSSProperties = {
  fontSize: '12px',
  color: 'rgba(255,255,255,0.5)',
  marginTop: '6px',
  fontFamily: 'monospace',
}

const paramsGridStyle: React.CSSProperties = {
  display: 'grid',
  gridTemplateColumns: 'repeat(auto-fill, minmax(200px, 1fr))',
  gap: '12px',
  marginBottom: '16px',
}

const paramItemStyle: React.CSSProperties = {
  background: 'rgba(255,255,255,0.03)',
  border: '1px solid rgba(255,255,255,0.05)',
  borderRadius: '10px',
  padding: '12px',
}

const paramLabelStyle: React.CSSProperties = {
  fontSize: '11px',
  color: 'rgba(255,255,255,0.4)',
  textTransform: 'uppercase',
  letterSpacing: '0.5px',
  marginBottom: '4px',
}

const paramValueStyle: React.CSSProperties = {
  fontSize: '15px',
  fontFamily: 'monospace',
  color: '#FFFFFF',
  marginBottom: '6px',
}

const paramBarContainerStyle: React.CSSProperties = {
  height: '6px',
  background: 'rgba(255,255,255,0.1)',
  borderRadius: '3px',
  overflow: 'hidden',
}

const paramBarFillStyle: React.CSSProperties = {
  height: '100%',
  background: '#61BEA2',
  borderRadius: '3px',
  transition: 'width 0.3s ease',
}
