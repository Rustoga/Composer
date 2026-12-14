import type { Viewport, SpatialNode } from '../types';
import { SpatialIndex } from './SpatialIndex';

export class CanvasRenderer {
  private canvas: HTMLCanvasElement;
  private ctx: CanvasRenderingContext2D;
  private spatialIndex: SpatialIndex;
  private viewport: Viewport;
  private animationId: number | null = null;
  private dpr: number;
  
  private showTextThreshold = 0.35;
  private showDetailThreshold = 0.2;
  
  constructor(canvas: HTMLCanvasElement, spatialIndex: SpatialIndex) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d')!;
    this.spatialIndex = spatialIndex;
    this.viewport = { x: 0, y: 0, scale: 1, selectedId: null, currentId: 'root' };
    this.dpr = window.devicePixelRatio || 1;
    
    this.setupCanvas();
    this.startRenderLoop();
  }
  
  private setupCanvas(): void {
    this.resize();
    window.addEventListener('resize', this.resize.bind(this));
  }
  
  private resize(): void {
    this.dpr = window.devicePixelRatio || 1;
    this.canvas.width = window.innerWidth * this.dpr;
    this.canvas.height = window.innerHeight * this.dpr;
    this.canvas.style.width = `${window.innerWidth}px`;
    this.canvas.style.height = `${window.innerHeight}px`;
    this.ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
  }
  
  private startRenderLoop(): void {
    const render = (): void => {
      this.renderFrame();
      this.animationId = requestAnimationFrame(render);
    };
    render();
  }
  
  private renderFrame(): void {
    const w = this.canvas.width / this.dpr;
    const h = this.canvas.height / this.dpr;
    
    this.ctx.clearRect(0, 0, w, h);
    
    this.ctx.save();
    this.ctx.translate(w / 2, h / 2);
    this.ctx.scale(this.viewport.scale, this.viewport.scale);
    this.ctx.translate(-this.viewport.x, -this.viewport.y);
    
    const visible = this.spatialIndex.queryViewport(this.viewport, w, h);
    
    this.drawConnections(visible);
    this.drawNodes(visible);
    
    this.ctx.restore();
  }
  
  private drawNodes(nodes: SpatialNode[]): void {
    const scale = this.viewport.scale;
    const showText = scale >= this.showTextThreshold;
    const showDetail = scale >= this.showDetailThreshold;
    
    for (const node of nodes) {
      const style = node.style;
      const glow = style.glowColor;
      const isSelected = node.id === this.viewport.selectedId;
      const isCurrent = node.id === this.viewport.currentId;
      
      const radius = showDetail ? 12 : 6;
      const textSize = style.fontSize * Math.max(0.5, Math.min(1.5, 1 / scale));
      
      if (isSelected || isCurrent) {
        this.ctx.shadowColor = glow;
        this.ctx.shadowBlur = isCurrent ? 20 / scale : 12 / scale;
      }
      
      const x = node.x - node.width / 2;
      const y = node.y - node.height / 2;
      
      this.ctx.fillStyle = 'rgba(255,255,255,0.03)';
      this.roundRect(x, y, node.width, node.height, radius);
      this.ctx.fill();
      
      this.ctx.strokeStyle = glow;
      this.ctx.lineWidth = (isCurrent ? 2 : 1) / scale;
      this.ctx.stroke();
      
      this.ctx.shadowBlur = 0;
      
      if (showText) {
        this.ctx.font = `${style.fontWeight} ${textSize}px system-ui`;
        this.ctx.textAlign = 'center';
        this.ctx.textBaseline = 'middle';
        this.ctx.fillStyle = style.color;
        this.ctx.fillText(node.text, node.x, node.y);
      }
      
      if (node.children && node.children.length > 0 && scale > 0.5) {
        this.ctx.font = '10px system-ui';
        this.ctx.fillStyle = 'rgba(255,255,255,0.4)';
        this.ctx.fillText(`+${node.children.length}`, node.x + node.width / 2 - 8, node.y - node.height / 2 + 12);
      }
    }
  }
  
  private drawConnections(nodes: SpatialNode[]): void {
    const nodeMap = new Map(nodes.map(n => [n.id, n]));
    this.ctx.lineWidth = 1.5 / this.viewport.scale;
    
    for (const node of nodes) {
      if (!node.parentId) continue;
      const parent = nodeMap.get(node.parentId);
      if (!parent) continue;
      
      this.ctx.beginPath();
      this.ctx.moveTo(parent.x, parent.y);
      const cpX = (parent.x + node.x) / 2;
      this.ctx.bezierCurveTo(cpX, parent.y, cpX, node.y, node.x, node.y);
      
      const grad = this.ctx.createLinearGradient(parent.x, parent.y, node.x, node.y);
      grad.addColorStop(0, 'rgba(97,190,162,0.4)');
      grad.addColorStop(0.5, 'rgba(82,156,160,0.3)');
      grad.addColorStop(1, 'rgba(97,190,162,0.4)');
      this.ctx.strokeStyle = grad;
      this.ctx.stroke();
    }
  }
  
  private roundRect(x: number, y: number, w: number, h: number, r: number): void {
    this.ctx.beginPath();
    this.ctx.moveTo(x + r, y);
    this.ctx.lineTo(x + w - r, y);
    this.ctx.quadraticCurveTo(x + w, y, x + w, y + r);
    this.ctx.lineTo(x + w, y + h - r);
    this.ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
    this.ctx.lineTo(x + r, y + h);
    this.ctx.quadraticCurveTo(x, y + h, x, y + h - r);
    this.ctx.lineTo(x, y + r);
    this.ctx.quadraticCurveTo(x, y, x + r, y);
  }
  
  setViewport(v: Viewport): void {
    this.viewport = v;
  }
  
  getViewport(): Viewport {
    return this.viewport;
  }
  
  screenToWorld(screenX: number, screenY: number): { x: number; y: number } {
    const w = this.canvas.width / this.dpr;
    const h = this.canvas.height / this.dpr;
    return {
      x: (screenX - w / 2) / this.viewport.scale + this.viewport.x,
      y: (screenY - h / 2) / this.viewport.scale + this.viewport.y,
    };
  }
  
  destroy(): void {
    if (this.animationId) cancelAnimationFrame(this.animationId);
    window.removeEventListener('resize', this.resize.bind(this));
  }
}