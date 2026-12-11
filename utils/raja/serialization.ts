import type { StoredData, UserSettings, MindNode, Viewport } from '@/types/raja';
import { createRootNode } from './geometry';

const STORAGE_KEY = 'raja-mindmap-v1';
const SETTINGS_KEY = 'raja-settings-v1';

export const defaultSettings: UserSettings = {
  theme: 'dark',
  reducedMotion: false,
  autoSave: true,
  showNavigator: true,
  fontSize: 16,
  language: 'en',
};

export function loadFromStorage(): StoredData | null {
  if (typeof window === 'undefined') return null;
  try {
    const data = localStorage.getItem(STORAGE_KEY);
    if (!data) return null;
    const parsed = JSON.parse(data) as StoredData;
    if (parsed.version !== 1) return null;
    return parsed;
  } catch {
    return null;
  }
}

export function saveToStorage(data: StoredData): void {
  if (typeof window === 'undefined') return;
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(data));
  } catch (error) {
    console.error('Failed to save to localStorage:', error);
    // Try IndexedDB as fallback
    saveToIndexedDB(data);
  }
}

export function loadSettings(): UserSettings {
  if (typeof window === 'undefined') return defaultSettings;
  try {
    const data = localStorage.getItem(SETTINGS_KEY);
    if (!data) return defaultSettings;
    return { ...defaultSettings, ...JSON.parse(data) };
  } catch {
    return defaultSettings;
  }
}

export function saveSettings(settings: UserSettings): void {
  if (typeof window === 'undefined') return;
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
  } catch (error) {
    console.error('Failed to save settings:', error);
  }
}

export function createInitialData(): StoredData {
  const rootNode = createRootNode();
  return {
    version: 1,
    rootNode,
    viewport: {
      x: 0,
      y: 0,
      scale: 1,
      targetNodeId: rootNode.id,
      history: [],
    },
    settings: defaultSettings,
    lastModified: Date.now(),
  };
}

export function exportToJSON(data: StoredData): string {
  return JSON.stringify(data, null, 2);
}

export function importFromJSON(json: string): StoredData | null {
  try {
    const data = JSON.parse(json) as StoredData;
    if (data.version !== 1 || !data.rootNode) return null;
    return data;
  } catch {
    return null;
  }
}

export function downloadJSON(data: StoredData, filename: string = 'raja-mindmap.json'): void {
  const json = exportToJSON(data);
  const blob = new Blob([json], { type: 'application/json' });
  const url = URL.createObjectURL(blob);
  const link = document.createElement('a');
  link.href = url;
  link.download = filename;
  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);
  URL.revokeObjectURL(url);
}

export function handleFileImport(file: File): Promise<StoredData | null> {
  return new Promise((resolve) => {
    const reader = new FileReader();
    reader.onload = (e) => {
      const result = importFromJSON(e.target?.result as string);
      resolve(result);
    };
    reader.onerror = () => resolve(null);
    reader.readAsText(file);
  });
}

async function saveToIndexedDB(data: StoredData): Promise<void> {
  if (typeof window === 'undefined') return;
  try {
    const db = await openDB();
    const tx = db.transaction('mindmaps', 'readwrite');
    await tx.store.put(data, 'current');
    await tx.done;
  } catch (error) {
    console.error('IndexedDB save failed:', error);
  }
}

function openDB(): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open('raja-mindmap', 1);
    request.onupgradeneeded = () => {
      const db = request.result;
      if (!db.objectStoreNames.contains('mindmaps')) {
        db.createObjectStore('mindmaps');
      }
    };
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}