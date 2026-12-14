import * as Y from 'yjs';
import type { NodeStyle, MindNodeData } from '../types';

const DEFAULT_STYLE: NodeStyle = {
  color: '#CCCCCC',
  fontSize: 16,
  fontWeight: '300',
  glowColor: '#61BEA2',
};

const ROOT_STYLE: NodeStyle = {
  color: '#FFFFFF',
  fontSize: 28,
  fontWeight: '300',
  glowColor: '#FFFFFF',
};

export function createRajaDoc(): Y.Doc {
  const doc = new Y.Doc();
  
  const nodes = doc.getMap('nodes');
  const meta = doc.getMap('meta');
  
  meta.set('root', 'root');
  meta.set('schemaVersion', 1);
  meta.set('createdAt', Date.now());
  
  const rootNode = createNodeYMap(doc, {
    id: 'root',
    text: 'RAJA',
    x: 0,
    y: 0,
    width: 200,
    height: 60,
    parentId: null,
    depth: 0,
    style: ROOT_STYLE,
    metadata: {},
    createdAt: Date.now(),
    updatedAt: Date.now(),
  });
  
  rootNode.get('children') as Y.Array<string>; // ensure array exists
  nodes.set('root', rootNode);
  
  return doc;
}

export function createNodeYMap(data: Partial<MindNodeData> = {}): Y.Map<unknown> {
  const now = Date.now();
  const node = new Y.Map<unknown>();
  
  node.set('id', data.id ?? crypto.randomUUID());
  node.set('text', new Y.Text(data.text ?? 'New Idea'));
  node.set('x', data.x ?? 0);
  node.set('y', data.y ?? 0);
  node.set('width', data.width ?? 160);
  node.set('height', data.height ?? 50);
  node.set('parentId', data.parentId ?? null);
  node.set('depth', data.depth ?? 0);
  node.set('style', createStyleYMap(data.style ?? DEFAULT_STYLE));
  node.set('metadata', new Y.Map(Object.entries(data.metadata ?? {})));
  node.set('createdAt', data.createdAt ?? now);
  node.set('updatedAt', data.updatedAt ?? now);
  node.set('children', new Y.Array<string>());
  
  return node;
}

function createStyleYMap(style: NodeStyle): Y.Map<unknown> {
  const m = new Y.Map<unknown>();
  m.set('color', style.color);
  m.set('fontSize', style.fontSize);
  m.set('fontWeight', style.fontWeight);
  m.set('glowColor', style.glowColor);
  return m;
}

export function yMapToNode(yMap: Y.Map<unknown>): MindNodeData {
  const text = yMap.get('text') as Y.Text;
  const style = yMap.get('style') as Y.Map<unknown>;
  const metadata = yMap.get('metadata') as Y.Map<unknown>;
  
  return {
    id: yMap.get('id') as string,
    text: text.toString(),
    x: yMap.get('x') as number,
    y: yMap.get('y') as number,
    width: yMap.get('width') as number,
    height: yMap.get('height') as number,
    parentId: yMap.get('parentId') as string | null,
    depth: yMap.get('depth') as number,
    style: {
      color: style.get('color') as string,
      fontSize: style.get('fontSize') as number,
      fontWeight: style.get('fontWeight') as string,
      glowColor: style.get('glowColor') as string,
    },
    metadata: Object.fromEntries(metadata) as MindNodeData['metadata'],
    createdAt: yMap.get('createdAt') as number,
    updatedAt: yMap.get('updatedAt') as number,
  };
}

export function addChildToParent(doc: Y.Doc, parentId: string, child: Y.Map<unknown>): void {
  const nodes = doc.getMap('nodes');
  const parent = nodes.get(parentId) as Y.Map<unknown>;
  if (!parent) return;
  
  const children = parent.get('children') as Y.Array<string>;
  const childId = child.get('id') as string;
  children.push([childId]);
  
  child.set('parentId', parentId);
  child.set('depth', (parent.get('depth') as number) + 1);
  child.set('updatedAt', Date.now());
  
  nodes.set(childId, child);
}

export function moveNode(doc: Y.Doc, childId: string, newParentId: string, newX: number, newY: number): boolean {
  const nodes = doc.getMap('nodes');
  const child = nodes.get(childId) as Y.Map<unknown>;
  const newParent = nodes.get(newParentId) as Y.Map<unknown>;
  if (!child || !newParent) return false;
  
  const oldParentId = child.get('parentId') as string | null;
  if (oldParentId === newParentId) return false;
  
  if (oldParentId) {
    const oldParent = nodes.get(oldParentId) as Y.Map<unknown>;
    if (oldParent) {
      const oldChildren = oldParent.get('children') as Y.Array<string>;
      const idx = oldChildren.toArray().indexOf(childId);
      if (idx >= 0) oldChildren.delete(idx, 1);
    }
  }
  
  const newChildren = newParent.get('children') as Y.Array<string>;
  newChildren.push([childId]);
  
  child.set('parentId', newParentId);
  child.set('depth', (newParent.get('depth') as number) + 1);
  child.set('x', newX);
  child.set('y', newY);
  child.set('updatedAt', Date.now());
  
  return true;
}

export function deleteNodeAndSubtree(doc: Y.Doc, nodeId: string): void {
  const nodes = doc.getMap('nodes');
  const node = nodes.get(nodeId) as Y.Map<unknown>;
  if (!node) return;
  
  const children = node.get('children') as Y.Array<string>;
  const childIds = children.toArray();
  
  for (const childId of childIds) {
    deleteNodeAndSubtree(doc, childId);
  }
  
  const parentId = node.get('parentId') as string | null;
  if (parentId) {
    const parent = nodes.get(parentId) as Y.Map<unknown>;
    if (parent) {
      const parentChildren = parent.get('children') as Y.Array<string>;
      const idx = parentChildren.toArray().indexOf(nodeId);
      if (idx >= 0) parentChildren.delete(idx, 1);
    }
  }
  
  nodes.delete(nodeId);
}

export function getAllNodes(doc: Y.Doc): Map<string, MindNodeData> {
  const nodes = doc.getMap('nodes');
  const result = new Map<string, MindNodeData>();
  
  nodes.forEach((yMap, id) => {
    result.set(id, yMapToNode(yMap as Y.Map<unknown>));
  });
  
  return result;
}

export function getNodePath(doc: Y.Doc, targetId: string): MindNodeData[] {
  const nodes = doc.getMap('nodes');
  const path: MindNodeData[] = [];
  
  let currentId: string | null = targetId;
  while (currentId) {
    const node = nodes.get(currentId) as Y.Map<unknown> | undefined;
    if (!node) break;
    path.unshift(yMapToNode(node));
    currentId = node.get('parentId') as string | null;
  }
  
  return path;
}