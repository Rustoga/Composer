import type { Viewport, MindNodeData, SpatialNode } from '../types';

export function worldToScreen(worldX: number, worldY: number, viewport: Viewport, canvasWidth: number, canvasHeight: number): { x: number; y: number } {
  return {
    x: (worldX - viewport.x) * viewport.scale + canvasWidth / 2,
    y: (worldY - viewport.y) * viewport.scale + canvasHeight / 2,
  };
}

export function screenToWorld(screenX: number, screenY: number, viewport: Viewport, canvasWidth: number, canvasHeight: number): { x: number; y: number } {
  return {
    x: (screenX - canvasWidth / 2) / viewport.scale + viewport.x,
    y: (screenY - canvasHeight / 2) / viewport.scale + viewport.y,
  };
}

export function getNodeScreenBounds(node: SpatialNode, viewport: Viewport, canvasWidth: number, canvasHeight: number): { x: number; y: number; width: number; height: number } {
  const topLeft = worldToScreen(node.x - node.width / 2, node.y - node.height / 2, viewport, canvasWidth, canvasHeight);
  const bottomRight = worldToScreen(node.x + node.width / 2, node.y + node.height / 2, viewport, canvasWidth, canvasHeight);
  return {
    x: topLeft.x,
    y: topLeft.y,
    width: bottomRight.x - topLeft.x,
    height: bottomRight.y - topLeft.y,
  };
}

export function isPointInNode(screenX: number, screenY: number, node: SpatialNode, viewport: Viewport, canvasWidth: number, canvasHeight: number): boolean {
  const bounds = getNodeScreenBounds(node, viewport, canvasWidth, canvasHeight);
  return screenX >= bounds.x && screenX <= bounds.x + bounds.width && screenY >= bounds.y && screenY <= bounds.y + bounds.height;
}

export function easeInOutCubic(t: number): number {
  return t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2;
}

export function lerp(a: number, b: number, t: number): number {
  return a + (b - a) * t;
}

export function clamp(value: number, min: number, max: number): number {
  return Math.max(min, Math.min(max, value));
}

export function nodeToSpatial(node: MindNodeData): SpatialNode {
  return {
    ...node,
    minX: node.x - node.width / 2,
    minY: node.y - node.height / 2,
    maxX: node.x + node.width / 2,
    maxY: node.y + node.height / 2,
    children: [],
  };
}

export function calculateNodeBounds(text: string, fontSize: number, fontWeight: string, ctx: CanvasRenderingContext2D): { width: number; height: number } {
  const font = `${fontWeight} ${fontSize}px system-ui`;
  ctx.font = font;
  const metrics = ctx.measureText(text);
  const padding = 24;
  return {
    width: metrics.width + padding * 2,
    height: fontSize + padding,
  };
}