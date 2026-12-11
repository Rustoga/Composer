'use client';

import { useState, useEffect, useRef, useCallback, useMemo } from 'react';
import type { MindNode, Viewport } from '@/types/raja';
import { worldToScreen, getNodeScreenBounds, isPointInNode, easeInOutCubic } from '@/utils/raja/geometry';

interface CanvasRendererProps {
  nodes: MindNode[];
  viewport: Viewport;
  selectedNodeId: string | null;
  currentNodeId: string;
  onNodeClick: (node: MindNode, event: React.MouseEvent) => void;
  onNodeDoubleClick: (node: MindNode, event: React.MouseEvent) => void;
  onCanvasDoubleClick: (worldX: number, worldY: number, event: React.MouseEvent) => void;
  onCanvasClick: (event: React.MouseEvent) => void;
  onPanStart: (event: React.MouseEvent | React.TouchEvent) => void;
  onPanMove: (event: React.MouseEvent | React.TouchEvent) => void;
  onPanEnd: () => void;
  onZoom: (delta: number, centerX: number, centerY: number) => void;
  onKeyDown: (event: React.KeyboardEvent) => void;
  reducedMotion: boolean;
  editMode: { nodeId: string | null; text: string };
  onEditSubmit: (nodeId: string, text: string) => void;
  onEditCancel: () => void;
}

export function CanvasRenderer({
  nodes,
  viewport,
  selectedNodeId,
  currentNodeId,
  onNodeClick,
  onNodeDoubleClick,
  onCanvasDoubleClick,
  onCanvasClick,
  onPanStart,
  onPanMove,
  onPanEnd,
  onZoom,
  onKeyDown,
  reducedMotion,
  editMode,
  onEditSubmit,
  onEditCancel,
}: CanvasRendererProps) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const ctxRef = useRef<CanvasRenderingContext2D | null>(null);
  const animationRef = useRef<number | null>(null);
  const lastRenderTimeRef = useRef(0);
  const panStartRef = useRef<{ x: number; y: number; viewportX: number; viewportY: number } | null>(null);
  const isPanningRef = useRef(false);
  const hoveredNodeRef = useRef<string | null>(null);
  const editInputRef = useRef<HTMLInputElement | null>(null);
  const [canvasSize, setCanvasSize] = useState({ width: 1920, height: 1080 });

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    ctxRef.current = ctx;

    const resize = () => {
      const dpr = window.devicePixelRatio || 1;
      canvas.width = window.innerWidth * dpr;
      canvas.height = window.innerHeight * dpr;
      canvas.style.width = `${window.innerWidth}px`;
      canvas.style.height = `${window.innerHeight}px`;
      ctx.scale(dpr, dpr);
      setCanvasSize({ width: window.innerWidth, height: window.innerHeight });
    };

    resize();
    window.addEventListener('resize', resize);
    return () => window.removeEventListener('resize', resize);
  }, []);

  const render = useCallback(() => {
    const canvas = canvasRef.current;
    const ctx = ctxRef.current;
    if (!canvas || !ctx) return;

    const width = canvasSize.width;
    const height = canvasSize.height;

    ctx.clearRect(0, 0, width, height);

    ctx.save();
    ctx.translate(width / 2, height / 2);
    ctx.scale(viewport.scale, viewport.scale);
    ctx.translate(-viewport.x, -viewport.y);

    const allNodes = nodes.flatMap((node) => getAllNodesRecursive(node));
    const visibleNodes = allNodes.filter((node) => {
      const bounds = getNodeScreenBounds(node, viewport, width, height);
      return bounds.x < width / viewport.scale && bounds.y < height / viewport.scale && 
             bounds.x + bounds.width > 0 && bounds.y + bounds.height > 0;
    });

    renderConnections(ctx, visibleNodes, viewport, width, height);
    renderNodes(ctx, visibleNodes, viewport, width, height, selectedNodeId, currentNodeId, editMode);

    ctx.restore();

    lastRenderTimeRef.current = performance.now();
    animationRef.current = requestAnimationFrame(render);
  }, [nodes, viewport, selectedNodeId, currentNodeId, editMode]);

  useEffect(() => {
    animationRef.current = requestAnimationFrame(render);
    return () => {
      if (animationRef.current) cancelAnimationFrame(animationRef.current);
    };
  }, [render]);

  function getAllNodesRecursive(node: MindNode): MindNode[] {
    const result: MindNode[] = [node];
    for (const child of node.children) {
      result.push(...getAllNodesRecursive(child));
    }
    return result;
  }

  function renderConnections(
    ctx: CanvasRenderingContext2D,
    nodes: MindNode[],
    viewport: Viewport,
    width: number,
    height: number
  ) {
    const nodeMap = new Map(nodes.map((n) => [n.id, n]));
    
    for (const node of nodes) {
      if (!node.parentId) continue;
      const parent = nodeMap.get(node.parentId);
      if (!parent) continue;

      const parentScreen = worldToScreen(parent.x, parent.y, viewport, width, height);
      const childScreen = worldToScreen(node.x, node.y, viewport, width, height);

      ctx.beginPath();
      ctx.moveTo(parentScreen.x, parentScreen.y);
      
      const cpX = (parentScreen.x + childScreen.x) / 2;
      const cpY = parentScreen.y;
      ctx.bezierCurveTo(cpX, cpY, cpX, cpY, childScreen.x, childScreen.y);

      const gradient = ctx.createLinearGradient(parentScreen.x, parentScreen.y, childScreen.x, childScreen.y);
      gradient.addColorStop(0, 'rgba(97, 190, 162, 0.4)');
      gradient.addColorStop(0.5, 'rgba(82, 156, 160, 0.3)');
      gradient.addColorStop(1, 'rgba(97, 190, 162, 0.4)');

      ctx.strokeStyle = gradient;
      ctx.lineWidth = 1.5 / viewport.scale;
      ctx.shadowColor = '#61BEA2';
      ctx.shadowBlur = 8 / viewport.scale;
      ctx.stroke();
      ctx.shadowBlur = 0;
    }
  }

  function renderNodes(
    ctx: CanvasRenderingContext2D,
    nodes: MindNode[],
    viewport: Viewport,
    width: number,
    height: number,
    selectedNodeId: string | null,
    currentNodeId: string,
    editMode: { nodeId: string | null; text: string }
  ) {
    const time = performance.now() / 1000;

    for (const node of nodes) {
      const screenPos = worldToScreen(node.x, node.y, viewport, width, height);
      const bounds = getNodeScreenBounds(node, viewport, width, height);
      
      const isSelected = node.id === selectedNodeId;
      const isCurrent = node.id === currentNodeId;
      const isEditing = editMode.nodeId === node.id;
      const isHovered = hoveredNodeRef.current === node.id;
      const depthFactor = 1 - Math.min(node.depth * 0.08, 0.4);
      const baseOpacity = (node.style?.opacity ?? 1) * depthFactor;
      
      const breatheIntensity = reducedMotion ? 0 : Math.sin(time * 1.5 + node.id.charCodeAt(0) * 0.1) * 0.15 + 0.85;
      const glowIntensity = isSelected || isCurrent ? 1 : (isHovered ? 0.7 : 0.4);
      const pulseScale = isCurrent ? 1 + Math.sin(time * 2) * 0.02 : 1;

      const nodeWidth = bounds.width * pulseScale;
      const nodeHeight = bounds.height * pulseScale;
      const nodeX = screenPos.x - nodeWidth / 2;
      const nodeY = screenPos.y - nodeHeight / 2;

      const glowColor = node.style?.glowColor || (node.depth % 2 === 0 ? '#61BEA2' : '#529CA0');
      const textColor = node.style?.color || (isCurrent ? '#FFFFFF' : '#CCCCCC');

      if (isSelected || isCurrent || isHovered) {
        ctx.save();
        ctx.shadowColor = glowColor;
        ctx.shadowBlur = (20 + (isCurrent ? 15 : 0)) / viewport.scale * glowIntensity * breatheIntensity;
        ctx.globalAlpha = baseOpacity * glowIntensity * breatheIntensity;
        
        ctx.beginPath();
        const radius = 12 / viewport.scale;
        ctx.roundRect(nodeX, nodeY, nodeWidth, nodeHeight, radius);
        ctx.fillStyle = 'rgba(255, 255, 255, 0.05)';
        ctx.fill();
        
        ctx.strokeStyle = glowColor;
        ctx.lineWidth = (2 + (isCurrent ? 1 : 0)) / viewport.scale;
        ctx.stroke();
        ctx.restore();
      }

      if (!isEditing) {
        ctx.font = `${node.style?.fontWeight || '300'} ${(node.style?.fontSize || 16) * pulseScale}px -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif`;
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillStyle = textColor;
        ctx.globalAlpha = baseOpacity * breatheIntensity;
        
        if (isSelected || isCurrent) {
          ctx.shadowColor = glowColor;
          ctx.shadowBlur = 10 / viewport.scale;
        }
        
        ctx.fillText(node.text, screenPos.x, screenPos.y);
        ctx.shadowBlur = 0;
      }

      if (node.children.length > 0 && !isCurrent && viewport.scale > 0.5) {
        const childCount = node.children.length;
        ctx.font = `10px -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif`;
        ctx.fillStyle = 'rgba(255, 255, 255, 0.4)';
        ctx.globalAlpha = baseOpacity * 0.6;
        ctx.fillText(`+${childCount}`, screenPos.x + nodeWidth / 2 - 8, screenPos.y - nodeHeight / 2 + 12);
      }
    }
  }

  const handleMouseDown = useCallback((e: React.MouseEvent<HTMLCanvasElement>) => {
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;

    if (e.button === 1 || (e.button === 0 && e.altKey)) {
      onPanStart(e);
      panStartRef.current = { x: screenX, y: screenY, viewportX: viewport.x, viewportY: viewport.y };
      isPanningRef.current = true;
      return;
    }

    const worldPos = screenToWorld(screenX, screenY, viewport, rect.width, rect.height);
    let clickedNode: MindNode | null = null;

    for (const node of nodes) {
      const allNodes = getAllNodesRecursive(node);
      for (const n of allNodes) {
        if (isPointInNode(screenX, screenY, n, viewport, rect.width, rect.height)) {
          clickedNode = n;
          break;
        }
      }
      if (clickedNode) break;
    }

    if (clickedNode) {
      if (e.detail === 2) {
        onNodeDoubleClick(clickedNode, e);
      } else {
        onNodeClick(clickedNode, e);
      }
    } else {
      if (e.detail === 2) {
        onCanvasDoubleClick(worldPos.x, worldPos.y, e);
      } else {
        onCanvasClick(e);
      }
    }
  }, [nodes, viewport, onNodeClick, onNodeDoubleClick, onCanvasDoubleClick, onCanvasClick, onPanStart]);

  const handleMouseMove = useCallback((e: React.MouseEvent<HTMLCanvasElement>) => {
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;

    if (isPanningRef.current && panStartRef.current) {
      const dx = (screenX - panStartRef.current.x) / viewport.scale;
      const dy = (screenY - panStartRef.current.y) / viewport.scale;
      onPanMove(e);
      return;
    }

    let hovered: string | null = null;
    for (const node of nodes) {
      const allNodes = getAllNodesRecursive(node);
      for (const n of allNodes) {
        if (isPointInNode(screenX, screenY, n, viewport, rect.width, rect.height)) {
          hovered = n.id;
          break;
        }
      }
      if (hovered) break;
    }
    hoveredNodeRef.current = hovered;
  }, [nodes, viewport, onPanMove]);

  const handleMouseUp = useCallback(() => {
    if (isPanningRef.current) {
      isPanningRef.current = false;
      panStartRef.current = null;
      onPanEnd();
    }
  }, [onPanEnd]);

  const handleWheel = useCallback((e: React.WheelEvent<HTMLCanvasElement>) => {
    e.preventDefault();
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;
    const delta = e.deltaY > 0 ? -0.1 : 0.1;
    onZoom(delta, screenX, screenY);
  }, [onZoom]);

  const handleKeyDown = useCallback((e: React.KeyboardEvent<HTMLCanvasElement>) => {
    if (editMode.nodeId) {
      if (e.key === 'Enter') {
        onEditSubmit(editMode.nodeId, editMode.text);
      } else if (e.key === 'Escape') {
        onEditCancel();
      }
      return;
    }
    onKeyDown(e);
  }, [editMode, onEditSubmit, onEditCancel, onKeyDown]);

  const handleTouchStart = useCallback((e: React.TouchEvent<HTMLCanvasElement>) => {
    if (e.touches.length === 2) {
      onPanStart(e);
      const touch1 = e.touches[0];
      const touch2 = e.touches[1];
      const centerX = (touch1.clientX + touch2.clientX) / 2;
      const centerY = (touch1.clientY + touch2.clientY) / 2;
      const rect = canvasRef.current?.getBoundingClientRect();
      if (rect) {
        panStartRef.current = { 
          x: centerX - rect.left, 
          y: centerY - rect.top, 
          viewportX: viewport.x, 
          viewportY: viewport.y 
        };
        isPanningRef.current = true;
      }
    } else if (e.touches.length === 1) {
      const touch = e.touches[0];
      const rect = canvasRef.current?.getBoundingClientRect();
      if (!rect) return;
      const screenX = touch.clientX - rect.left;
      const screenY = touch.clientY - rect.top;
      
      let clickedNode: MindNode | null = null;
      for (const node of nodes) {
        const allNodes = getAllNodesRecursive(node);
        for (const n of allNodes) {
          if (isPointInNode(screenX, screenY, n, viewport, rect.width, rect.height)) {
            clickedNode = n;
            break;
          }
        }
        if (clickedNode) break;
      }
      
      if (clickedNode) {
        onNodeClick(clickedNode, e as any);
      }
    }
  }, [nodes, viewport, onNodeClick, onPanStart]);

  const handleTouchMove = useCallback((e: React.TouchEvent<HTMLCanvasElement>) => {
    if (e.touches.length === 2 && isPanningRef.current && panStartRef.current) {
      e.preventDefault();
      const touch1 = e.touches[0];
      const touch2 = e.touches[1];
      const centerX = (touch1.clientX + touch2.clientX) / 2;
      const centerY = (touch1.clientY + touch2.clientY) / 2;
      const rect = canvasRef.current?.getBoundingClientRect();
      if (rect) {
        const dx = (centerX - rect.left - panStartRef.current.x) / viewport.scale;
        const dy = (centerY - rect.top - panStartRef.current.y) / viewport.scale;
        onPanMove(e);
      }
    }
  }, [viewport, onPanMove]);

  const handleTouchEnd = useCallback(() => {
    if (isPanningRef.current) {
      isPanningRef.current = false;
      panStartRef.current = null;
      onPanEnd();
    }
  }, [onPanEnd]);

  function screenToWorld(screenX: number, screenY: number, viewport: Viewport, canvasWidth: number, canvasHeight: number) {
    return {
      x: (screenX - canvasWidth / 2) / viewport.scale + viewport.x,
      y: (screenY - canvasHeight / 2) / viewport.scale + viewport.y,
    };
  }

  return (
    <canvas
      ref={canvasRef}
      tabIndex={0}
      onMouseDown={handleMouseDown}
      onMouseMove={handleMouseMove}
      onMouseUp={handleMouseUp}
      onMouseLeave={handleMouseUp}
      onWheel={handleWheel}
      onKeyDown={handleKeyDown}
      onTouchStart={handleTouchStart}
      onTouchMove={handleTouchMove}
      onTouchEnd={handleTouchEnd}
      onTouchCancel={handleTouchEnd}
      style={{
        width: '100%',
        height: '100%',
        cursor: isPanningRef.current ? 'grabbing' : 'grab',
        background: '#000',
      }}
    />
  );
}