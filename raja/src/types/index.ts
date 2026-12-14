import * as Y from 'yjs';

export interface Viewport {
  x: number;
  y: number;
  scale: number;
  selectedId: string | null;
  currentId: string;
}

export interface NodeStyle {
  color: string;
  fontSize: number;
  fontWeight: string;
  glowColor: string;
}

export interface NodeMetadata {
  isCalendarEvent?: boolean;
  calendarData?: CalendarEvent;
  voiceNoteId?: string;
  tags?: string[];
  completed?: boolean;
}

export interface CalendarEvent {
  summary: string;
  description: string;
  location?: string;
  start: Date;
  end: Date;
  reminders: number[];
  url?: string;
}

export interface MindNodeData {
  id: string;
  text: string;
  x: number;
  y: number;
  width: number;
  height: number;
  parentId: string | null;
  depth: number;
  style: NodeStyle;
  metadata: NodeMetadata;
  createdAt: number;
  updatedAt: number;
}

export type MindNodeYMap = Y.Map<unknown> & {
  get(key: 'id'): string;
  get(key: 'text'): Y.Text;
  get(key: 'x'): number;
  get(key: 'y'): number;
  get(key: 'width'): number;
  get(key: 'height'): number;
  get(key: 'parentId'): string | null;
  get(key: 'depth'): number;
  get(key: 'style'): Y.Map<unknown>;
  get(key: 'metadata'): Y.Map<unknown>;
  get(key: 'createdAt'): number;
  get(key: 'updatedAt'): number;
  get(key: 'children'): Y.Array<string>;
};

export interface SpatialNode extends MindNodeData {
  minX: number;
  minY: number;
  maxX: number;
  maxY: number;
  children: string[];
}

export interface UIState {
  tool: 'select' | 'pan' | 'create';
  activeModal: 'realize' | 'voice' | 'settings' | 'search' | 'import' | null;
  contextMenu: { x: number; y: number; nodeId: string } | null;
  isSpacePressed: boolean;
  reducedMotion: boolean;
  showNavigator: boolean;
}

export type Tool = UIState['tool'];