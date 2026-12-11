'use client';

import { useRef, useEffect, useCallback } from 'react';
import type { MindNode, Viewport } from '@/types/raja';
import { worldToScreen, getAllNodesRecursive } from '@/utils/raja/geometry';

interface NavigatorProps {
  nodes: MindNode[];
  viewport: Viewport;
  visible: boolean;
  onNavigate: (worldX: number, worldY: number) => void;
  canvasWidth: number;
  canvasHeight: number;
}

export function Navigator({ nodes, viewport, visible, onNavigate, canvasWidth, canvasHeight }: NavigatorProps) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const ctxRef = useRef<CanvasRenderingContext2D | null>(null);
  const isDraggingRef = useRef(false);
  const animationRef = useRef<number | null>(null);

  const NAV_WIDTH = 240;
  const NAV_HEIGHT = 240;

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    ctxRef.current = ctx;

    const dpr = window.devicePixelRatio || 1;
    canvas.width = NAV_WIDTH * dpr;
    canvas.height = NAV_HEIGHT * dpr;
    canvas.style.width = `${NAV_WIDTH}px`;
    canvas.style.height = `${NAV_HEIGHT}px`;
    ctx.scale(dpr, dpr);
  }, []);

  const render = useCallback(() => {
    const canvas = canvasRef.current;
    const ctx = ctxRef.current;
    if (!canvas || !ctx || !visible) return;

    ctx.clearRect(0, 0, NAV_WIDTH, NAV_HEIGHT);

    ctx.fillStyle = 'rgba(0, 0, 0, 0.8)';
    ctx.fillRect(0, 0, NAV_WIDTH, NAV_HEIGHT);

    ctx.strokeStyle = 'rgba(255, 255, 255, 0.1)';
    ctx.lineWidth = 1;
    ctx.strokeRect(0, 0, NAV_WIDTH, NAV_HEIGHT);

    const allNodes = nodes.flatMap((node) => getAllNodesRecursive(node));
    if (allNodes.length === 0) return;

    let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
    for (const node of allNodes) {
      minX = Math.min(minX, node.x - node.width / 2);
      minY = Math.min(minY, node.y - node.height / 2);
      maxX = Math.max(maxX, node.x + node.width / 2);
      maxY = Math.max(maxY, node.y + node.height / 2);
    }

    const padding = 100;
    const worldWidth = maxX - minX + padding * 2;
    const worldHeight = maxY - minY + padding * 2;
    const scale = Math.min(NAV_WIDTH / worldWidth, NAV_HEIGHT / worldHeight) * 0.9;

    const offsetX = NAV_WIDTH / 2 - (minX + maxX) / 2 * scale;
    const offsetY = NAV_HEIGHT / 2 - (minY + maxY) / 2 * scale;

    ctx.save();
    ctx.translate(offsetX, offsetY);
    ctx.scale(scale, scale);

    for (const node of allNodes) {
      const parent = allNodes.find((n) => n.id === node.parentId);
      if (parent) {
        ctx.beginPath();
        ctx.moveTo(parent.x, parent.y);
        const cpX = (parent.x + node.x) / 2;
        ctx.bezierCurveTo(cpX, parent.y, cpX, node.y, node.x, node.y);
        ctx.strokeStyle = 'rgba(97, 190, 162, 0.3)';
        ctx.lineWidth = 1 / scale;
        ctx.stroke();
      }
    }

    for (const node of allNodes) {
      const depthFactor = 1 - Math.min(node.depth * 0.1, 0.5);
      const radius = Math.max(3, Math.min(node.width, node.height) / 4) * scale * depthFactor;
      
      ctx.beginPath();
      ctx.arc(node.x, node.y, radius, 0, Math.PI * 2);
      
      const isCurrent = node.id === viewport.targetNodeId;
      const glowColor = node.style?.glowColor || (node.depth % 2 === 0 ? '#61BEA2' : '#529CA0');
      
      if (isCurrent) {
        ctx.shadowColor = glowColor;
        ctx.shadowBlur = 8;
        ctx.fillStyle = glowColor;
      } else {
        ctx.fillStyle = `rgba(255, 255, 255, ${0.3 * depthFactor})`;
      }
      ctx.fill();
      ctx.shadowBlur = 0;
    }

    ctx.restore();

    const viewLeft = (viewport.x - canvasWidth / 2 / viewport.scale) * scale + offsetX;
    const viewTop = (viewport.y - canvasHeight / 2 / viewport.scale) * scale + offsetY;
    const viewWidth = (canvasWidth / viewport.scale) * scale;
    const viewHeight = (canvasHeight / viewport.scale) * scale;

    ctx.strokeStyle = '#FFFFFF';
    ctx.lineWidth = 2;
    ctx.setLineDash([4, 4]);
    ctx.strokeRect(viewLeft, viewTop, viewWidth, viewHeight);
    ctx.setLineDash([]);

    const time = performance.now() / 1000;
    const pulse = Math.sin(time * 3) * 0.3 + 0.7;
    ctx.strokeStyle = `rgba(255, 255, 255, ${pulse})`;
    ctx.lineWidth = 2;
    ctx.strokeRect(viewLeft, viewTop, viewWidth, viewHeight);

    animationRef.current = requestAnimationFrame(render);
  }, [nodes, viewport, visible, canvasWidth, canvasHeight]);

  useEffect(() => {
    if (visible) {
      animationRef.current = requestAnimationFrame(render);
    }
    return () => {
      if (animationRef.current) cancelAnimationFrame(animationRef.current);
    };
  }, [render, visible]);

  const handleMouseDown = useCallback((e: React.MouseEvent<HTMLCanvasElement>) => {
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;

    const allNodes = nodes.flatMap((node) => getAllNodesRecursive(node));
    if (allNodes.length === 0) return;

    let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
    for (const node of allNodes) {
      minX = Math.min(minX, node.x - node.width / 2);
      minY = Math.min(minY, node.y - node.height / 2);
      maxX = Math.max(maxX, node.x + node.width / 2);
      maxY = Math.max(maxY, node.y + node.height / 2);
    }

    const padding = 100;
    const worldWidth = maxX - minX + padding * 2;
    const worldHeight = maxY - minY + padding * 2;
    const scale = Math.min(NAV_WIDTH / worldWidth, NAV_HEIGHT / worldHeight) * 0.9;
    const offsetX = NAV_WIDTH / 2 - (minX + maxX) / 2 * scale;
    const offsetY = NAV_HEIGHT / 2 - (minY + maxY) / 2 * scale;

    const worldX = (screenX - offsetX) / scale;
    const worldY = (screenY - offsetY) / scale;

    isDraggingRef.current = true;
    onNavigate(worldX, worldY);
  }, [nodes, onNavigate]);

  const handleMouseMove = useCallback((e: React.MouseEvent<HTMLCanvasElement>) => {
    if (!isDraggingRef.current) return;
    
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;

    const allNodes = nodes.flatMap((node) => getAllNodesRecursive(node));
    if (allNodes.length === 0) return;

    let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
    for (const node of allNodes) {
      minX = Math.min(minX, node.x - node.width / 2);
      minY = Math.min(minY, node.y - node.height / 2);
      maxX = Math.max(maxX, node.x + node.width / 2);
      maxY = Math.max(maxY, node.y + node.height / 2);
    }

    const padding = 100;
    const worldWidth = maxX - minX + padding * 2;
    const worldHeight = maxY - minY + padding * 2;
    const scale = Math.min(NAV_WIDTH / worldWidth, NAV_HEIGHT / worldHeight) * 0.9;
    const offsetX = NAV_WIDTH / 2 - (minX + maxX) / 2 * scale;
    const offsetY = NAV_HEIGHT / 2 - (minY + maxY) / 2 * scale;

    const worldX = (screenX - offsetX) / scale;
    const worldY = (screenY - offsetY) / scale;

    onNavigate(worldX, worldY);
  }, [nodes, onNavigate]);

  const handleMouseUp = useCallback(() => {
    isDraggingRef.current = false;
  }, []);

  if (!visible) return null;

  return (
    <div
      style={{
        position: 'fixed',
        top: '20px',
        right: '20px',
        width: NAV_WIDTH,
        height: NAV_HEIGHT,
        zIndex: 100,
        borderRadius: '12px',
        overflow: 'hidden',
        boxShadow: '0 8px 32px rgba(0, 0, 0, 0.5), 0 0 0 1px rgba(255, 255, 255, 0.1)',
        background: 'rgba(0, 0, 0, 0.9)',
        backdropFilter: 'blur(10px)',
        cursor: 'crosshair',
      }}
    >
      <canvas
        ref={canvasRef}
        onMouseDown={handleMouseDown}
        onMouseMove={handleMouseMove}
        onMouseUp={handleMouseUp}
        onMouseLeave={handleMouseUp}
        style={{ display: 'block' }}
      />
      <div
        style={{
          position: 'absolute',
          bottom: 8,
          left: 8,
          right: 8,
          fontSize: '11px',
          color: 'rgba(255, 255, 255, 0.5)',
          textAlign: 'center',
          fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
          pointerEvents: 'none',
        }}
      >
        NAVIGATOR
      </div>
    </div>
  );
}