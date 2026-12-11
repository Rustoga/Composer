'use client';

import { useState, useEffect, useCallback, useRef } from 'react';
import { CanvasRenderer } from '@/components/raja/CanvasRenderer';
import { Navigator } from '@/components/raja/Navigator';
import { Toolbar } from '@/components/raja/Toolbar';
import { ContextMenu } from '@/components/raja/ContextMenu';
import { RealizeModal } from '@/components/raja/RealizeModal';
import { VoiceRecorder } from '@/components/raja/VoiceRecorder';
import { useMindMap } from '@/hooks/raja/useMindMap';
import type { MindNode, Viewport } from '@/types/raja';
import { worldToScreen, screenToWorld, getAllNodesRecursive, findNodeById } from '@/utils/raja/geometry';
import { exportToJSON, downloadJSON, importFromJSON, handleFileImport } from '@/utils/raja/serialization';

export default function RajaPage() {
  const {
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
    animateToViewport,
  } = useMindMap();

  const [contextMenu, setContextMenu] = useState<{ x: number; y: number; node: MindNode } | null>(null);
  const [realizeModalOpen, setRealizeModalOpen] = useState(false);
  const [voiceRecorderOpen, setVoiceRecorderOpen] = useState(false);
  const [fileInputKey, setFileInputKey] = useState(0);
  const [windowSize, setWindowSize] = useState({ width: 1920, height: 1080 });
  const canvasRef = useRef<HTMLDivElement>(null);
  const isSpacePressedRef = useRef(false);

  useEffect(() => {
    const handleResize = () => {
      setWindowSize({ width: window.innerWidth, height: window.innerHeight });
    };
    handleResize();
    window.addEventListener('resize', handleResize);
    return () => window.removeEventListener('resize', handleResize);
  }, []);

  const currentNode = getCurrentNode();
  const selectedNode = getSelectedNode();
  const canGoUp = currentNode.parentId !== null;
  const canGoDown = selectedNode ? selectedNode.children.length > 0 : currentNode.children.length > 0;

  const handleCanvasDoubleClick = useCallback((worldX: number, worldY: number, e: React.MouseEvent) => {
    const targetNode = e.target as HTMLElement;
    if (targetNode.tagName === 'CANVAS') {
      createNodeAt(worldX, worldY, currentNode.id);
    }
  }, [createNodeAt, currentNode.id]);

  const handleCanvasClick = useCallback((e: React.MouseEvent) => {
    selectNode(null);
  }, [selectNode]);

  const handleNodeClick = useCallback((node: MindNode, e: React.MouseEvent) => {
    e.stopPropagation();
    selectNode(node.id);
    
    if (e.button === 2) {
      e.preventDefault();
      const rect = canvasRef.current?.getBoundingClientRect();
      if (rect) {
        setContextMenu({ x: e.clientX, y: e.clientY, node });
      }
    }
  }, [selectNode]);

  const handleNodeDoubleClick = useCallback((node: MindNode, e: React.MouseEvent) => {
    e.stopPropagation();
    enterNode(node.id);
  }, [enterNode]);

  const handlePanStart = useCallback((e: React.MouseEvent | React.TouchEvent) => {
    e.preventDefault();
  }, []);

  const handlePanMove = useCallback((e: React.MouseEvent | React.TouchEvent) => {
    let clientX: number, clientY: number;
    
    if ('touches' in e) {
      if (e.touches.length < 2) return;
      const touch1 = e.touches[0];
      const touch2 = e.touches[1];
      clientX = (touch1.clientX + touch2.clientX) / 2;
      clientY = (touch1.clientY + touch2.clientY) / 2;
    } else {
      clientX = e.clientX;
      clientY = e.clientY;
    }

    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const screenX = clientX - rect.left;
    const screenY = clientY - rect.top;

    const dx = (screenX - (rect.width / 2)) / state.viewport.scale;
    const dy = (screenY - (rect.height / 2)) / state.viewport.scale;

    setViewport({
      x: state.viewport.x - dx,
      y: state.viewport.y - dy,
    });
  }, [state.viewport, setViewport]);

  const handlePanEnd = useCallback(() => {
  }, []);

  const handleZoom = useCallback((delta: number, centerX: number, centerY: number) => {
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;

    const worldBefore = screenToWorld(centerX, centerY, state.viewport, rect.width, rect.height);
    const newScale = Math.max(0.1, Math.min(5, state.viewport.scale + delta));
    const worldAfter = screenToWorld(centerX, centerY, { ...state.viewport, scale: newScale }, rect.width, rect.height);

    setViewport({
      scale: newScale,
      x: state.viewport.x + (worldBefore.x - worldAfter.x),
      y: state.viewport.y + (worldBefore.y - worldAfter.y),
    });
  }, [state.viewport, setViewport]);

  const handleKeyDown = useCallback((e: React.KeyboardEvent) => {
    if (e.target instanceof HTMLInputElement || e.target instanceof HTMLTextAreaElement) return;

    if (e.key === ' ') {
      isSpacePressedRef.current = true;
    }

    switch (e.key) {
      case 'Escape':
        if (state.editMode.nodeId) {
          // Handled in CanvasRenderer
        } else if (contextMenu) {
          setContextMenu(null);
        } else if (realizeModalOpen) {
          setRealizeModalOpen(false);
        } else if (voiceRecorderOpen) {
          setVoiceRecorderOpen(false);
        } else if (selectedNode) {
          selectNode(null);
        } else if (currentNode.parentId) {
          goUp();
        }
        break;
      case 'Enter':
        if (selectedNode && !state.editMode.nodeId) {
          enterNode(selectedNode.id);
        }
        break;
      case 'ArrowUp':
        e.preventDefault();
        goUp();
        break;
      case 'ArrowDown':
        e.preventDefault();
        goDown();
        break;
      case 'Home':
        e.preventDefault();
        goToRoot();
        break;
      case 'k':
        if (e.metaKey || e.ctrlKey) {
          e.preventDefault();
          // TODO: Open search
        }
        break;
      case 'v':
        if (e.metaKey || e.ctrlKey) {
          // Paste - handled by browser
        } else if (!e.metaKey && !e.ctrlKey) {
          setVoiceRecorderOpen(true);
        }
        break;
      case 'r':
        if (e.metaKey || e.ctrlKey) {
          e.preventDefault();
          if (selectedNode) {
            setRealizeModalOpen(true);
          }
        }
        break;
      case 'Delete':
      case 'Backspace':
        if (selectedNode && selectedNode.id !== state.rootNode.id) {
          deleteNode(selectedNode.id);
        }
        break;
      case 'd':
        if (e.metaKey || e.ctrlKey) {
          e.preventDefault();
          if (selectedNode) {
            // Duplicate node
            const parent = findNodeById(state.rootNode, selectedNode.parentId || '');
            if (parent) {
              createNodeAt(selectedNode.x + 50, selectedNode.y + 50, parent.id, selectedNode.text + ' (copy)');
            }
          }
        }
        break;
    }
  }, [state, selectedNode, currentNode, contextMenu, realizeModalOpen, voiceRecorderOpen, goUp, goDown, goToRoot, enterNode, deleteNode, createNodeAt, selectNode]);

  const handleKeyUp = useCallback((e: React.KeyboardEvent) => {
    if (e.key === ' ') {
      isSpacePressedRef.current = false;
    }
  }, []);

  useEffect(() => {
    window.addEventListener('keydown', handleKeyDown);
    window.addEventListener('keyup', handleKeyUp);
    return () => {
      window.removeEventListener('keydown', handleKeyDown);
      window.removeEventListener('keyup', handleKeyUp);
    };
  }, [handleKeyDown, handleKeyUp]);

  const handleEdit = useCallback((node: MindNode) => {
    startEdit(node.id, node.text);
  }, [startEdit]);

  const handleDelete = useCallback((node: MindNode) => {
    if (node.id !== state.rootNode.id) {
      deleteNode(node.id);
    }
    setContextMenu(null);
  }, [deleteNode, state.rootNode.id]);

  const handleDuplicate = useCallback((node: MindNode) => {
    const parent = findNodeById(state.rootNode, node.parentId || '');
    if (parent) {
      createNodeAt(node.x + 50, node.y + 50, parent.id, node.text + ' (copy)');
    }
    setContextMenu(null);
  }, [createNodeAt, state.rootNode]);

  const handleRealize = useCallback((node: MindNode) => {
    setRealizeModalOpen(true);
    setContextMenu(null);
  }, []);

  const handleEnter = useCallback((node: MindNode) => {
    enterNode(node.id);
    setContextMenu(null);
  }, [enterNode]);

  const handleAddChild = useCallback((parentId: string) => {
    const parent = findNodeById(state.rootNode, parentId);
    if (parent) {
      createNodeAt(parent.x + 150, parent.y, parent.id);
    }
    setContextMenu(null);
  }, [createNodeAt, state.rootNode]);

  const handleExport = useCallback(() => {
    const data = {
      version: 1,
      rootNode: state.rootNode,
      viewport: state.viewport,
      settings: state.settings,
      lastModified: Date.now(),
    };
    downloadJSON(data);
  }, [state.rootNode, state.viewport, state.settings]);

  const handleImport = useCallback(() => {
    setFileInputKey((k) => k + 1);
  }, []);

  const handleFileImportComplete = useCallback(async (e: React.ChangeEvent<HTMLInputElement>) => {
    const file = e.target.files?.[0];
    if (!file) return;
    
    const data = await handleFileImport(file);
    if (data) {
      window.location.reload();
    }
    setFileInputKey((k) => k + 1);
  }, []);

  const handleVoiceTranscript = useCallback((text: string) => {
    if (text.trim()) {
      createNodeAt(currentNode.x + 200, currentNode.y, currentNode.id, text);
    }
    setVoiceRecorderOpen(false);
  }, [createNodeAt, currentNode]);

  const handleSettings = useCallback(() => {
    // TODO: Open settings modal
  }, []);

  const handleSearch = useCallback(() => {
    // TODO: Open search modal
  }, []);

  return (
    <div
      ref={canvasRef}
      style={{
        position: 'relative',
        width: '100vw',
        height: '100vh',
        overflow: 'hidden',
        background: '#000000',
        fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
      }}
    >
      <input
        type="file"
        accept=".json"
        style={{ display: 'none' }}
        onChange={handleFileImportComplete}
        key={fileInputKey}
      />

      <CanvasRenderer
        nodes={[state.rootNode]}
        viewport={state.viewport}
        selectedNodeId={state.selectedNodeId}
        currentNodeId={state.currentNodeId}
        onNodeClick={handleNodeClick}
        onNodeDoubleClick={handleNodeDoubleClick}
        onCanvasDoubleClick={handleCanvasDoubleClick}
        onCanvasClick={handleCanvasClick}
        onPanStart={handlePanStart}
        onPanMove={handlePanMove}
        onPanEnd={handlePanEnd}
        onZoom={handleZoom}
        onKeyDown={handleKeyDown}
        reducedMotion={state.settings.reducedMotion}
        editMode={state.editMode}
        onEditSubmit={finishEdit}
        onEditCancel={() => setViewport({ editMode: { nodeId: null, text: '' } })}
      />

      <Navigator
        nodes={[state.rootNode]}
        viewport={state.viewport}
        visible={state.settings.showNavigator}
        onNavigate={(worldX, worldY) => setViewport({ x: worldX, y: worldY })}
        canvasWidth={windowSize.width}
        canvasHeight={windowSize.height}
      />

      <Toolbar
        currentNode={currentNode}
        rootNode={state.rootNode}
        selectedNode={selectedNode}
        canGoUp={canGoUp}
        canGoDown={canGoDown}
        onGoRoot={goToRoot}
        onGoUp={goUp}
        onGoDown={goDown}
        onRealize={handleRealize}
        onVoiceRecord={() => setVoiceRecorderOpen(true)}
        onExport={handleExport}
        onImport={handleImport}
        onSettings={handleSettings}
        onSearch={handleSearch}
        isRecording={voiceRecorderOpen}
      />

      <ContextMenu
        x={contextMenu?.x || 0}
        y={contextMenu?.y || 0}
        node={contextMenu?.node || null}
        isOpen={!!contextMenu}
        onClose={() => setContextMenu(null)}
        onEdit={handleEdit}
        onDelete={handleDelete}
        onDuplicate={handleDuplicate}
        onRealize={handleRealize}
        onEnter={handleEnter}
        onAddChild={handleAddChild}
      />

      <RealizeModal
        node={selectedNode || currentNode}
        rootNode={state.rootNode}
        isOpen={realizeModalOpen}
        onClose={() => setRealizeModalOpen(false)}
      />

      <VoiceRecorder
        isOpen={voiceRecorderOpen}
        onClose={() => setVoiceRecorderOpen(false)}
        onTranscript={handleVoiceTranscript}
      />

      <style jsx global>{`
        * {
          -webkit-tap-highlight-color: transparent;
        }
        ::selection {
          background: rgba(97, 190, 162, 0.3);
        }
        @media (prefers-reduced-motion: reduce) {
          *, *::before, *::after {
            animation-duration: 0.01ms !important;
            animation-iteration-count: 1 !important;
            transition-duration: 0.01ms !important;
          }
        }
      `}</style>
    </div>
  );
}