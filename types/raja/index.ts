export interface MindNode {
  id: string;
  text: string;
  x: number;
  y: number;
  width: number;
  height: number;
  children: MindNode[];
  parentId: string | null;
  depth: number;
  createdAt: number;
  updatedAt: number;
  style?: NodeStyle;
  metadata?: NodeMetadata;
}

export interface NodeStyle {
  color?: string;
  fontSize?: number;
  fontWeight?: string;
  opacity?: number;
  glowColor?: string;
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

export interface Viewport {
  x: number;
  y: number;
  scale: number;
  targetNodeId: string | null;
  history: ViewportSnapshot[];
}

export interface ViewportSnapshot {
  x: number;
  y: number;
  scale: number;
  targetNodeId: string | null;
  timestamp: number;
}

export interface NavigatorState {
  visible: boolean;
  width: number;
  height: number;
  viewportRect: { x: number; y: number; width: number; height: number };
  dragActive: boolean;
}

export interface UserSettings {
  theme: 'dark' | 'light' | 'sepia';
  reducedMotion: boolean;
  autoSave: boolean;
  showNavigator: boolean;
  fontSize: number;
  language: string;
}

export interface StoredData {
  version: number;
  rootNode: MindNode;
  viewport: Viewport;
  settings: UserSettings;
  lastModified: number;
}

export type MindMapAction =
  | { type: 'CREATE_NODE'; payload: { parentId: string | null; x: number; y: number; text?: string } }
  | { type: 'UPDATE_NODE'; payload: { id: string; updates: Partial<MindNode> } }
  | { type: 'DELETE_NODE'; payload: { id: string } }
  | { type: 'ENTER_NODE'; payload: { nodeId: string } }
  | { type: 'EXIT_NODE'; payload: undefined }
  | { type: 'SET_VIEWPORT'; payload: Partial<Viewport> }
  | { type: 'PUSH_HISTORY'; payload: ViewportSnapshot }
  | { type: 'GO_BACK'; payload: undefined }
  | { type: 'GO_FORWARD'; payload: undefined }
  | { type: 'SET_SELECTED_NODE'; payload: { nodeId: string | null } }
  | { type: 'LOAD_DATA'; payload: StoredData }
  | { type: 'SET_SETTINGS'; payload: Partial<UserSettings> }
  | { type: 'UNDO'; payload: undefined }
  | { type: 'REDO'; payload: undefined };

export interface MindMapState {
  rootNode: MindNode;
  currentNodeId: string;
  viewport: Viewport;
  selectedNodeId: string | null;
  settings: UserSettings;
  history: ViewportSnapshot[];
  historyIndex: number;
  isAnimating: boolean;
  editMode: { nodeId: string | null; text: string };
}