# Raja - Zoomable Mind Mapping Platform
## Architecture & Implementation Plan

### Vision
A calm, aesthetically pleasing, consciousness-linked zoomable mind mapping platform that feels like "levitating inwards of ideas" - designed for ADHD minds to visualize, organize, and reduce clutter.

---

## 1. Core Concept: Fractal Zoomable Universe

### Mental Model
```
ROOT (Universe)
├── MUSIC (Constellation)
│   ├── ALBUMS (Cluster)
│   │   ├── METAL (Nebula)
│   │   │   ├── Track 1 (Star)
│   │   │   └── Track 2 (Star)
│   │   ├── INDIE (Nebula)
│   │   └── FOLK (Nebula)
│   └── PLAYLISTS (Cluster)
├── READING (Constellation)
│   ├── PHYSICAL BOOKS (Cluster)
│   │   └── ADLIBRIS (Nebula)
│   │       └── Carl Jung Book XY (Star)
│   └── EBOOKS (Cluster)
└── PROJECTS (Constellation)
```

### Key Principles
- **Each node is a container** - can be entered/zoomed into
- **Infinite depth** - fractal-like nesting
- **Parallel siblings** - multiple nodes at same level within a parent
- **Context preservation** - always know where you are via navigator
- **Calm aesthetics** - black background, white glowing lines, breathe animations

---

## 2. Technical Architecture

### 2.1 Technology Stack
```
Frontend: Next.js 13.5.5 + React 18 + TypeScript
Rendering: HTML5 Canvas (high performance, like Prezi)
State: React Context + useReducer (single source of truth)
Persistence: localStorage (primary) + IndexedDB (large data) + optional Supabase/Firebase
Voice: Web Speech API (iPhone Safari supported) + MediaRecorder API
Calendar: ICS file generation (client-side)
Build: Static export for rudolfwesterholm.com/raja
```

### 2.2 Data Structures

```typescript
// Core Node Structure
interface MindNode {
  id: string;                    // UUID
  text: string;                  // Node content
  x: number;                     // Position in parent's coordinate space
  y: number;
  width: number;                 // Bounding box
  height: number;
  children: MindNode[];          // Child nodes (empty = leaf)
  parentId: string | null;       // Parent reference
  depth: number;                 // Nesting level (0 = root)
  createdAt: number;             // Timestamp
  updatedAt: number;
  style?: NodeStyle;             // Optional styling
  metadata?: NodeMetadata;       // Extensible
}

interface NodeStyle {
  color?: string;                // Glow color
  fontSize?: number;
  fontWeight?: string;
  opacity?: number;
}

interface NodeMetadata {
  isCalendarEvent?: boolean;     // For "Realize" feature
  calendarData?: CalendarEvent;  // ICS data
  voiceNoteId?: string;          // Reference to audio blob
  tags?: string[];
  completed?: boolean;
}

// Viewport State
interface Viewport {
  x: number;                     // World coordinates of viewport center
  y: number;
  scale: number;                 // Zoom level (0.1 - 10)
  targetNodeId: string | null;   // Currently focused/entered node
  history: ViewportSnapshot[];   // For back/forward navigation
}

interface ViewportSnapshot {
  x: number;
  y: number;
  scale: number;
  targetNodeId: string | null;
  timestamp: number;
}

// Navigator/Minimap State
interface NavigatorState {
  visible: boolean;
  width: number;
  height: number;
  viewportRect: { x: number; y: number; width: number; height: number };
  dragActive: boolean;
}
```

### 2.3 Coordinate Systems

```
World Space (Infinite Canvas)
├── Root Node at (0, 0) - centered
├── Child nodes positioned relative to parent
└── Each node has its own local coordinate system

Screen Space (Viewport)
├── Canvas element (full viewport)
├── Transform: translate(-viewport.x, -viewport.y) * scale
└── Navigator: scaled-down world view with viewport indicator
```

---

## 3. Core Features Implementation

### 3.1 Canvas Rendering Engine (Like Prezi)

**Key Insights from Prezi Research:**
- Canvas-based rendering (not DOM) for performance
- Custom text rendering for consistency across browsers
- Bitmap caching for complex subtrees
- Smooth zoom/pan with easing
- Viewport culling (only render visible nodes)

**Implementation:**
```typescript
class CanvasRenderer {
  canvas: HTMLCanvasElement;
  ctx: CanvasRenderingContext2D;
  viewport: Viewport;
  nodeCache: Map<string, OffscreenCanvas>; // Bitmap cache
  
  render(nodes: MindNode[], viewport: Viewport) {
    // 1. Clear
    // 2. Apply transform
    // 3. Cull invisible nodes
    // 4. Render connections (lines) first
    // 5. Render nodes (text + glow)
    // 6. Render selection/highlight
    // 7. Render navigator overlay
  }
  
  // Smooth zoom to node
  animateToNode(node: MindNode, duration: number = 800) {
    // Easing: cubic-bezier(0.5, 0, 0.5, 1) - like Apple Watch breathe
  }
}
```

### 3.2 Node Interactions

| Action | Behavior |
|--------|----------|
| Double-click empty space | Create new node at world position |
| Click node | Select node (show glow) |
| Double-click node | **Enter/Zoom into node** (becomes new root context) |
| Right-click node | Context menu (edit, delete, realize, duplicate) |
| Drag node | Move within parent |
| Drag canvas (middle mouse / two-finger) | Pan |
| Scroll / pinch | Zoom in/out |
| Enter key (selected) | Edit text inline |
| Escape | Deselect / go up one level |

### 3.3 Navigator (Photoshop-style)

```typescript
// Right-side minimap showing entire tree
// Viewport indicator (red rectangle) shows current view
// Click/drag on minimap -> instant navigation
// Auto-hide on mobile, show on hover/desktop
```

### 3.4 Navigation Controls (Top Bar)

```
[🏠 Root] [⬆ Up] [⬇ Down/In] [🔍 Search] [⚙️ Settings]
```

- **Root**: Instant animate to root node (depth 0)
- **Up**: Go to parent of current focus node
- **Down/In**: Enter first child of selected node (or create if none)

### 3.5 "Realize" - ICS Calendar Export

```typescript
interface CalendarEvent {
  summary: string;           // Node text
  description: string;       // Full path + children
  location?: string;
  start: Date;               // User picks date/time
  end: Date;
  reminders: number[];       // Minutes before
  url?: string;              // Link back to this node
}

function generateICS(event: CalendarEvent): string {
  // RFC 5545 format
  // Download as .ics file
}
```

**UI Flow:**
1. Click "Realize" button on node (or right-click menu)
2. Modal: Pick date/time, duration, reminders
3. Generate .ics file → download
4. On iPhone: Opens in Calendar app directly

### 3.6 Voice Recording (iPhone)

```typescript
// Web Speech API for speech-to-text
// MediaRecorder API for audio capture
// Flow:
// 1. Hold "🎤 Record" button (or long-press node)
// 2. Record audio → send to Speech Recognition
// 3. Create nodes from transcribed text
// 4. Optionally attach audio blob to node metadata
```

---

## 4. Aesthetics & Animations

### 4.1 Color Scheme
```
Background: #000000 (pure black)
Primary Glow: #FFFFFF (white) with opacity variations
Secondary Glow: #61BEA2 (breathe green) - for active/entered nodes
Accent Glow: #529CA0 (breathe blue) - for connections
Text: #FFFFFF / #CCCCCC / #888888 (hierarchy)
Selection: #FFFFFF with strong glow
```

### 4.2 Breathe Animation (Apple Watch Style)

```css
/* Applied to: node glow pulse, connection flow, navigator indicator */
@keyframes breathe {
  0% { transform: scale(0.95); opacity: 0.6; }
  50% { transform: scale(1.02); opacity: 1; }
  100% { transform: scale(0.95); opacity: 0.6; }
}

/* Node entrance */
@keyframes nodeBirth {
  0% { transform: scale(0); opacity: 0; }
  100% { transform: scale(1); opacity: 1; }
}

/* Zoom transition */
@keyframes zoomIn {
  0% { transform: scale(1); }
  100% { transform: scale(var(--target-scale)); }
}
```

### 4.3 Visual Effects
- **Glow lines**: Canvas `shadowBlur` + `shadowColor` for connections
- **Node aura**: Radial gradient behind text
- **Depth cueing**: Nodes at deeper levels slightly dimmer/smaller
- **Connection curves**: Bezier curves with glow
- **Minimap**: Simplified dots/lines, viewport rect with breathe pulse

---

## 5. Persistence Strategy

### 5.1 Local Storage (Primary)
```typescript
// Single JSON blob in localStorage
const STORAGE_KEY = 'raja-mindmap-v1';

interface StoredData {
  version: number;
  rootNode: MindNode;
  viewport: Viewport;
  settings: UserSettings;
  lastModified: number;
}

// Auto-save on every change (debounced 500ms)
// Load on init
// Export/Import JSON for backup
```

### 5.2 IndexedDB (Large Data)
- For audio blobs (voice notes)
- For large mind maps (>5MB)
- Using `idb` library

### 5.3 Optional Cloud Sync (Future)
- Supabase / Firebase for cross-device sync
- CRDT (Yjs) for collaborative editing
- End-to-end encryption for privacy

---

## 6. Mobile/Responsive Considerations

### 6.1 iPhone Safari Specifics
- Touch events: `touchstart`, `touchmove`, `touchend`
- Pinch zoom: `gesturechange` or manual calculation
- Voice: `webkitSpeechRecognition` (Safari support)
- Audio: `MediaRecorder` with `audio/webm` or `audio/mp4`
- PWA: Add to Home Screen manifest
- Viewport: `viewport-fit=cover` for notch support

### 6.2 Responsive Layout
```
Desktop: Canvas (70%) + Navigator (30% right)
Tablet:  Canvas (100%) + Navigator (toggle button)
Mobile:  Canvas (100%) + Navigator (bottom sheet)
```

---

## 7. File Structure

```
/Users/shind/Documents/GitHub/Composer/
├── pages/
│   └── raja/
│       ├── index.tsx              # Main entry point
│       ├── components/
│       │   ├── CanvasRenderer.tsx # Core canvas logic
│       │   ├── Navigator.tsx      # Minimap
│       │   ├── Toolbar.tsx        # Navigation controls
│       │   ├── NodeEditor.tsx     # Inline text editing
│       │   ├── ContextMenu.tsx    # Right-click menu
│       │   ├── RealizeModal.tsx   # ICS calendar export
│       │   ├── VoiceRecorder.tsx  # Speech-to-text
│       │   └── BreatheAnimation.tsx # CSS animations
│       ├── hooks/
│       │   ├── useMindMap.ts      # State management
│       │   ├── useViewport.ts     # Zoom/pan logic
│       │   ├── usePersistence.ts  # localStorage/IndexedDB
│       │   └── useVoice.ts        # Speech recognition
│       ├── utils/
│       │   ├── geometry.ts        # Coordinate transforms
│       │   ├── ics.ts             # ICS generation
│       │   ├── uuid.ts            # UUID generation
│       │   └── serialization.ts   # Save/load
│       ├── styles/
│       │   └── raja.css           # All styles + animations
│       └── types/
│           └── index.ts           # TypeScript types
├── public/
│   └── raja/
│       ├── manifest.json          # PWA manifest
│       └── sw.js                  # Service worker (optional)
```

---

## 8. Implementation Phases

### Phase 1: Foundation (Week 1)
- [ ] Project setup: types, basic state, persistence
- [ ] Canvas renderer: basic node rendering, zoom/pan
- [ ] Data model: create/read/update/delete nodes
- [ ] Double-click to create node

### Phase 2: Navigation & Structure (Week 1-2)
- [ ] Enter node (zoom into children)
- [ ] Navigator/minimap
- [ ] Toolbar: Root, Up, Down buttons
- [ ] Breadcrumbs/path display

### Phase 3: Polish & Aesthetics (Week 2)
- [ ] Glow effects, breathe animations
- [ ] Connection lines with curves
- [ ] Node entrance/exit animations
- [ ] Smooth zoom transitions (cubic-bezier)

### Phase 4: Advanced Features (Week 2-3)
- [ ] Inline text editing
- [ ] Context menu (edit, delete, duplicate, realize)
- [ ] ICS calendar export (Realize)
- [ ] Voice recording + speech-to-text
- [ ] Keyboard shortcuts

### Phase 5: Mobile & Deploy (Week 3)
- [ ] Touch gestures (pan, pinch, tap)
- [ ] iPhone voice support
- [ ] PWA manifest
- [ ] Deploy to /raja route
- [ ] Test cross-device

---

## 9. Key Algorithms

### 9.1 Auto-Layout (Force-Directed for Siblings)
```typescript
function layoutChildren(parent: MindNode, children: MindNode[]) {
  // Circular or grid layout for immediate children
  // Radius based on child count
  // Prevent overlap with padding
}
```

### 9.2 Viewport Culling
```typescript
function getVisibleNodes(nodes: MindNode[], viewport: Viewport): MindNode[] {
  const screenBounds = getScreenBounds(viewport);
  return nodes.filter(node => 
    node.x + node.width > screenBounds.left &&
    node.x < screenBounds.right &&
    node.y + node.height > screenBounds.top &&
    node.y < screenBounds.bottom
  );
}
```

### 9.3 Smooth Zoom Animation
```typescript
function animateZoom(from: Viewport, to: Viewport, duration: number) {
  const start = performance.now();
  function step(now: number) {
    const progress = Math.min((now - start) / duration, 1);
    const eased = easeInOutCubic(progress); // cubic-bezier(0.5, 0, 0.5, 1)
    viewport.x = lerp(from.x, to.x, eased);
    viewport.y = lerp(from.y, to.y, eased);
    viewport.scale = lerp(from.scale, to.scale, eased);
    if (progress < 1) requestAnimationFrame(step);
  }
  requestAnimationFrame(step);
}
```

---

## 10. Accessibility & ADHD-Friendly Design

- **Reduced motion**: Respect `prefers-reduced-motion`
- **High contrast**: Already high (black/white)
- **Focus indicators**: Clear glow on selected node
- **Keyboard navigation**: Tab, arrows, enter, escape
- **Screen reader**: ARIA labels on all controls
- **Auto-save**: Never lose thoughts
- **Undo/Redo**: Cmd+Z / Cmd+Shift+Z
- **Search**: Cmd+K to find nodes instantly

---

## 11. Deployment to rudolfwesterholm.com/raja

```javascript
// next.config.js - already has output: 'export'
// Build: pnpm build
// Output: /out/raja/
// Deploy: Upload /out/raja/ to subdomain or subdirectory
```

---

## 12. Future Enhancements

- [ ] Collaborative editing (Yjs + WebRTC)
- [ ] AI-assisted node suggestions
- [ ] Markdown import/export
- [ ] Image attachments
- [ ] Tags & filtering
- [ ] Time-travel history
- [ ] Export to PNG/PDF
- [ ] Themes (dark, sepia, high contrast)
- [ ] Plugin system

---

*This document serves as the single source of truth for the Raja mind mapping platform implementation.*