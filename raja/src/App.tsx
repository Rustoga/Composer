import { useRef, useEffect, useCallback } from 'react';
import { useRaja } from './hooks/useRaja';
import { useUIStore } from './store/uiStore';
import type { Viewport } from './types';
import './styles/main.css';

function App() {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const { 
    createNodeAt, 
    deleteNode, 
    enterNode, 
    exitNode, 
    goToRoot, 
    selectNode, 
    pan, 
    zoom, 
    animateTo,
    isReady 
  } = useRaja(canvasRef);
  
  const { viewport, ui, setUI } = useUIStore();
  
  const handleCanvasDoubleClick = useCallback((e: React.MouseEvent<HTMLCanvasElement>) => {
    if (!isReady) return;
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;
    
    const screenX = e.clientX - rect.left;
    const screenY = e.clientY - rect.top;
    
    const canvas = canvasRef.current;
    if (!canvas) return;
    
    const w = canvas.width / (window.devicePixelRatio || 1);
    const h = canvas.height / (window.devicePixelRatio || 1);
    
    const worldX = (screenX - w / 2) / viewport.scale + viewport.x;
    const worldY = (screenY - h / 2) / viewport.scale + viewport.y;
    
    createNodeAt(worldX, worldY, viewport.currentId);
  }, [isReady, createNodeAt, viewport]);
  
  const handleCanvasClick = useCallback(() => {
    selectNode(null);
  }, [selectNode]);
  
  const handleNodeClick = useCallback((nodeId: string, e: React.MouseEvent) => {
    e.stopPropagation();
    selectNode(nodeId);
    
    if (e.button === 2) {
      e.preventDefault();
      const rect = canvasRef.current?.getBoundingClientRect();
      if (rect) {
        setUI({ contextMenu: { x: e.clientX, y: e.clientY, nodeId } });
      }
    }
  }, [selectNode, setUI]);
  
  const handleNodeDoubleClick = useCallback((nodeId: string, e: React.MouseEvent) => {
    e.stopPropagation();
    enterNode(nodeId);
  }, [enterNode]);
  
  const handlePanStart = useCallback((e: MouseEvent | TouchEvent) => {
    if ('button' in e) {
      if (e.button === 1 || (e.button === 0 && e.altKey)) {
        e.preventDefault();
      }
    } else if ('touches' in e) {
      e.preventDefault();
    }
  }, []);
  
  const handlePanMove = useCallback((e: MouseEvent | TouchEvent) => {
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
    
    pan(
      clientX - rect.left - rect.width / 2,
      clientY - rect.top - rect.height / 2
    );
  }, [pan]);
  
  const handleWheel = useCallback((e: WheelEvent) => {
    e.preventDefault();
    const rect = canvasRef.current?.getBoundingClientRect();
    if (!rect) return;
    
    const delta = e.deltaY > 0 ? -0.1 : 0.1;
    zoom(delta, e.clientX - rect.left, e.clientY - rect.top);
  }, [zoom]);
  
  const handleKeyDown = useCallback((e: KeyboardEvent) => {
    if (e.target instanceof HTMLInputElement || e.target instanceof HTMLTextAreaElement) return;
    
    if (e.key === ' ') {
      setUI({ isSpacePressed: true });
    }
    
    switch (e.key) {
      case 'Escape':
        if (ui.contextMenu) setUI({ contextMenu: null });
        else if (ui.activeModal) setUI({ activeModal: null });
        else if (viewport.selectedId) selectNode(null);
        else if (viewport.currentId !== 'root') exitNode();
        break;
      case 'Enter':
        if (viewport.selectedId) enterNode(viewport.selectedId);
        break;
      case 'ArrowUp':
        e.preventDefault(); exitNode(); break;
      case 'ArrowDown':
        e.preventDefault(); 
        // Could go down to first child
        break;
      case 'Home':
        e.preventDefault(); goToRoot(); break;
      case 'v':
        if (!e.metaKey && !e.ctrlKey) setUI({ activeModal: 'voice' });
        break;
      case 'r':
        if (e.metaKey || e.ctrlKey) {
          e.preventDefault();
          if (viewport.selectedId) setUI({ activeModal: 'realize' });
        }
        break;
      case 'Delete':
      case 'Backspace':
        if (viewport.selectedId && viewport.selectedId !== 'root') {
          deleteNode(viewport.selectedId);
        }
        break;
      case 'd':
        if (e.metaKey || e.ctrlKey) {
          e.preventDefault();
          // Duplicate - would need implementation
        }
        break;
    }
  }, [ui, viewport, selectNode, enterNode, exitNode, goToRoot, deleteNode, setUI]);
  
  const handleKeyUp = useCallback((e: KeyboardEvent) => {
    if (e.key === ' ') {
      setUI({ isSpacePressed: false });
    }
  }, [setUI]);
  
  useEffect(() => {
    window.addEventListener('keydown', handleKeyDown as EventListener);
    window.addEventListener('keyup', handleKeyUp as EventListener);
    return () => {
      window.removeEventListener('keydown', handleKeyDown as EventListener);
      window.removeEventListener('keyup', handleKeyUp as EventListener);
    };
  }, [handleKeyDown, handleKeyUp]);
  
  const handleEdit = useCallback((nodeId: string) => {
    // Would open inline editor
    setUI({ contextMenu: null });
  }, [setUI]);
  
  const handleDelete = useCallback((nodeId: string) => {
    if (nodeId !== 'root') deleteNode(nodeId);
    setUI({ contextMenu: null });
  }, [deleteNode, setUI]);
  
  const handleDuplicate = useCallback((nodeId: string) => {
    setUI({ contextMenu: null });
  }, [setUI]);
  
  const handleRealize = useCallback((nodeId: string) => {
    setUI({ activeModal: 'realize', contextMenu: null });
  }, [setUI]);
  
  const handleEnter = useCallback((nodeId: string) => {
    enterNode(nodeId);
    setUI({ contextMenu: null });
  }, [enterNode, setUI]);
  
  const handleAddChild = useCallback((parentId: string) => {
    setUI({ contextMenu: null });
  }, [setUI]);
  
  const handleExport = useCallback(() => {
    // Export JSON
  }, []);
  
  const handleImport = useCallback(() => {
    setUI({ activeModal: 'import' });
  }, [setUI]);
  
  const handleSettings = useCallback(() => {
    setUI({ activeModal: 'settings' });
  }, [setUI]);
  
  const handleVoiceRecord = useCallback(() => {
    setUI({ activeModal: 'voice' });
  }, [setUI]);
  
  const canGoUp = viewport.currentId !== 'root';
  const canGoDown = viewport.selectedId !== null; // simplified
  
  if (!isReady) {
    return (
      <div className="loading">
        <div className="spinner"></div>
        <p>Initializing RAJA...</p>
      </div>
    );
  }
  
  return (
    <div className="app">
      <canvas
        ref={canvasRef}
        className="main-canvas"
        onDoubleClick={handleCanvasDoubleClick}
        onClick={handleCanvasClick}
        onContextMenu={(e) => e.preventDefault()}
        onMouseDown={handlePanStart}
        onMouseMove={handlePanMove}
        onWheel={handleWheel}
        tabIndex={0}
      />
      
      <Navigator 
        viewport={viewport}
        onNavigate={(x, y) => {
          animateTo({ x, y });
        }}
      />
      
      <Toolbar
        currentNodeId={viewport.currentId}
        rootNodeId="root"
        selectedNodeId={viewport.selectedId}
        canGoUp={canGoUp}
        canGoDown={canGoDown}
        onGoRoot={goToRoot}
        onGoUp={exitNode}
        onGoDown={() => {}}
        onRealize={viewport.selectedId ? () => handleRealize(viewport.selectedId) : () => {}}
        onVoiceRecord={handleVoiceRecord}
        onExport={handleExport}
        onImport={handleImport}
        onSettings={handleSettings}
        onSearch={() => {}}
        isRecording={ui.activeModal === 'voice'}
      />
      
      {ui.contextMenu && (
        <ContextMenu
          x={ui.contextMenu.x}
          y={ui.contextMenu.y}
          nodeId={ui.contextMenu.nodeId}
          onClose={() => setUI({ contextMenu: null })}
          onEdit={handleEdit}
          onDelete={handleDelete}
          onDuplicate={handleDuplicate}
          onRealize={handleRealize}
          onEnter={handleEnter}
          onAddChild={handleAddChild}
        />
      )}
      
      {ui.activeModal === 'realize' && (
        <RealizeModal
          nodeId={viewport.selectedId || viewport.currentId}
          onClose={() => setUI({ activeModal: null })}
        />
      )}
      
      {ui.activeModal === 'voice' && (
        <VoiceRecorder
          onClose={() => setUI({ activeModal: null })}
        />
      )}
      
      {ui.activeModal === 'settings' && (
        <SettingsModal
          onClose={() => setUI({ activeModal: null })}
        />
      )}
      
      {ui.activeModal === 'import' && (
        <ImportModal
          onClose={() => setUI({ activeModal: null })}
        />
      )}
    </div>
  );
}

// Placeholder components - to be implemented
function Navigator({ viewport, onNavigate }: { viewport: Viewport; onNavigate: (x: number, y: number) => void }) {
  return (
    <div className="navigator" style={{ display: 'none' }}>
      {/* Minimap implementation */}
    </div>
  );
}

function Toolbar({ 
  currentNodeId, 
  rootNodeId, 
  selectedNodeId, 
  canGoUp, 
  canGoDown,
  onGoRoot, 
  onGoUp, 
  onGoDown, 
  onRealize, 
  onVoiceRecord, 
  onExport, 
  onImport, 
  onSettings, 
  onSearch,
  isRecording 
}: any) {
  return (
    <div className="toolbar">
      <div className="toolbar-left">
        <button onClick={onGoRoot} disabled={!canGoUp} title="Root (Home)" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M3 9l9-7 9 7v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" />
            <polyline points="9 22 9 12 15 12 15 22" />
          </svg>
        </button>
        <button onClick={onGoUp} disabled={!canGoUp} title="Up (←)" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <polyline points="17 18 11 12 17 6" />
          </svg>
        </button>
        <button onClick={onGoDown} disabled={!canGoDown} title="Down/In (→)" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <polyline points="7 6 13 12 7 18" />
          </svg>
        </button>
      </div>
      <div className="toolbar-right">
        <button onClick={onSearch} title="Search (⌘K)" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <circle cx="11" cy="11" r="8" />
            <line x1="21" y1="21" x2="16.65" y2="16.65" />
          </svg>
        </button>
        <button onClick={onVoiceRecord} className={`toolbar-btn ${isRecording ? 'recording' : ''}`} title={isRecording ? 'Stop Recording' : 'Voice Record (V)'}>
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            {isRecording ? (
              <rect x="6" y="4" width="12" height="16" rx="2" />
            ) : (
              <>
                <path d="M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3z" />
                <path d="M19 10v2a7 7 0 0 1-14 0v-2" />
                <line x1="12" y1="19" x2="12" y2="22" />
              </>
            )}
          </svg>
        </button>
        <button onClick={onRealize} className="toolbar-btn realize-btn" title="Realize - Add to Calendar">
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <rect x="3" y="4" width="18" height="18" rx="2" ry="2" />
            <line x1="16" y1="2" x2="16" y2="6" />
            <line x1="8" y1="2" x2="8" y2="6" />
            <line x1="3" y1="10" x2="21" y2="10" />
          </svg>
          <span>REALIZE</span>
        </button>
        <button onClick={onExport} title="Export JSON" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
            <polyline points="17 8 12 3 7 8" />
            <line x1="12" y1="3" x2="12" y2="15" />
          </svg>
        </button>
        <button onClick={onImport} title="Import JSON" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
            <polyline points="7 10 12 15 17 10" />
            <line x1="12" y1="15" x2="12" y2="3" />
          </svg>
        </button>
        <button onClick={onSettings} title="Settings" className="toolbar-btn">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <circle cx="12" cy="12" r="3" />
            <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z" />
          </svg>
        </button>
      </div>
    </div>
  );
}

function ContextMenu({ x, y, nodeId, onClose, onEdit, onDelete, onDuplicate, onRealize, onEnter, onAddChild }: any) {
  return (
    <div className="context-menu" style={{ left: x, top: y }}>
      <button onClick={() => { onEnter(nodeId); onClose(); }}>Enter</button>
      <button onClick={() => { onEdit(nodeId); onClose(); }}>Edit</button>
      <button onClick={() => { onAddChild(nodeId); onClose(); }}>Add Child</button>
      <button onClick={() => { onDuplicate(nodeId); onClose(); }}>Duplicate</button>
      <button onClick={() => { onRealize(nodeId); onClose(); }}>Realize</button>
      <hr />
      <button onClick={() => { onDelete(nodeId); onClose(); }} className="danger">Delete</button>
    </div>
  );
}

function RealizeModal({ nodeId, onClose }: any) {
  return (
    <div className="modal-overlay" onClick={onClose}>
      <div className="modal" onClick={(e) => e.stopPropagation()}>
        <h2>Realize Idea</h2>
        <p>Node: {nodeId}</p>
        <button onClick={onClose}>Close</button>
      </div>
    </div>
  );
}

function VoiceRecorder({ onClose }: any) {
  return (
    <div className="modal-overlay" onClick={onClose}>
      <div className="modal" onClick={(e) => e.stopPropagation()}>
        <h2>Voice Record</h2>
        <p>Coming soon - native iOS plugin</p>
        <button onClick={onClose}>Close</button>
      </div>
    </div>
  );
}

function SettingsModal({ onClose }: any) {
  return (
    <div className="modal-overlay" onClick={onClose}>
      <div className="modal" onClick={(e) => e.stopPropagation()}>
        <h2>Settings</h2>
        <button onClick={onClose}>Close</button>
      </div>
    </div>
  );
}

function ImportModal({ onClose }: any) {
  return (
    <div className="modal-overlay" onClick={onClose}>
      <div className="modal" onClick={(e) => e.stopPropagation()}>
        <h2>Import JSON</h2>
        <input type="file" accept=".json" onChange={onClose} />
        <button onClick={onClose}>Close</button>
      </div>
    </div>
  );
}

export default App;