'use client';

import { useEffect, useRef } from 'react';
import type { MindNode } from '@/types/raja';

interface ContextMenuProps {
  x: number;
  y: number;
  node: MindNode | null;
  isOpen: boolean;
  onClose: () => void;
  onEdit: (node: MindNode) => void;
  onDelete: (node: MindNode) => void;
  onDuplicate: (node: MindNode) => void;
  onRealize: (node: MindNode) => void;
  onEnter: (node: MindNode) => void;
  onAddChild: (parentId: string) => void;
}

export function ContextMenu({
  x,
  y,
  node,
  isOpen,
  onClose,
  onEdit,
  onDelete,
  onDuplicate,
  onRealize,
  onEnter,
  onAddChild,
}: ContextMenuProps) {
  const menuRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    const handleClickOutside = (e: MouseEvent) => {
      if (menuRef.current && !menuRef.current.contains(e.target as Node)) {
        onClose();
      }
    };

    if (isOpen) {
      document.addEventListener('mousedown', handleClickOutside);
    }
    return () => document.removeEventListener('mousedown', handleClickOutside);
  }, [isOpen, onClose]);

  useEffect(() => {
    if (isOpen) {
      const handleKeyDown = (e: KeyboardEvent) => {
        if (e.key === 'Escape') onClose();
      };
      document.addEventListener('keydown', handleKeyDown);
      return () => document.removeEventListener('keydown', handleKeyDown);
    }
  }, [isOpen, onClose]);

  if (!isOpen || !node) return null;

  const items = [
    { label: 'Enter', icon: EnterIcon, action: () => { onEnter(node); onClose(); }, shortcut: '→' },
    { label: 'Edit', icon: EditIcon, action: () => { onEdit(node); onClose(); }, shortcut: '⏎' },
    { label: 'Add Child', icon: AddIcon, action: () => { onAddChild(node.id); onClose(); }, shortcut: '⌘+' },
    { label: 'Duplicate', icon: DuplicateIcon, action: () => { onDuplicate(node); onClose(); }, shortcut: '⌘D' },
    { label: 'Realize', icon: CalendarIcon, action: () => { onRealize(node); onClose(); }, shortcut: '⌘R' },
    { type: 'separator' as const },
    { label: 'Delete', icon: DeleteIcon, action: () => { onDelete(node); onClose(); }, shortcut: '⌫', danger: true },
  ];

  return (
    <div
      ref={menuRef}
      style={{
        position: 'fixed',
        left: x,
        top: y,
        zIndex: 300,
        background: 'rgba(10, 10, 10, 0.98)',
        backdropFilter: 'blur(20px)',
        border: '1px solid rgba(255, 255, 255, 0.1)',
        borderRadius: '12px',
        padding: '8px',
        minWidth: '200px',
        boxShadow: '0 16px 48px rgba(0, 0, 0, 0.6), 0 0 0 1px rgba(255, 255, 255, 0.05)',
        fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
        animation: 'fadeIn 0.15s ease-out',
      }}
    >
      <div
        style={{
          padding: '8px 12px',
          marginBottom: '8px',
          borderBottom: '1px solid rgba(255,255,255,0.05)',
          fontSize: '11px',
          fontWeight: '600',
          letterSpacing: '0.5px',
          textTransform: 'uppercase',
          color: 'rgba(255,255,255,0.4)',
        }}
      >
        {node.text.length > 30 ? node.text.slice(0, 30) + '…' : node.text}
      </div>
      {items.map((item, i) => 
        item.type === 'separator' ? (
          <div key={i} style={{ height: 1, background: 'rgba(255,255,255,0.05)', margin: '8px 0' }} />
        ) : (
          <button
            key={i}
            onClick={item.action}
            style={{
              ...menuItemStyle,
              color: item.danger ? '#FF3C3C' : 'rgba(255,255,255,0.9)',
              background: item.danger ? 'rgba(255, 60, 60, 0.1)' : 'transparent',
            }}
            onMouseEnter={(e) => {
              e.currentTarget.style.background = item.danger 
                ? 'rgba(255, 60, 60, 0.2)' 
                : 'rgba(255,255,255,0.08)';
            }}
            onMouseLeave={(e) => {
              e.currentTarget.style.background = item.danger 
                ? 'rgba(255, 60, 60, 0.1)' 
                : 'transparent';
            }}
          >
            <span style={{ display: 'flex', alignItems: 'center', gap: '10px' }}>
              {item.icon}
              <span style={{ fontSize: '14px', fontWeight: '400' }}>{item.label}</span>
            </span>
            <span style={{ fontSize: '11px', color: 'rgba(255,255,255,0.3)', fontFamily: 'monospace' }}>
              {item.shortcut}
            </span>
          </button>
        )
      )}
    </div>
  );
}

const menuItemStyle: React.CSSProperties = {
  display: 'flex',
  alignItems: 'center',
  justifyContent: 'space-between',
  width: '100%',
  padding: '10px 12px',
  borderRadius: '8px',
  border: 'none',
  background: 'transparent',
  cursor: 'pointer',
  fontFamily: 'inherit',
  transition: 'background 0.15s ease',
};

const styleSheet = `
  @keyframes fadeIn {
    from { opacity: 0; transform: translateY(-4px); }
    to { opacity: 1; transform: translateY(0); }
  }
`;

if (typeof document !== 'undefined' && !document.getElementById('context-menu-styles')) {
  const style = document.createElement('style');
  style.id = 'context-menu-styles';
  style.textContent = styleSheet;
  document.head.appendChild(style);
}

function EnterIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <polyline points="7 6 13 12 7 18" />
    </svg>
  );
}

function EditIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <path d="M11 4H4a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14a2 2 0 0 0 2-2v-7" />
      <path d="M18.5 2.5a2.121 2.121 0 0 1 3 3L12 15l-4 1 1-4 9.5-9.5z" />
    </svg>
  );
}

function AddIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <line x1="12" y1="5" x2="12" y2="19" />
      <line x1="5" y1="12" x2="19" y2="12" />
    </svg>
  );
}

function DuplicateIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <rect x="9" y="9" width="13" height="13" rx="2" ry="2" />
      <path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1" />
    </svg>
  );
}

function CalendarIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <rect x="3" y="4" width="18" height="18" rx="2" ry="2" />
      <line x1="16" y1="2" x2="16" y2="6" />
      <line x1="8" y1="2" x2="8" y2="6" />
      <line x1="3" y1="10" x2="21" y2="10" />
    </svg>
  );
}

function DeleteIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2" style={{ flexShrink: 0 }}>
      <polyline points="3 6 5 6 21 6" />
      <path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6m3 0V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2" />
    </svg>
  );
}