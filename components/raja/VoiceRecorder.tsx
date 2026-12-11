'use client';

import { useState, useRef, useCallback, useEffect } from 'react';

interface VoiceRecorderProps {
  onTranscript: (text: string) => void;
  onClose: () => void;
  isOpen: boolean;
}

export function VoiceRecorder({ onTranscript, onClose, isOpen }: VoiceRecorderProps) {
  const [isRecording, setIsRecording] = useState(false);
  const [transcript, setTranscript] = useState('');
  const [interimTranscript, setInterimTranscript] = useState('');
  const [error, setError] = useState<string | null>(null);
  const [isSupported, setIsSupported] = useState(false);
  
  const recognitionRef = useRef<SpeechRecognition | null>(null);
  const mediaRecorderRef = useRef<MediaRecorder | null>(null);
  const audioChunksRef = useRef<Blob[]>([]);
  const animationRef = useRef<number | null>(null);
  const audioContextRef = useRef<AudioContext | null>(null);
  const analyserRef = useRef<AnalyserNode | null>(null);
  const dataArrayRef = useRef<Uint8Array | null>(null);

  useEffect(() => {
    if (typeof window !== 'undefined') {
      const SpeechRecognition = (window as any).SpeechRecognition || (window as any).webkitSpeechRecognition;
      if (SpeechRecognition) {
        setIsSupported(true);
        const recognition = new SpeechRecognition();
        recognition.continuous = true;
        recognition.interimResults = true;
        recognition.lang = navigator.language || 'en-US';
        
        recognition.onresult = (event: SpeechRecognitionEvent) => {
          let finalTranscript = '';
          let interim = '';
          
          for (let i = event.resultIndex; i < event.results.length; i++) {
            const result = event.results[i];
            if (result.isFinal) {
              finalTranscript += result[0].transcript;
            } else {
              interim += result[0].transcript;
            }
          }
          
          if (finalTranscript) {
            setTranscript((prev) => prev + finalTranscript);
          }
          setInterimTranscript(interim);
        };
        
        recognition.onerror = (event: SpeechRecognitionErrorEvent) => {
          console.warn('Speech recognition error:', event.error);
          if (event.error === 'not-allowed' || event.error === 'service-not-allowed') {
            setError('Microphone permission denied. Please allow microphone access.');
          } else if (event.error === 'no-speech') {
            setError('No speech detected. Try speaking louder.');
          } else {
            setError(`Recognition error: ${event.error}`);
          }
        };
        
        recognition.onend = () => {
          if (isRecording) {
            try {
              recognition.start();
            } catch {
              setIsRecording(false);
            }
          }
        };
        
        recognitionRef.current = recognition;
      } else {
        setError('Speech recognition not supported in this browser. Try Chrome, Edge, or Safari.');
      }
    }
  }, []);

  useEffect(() => {
    if (isOpen && !isSupported) {
      setError('Speech recognition not available. Use the text input instead.');
    }
  }, [isOpen, isSupported]);

  const startRecording = useCallback(async () => {
    if (isRecording) return;
    
    setError(null);
    setTranscript('');
    setInterimTranscript('');
    
    try {
      const stream = await navigator.mediaDevices.getUserMedia({ 
        audio: {
          echoCancellation: true,
          noiseSuppression: true,
          autoGainControl: true,
        } 
      });
      
      audioContextRef.current = new AudioContext();
      analyserRef.current = audioContextRef.current.createAnalyser();
      analyserRef.current.fftSize = 256;
      const source = audioContextRef.current.createMediaStreamSource(stream);
      source.connect(analyserRef.current);
      dataArrayRef.current = new Uint8Array(analyserRef.current.frequencyBinCount);
      
      mediaRecorderRef.current = new MediaRecorder(stream, {
        mimeType: MediaRecorder.isTypeSupported('audio/webm') ? 'audio/webm' : 'audio/mp4',
      });
      
      audioChunksRef.current = [];
      mediaRecorderRef.current.ondataavailable = (e) => {
        if (e.data.size > 0) audioChunksRef.current.push(e.data);
      };
      
      mediaRecorderRef.current.start(100);
      
      if (recognitionRef.current) {
        recognitionRef.current.start();
      }
      
      setIsRecording(true);
      animateWaveform();
    } catch (err) {
      console.error('Failed to start recording:', err);
      setError('Failed to access microphone. Please check permissions.');
    }
  }, [isRecording]);

  const stopRecording = useCallback(() => {
    if (!isRecording) return;
    
    if (recognitionRef.current) {
      recognitionRef.current.stop();
    }
    
    if (mediaRecorderRef.current && mediaRecorderRef.current.state !== 'inactive') {
      mediaRecorderRef.current.stop();
    }
    
    if (audioContextRef.current) {
      audioContextRef.current.close();
    }
    
    if (animationRef.current) {
      cancelAnimationFrame(animationRef.current);
    }
    
    setIsRecording(false);
    
    if (transcript.trim() || interimTranscript.trim()) {
      const finalText = (transcript + interimTranscript).trim();
      onTranscript(finalText);
    }
    
    onClose();
  }, [isRecording, transcript, interimTranscript, onTranscript, onClose]);

  const animateWaveform = useCallback(() => {
    if (!analyserRef.current || !dataArrayRef.current || !isRecording) return;
    
    analyserRef.current.getByteFrequencyData(dataArrayRef.current);
    
    animationRef.current = requestAnimationFrame(animateWaveform);
  }, [isRecording]);

  const handleKeyDown = useCallback((e: KeyboardEvent) => {
    if (e.key === 'Escape') {
      if (isRecording) stopRecording();
      else onClose();
    } else if (e.key === ' ' && e.target === document.body) {
      e.preventDefault();
      if (isRecording) stopRecording();
      else startRecording();
    }
  }, [isRecording, startRecording, stopRecording, onClose]);

  useEffect(() => {
    if (isOpen) {
      document.addEventListener('keydown', handleKeyDown);
      if (!isRecording && isSupported) {
        startRecording();
      }
    }
    return () => {
      document.removeEventListener('keydown', handleKeyDown);
      if (isRecording) stopRecording();
    };
  }, [isOpen, isRecording, isSupported, startRecording, stopRecording, handleKeyDown]);

  if (!isOpen) return null;

  const fullTranscript = transcript + interimTranscript;

  return (
    <div
      style={{
        position: 'fixed',
        inset: 0,
        zIndex: 500,
        background: 'rgba(0, 0, 0, 0.85)',
        backdropFilter: 'blur(12px)',
        display: 'flex',
        flexDirection: 'column',
        alignItems: 'center',
        justifyContent: 'center',
        padding: '24px',
        fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
      }}
    >
      <div
        style={{
          width: '100%',
          maxWidth: '500px',
          textAlign: 'center',
          animation: 'fadeIn 0.3s ease-out',
        }}
      >
        <div style={{ marginBottom: '32px' }}>
          <div
            style={{
              width: '160px',
              height: '160px',
              margin: '0 auto 24px',
              borderRadius: '50%',
              background: `radial-gradient(circle at center, rgba(97, 190, 162, ${isRecording ? '0.3' : '0.1'}) 0%, transparent 70%)`,
              border: `3px solid ${isRecording ? '#61BEA2' : 'rgba(255,255,255,0.1)'}`,
              display: 'flex',
              alignItems: 'center',
              justifyContent: 'center',
              animation: isRecording ? 'pulse 1.5s ease-in-out infinite' : 'none',
              boxShadow: isRecording ? '0 0 60px rgba(97, 190, 162, 0.4)' : 'none',
            }}
          >
            <svg
              width={isRecording ? '64' : '72'}
              height={isRecording ? '64' : '72'}
              viewBox="0 0 24 24"
              fill={isRecording ? 'none' : 'currentColor'}
              stroke={isRecording ? 'currentColor' : 'none'}
              strokeWidth={isRecording ? '2.5' : '0'}
              style={{ color: isRecording ? '#61BEA2' : '#FFFFFF', filter: isRecording ? 'drop-shadow(0 0 8px rgba(97, 190, 162, 0.6))' : 'none' }}
            >
              {isRecording ? (
                <rect x="6" y="4" width="12" height="16" rx="2" />
              ) : (
                <>
                  <path d="M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3z" />
                  <path d="M19 10v2a7 7 0 0 1-14 0v-2" />
                  <line x1="12" y1="19" x2="12" y2="22" />
                </>
              )}
            </svg>
          </div>
          
          <h2 style={{ margin: '0 0 8px', fontSize: '24px', fontWeight: '400', color: '#FFFFFF', letterSpacing: '-0.02em' }}>
            {isRecording ? 'Listening…' : 'Tap to Speak'}
          </h2>
          <p style={{ margin: 0, fontSize: '14px', color: 'rgba(255,255,255,0.5)' }}>
            {isRecording 
              ? 'Speak naturally. Press Space or click to stop.'
              : 'Click the microphone or press Space to start recording.'}
          </p>
        </div>

        {error && (
          <div
            style={{
              marginBottom: '24px',
              padding: '16px',
              background: 'rgba(255, 60, 60, 0.15)',
              border: '1px solid rgba(255, 60, 60, 0.3)',
              borderRadius: '12px',
              color: '#FF6B6B',
              fontSize: '13px',
              textAlign: 'left',
            }}
          >
            {error}
          </div>
        )}

        {fullTranscript && (
          <div
            style={{
              marginBottom: '24px',
              padding: '20px',
              background: 'rgba(255,255,255,0.03)',
              border: '1px solid rgba(255,255,255,0.05)',
              borderRadius: '12px',
              textAlign: 'left',
              minHeight: '100px',
              maxHeight: '200px',
              overflow: 'auto',
            }}
          >
            <div style={{ fontSize: '11px', fontWeight: '600', color: 'rgba(255,255,255,0.3)', textTransform: 'uppercase', letterSpacing: '0.5px', marginBottom: '12px' }}>
              Transcript
            </div>
            <div style={{ 
              fontSize: '16px', 
              lineHeight: '1.6', 
              color: '#FFFFFF',
              whiteSpace: 'pre-wrap',
              wordBreak: 'break-word',
            }}>
              {transcript}
              {interimTranscript && (
                <span style={{ color: 'rgba(97, 190, 162, 0.8)', fontStyle: 'italic' }}>
                  {interimTranscript}
                </span>
              )}
            </div>
          </div>
        )}

        <div style={{ display: 'flex', gap: '16px', justifyContent: 'center' }}>
          <button
            onClick={onClose}
            disabled={isRecording}
            style={{
              ...buttonStyle,
              background: 'transparent',
              borderColor: 'rgba(255,255,255,0.1)',
              color: 'rgba(255,255,255,0.6)',
              opacity: isRecording ? 0.5 : 1,
            }}
          >
            {isRecording ? 'Stop First' : 'Cancel'}
          </button>
          <button
            onClick={isRecording ? stopRecording : startRecording}
            disabled={!isSupported && !isRecording}
            style={{
              ...buttonStyle,
              background: isRecording ? 'rgba(255, 60, 60, 0.2)' : 'rgba(97, 190, 162, 0.2)',
              borderColor: isRecording ? 'rgba(255, 60, 60, 0.4)' : 'rgba(97, 190, 162, 0.4)',
              color: isRecording ? '#FF6B6B' : '#61BEA2',
              padding: '14px 32px',
              fontSize: '15px',
              fontWeight: '500',
            }}
          >
            {isRecording ? 'Stop Recording' : 'Start Recording'}
          </button>
        </div>

        {!isSupported && (
          <p style={{ margin: '24px 0 0', fontSize: '12px', color: 'rgba(255,255,255,0.3)', textAlign: 'center' }}>
            Speech recognition not available. Use Safari, Chrome, or Edge for voice input.
          </p>
        )}

        <p style={{ margin: '16px 0 0', fontSize: '11px', color: 'rgba(255,255,255,0.25)' }}>
          Press <kbd style={{ ...kbdStyle }}>Space</kbd> to {isRecording ? 'stop' : 'start'} • <kbd style={{ ...kbdStyle }}>Esc</kbd> to close
        </p>
      </div>
    </div>
  );
}

const buttonStyle: React.CSSProperties = {
  padding: '12px 24px',
  borderRadius: '10px',
  border: '1px solid',
  fontSize: '14px',
  fontWeight: '500',
  fontFamily: 'inherit',
  cursor: 'pointer',
  transition: 'all 0.2s ease',
};

const kbdStyle: React.CSSProperties = {
  padding: '2px 6px',
  borderRadius: '4px',
  background: 'rgba(255,255,255,0.1)',
  border: '1px solid rgba(255,255,255,0.1)',
  fontFamily: 'monospace',
  fontSize: '10px',
};

const styleSheet = `
  @keyframes fadeIn {
    from { opacity: 0; transform: scale(0.96); }
    to { opacity: 1; transform: scale(1); }
  }
  @keyframes pulse {
    0%, 100% { transform: scale(1); opacity: 0.8; }
    50% { transform: scale(1.05); opacity: 1; }
  }
`;

if (typeof document !== 'undefined' && !document.getElementById('voice-recorder-styles')) {
  const style = document.createElement('style');
  style.id = 'voice-recorder-styles';
  style.textContent = styleSheet;
  document.head.appendChild(style);
}