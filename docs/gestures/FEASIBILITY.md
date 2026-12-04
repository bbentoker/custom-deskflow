# Gesture forwarding — feasibility results

Status legend: **VERIFIED** (measured on hardware), **CODE** (verified by source reading only), **PENDING** (needs a hardware run).

Test machine: Apple Silicon MacBook, built-in trackpad, macOS 26.2 (25C56).
Upstream base: `80221f0f7b7ebd807fb1ffdf00906bbcfe561011` (2026-11-18), reported version 1.27.0.29.
Probes: `tools/gesture-probe/` (dev-only, not built by CMake, not shipped). Build:

```sh
mkdir -p build/probe
clang++ -std=c++20 -fobjc-arc -O1 tools/gesture-probe/tap_probe.mm -framework AppKit -framework ApplicationServices -o build/probe/tap_probe
clang++ -std=c++20 -O1 tools/gesture-probe/mt_probe.mm -framework CoreFoundation -o build/probe/mt_probe
```

## A. Global gesture recognition

| Source | Result | Status |
|---|---|---|
| MultitouchSupport.framework via `dlopen` | Loads; `MTDeviceCreateList`, `MTRegisterContactFrameCallback`, `MTUnregisterContactFrameCallback`, `MTDeviceStart`, `MTDeviceStop` all resolve. 1 device (built-in trackpad, family 0x6e, 26×18). Contact frames arrive with plausible data (167 frames / 2 s, 0 failed sanity checks). Finger count and normalised positions available. No extra permission prompt was needed. | VERIFIED (short run) |
| `MTContact` layout (96 bytes) | Positions in [0,1], states in 0..7, finger count matches touches during the run. Layout is undocumented: production code must sanity-check every frame and fail closed. | VERIFIED (short run) |
| CGEventTap gesture events (types ≥ 29), session-level tap | A `kCGSessionEventTap` sees 3-finger swipes as type 29 (NSEventTypeGesture, ~30 Hz, phase 0) plus type 30 (Dock-control / Spaces swipe; NSEvent does not recognise it) with phases 1 began / 4 changed / 8 ended (16 = cancelled). Type 30 carries non-zero fields 110 (=23), 119–126, 132–139; fields 124/125 are small signed floats that may encode direction (UNVERIFIED). Field 40 = pid of the app under the cursor. Not yet checked at Deskflow's `kCGHIDEventTap` level. | VERIFIED (2026-12-04, session tap) |
| NSEvent gesture APIs | Only deliver to the app's own windows (local), not global. Not usable for a background server. | CODE / Apple docs |

Working conclusion: raw touch acquisition uses MultitouchSupport (private, dynamically loaded, fully optional). Recognition is our own state machine on the contact frames.
Alternative checked and rejected 2026-12-04: the type-30 Dock-swipe event carries began/changed/ended phases, but with the cursor on the Windows client it is not produced reliably. Test 2 got 48 type-30 events (at 20–31 s into the run, cursor on Windows); a later 60 s left-only run with the same setup got 0 (222 type-29 events, no type 30). Cause unknown. **Decision (2026-12-04): keep MultitouchSupport as the swipe source; do not use type-30 events.**

## B. Authoritative active-screen detection — CODE

- `Server::m_active` (`src/lib/server/Server.h`) is the single source of truth; "remote active" ⇔ `m_active != m_primaryClient`.
- `Server::switchComputer` bumps `m_seqNum` and posts `EventTypes::ServerComputerSwitched`.
- `Server::forceLeaveClient` (client disconnect) sets `m_active = primary` without bumping `m_seqNum` → the gesture router needs its own activation generation, bumped on both paths.
- Final validation and dispatch must run on the core event-queue thread (where `m_active` lives). The touch callback thread only posts a non-immediate event.

## C. Native macOS gesture suppression

- Deskflow's existing HID-level tap already returns `nullptr` for **every** event type (including unknown gesture types) while a client is active (`OSXComputer.mm:1741`). If Dock swipes travel through this tap, suppression already exists in stock Deskflow.
- VERIFIED (2026-12-04): with stock Deskflow 1.26.0 and the cursor on the Windows client, 3-finger swipes do **not** switch Spaces. The session tap still saw 48 type-30 Dock-swipe events (about 7 swipes), so the events are produced but the Dock does not act on them. Mechanism UNVERIFIED (likely the HID tap at `OSXComputer.mm:1741`).
- VERIFIED control (2026-12-04): cursor on the Mac, same swipes → Spaces switch; 76 type-30 events (about 10 swipes), same field layout as above.
- VERIFIED (2026-12-04): a session tap that returns `nullptr` for type-29 gesture events stops the Dock swipe completely: 0 type-30 events were produced and Spaces did not move.
- Raw MultitouchSupport callbacks are observe-only; they do not suppress anything.
- Not allowed: toggling `com.apple.AppleMultitouchTrackpad` / Dock preferences at runtime.

## D. Side finding: hidden Mac cursor still hovers (2026-12-04)

While the cursor is on the Windows client, the hidden Mac cursor still moves over Mac windows: Mac apps briefly show hover animations, and gesture events target the app under it (field 40 changed Claude → Obsidian → Chrome during the run). Stock Deskflow behaviour, separate from gestures.

## Hardware runs

Done 2026-12-04 (logs in `build/probe/observe.log`, `block.log`, `control.log`, not committed):

1. Stock Deskflow controlling Windows, 3-finger swipes → Spaces did not move.
2. `tap_probe --seconds 45`, cursor on Windows (observe) → events seen, see A and C.
3. `tap_probe --block --seconds 45`, cursor on Windows → no type-30 events, Spaces still.
4. Control: `tap_probe --seconds 45`, cursor on the Mac → Spaces switch.

Note: TCC attributes the probe to the inner Claude Code app (`~/Library/Application Support/Claude/claude-code/<version>/…/claude.app`), not to Claude.app or Terminal, when run from a Claude Code session.

5. Left-only swipes, cursor on Windows, 60 s (`left.log`) → 0 type-30 events. Led to the decision in A.

Still open: Mission Control (3-finger up) not tested.
