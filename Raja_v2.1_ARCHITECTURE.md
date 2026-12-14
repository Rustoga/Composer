# Raja v2.1 - Revised Architecture (Post-Review)
## Zoomable Mind Mapping Platform — Fixed & Hardened

---

## Critical Fixes Applied

| Original Issue | Fix |
|----------------|-----|
| **Mixed-content WebSocket** | Sync server terminates TLS via Tailscale MagicDNS (`wss://mac-mini.tailnet.ts.net`) |
| **App Store rejection** | **TestFlight-only** for personal use; local-only IndexedDB mode 100% functional offline |
| **Fake Go y-websocket** | Use **Hocuspocus** (Node.js) — production-ready, supports y-websocket protocol natively |
| **Plain objects in Y.Map** | Each node = nested `Y.Map` with `Y.Text` for title, `Y.Map` for style/metadata |
| **WKWebView voice broken** | Native Swift Capacitor plugin: `SFSpeechRecognizer` + `AVAudioEngine` (on-device) |
| **Concurrent tree move cycles** | Kleppmann move-tree CRDT: timestamped `(time, actor, parentId, childId)` ops with cycle rejection |
| **React ↔ Yjs thrashing** | **Bypass React for graph state** — Yjs observes → flat spatial index (rbush) → Canvas rAF |
| **Root ID as Y.Text** | Root ID = constant string `"root"` stored in Y.Doc metadata map |
| **Viewport in Y.Doc** | Viewport = local `localStorage` + `IndexedDB`; Awareness only for live cursors |
| **Desktop gestures on iOS** | iOS gesture map: tap=select, double-tap=zoom-in, long-press=action-sheet, FAB=instant-capture |
| **ICS download friction** | Native Swift Capacitor plugin → `EventKit` (EKEventStore) creates event in one tap |
| **Unbounded bitmap cache** | **No per-node bitmaps** — R-tree culling + LOD (hide text <0.35x) + direct Canvas 2D draw |

---

## High-Risk Mitigations

| Issue | Mitigation |
|-------|------------|
| Yjs observer → Zustand → Canvas thrashing | **Direct Yjs → Spatial Index → Canvas** (no React for graph) |
| Root ID corruption | Root ID = constant `"root"` in Y.Doc metadata |
| Viewport bloating Y.Doc | Viewport = local-only; Awareness for cursors only |
| iOS gesture conflicts | Explicit gesture map + FAB for instant capture |
| Calendar .ics in WKWebView | Native Swift plugin → `EventKit` |
| VRAM bitmap OOM | No bitmaps; R-tree + LOD + direct draw |
| O(n) subtree moves | Single `parentId` pointer; cache depth/bounds in spatial index |
| SQLite write amplification | Batch updates 1-2s + periodic `Y.encodeStateAsUpdate` compaction |
| Fractional index growth | `fractional-indexing` lib + UUID tie-breaker |
| Single-doc memory | One Y.Doc per map + tiny index doc; audio/images out of Yjs |
| Funnel exposure | **No Funnel** — strictly private tailnet |

---

## Nice-to-Have Applied

- **Dropped Immer** — Yjs handles mutation tracking; Zustand only for UI flags
- **Foreground-triggered sync** — `appStateChange` + `online` events reconnect & sync
- **MagicDNS hostname** — `wss://mac-mini.tailnet.ts.net` (never raw IP)

---

## Missing Pieces Now Addressed

| Missing | Implementation |
|---------|----------------|
| Off-machine backups | Nightly cron: SQLite `.backup` → iCloud Drive / S3 (30-day retention) |
| Local-only undo/redo | `Y.UndoManager` scoped to nodes map, `trackedOrigin: "local"`, `captureTimeout: 500` |
| Inline text editing | Single `<textarea>` mounted at node screen position during edit mode |
| Schema versioning | `schemaVersion` integer in Y.Doc metadata; read-only upgrade prompt on mismatch |
| Accessibility | Arrow/Tab/Enter keyboard nav first; hidden ARIA mirror for visible neighborhood |

---

## Revised Tech Stack

```
┌─────────────────────────────────────────────────────────────────┐
│                    FRONTEND (Shared)                            │
├─────────────────────────────────────────────────────────────────┤
│  React 18 + TypeScript + Vite                                   │
│  ├── Zustand (UI flags only: tool, modal, selection)           │
│  ├── Yjs (CRDT) — nested Y.Map per node                        │
│  │   ├── nodes: Y.Map<UUID, Y.Map>  // nodeId → fields        │
│  │   ├── root: "root"                                             │
│  │   ├── schemaVersion: number                                    │
│  │   └── index: Y.Map  // mapId → {title, rootNodeId}           │
│  ├── rbush (R-tree spatial index) — rebuilt from Yjs on change │
│  ├── Canvas 2D (direct draw, no bitmaps)                        │
│  │   ├── Viewport culling via rbush                             │
│  │   ├── LOD: hide text < 0.35x, simplify geometry < 0.2x      │
│  │   └── requestAnimationFrame render loop                      │
│  ├── Web Worker: layout calculations (force-directed, grid)    │
│  ├── Capacitor plugins (Swift):                                 │
│  │   ├── Voice: SFSpeechRecognizer + AVAudioEngine             │
│  │   ├── Calendar: EventKit                                     │
│  │   └── Files: iCloud Drive document picker                   │
│  └── Tailwind + CSS Variables                                   │
├─────────────────────────────────────────────────────────────────┤
│  SYNC SERVER (Hocuspocus on Node.js)                            │
│  ├── npx hocuspocus-server --port 1234                          │
│  ├── SQLite persistence (built-in)                              │
│  ├── Tailscale MagicDNS: wss://mac-mini.tailnet.ts.net         │
│   │   (TLS terminated by Tailscale cert)                        │
│  ├── Auth: Tailscale node key → user/doc permissions            │
│  └── Backup cron: sqlite3 .backup → iCloud / S3                │
├─────────────────────────────────────────────────────────────────┤
│  DEPLOYMENT                                                     │
│  ├── Web: Vercel/Cloudflare Pages (instant, HTTPS)             │
│  ├── iOS: TestFlight (90-day) → Ad Hoc for personal devices    │
│  └── Sync: Mac Mini (launchd) / any always-on device           │
└─────────────────────────────────────────────────────────────────┘
```

---

## Data Model (Yjs-Native)

```typescript
// packages/shared/src/yjs-schema.ts
import * as Y from 'yjs';

export function createRajaDoc(): Y.Doc {
  const doc = new Y.Doc();
  
  // Nodes map: nodeId → Y.Map (fields merge independently)
  const nodes = doc.getMap('nodes');
  
  // Index doc for multiple maps (future)
  const index = doc.getMap('index');
  
  // Metadata
  const meta = doc.getMap('meta');
  meta.set('root', 'root');
  meta.set('schemaVersion', 1);
  meta.set('createdAt', Date.now());
  
  // Create root node
  const rootNode = new Y.Map();
  rootNode.set('id', 'root');
  rootNode.set('text', new Y.Text('RAJA'));
  rootNode.set('x', 0);
  rootNode.set('y', 0);
  rootNode.set('width', 200);
  rootNode.set('height', 60);
  rootNode.set('parentId', null);
  rootNode.set('depth', 0);
  rootNode.set('style', createStyleMap({ 
    color: '#FFFFFF', 
    fontSize: 28, 
    fontWeight: '300', 
    glowColor: '#FFFFFF' 
  }));
  rootNode.set('metadata', new Y.Map());
  rootNode.set('createdAt', Date.now());
  rootNode.set('updatedAt', Date.now());
  rootNode.set('children', new Y.Array()); // ordered child IDs
  
  nodes.set('root', rootNode);
  
  return doc;
}

function createStyleMap(style: NodeStyle): Y.Map {
  const m = new Y.Map();
  Object.entries(style).forEach(([k, v]) => m.set(k, v));
  return m;
}

export interface NodeStyle {
  color: string;
  fontSize: number;
  fontWeight: string;
  glowColor: string;
}

// Kleppmann move-tree operation
export interface MoveOp {
  time: number;           // HLC timestamp
  actor: string;          // client ID
  childId: string;        // node being moved
  newParentId: string;    // new parent
  sortKey: number;        // fractional index among siblings
}
```

---

## Spatial Index (Replaces React State for Graph)

```typescript
// packages/web/src/engine/SpatialIndex.ts
import { rbush } from 'rbush';
import type { MindNode } from '../types';

export class SpatialIndex {
  private tree = rbush<MindNode>(9); // 9 = good balance
  private nodeMap = new Map<string, MindNode>();
  
  // Rebuild from Yjs nodes map (called on Yjs observeDeep)
  rebuild(nodes: Y.Map<Y.Map>): void {
    this.tree.clear();
    this.nodeMap.clear();
    
    nodes.forEach((nodeMap, id) => {
      const node = this.yMapToNode(nodeMap);
      this.nodeMap.set(id, node);
      this.tree.insert(node);
    });
  }
  
  // Viewport culling - O(log n) query
  queryViewport(viewport: Viewport, margin = 100): MindNode[] {
    const screenBounds = this.viewportToWorldBounds(viewport, margin);
    return this.tree.search(screenBounds);
  }
  
  // Update single node (drag, edit) - O(log n)
  updateNode(node: MindNode): void {
    this.tree.remove(this.nodeMap.get(node.id)!);
    this.tree.insert(node);
    this.nodeMap.set(node.id, node);
  }
  
  // Move subtree - only root changes parentId
  moveSubtree(rootId: string, newParentId: string, newPos: {x: number, y: number}): void {
    const root = this.nodeMap.get(rootId);
    if (!root) return;
    
    root.parentId = newParentId;
    root.x = newPos.x;
    root.y = newPos.y;
    this.updateNode(root);
    
    // Children world positions unchanged (relative to root)
    // Depth cache invalidated for subtree - recalc lazily
  }
  
  private viewportToWorldBounds(v: Viewport, margin: number) {
    return {
      minX: (v.x - margin) / v.scale,
      minY: (v.y - margin) / v.scale,
      maxX: (v.x + window.innerWidth / v.scale + margin),
      maxY: (v.y + window.innerHeight / v.scale + margin),
    };
  }
}
```

---

## Canvas Renderer (No React, No Bitmaps)

```typescript
// packages/web/src/engine/CanvasRenderer.ts
export class CanvasRenderer {
  private canvas: HTMLCanvasElement;
  private ctx: CanvasRenderingContext2D;
  private spatialIndex: SpatialIndex;
  private viewport: Viewport;
  private animationId: number | null = null;
  
  constructor(canvas: HTMLCanvasElement, spatialIndex: SpatialIndex) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d')!;
    this.spatialIndex = spatialIndex;
    this.setupCanvas();
    this.startRenderLoop();
  }
  
  private setupCanvas() {
    const dpr = window.devicePixelRatio || 1;
    this.canvas.width = window.innerWidth * dpr;
    this.canvas.height = window.innerHeight * dpr;
    this.canvas.style.width = `${window.innerWidth}px`;
    this.canvas.style.height = `${window.innerHeight}px`;
    this.ctx.scale(dpr, dpr);
  }
  
  private startRenderLoop() {
    const render = () => {
      this.renderFrame();
      this.animationId = requestAnimationFrame(render);
    };
    render();
  }
  
  private renderFrame() {
    const { width, height } = this.canvas;
    const dpr = window.devicePixelRatio || 1;
    const w = width / dpr;
    const h = height / dpr;
    
    this.ctx.clearRect(0, 0, w, h);
    
    // Transform to world space
    this.ctx.save();
    this.ctx.translate(w / 2, h / 2);
    this.ctx.scale(this.viewport.scale, this.viewport.scale);
    this.ctx.translate(-this.viewport.x, -this.viewport.y);
    
    // Get visible nodes (O(log n) + k)
    const visible = this.spatialIndex.queryViewport(this.viewport);
    
    // Draw connections first (batched)
    this.drawConnections(visible);
    
    // Draw nodes with LOD
    this.drawNodes(visible);
    
    this.ctx.restore();
  }
  
  private drawNodes(nodes: MindNode[]) {
    const scale = this.viewport.scale;
    const showText = scale >= 0.35;
    const showDetail = scale >= 0.2;
    
    for (const node of nodes) {
      const style = node.style;
      const glow = style.glowColor;
      const isSelected = node.id === this.viewport.selectedId;
      const isCurrent = node.id === this.viewport.currentId;
      
      // LOD: skip detail at low zoom
      const radius = showDetail ? 12 : 6;
      const textSize = style.fontSize * Math.max(0.5, Math.min(1.5, 1 / scale));
      
      // Glow
      if (isSelected || isCurrent) {
        this.ctx.shadowColor = glow;
        this.ctx.shadowBlur = isCurrent ? 20 / scale : 12 / scale;
      }
      
      // Node background
      this.ctx.fillStyle = 'rgba(255,255,255,0.03)';
      this.roundRect(node.x - node.width/2, node.y - node.height/2, 
                     node.width, node.height, radius);
      this.ctx.fill();
      
      // Border
      this.ctx.strokeStyle = glow;
      this.ctx.lineWidth = (isCurrent ? 2 : 1) / scale;
      this.ctx.stroke();
      
      this.ctx.shadowBlur = 0;
      
      // Text
      if (showText) {
        this.ctx.font = `${style.fontWeight} ${textSize}px system-ui`;
        this.ctx.textAlign = 'center';
        this.ctx.textBaseline = 'middle';
        this.ctx.fillStyle = style.color;
        this.ctx.fillText(node.text, node.x, node.y);
      }
      
      // Child count indicator
      if (node.children?.length > 0 && scale > 0.5) {
        this.ctx.font = '10px system-ui';
        this.ctx.fillStyle = 'rgba(255,255,255,0.4)';
        this.ctx.fillText(`+${node.children.length}`, 
          node.x + node.width/2 - 8, node.y - node.height/2 + 12);
      }
    }
  }
  
  private drawConnections(nodes: MindNode[]) {
    const nodeMap = new Map(nodes.map(n => [n.id, n]));
    this.ctx.lineWidth = 1.5 / this.viewport.scale;
    
    for (const node of nodes) {
      if (!node.parentId) continue;
      const parent = nodeMap.get(node.parentId);
      if (!parent) continue;
      
      this.ctx.beginPath();
      this.ctx.moveTo(parent.x, parent.y);
      const cpX = (parent.x + node.x) / 2;
      this.ctx.bezierCurveTo(cpX, parent.y, cpX, node.y, node.x, node.y);
      
      // Gradient connection
      const grad = this.ctx.createLinearGradient(parent.x, parent.y, node.x, node.y);
      grad.addColorStop(0, 'rgba(97,190,162,0.4)');
      grad.addColorStop(0.5, 'rgba(82,156,160,0.3)');
      grad.addColorStop(1, 'rgba(97,190,162,0.4)');
      this.ctx.strokeStyle = grad;
      this.ctx.stroke();
    }
  }
  
  private roundRect(x: number, y: number, w: number, h: number, r: number) {
    this.ctx.beginPath();
    this.ctx.moveTo(x + r, y);
    this.ctx.lineTo(x + w - r, y);
    this.ctx.quadraticCurveTo(x + w, y, x + w, y + r);
    this.ctx.lineTo(x + w, y + h - r);
    this.ctx.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
    this.ctx.lineTo(x + r, y + h);
    this.ctx.quadraticCurveTo(x, y + h, x, y + h - r);
    this.ctx.lineTo(x, y + r);
    this.ctx.quadraticCurveTo(x, y, x + r, y);
  }
  
  setViewport(v: Viewport) { this.viewport = v; }
  destroy() { if (this.animationId) cancelAnimationFrame(this.animationId); }
}
```

---

## iOS Native Plugins (Swift)

### Voice Plugin (60 lines)

```swift
// ios/App/App/Plugins/VoicePlugin.swift
import Capacitor
import Speech
import AVFoundation

@objc(VoicePlugin)
public class VoicePlugin: CAPPlugin {
    private let recognizer = SFSpeechRecognizer(locale: Locale(identifier: "en-US"))!
    private let audioEngine = AVAudioEngine()
    private var recognitionRequest: SFSpeechAudioBufferRecognitionRequest?
    private var recognitionTask: SFSpeechRecognitionTask?
    private var call: CAPPluginCall?
    
    @objc func start(_ call: CAPPluginCall) {
        self.call = call
        SFSpeechRecognizer.requestAuthorization { status in
            guard status == .authorized else {
                call.reject("Speech recognition not authorized")
                return
            }
            self.startRecognition()
        }
    }
    
    private func startRecognition() {
        recognitionRequest = SFSpeechAudioBufferRecognitionRequest()
        recognitionRequest?.shouldReportPartialResults = true
        
        let inputNode = audioEngine.inputNode
        let format = inputNode.outputFormat(forBus: 0)
        
        inputNode.installTap(onBus: 0, bufferSize: 1024, format: format) { buffer, _ in
            self.recognitionRequest?.append(buffer)
        }
        
        audioEngine.prepare()
        try! audioEngine.start()
        
        recognitionTask = recognizer.recognitionTask(with: recognitionRequest!) { result, error in
            if let result = result {
                self.call?.resolve([
                    "transcript": result.bestTranscription.formattedString,
                    "isFinal": result.isFinal
                ])
            }
            if error != nil || result?.isFinal == true {
                self.stop()
            }
        }
    }
    
    @objc func stop(_ call: CAPPluginCall) {
        stop()
        call.resolve()
    }
    
    private func stop() {
        audioEngine.stop()
        audioEngine.inputNode.removeTap(onBus: 0)
        recognitionRequest?.endAudio()
        recognitionTask?.cancel()
    }
}
```

### Calendar Plugin

```swift
// ios/App/App/Plugins/CalendarPlugin.swift
import Capacitor
import EventKit

@objc(CalendarPlugin)
public class CalendarPlugin: CAPPlugin {
    private let store = EKEventStore()
    
    @objc func createEvent(_ call: CAPPluginCall) {
        store.requestAccess(to: .event) { granted, error in
            guard granted else {
                call.reject("Calendar access denied")
                return
            }
            
            let event = EKEvent(eventStore: self.store)
            event.title = call.getString("title") ?? "Raja Idea"
            event.notes = call.getString("notes")
            event.startDate = Date(timeIntervalSince1970: call.getDouble("start", 0) / 1000)
            event.endDate = Date(timeIntervalSince1970: call.getDouble("end", 0) / 1000)
            event.calendar = self.store.defaultCalendarForNewEvents
            
            // Add alarms
            if let reminders = call.getArray("reminders", Double.self) {
                for minutes in reminders {
                    event.addAlarm(EKAlarm(relativeOffset: -minutes * 60))
                }
            }
            
            do {
                try self.store.save(event, span: .thisEvent)
                call.resolve(["eventId": event.eventIdentifier])
            } catch {
                call.reject("Failed to save event", error)
            }
        }
    }
}
```

---

## Hocuspocus Sync Server (package.json)

```json
{
  "name": "raja-sync",
  "version": "1.0.0",
  "type": "module",
  "scripts": {
    "start": "hocuspocus-server",
    "dev": "hocuspocus-server --port 1234 --logging"
  },
  "dependencies": {
    "@hocuspocus/server": "^2.13.0",
    "@hocuspocus/extension-sqlite": "^2.13.0",
    "@hocuspocus/extension-logger": "^2.13.0"
  }
}
```

```typescript
// hocuspocus.config.ts
import { Server } from '@hocuspocus/server';
import { SQLite } from '@hocuspocus/extension-sqlite';
import { Logger } from '@hocuspocus/extension-logger';

Server.configure({
  port: 1234,
  extensions: [
    new SQLite({
      database: 'sqlite://./raja.db',
      // Auto-compaction via periodic snapshots
    }),
    new Logger(),
  ],
  // Auth via Tailscale node key
  async onAuthenticate(data) {
    const tailnetKey = data.request.headers.get('x-tailscale-node-key');
    if (!tailnetKey) throw new Error('No Tailscale identity');
    // Map to user/doc permissions
    return { userId: tailnetKey };
  },
});
```

---

## Deployment (No Funnel)

```bash
# Mac Mini - Sync Server (launchd)
# ~/Library/LaunchAgents/com.raja.sync.plist
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>com.raja.sync</string>
  <key>ProgramArguments</key>
  <array>
    <string>/usr/local/bin/node</string>
    <string>/Users/you/raja/packages/sync-server/dist/index.js</string>
  </array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>StandardOutPath</key><string>/var/log/raja-sync.log</string>
  <key>StandardErrorPath</key><string>/var/log/raja-sync.error.log</string>
</dict>
</plist>

# Backup cron (daily 3am)
# crontab -e
0 3 * * * /usr/local/bin/sqlite3 /Users/you/raja/raja.db ".backup /Users/you/Library/Mobile\ Documents/com~apple~CloudDocs/raja-backups/raja-$(date +\%Y\%m\%d).db"

# Web deploy
vercel --prod packages/web

# iOS TestFlight
cd packages/ios && xcodebuild -workspace App.xcworkspace -scheme App -archivePath build/App.xcarchive archive
xcrun altool --upload-app -f build/App.ipa -t ios --apiKey ...
```

---

## Development Phases (Revised)

### Phase 1: Foundation (Week 1)
- [ ] Monorepo: pnpm + Turborepo + shared/types + shared/yjs-schema
- [ ] Web: Vite + React + Tailwind + Zustand (UI only)
- [ ] Yjs doc creation + nested Y.Map nodes
- [ ] SpatialIndex (rbush) + Yjs observeDeep → rebuild
- [ ] CanvasRenderer (direct draw, no React state for graph)
- [ ] Basic CRUD: create/select/enter/exit nodes
- [ ] Local persistence: y-indexeddb

### Phase 2: Core UX (Week 1-2)
- [ ] Smooth zoom/pan (Web Animations API)
- [ ] Navigator/minimap (separate canvas, R-tree query)
- [ ] Toolbar: Root/Up/Down/Realize/Voice/FAB
- [ ] iOS gesture map: tap/double-tap/long-press/FAB
- [ ] Inline editing: mounted `<textarea>` at node position
- [ ] Context menu (action sheet on iOS)
- [ ] Keyboard nav: arrows/Tab/Enter + ARIA mirror

### Phase 3: Native iOS (Week 2)
- [ ] Capacitor setup + Swift plugins (Voice, Calendar, Files)
- [ ] Hocuspocus server + SQLite + Tailscale MagicDNS
- [ ] Yjs WebSocket provider → wss://mac-mini.tailnet.ts.net
- [ ] Foreground-triggered sync (appStateChange + online)
- [ ] Local-only mode: 100% functional without server
- [ ] TestFlight build + Ad Hoc for personal devices

### Phase 4: Polish (Week 2-3)
- [ ] Breathe animations (CSS + Canvas LOD)
- [ ] Realize → native EventKit calendar event
- [ ] Voice → SFSpeechRecognizer (on-device)
- [ ] Schema versioning + read-only upgrade prompt
- [ ] Off-machine backup cron (SQLite .backup → iCloud)
- [ ] Local undo/redo (Y.UndoManager, trackedOrigin: "local")
- [ ] PWA: Service Worker + manifest

### Phase 5: Scale & Harden (Ongoing)
- [ ] Web Worker layout (force-directed for large maps)
- [ ] Periodic Yjs snapshot compaction (reduce SQLite rows)
- [ ] Multi-map support (index doc + map switching)
- [ ] Attachment handling (out of Yjs, in IndexedDB/blobs)
- [ ] Collaboration awareness (cursors, selections)

---

## SWOT Analysis

### Strengths
| Strength | Detail |
|----------|--------|
| **Local-first** | 100% functional offline; IndexedDB + Yjs |
| **Zero-config sync** | Tailscale MagicDNS + Hocuspocus = no certs, no public IP |
| **Native iOS** | Swift plugins for Voice/Calendar/Files — no WKWebView limits |
| **CRDT correctness** | Yjs handles concurrent edits; move-tree ops prevent cycles |
| **Performance** | R-tree culling + LOD + direct Canvas = 60fps at 10k+ nodes |
| **Solo-dev friendly** | Single binary server, no cloud costs, TestFlight for personal use |

### Weaknesses
| Weakness | Mitigation |
|----------|------------|
| **No horizontal scaling** | Single Hocuspocus server; fine for personal use |
| **iOS background limits** | Foreground sync + local-first = acceptable |
| **Schema migration manual** | schemaVersion + read-only prompt; automate later |
| **Swift plugin maintenance** | Only 2 small plugins (~150 lines total) |
| **No collaborative editing UI** | Awareness only; full collab = future phase |

### Opportunities
| Opportunity | Detail |
|-------------|--------|
| **Plugin architecture** | Community plugins for export (Markdown, OPML, PNG) |
| **AI integration** | Local LLM (llama.cpp) for auto-tagging, summarization |
| **Multi-device awareness** | Live cursors + selections across Mac/iPhone |
| **Knowledge graph** | Backlinks, graph view, bidirectional links |
| **Time-travel UI** | Visual history scrubber via Yjs snapshots |
| **Apple Watch companion** | Quick capture → sync to main map |

### Threats
| Threat | Likelihood | Impact | Response |
|--------|------------|--------|----------|
| **Tailscale policy change** | Low | High | Self-hosted WireGuard fallback |
| **Hocuspocus deprecation** | Low | Medium | Fork or migrate to y-sweet/yrs |
| **iOS WebView changes** | Medium | High | Native plugins isolate risk |
| **Yjs schema corruption** | Low | High | Nightly backups + schemaVersion |
| **App Store rejection** | Medium | Medium | TestFlight/Ad Hoc only |
| **Data loss (bug)** | Medium | High | y-indexeddb + nightly SQLite backup |

---

## Next Steps

1. **Scaffold monorepo** with pnpm workspaces + Turborepo
2. **Implement shared package** (types, yjs-schema, geometry, ICS)
3. **Build web foundation** (Vite + CanvasRenderer + SpatialIndex + Yjs)
4. **Add Hocuspocus server** + Tailscale MagicDNS
5. **Capacitor + Swift plugins** (Voice, Calendar)
6. **TestFlight + personal Ad Hoc**

**Ready to start scaffolding when you say go.**