import { useEffect, useRef, useCallback } from 'react';
import * as Y from 'yjs';
import { IndexeddbPersistence } from 'y-indexeddb';
import { createRajaDoc, getAllNodes, deleteNodeAndSubtree } from '../utils/yjs-schema';
import { SpatialIndex } from '../engine/SpatialIndex';
import { CanvasRenderer } from '../engine/CanvasRenderer';
import { useUIStore } from '../store/uiStore';
import type { Viewport, MindNodeData } from '../types';

export function useRaja(canvasRef: React.RefObject<HTMLCanvasElement>) {
  const docRef = useRef<Y.Doc | null>(null);
  const spatialIndexRef = useRef<SpatialIndex | null>(null);
  const rendererRef = useRef<CanvasRenderer | null>(null);
  const persistenceRef = useRef<IndexeddbPersistence | null>(null);
  const isInitializedRef = useRef(false);
  
  const { setViewport, viewport, ui } = useUIStore();
  
  useEffect(() => {
    if (isInitializedRef.current) return;
    
    const doc = createRajaDoc();
    docRef.current = doc;
    
    const spatialIndex = new SpatialIndex();
    spatialIndexRef.current = spatialIndex;
    
    const persistence = new IndexeddbPersistence('raja-mindmap', doc);
    persistenceRef.current = persistence;
    
    persistence.once('synced', () => {
      console.log('[Raja] IndexedDB synced, nodes:', doc.getMap('nodes').size);
      rebuildSpatialIndex();
      initializeRenderer();
    });
    
    doc.on('update', () => {
      if (isInitializedRef.current) {
        rebuildSpatialIndex();
      }
    });
    
    isInitializedRef.current = true;
    
    return () => {
      persistence.destroy();
      rendererRef.current?.destroy();
    };
  }, []);
  
  const rebuildSpatialIndex = useCallback(() => {
    const doc = docRef.current;
    const spatialIndex = spatialIndexRef.current;
    if (!doc || !spatialIndex) return;
    
    const nodes = getAllNodes(doc);
    spatialIndex.rebuild(nodes);
  }, []);
  
  const initializeRenderer = useCallback(() => {
    const canvas = canvasRef.current;
    const spatialIndex = spatialIndexRef.current;
    if (!canvas || !spatialIndex) return;
    
    const renderer = new CanvasRenderer(canvas, spatialIndex);
    rendererRef.current = renderer;
    
    const initialViewport: Viewport = {
      x: 0,
      y: 0,
      scale: 1,
      selectedId: null,
      currentId: 'root',
    };
    renderer.setViewport(initialViewport);
    setViewport(initialViewport);
  }, [canvasRef, setViewport]);
  
  const createNodeAt = useCallback((worldX: number, worldY: number, parentId: string = 'root', text?: string): string => {
    const doc = docRef.current;
    if (!doc) return '';
    
    const nodesMap = doc.getMap('nodes');
    const parent = nodesMap.get(parentId) as Y.Map<unknown> | undefined;
    if (!parent) return '';
    
    const childNode = new Y.Map();
    const childId = crypto.randomUUID();
    const now = Date.now();
    const parentDepth = parent.get('depth') as number ?? 0;
    
    childNode.set('id', childId);
    childNode.set('text', new Y.Text(text ?? 'New Idea'));
    childNode.set('x', worldX);
    childNode.set('y', worldY);
    childNode.set('width', 160);
    childNode.set('height', 50);
    childNode.set('parentId', parentId);
    childNode.set('depth', parentDepth + 1);
    childNode.set('style', new Y.Map([
      ['color', '#CCCCCC'],
      ['fontSize', Math.max(16 - parentDepth * 2, 10)],
      ['fontWeight', '300'],
      ['glowColor', parentDepth % 2 === 0 ? '#61BEA2' : '#529CA0'],
    ]));
    childNode.set('metadata', new Y.Map());
    childNode.set('createdAt', now);
    childNode.set('updatedAt', now);
    childNode.set('children', new Y.Array());
    
    nodesMap.set(childId, childNode);
    
    const parentChildren = parent.get('children') as Y.Array<string>;
    parentChildren?.push([childId]);
    
    return childId;
  }, []);
  
  const updateNode = useCallback((nodeId: string, updates: Partial<MindNodeData>): void => {
    const doc = docRef.current;
    if (!doc) return;
    
    const nodesMap = doc.getMap('nodes');
    const node = nodesMap.get(nodeId) as Y.Map<unknown> | undefined;
    if (!node) return;
    
    doc.transact(() => {
      if (updates.text !== undefined) {
        const text = node.get('text') as Y.Text;
        text.delete(0, text.length);
        text.insert(0, updates.text);
      }
      if (updates.x !== undefined) node.set('x', updates.x);
      if (updates.y !== undefined) node.set('y', updates.y);
      if (updates.width !== undefined) node.set('width', updates.width);
      if (updates.height !== undefined) node.set('height', updates.height);
      if (updates.style) {
        const style = node.get('style') as Y.Map<unknown>;
        Object.entries(updates.style).forEach(([k, v]) => style.set(k, v));
      }
      if (updates.metadata) {
        const meta = node.get('metadata') as Y.Map<unknown>;
        Object.entries(updates.metadata).forEach(([k, v]) => meta.set(k, v));
      }
      node.set('updatedAt', Date.now());
    });
  }, []);
  
  const deleteNode = useCallback((nodeId: string): void => {
    const doc = docRef.current;
    if (!doc) return;
    if (nodeId === 'root') return;
    
    deleteNodeAndSubtree(doc, nodeId);
    
    const { selectedId, currentId } = viewport;
    if (selectedId === nodeId) setViewport({ ...viewport, selectedId: null });
    if (currentId === nodeId) setViewport({ ...viewport, currentId: 'root' });
  }, [viewport, setViewport]);
  
  const enterNode = useCallback((nodeId: string): void => {
    const doc = docRef.current;
    if (!doc) return;
    
    const nodesMap = doc.getMap('nodes');
    const node = nodesMap.get(nodeId) as Y.Map<unknown> | undefined;
    if (!node) return;
    
    const newViewport: Viewport = {
      ...viewport,
      x: node.get('x') as number,
      y: node.get('y') as number,
      scale: Math.max(1, 2 - (node.get('depth') as number) * 0.2),
      currentId: nodeId,
    };
    
    rendererRef.current?.setViewport(newViewport);
    setViewport(newViewport);
  }, [viewport, setViewport]);
  
  const exitNode = useCallback((): void => {
    const doc = docRef.current;
    if (!doc) return;
    
    const nodesMap = doc.getMap('nodes');
    const current = nodesMap.get(viewport.currentId) as Y.Map<unknown> | undefined;
    if (!current) return;
    
    const parentId = current.get('parentId') as string | null;
    if (!parentId) return;
    
    const parent = nodesMap.get(parentId) as Y.Map<unknown> | undefined;
    if (!parent) return;
    
    const newViewport: Viewport = {
      ...viewport,
      x: parent.get('x') as number,
      y: parent.get('y') as number,
      scale: Math.max(1, 2 - (parent.get('depth') as number) * 0.2),
      currentId: parentId,
    };
    
    rendererRef.current?.setViewport(newViewport);
    setViewport(newViewport);
  }, [viewport, setViewport]);
  
  const goToRoot = useCallback((): void => {
    const newViewport: Viewport = {
      x: 0,
      y: 0,
      scale: 1,
      selectedId: null,
      currentId: 'root',
    };
    rendererRef.current?.setViewport(newViewport);
    setViewport(newViewport);
  }, [setViewport]);
  
  const selectNode = useCallback((nodeId: string | null): void => {
    setViewport({ ...viewport, selectedId: nodeId });
  }, [viewport, setViewport]);
  
  const pan = useCallback((dx: number, dy: number): void => {
    const newViewport: Viewport = {
      ...viewport,
      x: viewport.x - dx / viewport.scale,
      y: viewport.y - dy / viewport.scale,
    };
    rendererRef.current?.setViewport(newViewport);
    setViewport(newViewport);
  }, [viewport, setViewport]);
  
  const zoom = useCallback((delta: number, centerX: number, centerY: number): void => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    
    const rect = canvas.getBoundingClientRect();
    const screenX = centerX - rect.left;
    const screenY = centerY - rect.top;
    
    const worldBefore = {
      x: (screenX - rect.width / 2) / viewport.scale + viewport.x,
      y: (screenY - rect.height / 2) / viewport.scale + viewport.y,
    };
    
    const newScale = Math.max(0.1, Math.min(5, viewport.scale + delta));
    
    const worldAfter = {
      x: (screenX - rect.width / 2) / newScale + viewport.x,
      y: (screenY - rect.height / 2) / newScale + viewport.y,
    };
    
    const newViewport: Viewport = {
      ...viewport,
      scale: newScale,
      x: viewport.x + (worldBefore.x - worldAfter.x),
      y: viewport.y + (worldBefore.y - worldAfter.y),
    };
    
    rendererRef.current?.setViewport(newViewport);
    setViewport(newViewport);
  }, [canvasRef, viewport, setViewport]);
  
  const animateTo = useCallback((target: Partial<Viewport>, duration = 800): void => {
    const start = { ...viewport };
    const startTime = performance.now();
    
    const animate = (now: number): void => {
      const elapsed = now - startTime;
      const progress = Math.min(elapsed / duration, 1);
      const eased = ui.reducedMotion ? progress : (progress < 0.5 ? 4 * progress ** 3 : 1 - (-2 * progress + 2) ** 3 / 2);
      
      const newViewport: Viewport = {
        x: start.x + (target.x! - start.x) * eased,
        y: start.y + (target.y! - start.y) * eased,
        scale: start.scale + (target.scale! - start.scale) * eased,
        selectedId: target.selectedId ?? start.selectedId,
        currentId: target.currentId ?? start.currentId,
      };
      
      rendererRef.current?.setViewport(newViewport);
      setViewport(newViewport);
      
      if (progress < 1) {
        requestAnimationFrame(animate);
      }
    };
    
    requestAnimationFrame(animate);
  }, [viewport, ui.reducedMotion, setViewport]);
  
  return {
    doc: docRef.current,
    spatialIndex: spatialIndexRef.current,
    renderer: rendererRef.current,
    createNodeAt,
    updateNode,
    deleteNode,
    enterNode,
    exitNode,
    goToRoot,
    selectNode,
    pan,
    zoom,
    animateTo,
    isReady: isInitializedRef.current,
  };
}