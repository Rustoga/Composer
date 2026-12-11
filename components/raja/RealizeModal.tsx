'use client';

import { useState, useEffect, useRef } from 'react';
import type { CalendarEvent, MindNode } from '@/types/raja';
import { generateICS, downloadICS, createCalendarEventFromNode } from '@/utils/raja/ics';
import { getNodePath } from '@/utils/raja/geometry';

interface RealizeModalProps {
  node: MindNode | null;
  rootNode: MindNode;
  isOpen: boolean;
  onClose: () => void;
}

export function RealizeModal({ node, rootNode, isOpen, onClose }: RealizeModalProps) {
  const [event, setEvent] = useState<CalendarEvent | null>(null);
  const [isGenerating, setIsGenerating] = useState(false);
  const modalRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (isOpen && node) {
      const path = getNodePath(rootNode, node.id);
      const newEvent = createCalendarEventFromNode(node, path);
      setEvent(newEvent);
    } else {
      setEvent(null);
    }
  }, [isOpen, node, rootNode]);

  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape') onClose();
    };
    if (isOpen) {
      document.addEventListener('keydown', handleKeyDown);
      document.body.style.overflow = 'hidden';
    }
    return () => {
      document.removeEventListener('keydown', handleKeyDown);
      document.body.style.overflow = '';
    };
  }, [isOpen, onClose]);

  useEffect(() => {
    if (isOpen) {
      const handleClickOutside = (e: MouseEvent) => {
        if (modalRef.current && !modalRef.current.contains(e.target as Node)) {
          onClose();
        }
      };
      document.addEventListener('mousedown', handleClickOutside);
      return () => document.removeEventListener('mousedown', handleClickOutside);
    }
  }, [isOpen, onClose]);

  const handleDateChange = (field: 'start' | 'end', value: string) => {
    if (!event) return;
    const newDate = new Date(value);
    setEvent({ ...event, [field]: newDate });
  };

  const handleReminderChange = (minutes: number, checked: boolean) => {
    if (!event) return;
    const reminders = checked
      ? [...event.reminders, minutes].sort((a, b) => a - b)
      : event.reminders.filter((r) => r !== minutes);
    setEvent({ ...event, reminders });
  };

  const handleDownload = async () => {
    if (!event) return;
    setIsGenerating(true);
    try {
      downloadICS(event, `raja-${node?.text.slice(0, 30).replace(/[^a-z0-9]/gi, '-')}.ics`);
      onClose();
    } finally {
      setIsGenerating(false);
    }
  };

  const handleAddToAppleCalendar = () => {
    if (!event || !node) return;
    const icsContent = generateICS(event);
    const blob = new Blob([icsContent], { type: 'text/calendar' });
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = `raja-${node.text.slice(0, 30)}.ics`;
    link.click();
    URL.revokeObjectURL(url);
    onClose();
  };

  if (!isOpen || !event || !node) return null;

  const reminderOptions = [
    { minutes: 5, label: '5 minutes before' },
    { minutes: 15, label: '15 minutes before' },
    { minutes: 30, label: '30 minutes before' },
    { minutes: 60, label: '1 hour before' },
    { minutes: 1440, label: '1 day before' },
    { minutes: 10080, label: '1 week before' },
  ];

  return (
    <div
      className="realize-modal-overlay"
      style={{
        position: 'fixed',
        inset: 0,
        zIndex: 400,
        background: 'rgba(0, 0, 0, 0.7)',
        backdropFilter: 'blur(8px)',
        display: 'flex',
        alignItems: 'center',
        justifyContent: 'center',
        padding: '24px',
        animation: 'fadeIn 0.2s ease-out',
      }}
    >
      <div
        ref={modalRef}
        style={{
          background: 'rgba(10, 10, 10, 0.98)',
          backdropFilter: 'blur(20px)',
          border: '1px solid rgba(255, 255, 255, 0.1)',
          borderRadius: '16px',
          padding: '32px',
          width: '100%',
          maxWidth: '480px',
          maxHeight: '90vh',
          overflow: 'auto',
          boxShadow: '0 24px 64px rgba(0, 0, 0, 0.7), 0 0 0 1px rgba(255, 255, 255, 0.05)',
          fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
          animation: 'slideUp 0.3s cubic-bezier(0.5, 0, 0.5, 1)',
        }}
      >
        <div style={{ display: 'flex', alignItems: 'center', justifyContent: 'space-between', marginBottom: '24px' }}>
          <div>
            <h2 style={{ margin: 0, fontSize: '20px', fontWeight: '500', color: '#FFFFFF', letterSpacing: '-0.02em' }}>
              Realize Idea
            </h2>
            <p style={{ margin: '4px 0 0', fontSize: '13px', color: 'rgba(255,255,255,0.5)' }}>
              Add to calendar as an event
            </p>
          </div>
          <button
            onClick={onClose}
            style={{
              ...iconButtonStyle,
              padding: '8px',
            }}
            aria-label="Close"
          >
            <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
              <line x1="18" y1="6" x2="6" y2="18" />
              <line x1="6" y1="6" x2="18" y2="18" />
            </svg>
          </button>
        </div>

        <div style={{ marginBottom: '24px', padding: '16px', background: 'rgba(255,255,255,0.03)', borderRadius: '12px', border: '1px solid rgba(255,255,255,0.05)' }}>
          <div style={{ fontSize: '12px', fontWeight: '600', color: 'rgba(255,255,255,0.3)', textTransform: 'uppercase', letterSpacing: '0.5px', marginBottom: '8px' }}>
            Idea
          </div>
          <div style={{ fontSize: '18px', fontWeight: '400', color: '#FFFFFF', lineHeight: '1.4' }}>
            {node.text}
          </div>
        </div>

        <div style={{ display: 'grid', gap: '16px', marginBottom: '24px' }}>
          <div>
            <label style={{ display: 'block', fontSize: '12px', fontWeight: '500', color: 'rgba(255,255,255,0.6)', marginBottom: '8px' }}>
              Title
            </label>
            <input
              type="text"
              value={event.summary}
              onChange={(e) => setEvent({ ...event, summary: e.target.value })}
              style={{
                ...inputStyle,
                fontSize: '16px',
                fontWeight: '400',
              }}
            />
          </div>

          <div>
            <label style={{ display: 'block', fontSize: '12px', fontWeight: '500', color: 'rgba(255,255,255,0.6)', marginBottom: '8px' }}>
              Date & Time
            </label>
            <div style={{ display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '12px' }}>
              <div>
                <label style={{ display: 'block', fontSize: '11px', color: 'rgba(255,255,255,0.4)', marginBottom: '4px' }}>Start</label>
                <input
                  type="datetime-local"
                  value={event.start.toISOString().slice(0, 16)}
                  onChange={(e) => handleDateChange('start', e.target.value)}
                  style={inputStyle}
                />
              </div>
              <div>
                <label style={{ display: 'block', fontSize: '11px', color: 'rgba(255,255,255,0.4)', marginBottom: '4px' }}>End</label>
                <input
                  type="datetime-local"
                  value={event.end.toISOString().slice(0, 16)}
                  onChange={(e) => handleDateChange('end', e.target.value)}
                  style={inputStyle}
                />
              </div>
            </div>
          </div>

          <div>
            <label style={{ display: 'block', fontSize: '12px', fontWeight: '500', color: 'rgba(255,255,255,0.6)', marginBottom: '8px' }}>
              Reminders
            </label>
            <div style={{ display: 'flex', flexWrap: 'wrap', gap: '8px' }}>
              {reminderOptions.map((opt) => (
                <label key={opt.minutes} style={{ ...chipStyle, background: event.reminders.includes(opt.minutes) ? 'rgba(97, 190, 162, 0.2)' : 'rgba(255,255,255,0.05)', borderColor: event.reminders.includes(opt.minutes) ? 'rgba(97, 190, 162, 0.4)' : 'rgba(255,255,255,0.1)' }}>
                  <input
                    type="checkbox"
                    checked={event.reminders.includes(opt.minutes)}
                    onChange={(e) => handleReminderChange(opt.minutes, e.target.checked)}
                    style={{ width: '14px', height: '14px', accentColor: '#61BEA2', cursor: 'pointer' }}
                  />
                  <span style={{ fontSize: '12px', color: event.reminders.includes(opt.minutes) ? '#61BEA2' : 'rgba(255,255,255,0.7)' }}>
                    {opt.label}
                  </span>
                </label>
              ))}
            </div>
          </div>

          <div>
            <label style={{ display: 'block', fontSize: '12px', fontWeight: '500', color: 'rgba(255,255,255,0.6)', marginBottom: '8px' }}>
              Description
            </label>
            <textarea
              value={event.description}
              onChange={(e) => setEvent({ ...event, description: e.target.value })}
              rows={4}
              style={{
                ...inputStyle,
                fontSize: '13px',
                lineHeight: '1.5',
                resize: 'vertical',
                minHeight: '100px',
                fontFamily: 'inherit',
              }}
            />
          </div>
        </div>

        <div style={{ display: 'flex', gap: '12px', justifyContent: 'flex-end' }}>
          <button onClick={onClose} style={{ ...buttonStyle, background: 'transparent', borderColor: 'rgba(255,255,255,0.1)', color: 'rgba(255,255,255,0.7)' }}>
            Cancel
          </button>
          <button onClick={handleAddToAppleCalendar} style={{ ...buttonStyle, background: 'rgba(97, 190, 162, 0.1)', borderColor: 'rgba(97, 190, 162, 0.3)', color: '#61BEA2' }}>
            Save as .ics
          </button>
          <button onClick={handleDownload} disabled={isGenerating} style={{ ...buttonStyle, background: '#61BEA2', borderColor: '#61BEA2', color: '#000' }}>
            {isGenerating ? 'Generating…' : 'Add to Calendar'}
          </button>
        </div>
      </div>
    </div>
  );
}

const inputStyle: React.CSSProperties = {
  width: '100%',
  padding: '12px 14px',
  borderRadius: '10px',
  background: 'rgba(255,255,255,0.03)',
  border: '1px solid rgba(255,255,255,0.1)',
  color: '#FFFFFF',
  fontFamily: 'inherit',
  fontSize: '14px',
  outline: 'none',
  transition: 'border-color 0.2s, box-shadow 0.2s',
  boxSizing: 'border-box',
};

const buttonStyle: React.CSSProperties = {
  padding: '12px 20px',
  borderRadius: '10px',
  border: '1px solid transparent',
  fontSize: '14px',
  fontWeight: '500',
  fontFamily: 'inherit',
  cursor: 'pointer',
  transition: 'all 0.2s ease',
};

const iconButtonStyle: React.CSSProperties = {
  display: 'flex',
  alignItems: 'center',
  justifyContent: 'center',
  width: '36px',
  height: '36px',
  borderRadius: '10px',
  background: 'rgba(255,255,255,0.05)',
  border: '1px solid transparent',
  color: 'rgba(255,255,255,0.6)',
  cursor: 'pointer',
  transition: 'all 0.2s ease',
};

const chipStyle: React.CSSProperties = {
  display: 'flex',
  alignItems: 'center',
  gap: '8px',
  padding: '8px 12px',
  borderRadius: '8px',
  border: '1px solid',
  cursor: 'pointer',
  transition: 'all 0.2s ease',
};

const styleSheet = `
  @keyframes fadeIn {
    from { opacity: 0; }
    to { opacity: 1; }
  }
  @keyframes slideUp {
    from { opacity: 0; transform: translateY(20px) scale(0.96); }
    to { opacity: 1; transform: translateY(0) scale(1); }
  }
  .realize-modal-overlay input:focus, .realize-modal-overlay textarea:focus {
    border-color: #61BEA2 !important;
    box-shadow: 0 0 0 3px rgba(97, 190, 162, 0.2) !important;
  }
  .realize-modal-overlay button:hover {
    transform: translateY(-1px);
  }
  .realize-modal-overlay button:active {
    transform: translateY(0);
  }
  .realize-modal-overlay button:disabled {
    opacity: 0.6;
    cursor: not-allowed;
    transform: none;
  }
`;

if (typeof document !== 'undefined' && !document.getElementById('realize-modal-styles')) {
  const style = document.createElement('style');
  style.id = 'realize-modal-styles';
  style.textContent = styleSheet;
  document.head.appendChild(style);
}