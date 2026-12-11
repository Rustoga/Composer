import type { MindNode } from '@/types/raja';

export function generateId(): string {
  return crypto.randomUUID?.() ?? 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, (c) => {
    const r = (Math.random() * 16) | 0;
    const v = c === 'x' ? r : (r & 0x3) | 0x8;
    return v.toString(16);
  });
}

export function createRootNode(): MindNode {
  const now = Date.now();
  return {
    id: generateId(),
    text: 'RAJA',
    x: 0,
    y: 0,
    width: 200,
    height: 60,
    children: [],
    parentId: null,
    depth: 0,
    createdAt: now,
    updatedAt: now,
    style: {
      color: '#FFFFFF',
      fontSize: 28,
      fontWeight: '300',
      opacity: 1,
      glowColor: '#FFFFFF',
    },
    metadata: {},
  };
}

export function createChildNode(parent: MindNode, text: string = '', offsetX: number = 0, offsetY: number = 0): MindNode {
  const now = Date.now();
  const angle = (parent.children.length * 2 * Math.PI) / Math.max(parent.children.length + 1, 6);
  const radius = 200 + parent.children.length * 30;
  
  return {
    id: generateId(),
    text: text || `New Idea`,
    x: parent.x + Math.cos(angle) * radius + offsetX,
    y: parent.y + Math.sin(angle) * radius + offsetY,
    width: 160,
    height: 50,
    children: [],
    parentId: parent.id,
    depth: parent.depth + 1,
    createdAt: now,
    updatedAt: now,
    style: {
      color: '#CCCCCC',
      fontSize: 16 - Math.min(parent.depth * 2, 8),
      fontWeight: '300',
      opacity: 1 - Math.min(parent.depth * 0.1, 0.4),
      glowColor: parent.depth % 2 === 0 ? '#61BEA2' : '#529CA0',
    },
    metadata: {},
  };
}

export function findNodeById(node: MindNode, id: string): MindNode | null {
  if (node.id === id) return node;
  for (const child of node.children) {
    const found = findNodeById(child, id);
    if (found) return found;
  }
  return null;
}

export function findNodeAndParent(root: MindNode, id: string): { node: MindNode; parent: MindNode | null } | null {
  if (root.id === id) return { node: root, parent: null };
  for (const child of root.children) {
    const result = findNodeAndParentRecursive(child, root, id);
    if (result) return result;
  }
  return null;
}

function findNodeAndParentRecursive(node: MindNode, parent: MindNode, id: string): { node: MindNode; parent: MindNode } | null {
  if (node.id === id) return { node, parent };
  for (const child of node.children) {
    const result = findNodeAndParentRecursive(child, node, id);
    if (result) return result;
  }
  return null;
}

export function getAllNodes(node: MindNode): MindNode[] {
  const result: MindNode[] = [node];
  for (const child of node.children) {
    result.push(...getAllNodes(child));
  }
  return result;
}

export const getAllNodesRecursive = getAllNodes;

export function getNodePath(root: MindNode, targetId: string): MindNode[] {
  const path: MindNode[] = [];
  function traverse(node: MindNode): boolean {
    path.push(node);
    if (node.id === targetId) return true;
    for (const child of node.children) {
      if (traverse(child)) return true;
    }
    path.pop();
    return false;
  }
  traverse(root);
  return path;
}

export function updateNodeInTree(root: MindNode, id: string, updates: Partial<MindNode>): MindNode {
  if (root.id === id) {
    return { ...root, ...updates, updatedAt: Date.now() };
  }
  return {
    ...root,
    children: root.children.map((child) => updateNodeInTree(child, id, updates)),
    updatedAt: Date.now(),
  };
}

export function deleteNodeFromTree(root: MindNode, id: string): MindNode | null {
  if (root.id === id) return null;
  const newChildren = root.children
    .map((child) => deleteNodeFromTree(child, id))
    .filter((child): child is MindNode => child !== null);
  return { ...root, children: newChildren, updatedAt: Date.now() };
}

export function addChildToNode(root: MindNode, parentId: string, child: MindNode): MindNode {
  if (root.id === parentId) {
    return {
      ...root,
      children: [...root.children, child],
      updatedAt: Date.now(),
    };
  }
  return {
    ...root,
    children: root.children.map((c) => addChildToNode(c, parentId, child)),
    updatedAt: Date.now(),
  };
}

export function calculateNodeBounds(node: MindNode, ctx: CanvasRenderingContext2D): { width: number; height: number } {
  const font = `${node.style?.fontWeight || '300'} ${node.style?.fontSize || 16}px -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif`;
  ctx.font = font;
  const metrics = ctx.measureText(node.text);
  const padding = 24;
  return {
    width: metrics.width + padding * 2,
    height: (node.style?.fontSize || 16) + padding,
  };
}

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

export function getNodeScreenBounds(node: MindNode, viewport: Viewport, canvasWidth: number, canvasHeight: number): { x: number; y: number; width: number; height: number } {
  const topLeft = worldToScreen(node.x - node.width / 2, node.y - node.height / 2, viewport, canvasWidth, canvasHeight);
  const bottomRight = worldToScreen(node.x + node.width / 2, node.y + node.height / 2, viewport, canvasWidth, canvasHeight);
  return {
    x: topLeft.x,
    y: topLeft.y,
    width: bottomRight.x - topLeft.x,
    height: bottomRight.y - topLeft.y,
  };
}

export function isPointInNode(screenX: number, screenY: number, node: MindNode, viewport: Viewport, canvasWidth: number, canvasHeight: number): boolean {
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