import RBush from 'rbush';
import type { MindNodeData, SpatialNode } from '../types';
import { nodeToSpatial } from '../utils/geometry';

export class SpatialIndex {
  private tree: RBush<SpatialNode>;
  private nodeMap = new Map<string, SpatialNode>();
  
  constructor() {
    this.tree = new RBush<SpatialNode>(9);
  }
  
  rebuild(nodes: Map<string, MindNodeData>): void {
    this.tree.clear();
    this.nodeMap.clear();
    
    nodes.forEach((node) => {
      const spatial = nodeToSpatial(node);
      this.nodeMap.set(node.id, spatial);
      this.tree.insert(spatial);
    });
  }
  
  queryViewport(viewport: { x: number; y: number; scale: number }, canvasWidth: number, canvasHeight: number, margin = 100): SpatialNode[] {
    const worldMargin = margin / viewport.scale;
    const minX = viewport.x - worldMargin;
    const minY = viewport.y - worldMargin;
    const maxX = viewport.x + canvasWidth / viewport.scale + worldMargin;
    const maxY = viewport.y + canvasHeight / viewport.scale + worldMargin;
    
    return this.tree.search({ minX, minY, maxX, maxY });
  }
  
  updateNode(node: SpatialNode): void {
    const old = this.nodeMap.get(node.id);
    if (old) {
      this.tree.remove(old);
    }
    this.tree.insert(node);
    this.nodeMap.set(node.id, node);
  }
  
  removeNode(nodeId: string): void {
    const node = this.nodeMap.get(nodeId);
    if (node) {
      this.tree.remove(node);
      this.nodeMap.delete(nodeId);
    }
  }
  
  getNode(nodeId: string): SpatialNode | undefined {
    return this.nodeMap.get(nodeId);
  }
  
  getAllNodes(): SpatialNode[] {
    return this.tree.all();
  }
  
  getNodeCount(): number {
    return this.nodeMap.size;
  }
}