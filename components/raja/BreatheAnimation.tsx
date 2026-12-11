'use client';

import { useEffect, useRef } from 'react';

interface BreatheAnimationProps {
  isActive?: boolean;
  color?: string;
  size?: number;
  particleCount?: number;
}

export function BreatheAnimation({ 
  isActive = true, 
  color = '#61BEA2', 
  size = 120,
  particleCount = 6 
}: BreatheAnimationProps) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const animationRef = useRef<number | null>(null);
  const timeRef = useRef(0);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || !isActive) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    const dpr = window.devicePixelRatio || 1;
    const containerSize = size * 2;
    
    canvas.width = containerSize * dpr;
    canvas.height = containerSize * dpr;
    canvas.style.width = `${containerSize}px`;
    canvas.style.height = `${containerSize}px`;
    ctx.scale(dpr, dpr);
    ctx.translate(containerSize / 2, containerSize / 2);

    const particles: Particle[] = [];
    const baseRadius = size * 0.4;
    const maxRadius = size * 0.85;

    for (let i = 0; i < particleCount; i++) {
      const angle = (i / particleCount) * Math.PI * 2 - Math.PI / 2;
      particles.push({
        angle,
        baseAngle: angle,
        radius: 0,
        targetRadius: baseRadius,
        hue: i % 2 === 0 ? 160 : 190,
        opacity: 0,
      });
    }

    function animate() {
      timeRef.current += 1 / 60;
      const t = timeRef.current;

      ctx.clearRect(-containerSize / 2, -containerSize / 2, containerSize, containerSize);

      const breatheCycle = Math.sin(t * 0.5) * 0.5 + 0.5;
      const globalScale = 0.15 + breatheCycle * 0.85;
      const globalRotation = breatheCycle * Math.PI;

      ctx.save();
      ctx.rotate(globalRotation);
      ctx.scale(globalScale, globalScale);

      for (let i = 0; i < particles.length; i++) {
        const p = particles[i];
        
        const particlePhase = (i / particleCount) * Math.PI * 2;
        const particleBreathe = Math.sin(t * 0.5 + particlePhase) * 0.5 + 0.5;
        p.radius = baseRadius * (0.3 + particleBreathe * 0.7);
        p.opacity = 0.3 + particleBreathe * 0.5;

        const x = Math.cos(p.baseAngle) * p.radius;
        const y = Math.sin(p.baseAngle) * p.radius;

        const gradient = ctx.createRadialGradient(x, y, 0, x, y, p.radius);
        const baseHue = p.hue;
        gradient.addColorStop(0, `hsla(${baseHue}, 70%, 60%, ${p.opacity})`);
        gradient.addColorStop(1, `hsla(${baseHue}, 50%, 40%, 0)`);

        ctx.beginPath();
        ctx.arc(x, y, p.radius, 0, Math.PI * 2);
        ctx.fillStyle = gradient;
        ctx.filter = `blur(${p.radius * 0.15}px)`;
        ctx.fill();
        ctx.filter = 'none';

        if (p.opacity > 0.5) {
          ctx.beginPath();
          ctx.arc(x, y, p.radius * 0.3, 0, Math.PI * 2);
          ctx.fillStyle = `hsla(${baseHue}, 80%, 70%, ${p.opacity * 0.5})`;
          ctx.fill();
        }
      }

      ctx.restore();
      animationRef.current = requestAnimationFrame(animate);
    }

    animationRef.current = requestAnimationFrame(animate);

    return () => {
      if (animationRef.current) cancelAnimationFrame(animationRef.current);
    };
  }, [isActive, color, size, particleCount]);

  if (!isActive) return null;

  return (
    <canvas
      ref={canvasRef}
      style={{
        position: 'absolute',
        pointerEvents: 'none',
        zIndex: 0,
      }}
    />
  );
}

interface Particle {
  angle: number;
  baseAngle: number;
  radius: number;
  targetRadius: number;
  hue: number;
  opacity: number;
}

export function NodeBreatheGlow({ 
  isActive = true, 
  color = '#61BEA2', 
  intensity = 1,
  size = 60 
}: { 
  isActive?: boolean; 
  color?: string; 
  intensity?: number;
  size?: number;
}) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const animationRef = useRef<number | null>(null);
  const timeRef = useRef(0);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || !isActive) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    const dpr = window.devicePixelRatio || 1;
    canvas.width = size * dpr;
    canvas.height = size * dpr;
    canvas.style.width = `${size}px`;
    canvas.style.height = `${size}px`;
    ctx.scale(dpr, dpr);

    function animate() {
      timeRef.current += 1 / 60;
      const t = timeRef.current;

      ctx.clearRect(0, 0, size, size);

      const breathe = Math.sin(t * 1.2) * 0.5 + 0.5;
      const radius = (size / 2) * (0.7 + breathe * 0.3) * intensity;
      const opacity = (0.15 + breathe * 0.15) * intensity;

      const gradient = ctx.createRadialGradient(size / 2, size / 2, 0, size / 2, size / 2, radius);
      
      const hexToRgb = (hex: string) => {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        return { r, g, b };
      };
      
      const { r, g, b } = hexToRgb(color);
      
      gradient.addColorStop(0, `rgba(${r}, ${g}, ${b}, ${opacity * 0.5})`);
      gradient.addColorStop(0.5, `rgba(${r}, ${g}, ${b}, ${opacity * 0.2})`);
      gradient.addColorStop(1, `rgba(${r}, ${g}, ${b}, 0)`);

      ctx.beginPath();
      ctx.arc(size / 2, size / 2, radius, 0, Math.PI * 2);
      ctx.fillStyle = gradient;
      ctx.filter = `blur(${radius * 0.3}px)`;
      ctx.fill();
      ctx.filter = 'none';

      animationRef.current = requestAnimationFrame(animate);
    }

    animationRef.current = requestAnimationFrame(animate);

    return () => {
      if (animationRef.current) cancelAnimationFrame(animationRef.current);
    };
  }, [isActive, color, intensity, size]);

  if (!isActive) return null;

  return (
    <canvas
      ref={canvasRef}
      style={{
        position: 'absolute',
        inset: -size / 2,
        pointerEvents: 'none',
        zIndex: -1,
      }}
    />
  );
}

export function ConnectionFlow({ 
  isActive = true, 
  color = '#61BEA2',
  fromX = 0,
  fromY = 0,
  toX = 100,
  toY = 100,
  thickness = 2
}: {
  isActive?: boolean;
  color?: string;
  fromX: number;
  fromY: number;
  toX: number;
  toY: number;
  thickness?: number;
}) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const animationRef = useRef<number | null>(null);
  const timeRef = useRef(0);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas || !isActive) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    const dpr = window.devicePixelRatio || 1;
    const padding = 20;
    const minX = Math.min(fromX, toX) - padding;
    const maxX = Math.max(fromX, toX) + padding;
    const minY = Math.min(fromY, toY) - padding;
    const maxY = Math.max(fromY, toY) + padding;

    canvas.width = (maxX - minX) * dpr;
    canvas.height = (maxY - minY) * dpr;
    canvas.style.width = `${maxX - minX}px`;
    canvas.style.height = `${maxY - minY}px`;
    ctx.scale(dpr, dpr);
    ctx.translate(-minX, -minY);

    function animate() {
      timeRef.current += 1 / 60;
      const t = timeRef.current;

      ctx.clearRect(minX, minY, maxX - minX, maxY - minY);

      const cpX = (fromX + toX) / 2;
      const cpY = fromY;

      for (let i = 0; i < 3; i++) {
        const progress = (t * 0.3 + i * 0.33) % 1;
        
        const x = bezierPoint(fromX, cpX, cpX, toX, progress);
        const y = bezierPoint(fromY, cpY, cpY, toY, progress);
        
        const pulseOpacity = Math.sin(progress * Math.PI) * 0.5 + 0.3;
        const radius = thickness * (1 + Math.sin(progress * Math.PI * 2) * 0.3);

        const gradient = ctx.createRadialGradient(x, y, 0, x, y, radius * 3);
        gradient.addColorStop(0, `${color}${Math.round(pulseOpacity * 255).toString(16).padStart(2, '0')}`);
        gradient.addColorStop(1, `${color}00`);

        ctx.beginPath();
        ctx.arc(x, y, radius * 3, 0, Math.PI * 2);
        ctx.fillStyle = gradient;
        ctx.fill();
      }

      animationRef.current = requestAnimationFrame(animate);
    }

    animationRef.current = requestAnimationFrame(animate);

    return () => {
      if (animationRef.current) cancelAnimationFrame(animationRef.current);
    };
  }, [isActive, color, fromX, fromY, toX, toY, thickness]);

  if (!isActive) return null;

  return (
    <canvas
      ref={canvasRef}
      style={{
        position: 'absolute',
        pointerEvents: 'none',
        zIndex: 0,
      }}
    />
  );
}

function bezierPoint(p0: number, p1: number, p2: number, p3: number, t: number): number {
  const u = 1 - t;
  return u * u * u * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t * p3;
}