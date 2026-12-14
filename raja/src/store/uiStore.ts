import { create } from 'zustand';
import type { Viewport, UIState } from '../types';

interface RajaStore {
  viewport: Viewport;
  ui: UIState;
  setViewport: (updates: Partial<Viewport>) => void;
  setUI: (updates: Partial<UIState>) => void;
}

const initialViewport: Viewport = {
  x: 0,
  y: 0,
  scale: 1,
  selectedId: null,
  currentId: 'root',
};

const initialUI: UIState = {
  tool: 'select',
  activeModal: null,
  contextMenu: null,
  isSpacePressed: false,
  reducedMotion: false,
  showNavigator: true,
};

export const useUIStore = create<RajaStore>((set) => ({
  viewport: initialViewport,
  ui: initialUI,
  setViewport: (updates) => set((state) => ({ viewport: { ...state.viewport, ...updates } })),
  setUI: (updates) => set((state) => ({ ui: { ...state.ui, ...updates } })),
}));