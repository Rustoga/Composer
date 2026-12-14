# Architecture Review Prompt for Raja v2
## Zoomable Mind Mapping Platform (Web + iOS + Tailscale)

---

**Please review the following architecture plan and identify:**
1. **Critical flaws / showstoppers** - Things that will definitely break
2. **Hidden complexity** - Areas that seem simple but aren't
3. **Scalability limits** - Where this architecture hits walls
4. **Better alternatives** - Specific technology choices you'd change
5. **Missing pieces** - What's not addressed but should be
6. **iOS App Store risks** - Capacitor-specific rejection risks
7. **Tailscale-specific gotchas** - Networking edge cases
8. **Yjs/CRDT pitfalls** - Data model conflicts, memory, performance

---

## Architecture Summary

### Stack
- **Frontend**: React 18 + TypeScript + Vite (SPA, no SSR)
- **State**: Zustand + Immer + Yjs (CRDT)
- **Rendering**: Canvas 2D + OffscreenCanvas + Web Workers
- **Sync**: Yjs + y-websocket (Go server) over Tailscale
- **iOS**: Capacitor (not React Native) - 100% web code reuse
- **Persistence**: IndexedDB (y-indexeddb) + SQLite (server)
- **Deploy**: Vercel/Cloudflare Pages (web), TestFlight → App Store (iOS), Mac Mini (sync server)

### Core Data Model (Yjs)
```typescript
// Y.Doc structure
nodes: Y.Map<string, MindNode>      // All nodes by UUID
rootId: Y.Text                      // Root node ID
viewport: Y.Map<string, ViewportState>  // Per-device viewport
settings: Y.Map<string, UserSettings>
```

### Key User Flows
1. **Double-click canvas** → Create node at world position
2. **Click node** → Select (glow)
3. **Double-click node** → Enter/zoom to children (smooth 800ms cubic-bezier)
4. **Right-click node** → Context menu: Edit, Duplicate, Delete, Realize, Voice
5. **Realize** → Generate ICS → Open in iOS Calendar / Download .ics
6. **Voice** → MediaRecorder + SpeechRecognition → Create nodes from transcript
6. **Navigator** → Minimap with animated viewport rect, click to jump

### Network Topology
```
Tailscale Mesh (100.x.x.x)
├── Mac Mini (Sync Server: Go + y-websocket + SQLite) ← Always on
├── iPhone (Capacitor App) ← Background sync via BackgroundTask
├── MacBook (Browser) ← WebSocket to 100.x.x.x:1234
└── Optional: Tailscale Funnel → Public HTTPS for non-Tailscale devices
```

---

## Specific Areas to Scrutinize

### 1. Canvas Rendering at Scale
- **Target**: 10,000+ nodes at 60fps
- **Approach**: Viewport culling + OffscreenCanvas bitmap caching + Web Worker layout
- **Concerns**: Memory for bitmap cache, cache invalidation on edit, text measurement off-main-thread

### 2. Yjs + Canvas Sync
- **Challenge**: Yjs observes changes → React state → Canvas re-render
- **Risk**: Render loop thrashing, double-transformation (Yjs coords → React → Canvas)
- **Question**: Should Canvas read directly from Yjs Map via observer, bypassing React state?

### 3. iOS Capacitor Limitations
- **Background sync**: `BackgroundTask` API limited to 30s, requires user interaction
- **Microphone**: `@capacitor-community/media-recorder` not maintained; native Swift may be needed
- **File access**: iOS sandboxing - can't easily "Save to Files" without document picker
- **WebView quirks**: `webkitSpeechRecognition` behaves differently in WKWebView vs Safari
- **App Store**: "Not native enough" rejection risk for Canvas-heavy app

### 4. Tailscale Networking Edge Cases
- **NAT traversal**: DERP relay fallback adds latency (affects real-time cursor awareness)
- **IP changes**: Tailscale IPs stable but not guaranteed; need discovery mechanism
- **Funnel**: Certificate rotation, rate limits, not for production WebSocket traffic
- **Mobile**: iOS kills background WebSocket after ~3 min; need reconnection logic

### 5. CRDT Data Model for Mind Maps
- **Tree structure in flat Map**: Parent/child via `parentId` - no native tree ops
- **Move subtree**: Requires updating `parentId` on all descendants (O(n) writes)
- **Concurrent moves**: Two users drag same node to different parents → conflict resolution?
- **Ordering**: Sibling order via `sortKey` (fractional indexing) - Yjs doesn't have ordered map

### 6. Offline-First + Sync
- **y-indexeddb**: Loads entire doc into memory on start - problem for large maps
- **Conflict resolution**: Last-write-wins per field, but tree structure needs semantic merge
- **Awareness**: Cursor positions, selection - ephemeral, not persisted

### 7. Go Sync Server
- **Single binary**: Easy deploy but no horizontal scaling
- **SQLite**: Single writer, WAL mode - fine for <100 concurrent
- **Persistence**: Every Yjs update → SQLite → potential bottleneck
- **Auth**: Tailscale provides identity (node key) - but need to map to user/doc permissions

### 8. Deployment & Updates
- **Web**: Instant deploys via Vercel
- **iOS**: App Store review (7-14 days), forced updates for breaking schema changes
- **Sync server**: Schema migrations for Yjs doc format changes
- **Versioning**: Web + iOS + Server must stay compatible

---

## Requested Output Format

Please provide a **prioritized list** with:

```
### CRITICAL (Will Break)
1. [Issue] - [Why it breaks] - [Mitigation]

### HIGH RISK (Likely Problems)
1. [Issue] - [Impact] - [Alternative approach]

### MEDIUM (Technical Debt / Scalability Limits)
1. [Issue] - [When it hits] - [Refactor path]

### NICE TO HAVE (Improvements)
1. [Suggestion] - [Benefit]

### MISSING (Not Addressed)
1. [Area] - [Why needed]
```

---

## Context
- **Solo developer** (me) - limited time for maintenance
- **Primary user**: Me (ADHD) - needs fast, calm, offline-first
- **Devices**: MacBook (dev), iPhone (daily), Mac Mini (sync server)
- **Timeline**: MVP in 2 weeks, TestFlight in 4, App Store in 8
- **Budget**: $0 infrastructure (Tailscale free, Mac Mini owned, Vercel free tier)

---

**Be ruthless.** I'd rather fix architecture now than debug in production.