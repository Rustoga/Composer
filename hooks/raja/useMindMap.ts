import { useReducer, useEffect, useCallback, useRef } from 'react';
import type { MindMapState, MindMapAction, MindNode, Viewport, ViewportSnapshot, UserSettings } from '@/types/raja';
import { createRootNode, findNodeById, getNodePath, updateNodeInTree, deleteNodeFromTree, addChildToNode, getAllNodes } from '@/utils/raja/geometry';
import { loadFromStorage, saveToStorage, createInitialData, loadSettings, saveSettings } from '@/utils/raja/serialization';
import { easeInOutCubic } from '@/utils/raja/geometry';

const initialState: MindMapState = {
  rootNode: createRootNode(),
  currentNodeId: '',
  viewport: {
    x: 0,
    y: 0,
    scale: 1,
    targetNodeId: null,
    history: [],
  },
  selectedNodeId: null,
  settings: {
    theme: 'dark',
    reducedMotion: false,
    autoSave: true,
    showNavigator: true,
    fontSize: 16,
    language: 'en',
  },
  history: [],
  historyIndex: -1,
  isAnimating: false,
  editMode: { nodeId: null, text: '' },
};

function mindMapReducer(state: MindMapState, action: MindMapAction): MindMapState {
  switch (action.type) {
    case 'LOAD_DATA': {
      const data = action.payload;
      const targetId = data.viewport.targetNodeId || data.rootNode.id;
      return {
        ...state,
        rootNode: data.rootNode,
        currentNodeId: targetId,
        viewport: data.viewport,
        settings: { ...state.settings, ...data.settings },
        history: data.viewport.history || [],
        historyIndex: (data.viewport.history?.length || 0) - 1,
      };
    }

    case 'CREATE_NODE': {
      const { parentId, x, y, text } = action.payload;
      const parent = parentId ? findNodeById(state.rootNode, parentId) : state.rootNode;
      if (!parent) return state;

      const newNode: MindNode = {
        id: crypto.randomUUID?.() ?? 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, (c) => {
          const r = (Math.random() * 16) | 0;
          const v = c === 'x' ? r : (r & 0x3) | 0x8;
          return v.toString(16);
        }),
        text: text || 'New Idea',
        x,
        y,
        width: 160,
        height: 50,
        children: [],
        parentId,
        depth: parent.depth + 1,
        createdAt: Date.now(),
        updatedAt: Date.now(),
        style: {
          color: '#CCCCCC',
          fontSize: Math.max(16 - parent.depth * 2, 10),
          fontWeight: '300',
          opacity: 1 - Math.min(parent.depth * 0.1, 0.4),
          glowColor: parent.depth % 2 === 0 ? '#61BEA2' : '#529CA0',
        },
        metadata: {},
      };

      const newRoot = parentId
        ? addChildToNode(state.rootNode, parentId, newNode)
        : { ...state.rootNode, children: [...state.rootNode.children, newNode], updatedAt: Date.now() };

      return {
        ...state,
        rootNode: newRoot,
        selectedNodeId: newNode.id,
      };
    }

    case 'UPDATE_NODE': {
      const { id, updates } = action.payload;
      return {
        ...state,
        rootNode: updateNodeInTree(state.rootNode, id, updates),
      };
    }

    case 'DELETE_NODE': {
      const { id } = action.payload;
      if (id === state.rootNode.id) return state;
      const newRoot = deleteNodeFromTree(state.rootNode, id);
      return {
        ...state,
        rootNode: newRoot!,
        selectedNodeId: state.selectedNodeId === id ? null : state.selectedNodeId,
        currentNodeId: state.currentNodeId === id ? state.rootNode.id : state.currentNodeId,
      };
    }

    case 'ENTER_NODE': {
      const { nodeId } = action.payload;
      const node = findNodeById(state.rootNode, nodeId);
      if (!node) return state;

      const path = getNodePath(state.rootNode, nodeId);
      const historySnapshot: ViewportSnapshot = {
        x: state.viewport.x,
        y: state.viewport.y,
        scale: state.viewport.scale,
        targetNodeId: state.viewport.targetNodeId,
        timestamp: Date.now(),
      };

      return {
        ...state,
        currentNodeId: nodeId,
        viewport: {
          ...state.viewport,
          targetNodeId: nodeId,
          history: [...state.viewport.history, historySnapshot],
        },
        history: [...state.history, historySnapshot],
        historyIndex: state.historyIndex + 1,
        selectedNodeId: nodeId,
      };
    }

    case 'EXIT_NODE': {
      const currentNode = findNodeById(state.rootNode, state.currentNodeId);
      if (!currentNode || !currentNode.parentId) return state;

      const parent = findNodeById(state.rootNode, currentNode.parentId);
      if (!parent) return state;

      const historySnapshot: ViewportSnapshot = {
        x: state.viewport.x,
        y: state.viewport.y,
        scale: state.viewport.scale,
        targetNodeId: state.viewport.targetNodeId,
        timestamp: Date.now(),
      };

      return {
        ...state,
        currentNodeId: parent.id,
        viewport: {
          ...state.viewport,
          targetNodeId: parent.id,
          history: [...state.viewport.history, historySnapshot],
        },
        history: [...state.history, historySnapshot],
        historyIndex: state.historyIndex + 1,
        selectedNodeId: parent.id,
      };
    }

    case 'SET_VIEWPORT': {
      return {
        ...state,
        viewport: { ...state.viewport, ...action.payload },
      };
    }

    case 'PUSH_HISTORY': {
      const snapshot = action.payload;
      return {
        ...state,
        viewport: { ...state.viewport, history: [...state.viewport.history, snapshot] },
        history: [...state.history.slice(0, state.historyIndex + 1), snapshot],
        historyIndex: state.historyIndex + 1,
      };
    }

    case 'GO_BACK': {
      if (state.historyIndex <= 0) return state;
      const snapshot = state.history[state.historyIndex - 1];
      return {
        ...state,
        viewport: { ...state.viewport, ...snapshot, targetNodeId: snapshot.targetNodeId },
        currentNodeId: snapshot.targetNodeId || state.rootNode.id,
        historyIndex: state.historyIndex - 1,
      };
    }

    case 'GO_FORWARD': {
      if (state.historyIndex >= state.history.length - 1) return state;
      const snapshot = state.history[state.historyIndex + 1];
      return {
        ...state,
        viewport: { ...state.viewport, ...snapshot, targetNodeId: snapshot.targetNodeId },
        currentNodeId: snapshot.targetNodeId || state.rootNode.id,
        historyIndex: state.historyIndex + 1,
      };
    }

    case 'SET_SELECTED_NODE': {
      return {
        ...state,
        selectedNodeId: action.payload.nodeId,
      };
    }

    case 'SET_SETTINGS': {
      const newSettings = { ...state.settings, ...action.payload };
      saveSettings(newSettings);
      return {
        ...state,
        settings: newSettings,
      };
    }

    case 'UNDO':
    case 'REDO': {
      return state;
    }

    default:
      return state;
  }
}

export function useMindMap() {
  const [state, dispatch] = useReducer(mindMapReducer, initialState);
  const animationFrameRef = useRef<number | null>(null);
  const saveTimeoutRef = useRef<NodeJS.Timeout | null>(null);

  useEffect(() => {
    const savedData = loadFromStorage();
    if (savedData) {
      dispatch({ type: 'LOAD_DATA', payload: savedData });
    } else {
      const settings = loadSettings();
      dispatch({ type: 'SET_SETTINGS', payload: settings });
      dispatch({ type: 'SET_SELECTED_NODE', payload: { nodeId: state.rootNode.id } });
    }
  }, []);

  useEffect(() => {
    if (saveTimeoutRef.current) clearTimeout(saveTimeoutRef.current);
    saveTimeoutRef.current = setTimeout(() => {
      if (state.settings.autoSave) {
        const dataToSave = {
          version: 1,
          rootNode: state.rootNode,
          viewport: state.viewport,
          settings: state.settings,
          lastModified: Date.now(),
        };
        saveToStorage(dataToSave);
      }
    }, 500);
    return () => {
      if (saveTimeoutRef.current) clearTimeout(saveTimeoutRef.current);
    };
  }, [state.rootNode, state.viewport, state.settings.autoSave]);

  const animateToViewport = useCallback((targetViewport: Partial<Viewport>, duration: number = 800) => {
    const startViewport = { ...state.viewport };
    const startTime = performance.now();

    const animate = (now: number) => {
      const elapsed = now - startTime;
      const progress = Math.min(elapsed / duration, 1);
      const eased = state.settings.reducedMotion ? progress : easeInOutCubic(progress);

      const newViewport: Viewport = {
        x: startViewport.x + (targetViewport.x! - startViewport.x) * eased,
        y: startViewport.y + (targetViewport.y! - startViewport.y) * eased,
        scale: startViewport.scale + (targetViewport.scale! - startViewport.scale) * eased,
        targetNodeId: targetViewport.targetNodeId ?? startViewport.targetNodeId,
        history: startViewport.history,
      };

      dispatch({ type: 'SET_VIEWPORT', payload: newViewport });

      if (progress < 1) {
        animationFrameRef.current = requestAnimationFrame(animate);
      } else {
        dispatch({ type: 'SET_VIEWPORT', payload: { isAnimating: false } });
      }
    };

    dispatch({ type: 'SET_VIEWPORT', payload: { isAnimating: true } });
    animationFrameRef.current = requestAnimationFrame(animate);
  }, [state.viewport, state.settings.reducedMotion]);

  const createNodeAt = useCallback((worldX: number, worldY: number, parentId: string | null = null, text?: string) => {
    dispatch({ type: 'CREATE_NODE', payload: { parentId, x: worldX, y: worldY, text } });
  }, []);

  const updateNode = useCallback((id: string, updates: Partial<MindNode>) => {
    dispatch({ type: 'UPDATE_NODE', payload: { id, updates } });
  }, []);

  const deleteNode = useCallback((id: string) => {
    dispatch({ type: 'DELETE_NODE', payload: { id } });
  }, []);

  const enterNode = useCallback((nodeId: string) => {
    const node = findNodeById(state.rootNode, nodeId);
    if (!node) return;

    const targetViewport = {
      x: node.x,
      y: node.y,
      scale: Math.max(1, 2 - node.depth * 0.2),
      targetNodeId: nodeId,
    };

    animateToViewport(targetViewport);
    dispatch({ type: 'ENTER_NODE', payload: { nodeId } });
  }, [state.rootNode, animateToViewport]);

  const exitNode = useCallback(() => {
    const currentNode = findNodeById(state.rootNode, state.currentNodeId);
    if (!currentNode || !currentNode.parentId) return;

    const parent = findNodeById(state.rootNode, currentNode.parentId);
    if (!parent) return;

    const targetViewport = {
      x: parent.x,
      y: parent.y,
      scale: Math.max(1, 2 - parent.depth * 0.2),
      targetNodeId: parent.id,
    };

    animateToViewport(targetViewport);
    dispatch({ type: 'EXIT_NODE', payload: undefined });
  }, [state.rootNode, state.currentNodeId, animateToViewport]);

  const goToRoot = useCallback(() => {
    const targetViewport = {
      x: state.rootNode.x,
      y: state.rootNode.y,
      scale: 1,
      targetNodeId: state.rootNode.id,
    };
    animateToViewport(targetViewport);
    dispatch({ type: 'ENTER_NODE', payload: { nodeId: state.rootNode.id } });
  }, [state.rootNode, animateToViewport]);

  const goUp = useCallback(() => {
    exitNode();
  }, [exitNode]);

  const goDown = useCallback(() => {
    const selectedNode = state.selectedNodeId ? findNodeById(state.rootNode, state.selectedNodeId) : null;
    const currentNode = findNodeById(state.rootNode, state.currentNodeId);
    const targetNode = selectedNode || currentNode;
    if (targetNode && targetNode.children.length > 0) {
      enterNode(targetNode.children[0].id);
    }
  }, [state.rootNode, state.selectedNodeId, state.currentNodeId, enterNode]);

  const setViewport = useCallback((updates: Partial<Viewport>) => {
    dispatch({ type: 'SET_VIEWPORT', payload: updates });
  }, []);

  const selectNode = useCallback((nodeId: string | null) => {
    dispatch({ type: 'SET_SELECTED_NODE', payload: { nodeId } });
  }, []);

  const startEdit = useCallback((nodeId: string, text: string) => {
    dispatch({ type: 'SET_VIEWPORT', payload: { editMode: { nodeId, text } } });
  }, []);

  const finishEdit = useCallback((nodeId: string, text: string) => {
    updateNode(nodeId, { text });
    dispatch({ type: 'SET_VIEWPORT', payload: { editMode: { nodeId: null, text: '' } } });
  }, [updateNode]);

  const getCurrentNode = useCallback((): MindNode => {
    return findNodeById(state.rootNode, state.currentNodeId) || state.rootNode;
  }, [state.rootNode, state.currentNodeId]);

  const getSelectedNode = useCallback((): MindNode | null => {
    if (!state.selectedNodeId) return null;
    return findNodeById(state.rootNode, state.selectedNodeId);
  }, [state.rootNode, state.selectedNodeId]);

  const getNodePath = useCallback((nodeId: string): MindNode[] => {
    return getNodePath(state.rootNode, nodeId);
  }, [state.rootNode]);

  const getAllNodesInCurrentView = useCallback((): MindNode[] => {
    const currentNode = getCurrentNode();
    return getAllNodes(currentNode);
  }, [getCurrentNode]);

  return {
    state,
    createNodeAt,
    updateNode,
    deleteNode,
    enterNode,
    exitNode,
    goToRoot,
    goUp,
    goDown,
    setViewport,
    selectNode,
    startEdit,
    finishEdit,
    getCurrentNode,
    getSelectedNode,
    getNodePath,
    getAllNodesInCurrentView,
    animateToViewport,
  };
}