'use client';

import { useState } from 'react';
import type { MindNode } from '@/types/raja';

interface ToolbarProps {
  currentNode: MindNode;
  rootNode: MindNode;
  selectedNode: MindNode | null;
  canGoUp: boolean;
  canGoDown: boolean;
  onGoRoot: () => void;
  onGoUp: () => void;
  onGoDown: () => void;
  onRealize: (node: MindNode) => void;
  onVoiceRecord: () => void;
  onExport: () => void;
  onImport: () => void;
  onSettings: () => void;
  onSearch: () => void;
  isRecording: boolean;
}

export function Toolbar({
  currentNode,
  rootNode,
  selectedNode,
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
  isRecording,
}: ToolbarProps) {
  const [showPath, setShowPath] = useState(false);

  const getPath = (node: MindNode): string[] => {
    const path: string[] = [];
    let current: MindNode | null = node;
    while (current) {
      path.unshift(current.text);
      current = current.parentId ? null : null;
    }
    return path;
  };

  const path = getPath(currentNode);

  return (
    <div
      style={{
        position: 'fixed',
        top: 0,
        left: 0,
        right: 0,
        height: '64px',
        zIndex: 200,
        background: 'rgba(0, 0, 0, 0.9)',
        backdropFilter: 'blur(20px)',
        borderBottom: '1px solid rgba(255, 255, 255, 0.05)',
        display: 'flex',
        alignItems: 'center',
        justifyContent: 'space-between',
        padding: '0 24px',
        fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
      }}
    >
      <div style={{ display: 'flex', alignItems: 'center', gap: '16px' }}>
        <button
          onClick={onGoRoot}
          disabled={currentNode.id === rootNode.id}
          style={{
            ...buttonStyle,
            opacity: currentNode.id === rootNode.id ? 0.3 : 1,
            cursor: currentNode.id === rootNode.id ? 'not-allowed' : 'pointer',
          }}
          title="Go to Root (Home)"
          aria-label="Go to Root"
        >
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M3 9l9-7 9 7v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" />
            <polyline points="9 22 9 12 15 12 15 22" />
          </svg>
        </button>

        <button
          onClick={onGoUp}
          disabled={!canGoUp}
          style={{
            ...buttonStyle,
            opacity: canGoUp ? 1 : 0.3,
            cursor: canGoUp ? 'pointer' : 'not-allowed',
          }}
          title="Go Up One Level (←)"
          aria-label="Go Up"
        >
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <polyline points="17 18 11 12 17 6" />
          </svg>
        </button>

        <button
          onClick={onGoDown}
          disabled={!canGoDown}
          style={{
            ...buttonStyle,
            opacity: canGoDown ? 1 : 0.3,
            cursor: canGoDown ? 'pointer' : 'not-allowed',
          }}
          title="Go Down/In (→)"
          aria-label="Go Down"
        >
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <polyline points="7 6 13 12 7 18" />
          </svg>
        </button>

        <div style={{ width: 1, height: '24px', background: 'rgba(255,255,255,0.1)' }} />

        <button
          onClick={() => setShowPath(!showPath)}
          style={{
            ...buttonStyle,
            padding: '8px 12px',
            borderRadius: '8px',
            background: 'rgba(255,255,255,0.05)',
          }}
          title="Show Path"
        >
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <polyline points="3 9 12 2 21 9" />
            <path d="M21 22V9" />
            <path d="M3 22V9" />
            <path d="M12 2v20" />
          </svg>
        </button>

        {showPath && (
          <div
            style={{
              position: 'absolute',
              top: '64px',
              left: '24px',
              background: 'rgba(0, 0, 0, 0.95)',
              backdropFilter: 'blur(20px)',
              border: '1px solid rgba(255,255,255,0.1)',
              borderRadius: '12px',
              padding: '12px 16px',
              zIndex: 201,
              minWidth: '200px',
              maxWidth: '400px',
              boxShadow: '0 8px 32px rgba(0,0,0,0.5)',
            }}
          >
            <div style={{ display: 'flex', flexDirection: 'column', gap: '4px' }}>
              {path.map((segment, i) => (
                <div
                  key={i}
                  style={{
                    display: 'flex',
                    alignItems: 'center',
                    gap: '8px',
                    color: i === path.length - 1 ? '#FFFFFF' : 'rgba(255,255,255,0.6)',
                    fontSize: '14px',
                    fontWeight: i === path.length - 1 ? '500' : '300',
                  }}
                >
                  {i > 0 && (
                    <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ opacity: 0.4 }}>
                      <polyline points="7 6 13 12 7 18" />
                    </svg>
                  )}
                  <span>{segment}</span>
                </div>
              ))}
            </div>
          </div>
        )}
      </div>

      <div style={{ display: 'flex', alignItems: 'center', gap: '8px' }}>
        <button
          onClick={onSearch}
          style={buttonStyle}
          title="Search (⌘K)"
          aria-label="Search"
        >
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <circle cx="11" cy="11" r="8" />
            <line x1="21" y1="21" x2="16.65" y2="16.65" />
          </svg>
        </button>

        <button
          onClick={onVoiceRecord}
          style={{
            ...buttonStyle,
            background: isRecording ? 'rgba(255, 60, 60, 0.2)' : 'transparent',
            borderColor: isRecording ? 'rgba(255, 60, 60, 0.5)' : 'transparent',
            animation: isRecording ? 'pulse 1s infinite' : 'none',
          }}
          title={isRecording ? 'Stop Recording' : 'Voice Record (V)'}
          aria-label={isRecording ? 'Stop Recording' : 'Start Voice Recording'}
        >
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

        <button
          onClick={() => onRealize(selectedNode || currentNode)}
          style={{
            ...buttonStyle,
            background: 'rgba(97, 190, 162, 0.1)',
            borderColor: 'rgba(97, 190, 162, 0.3)',
            padding: '8px 14px',
            gap: '8px',
          }}
          title="Realize - Add to Calendar"
          aria-label="Realize - Add to Calendar"
        >
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <rect x="3" y="4" width="18" height="18" rx="2" ry="2" />
            <line x1="16" y1="2" x2="16" y2="6" />
            <line x1="8" y1="2" x2="8" y2="6" />
            <line x1="3" y1="10" x2="21" y2="10" />
          </svg>
          <span style={{ fontSize: '13px', fontWeight: '500', letterSpacing: '0.5px' }}>REALIZE</span>
        </button>

        <div style={{ width: 1, height: '24px', background: 'rgba(255,255,255,0.1)' }} />

        <button onClick={onExport} style={buttonStyle} title="Export JSON" aria-label="Export">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
            <polyline points="17 8 12 3 7 8" />
            <line x1="12" y1="3" x2="12" y2="15" />
          </svg>
        </button>

        <button onClick={onImport} style={buttonStyle} title="Import JSON" aria-label="Import">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4" />
            <polyline points="7 10 12 15 17 10" />
            <line x1="12" y1="15" x2="12" y2="3" />
          </svg>
        </button>

        <button onClick={onSettings} style={buttonStyle} title="Settings" aria-label="Settings">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
            <circle cx="12" cy="12" r="3" />
            <path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z" />
          </svg>
        </button>
      </div>
    </div>
  );
}

const buttonStyle: React.CSSProperties = {
  display: 'flex',
  alignItems: 'center',
  justifyContent: 'center',
  width: '40px',
  height: '40px',
  borderRadius: '10px',
  background: 'transparent',
  border: '1px solid transparent',
  color: 'rgba(255, 255, 255, 0.7)',
  cursor: 'pointer',
  transition: 'all 0.2s ease',
  padding: 0,
};

const styleSheet = `
  @keyframes pulse {
    0%, 100% { opacity: 1; transform: scale(1); }
    50% { opacity: 0.6; transform: scale(1.05); }
  }
`;

if (typeof document !== 'undefined' && !document.getElementById('toolbar-styles')) {
  const style = document.createElement('style');
  style.id = 'toolbar-styles';
  style.textContent = styleSheet;
  document.head.appendChild(style);
}