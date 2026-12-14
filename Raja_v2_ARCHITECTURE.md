# Raja v2 - Comprehensive Architecture Plan
## Zoomable Mind Mapping Platform (Web + iOS + Tailscale)

---

## 1. Problem Analysis (What Failed)

| Issue | Root Cause | Solution |
|-------|------------|----------|
| Static export only produced 1 HTML file | `output: 'export'` + canvas app = broken SSR | Use `output: 'standalone'` + Node.js server OR pure SPA with Vite |
| Canvas rendering broken in static export | SSR tries to render canvas on server | Client-only rendering with `use client` + dynamic imports |
| No real persistence | localStorage only, no cross-device sync | Tailscale + sync server + CRDT (Yjs) |
| No iOS app | Web-only | Capacitor wrapper for iOS App Store |
| No offline support | No Service Worker | PWA with Workbox + IndexedDB |
| Performance issues | No virtualization, no bitmap caching | Viewport culling + OffscreenCanvas + Web Workers |

---

## 2. Recommended Architecture

### 2.1 Tech Stack (Modern, Maintainable)

```
┌─────────────────────────────────────────────────────────────┐
│                    FRONTEND (Shared)                        │
├─────────────────────────────────────────────────────────────┤
│  React 18 + TypeScript + Vite (not Next.js)                │
│  ├── Zustand (state) + Immer (immutable updates)           │
│  ├── Yjs + y-websocket (CRDT sync)                         │
│  ├── Canvas 2D + OffscreenCanvas (rendering)               │
│  ├── React 18 concurrent features (useTransition, Suspense)│
│  └── Tailwind CSS + CSS Variables (theming)                │
├─────────────────────────────────────────────────────────────┤
│  WEB DEPLOYMENT                                             │
│  ├── Vite → static files → Cloudflare Pages / Vercel       │
│  └── Service Worker (Workbox) for offline                  │
├─────────────────────────────────────────────────────────────┤
│  iOS APP (Capacitor)                                        │
│  ├── @capacitor/ios → native Xcode project                 │
│  ├── Capacitor plugins: Filesystem, Camera, Microphone     │
│  ├── Background sync via Tailscale                         │
│  └── TestFlight → App Store                                │
├─────────────────────────────────────────────────────────────┤
│  SYNC BACKEND (Tailscale)                                   │
│  ├── Small Go/Node.js WebSocket server                     │
│  ├── Runs on your Mac/mini via Tailscale                   │
│  ├── Yjs awareness + persistence (SQLite/Postgres)         │
│  └── Tailscale Funnel for public access if needed          │
└─────────────────────────────────────────────────────────────┘
```

### 2.2 Why This Stack?

| Decision | Reason |
|----------|--------|
| **Vite over Next.js** | Canvas apps don't need SSR; Vite is faster, simpler, better for SPAs |
| **Zustand + Immer** | Tiny (1KB), mutable-feeling immutable updates, great DevTools |
| **Yjs (CRDT)** | Conflict-free sync, offline-first, works over WebRTC/WebSocket |
| **Capacitor over React Native** | Reuse 100% of web code, native iOS APIs via plugins |
| **Tailscale** | Zero-config private network, no public IP needed, works behind NAT |
| **Go sync server** | Single binary, minimal RAM, easy to run on any device |

---

## 3. Data Model (Yjs-Compatible)

```typescript
// Shared types (packages/shared/types.ts)
interface MindNode {
  id: string;                    // Y.UUID
  text: string;                  // Y.Text (rich text later)
  x: number; y: number;          // World coordinates
  width: number; height: number; // Bounding box
  parentId: string | null;       // Tree structure
  depth: number;                 // Nesting level
  style?: NodeStyle;
  metadata?: NodeMetadata;
  createdAt: number;
  updatedAt: number;
}

interface NodeStyle {
  color: string;
  fontSize: number;
  fontWeight: string;
  glowColor: string;
}

interface NodeMetadata {
  isCalendarEvent?: boolean;
  calendarData?: CalendarEvent;
  voiceNoteId?: string;        // Reference to IndexedDB blob
  tags?: string[];
  completed?: boolean;
}

// Yjs Document Structure
interface RajaDoc {
  nodes: Y.Map<string, MindNode>;     // All nodes by ID
  rootId: string;                      // Root node ID
  viewport: Y.Map<string, ViewportState>; // Per-device viewport
  settings: Y.Map<string, UserSettings>;
}
```

---

## 4. Core Features Implementation

### 4.1 Canvas Rendering Engine (High Performance)

```typescript
// packages/web/src/engine/CanvasRenderer.ts
class CanvasRenderer {
  private canvas: HTMLCanvasElement;
  private ctx: CanvasRenderingContext2D;
  private offscreenCache: Map<string, OffscreenCanvas> = new Map();
  private viewport: ViewportState;
  private worker: Worker; // For layout calculations
  
  // Viewport culling - only render visible nodes
  render(nodes: MindNode[], viewport: ViewportState) {
    const visible = this.cullNodes(nodes, viewport);
    this.drawConnections(visible);
    this.drawNodes(visible); // With bitmap caching
    this.drawNavigator(visible);
  }
  
  // Smooth zoom with requestAnimationFrame + cubic-bezier
  animateTo(target: ViewportState, duration = 800) {
    // Uses Web Animations API for GPU acceleration
  }
}
```

**Performance features:**
- **Viewport culling**: Only render nodes in view ± margin
- **Bitmap caching**: Cache rendered subtrees to OffscreenCanvas
- **Web Worker**: Layout calculations off main thread
- **WebGL fallback**: For 10k+ nodes (future)

### 4.2 Navigation System

```
┌────────────────────────────────────────────────────────────┐
│  TOOLBAR (Top)                                             │
│  [🏠 Root] [⬆ Up] [⬇ Down] [🔍 Search] [🎤 Voice] [⚙️]   │
├────────────────────────────────────────────────────────────┤
│  CANVAS (Main)                                             │
│  • Double-click empty → Create node                        │
│  • Click node → Select                                     │
│  • Double-click node → Enter (zoom to children)            │
│  • Drag node → Move                                        │
│  • Middle-drag / 2-finger → Pan                            │
│  • Scroll / Pinch → Zoom                                   │
├────────────────────────────────────────────────────────────┤
│  NAVIGATOR (Right, collapsible)                            │
│  • Minimap of entire tree                                  │
│  • Viewport indicator (animated rect)                      │
│  • Click/drag to navigate                                  │
│  • Auto-hide on mobile                                     │
├────────────────────────────────────────────────────────────┤
│  CONTEXT MENU (Right-click node)                           │
│  • Edit / Duplicate / Delete                               │
│  • 🎯 Realize (Calendar)                                   │
│  • 🎤 Add Voice Note                                       │
│  • Enter / Exit                                            │
└────────────────────────────────────────────────────────────┘
```

### 4.3 "Realize" - Calendar Integration

```typescript
// Client-side ICS generation (works offline)
function realizeNode(node: MindNode, path: MindNode[]): void {
  const event = createCalendarEvent(node, path);
  const ics = generateICS(event);
  
  // On iOS: Open in Calendar app directly
  if (isIOS()) {
    openInCalendarApp(ics); // Uses data: URI or file download
  } else {
    downloadICS(ics, `raja-${node.text}.ics`);
  }
}
```

### 4.4 Voice Recording (iOS Safari Compatible)

```typescript
// Uses MediaRecorder + Web Speech API
class VoiceRecorder {
  private recognition: SpeechRecognition;
  private mediaRecorder: MediaRecorder;
  private audioChunks: Blob[] = [];
  
  async start(): Promise<string> {
    // 1. Request mic permission
    // 2. Start MediaRecorder (audio/webm or audio/mp4 for iOS)
    // 3. Start SpeechRecognition (continuous)
    // 4. Return transcript + audio blob ID
  }
  
  // Creates mind map nodes from transcript
  // Uses simple NLP: split by pauses, create sibling nodes
}
```

---

## 5. iOS App (Capacitor)

### 5.1 Project Structure

```
raja/
├── packages/
│   ├── shared/          # Types, utilities, Yjs schema
│   ├── web/             # Vite + React SPA
│   ├── sync-server/     # Go WebSocket server
│   └── ios/             # Capacitor iOS project (generated)
├── capacitor.config.ts
└── package.json
```

### 5.2 Capacitor Config

```typescript
// capacitor.config.ts
import { CapacitorConfig } from '@capacitor/cli';

export default {
  appId: 'com.rudolfwesterholm.raja',
  appName: 'Raja',
  webDir: 'packages/web/dist',
  server: {
    url: 'http://localhost:5173', // Dev server
    cleartext: true,
  },
  ios: {
    scheme: 'raja',
    contentInset: 'automatic',
    scrollEnabled: true,
  },
  plugins: {
    Filesystem: { iosDocumentBrowser: true },
    Camera: { iosRequireExplanation: true },
    Microphone: { iosRequireExplanation: true },
    BackgroundTask: { enabled: true },
    LocalNotifications: { smallIcon: 'icon.png' },
  },
} as CapacitorConfig;
```

### 5.3 Native iOS Features

| Feature | Implementation |
|---------|----------------|
| **Microphone** | `@capacitor-community/media-recorder` + native audio |
| **Filesystem** | Save/load `.raja` files to iCloud Drive |
| **Background Sync** | `BackgroundTask` + Tailscale always-on |
| **Push Notifications** | Calendar reminders via `LocalNotifications` |
| **Haptic Feedback** | `Haptics` on node enter/create |
| **Share Extension** | "Share to Raja" from Safari/Notes |

---

## 6. Tailscale Integration

### 6.1 Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      TAILSCALE NETWORK                      │
│  ┌─────────────┐    ┌─────────────┐    ┌─────────────┐     │
│  │   Mac Mini  │◄───│   iPhone    │◄───│  MacBook    │     │
│  │ (Sync Srv)  │    │  (Capacitor)│    │  (Browser)  │     │
│  └──────┬──────┘    └──────┬──────┘    └──────┬──────┘     │
│         │                  │                  │             │
│         └──────────────────┼──────────────────┘             │
│                            ▼                                 │
│              ┌───────────────────────┐                      │
│              │   y-websocket Server  │                      │
│              │   (Go, port 1234)     │                      │
│              │   SQLite persistence  │                      │
│              └───────────────────────┘                      │
└─────────────────────────────────────────────────────────────┘
```

### 6.2 Sync Server (Go - Single Binary)

```go
// packages/sync-server/main.go
package main

import (
	"log"
	"net/http"
	"github.com/yjs/yjs-websocket-go"
	_ "github.com/mattn/go-sqlite3"
)

func main() {
	// Yjs WebSocket server with SQLite persistence
	// Runs on Tailscale IP (e.g., 100.x.x.x:1234)
	// Auto-starts via launchd/systemd
}
```

### 6.3 Client Connection

```typescript
// packages/shared/src/sync.ts
import * as Y from 'yjs';
import { WebsocketProvider } from 'y-websocket';

export function createSyncProvider(doc: Y.Doc, userId: string) {
  const tailscaleUrl = import.meta.env.VITE_TAILSCALE_SYNC_URL 
    || 'wss://raja-sync.ts.net'; // Tailscale Funnel URL
  
  return new WebsocketProvider(
    tailscaleUrl,
    'raja-mindmap',
    doc,
    { connect: true, params: { userId } }
  );
}
```

### 6.4 Tailscale Funnel (Optional Public Access)

```bash
# On sync server machine:
tailscale funnel 1234  # Exposes localhost:1234 as https://raja-sync.ts.net
```

---

## 7. Deployment Strategy

### 7.1 Web (Vercel/Cloudflare Pages)

```bash
# packages/web/
npm run build  # Outputs to dist/
# Deploy dist/ to Vercel/Cloudflare
# Automatic HTTPS, CDN, edge caching
```

### 7.2 iOS App (TestFlight → App Store)

```bash
# Build web
npm run build

# Sync to iOS
npx cap sync ios

# Open in Xcode
npx cap open ios

# Archive → TestFlight → App Store Connect
```

### 7.3 Sync Server (Your Mac Mini / Always-on Device)

```bash
# Build Go binary
cd packages/sync-server
go build -o raja-sync

# Run via Tailscale (auto-starts on boot)
# macOS: launchd plist
# Linux: systemd service
```

---

## 8. Development Workflow

```bash
# 1. Start all dev servers
npm run dev          # Vite (web) + sync server

# 2. iOS development
npx cap run ios      # Opens in Simulator
# Or npx cap run ios --target="iPhone 15" for device

# 3. Type checking
npm run typecheck    # tsc --noEmit across all packages

# 4. Sync server logs
tailscale ssh user@macmini "journalctl -u raja-sync -f"
```

---

## 9. File Structure (Monorepo with pnpm Workspaces)

```
raja/
├── package.json              # Root: pnpm workspaces
├── pnpm-workspace.yaml
├── turbo.json                # Turborepo for build caching
├── capacitor.config.ts
├── tailwind.config.ts
├── tsconfig.base.json
│
├── packages/
│   ├── shared/               # Types, Yjs schema, utils
│   │   ├── src/
│   │   │   ├── types.ts
│   │   │   ├── yjs-schema.ts
│   │   │   ├── geometry.ts
│   │   │   ├── ics.ts
│   │   │   └── index.ts
│   │   └── package.json
│   │
│   ├── web/                  # Vite + React SPA
│   │   ├── src/
│   │   │   ├── main.tsx
│   │   │   ├── App.tsx
│   │   │   ├── engine/       # CanvasRenderer, Viewport, Layout
│   │   │   ├── components/   # Toolbar, Navigator, Node, Modals
│   │   │   ├── hooks/        # useMindMap, useSync, useVoice
│   │   │   ├── store/        # Zustand store + persistence
│   │   │   ├── styles/       # Tailwind + CSS variables
│   │   │   └── workers/      # Layout worker
│   │   ├── index.html
│   │   ├── vite.config.ts
│   │   └── package.json
│   │
│   ├── sync-server/          # Go WebSocket server
│   │   ├── main.go
│   │   ├── go.mod
│   │   ├── Dockerfile
│   │   └── raja-sync.service (systemd)
│   │
│   └── ios/                  # Generated by Capacitor
│       ├── App/
│       ├── App.xcodeproj/
│       └── Podfile
│
└── .github/
    └── workflows/
        ├── web-deploy.yml
        ├── ios-build.yml
        └── sync-server-release.yml
```

---

## 10. Implementation Phases

### Phase 1: Foundation (Week 1)
- [ ] Set up monorepo with pnpm + Turborepo
- [ ] Shared package: types, Yjs schema, geometry, ICS
- [ ] Web package: Vite + React + Tailwind + Zustand
- [ ] Basic CanvasRenderer with viewport culling
- [ ] Node CRUD + tree navigation (enter/exit)

### Phase 2: Core UX (Week 1-2)
- [ ] Smooth zoom/pan animations (Web Animations API)
- [ ] Navigator/minimap component
- [ ] Toolbar with Root/Up/Down/Realize/Voice
- [ ] Context menu + inline editing
- [ ] Local persistence (IndexedDB via Yjs y-indexeddb)

### Phase 3: Sync + iOS (Week 2)
- [ ] Go sync server + SQLite persistence
- [ ] Tailscale configuration + Funnel
- [ ] Yjs WebSocket provider integration
- [ ] Capacitor iOS setup + native plugins
- [ ] Background sync + offline support

### Phase 4: Polish (Week 2-3)
- [ ] Breathe animations + aesthetic refinements
- [ ] Voice recording + speech-to-text
- [ ] Calendar .ics export (Realize)
- [ ] PWA manifest + Service Worker
- [ ] TestFlight beta + App Store submission

---

## 11. Key Technical Decisions Summary

| Area | Choice | Why |
|------|--------|-----|
| **Build Tool** | Vite | Fast, no SSR complexity, great for Canvas SPAs |
| **State** | Zustand + Immer + Yjs | Minimal boilerplate, CRDT sync built-in |
| **Rendering** | Canvas 2D + OffscreenCanvas | 60fps at 10k nodes, GPU accelerated |
| **Sync** | Yjs + y-websocket | Battle-tested CRDT, offline-first |
| **iOS** | Capacitor | 100% code reuse, native plugins |
| **Network** | Tailscale | Zero-config, works everywhere, secure |
| **Server** | Go | Single binary, low memory, easy deploy |
| **Styling** | Tailwind + CSS Variables | Fast, consistent, easy theming |

---

## 12. Next Steps

1. **Confirm direction** - Does this architecture align with your vision?
2. **Choose sync approach** - Tailscale-only (private) or Tailscale Funnel (public HTTPS)?
3. **Decide on iOS timeline** - Web first, then Capacitor? Or parallel?
4. **Start Phase 1** - I'll scaffold the monorepo with all packages

---

*This plan addresses all failures from v1: proper SPA architecture, real sync, native iOS, and private networking via Tailscale.*