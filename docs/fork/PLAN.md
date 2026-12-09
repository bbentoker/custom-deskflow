# custom-deskflow — implementation plan

Status (2026-12-04): Phase 0 done; Phase 1 working on hardware (see Phase 1 "Result"). Phases 2–4 not started.
Setup: macOS laptop = Deskflow **server**, Windows PC = Deskflow **client**. Both will run this fork.

## Goals

1. **Gestures:** 3-finger swipe on the Mac trackpad while the cursor is on Windows → Windows shortcut on the client (Win+Ctrl+Left/Right = switch virtual desktop; up = Task View).
2. **Clipboard that works:** text and images copy/paste both ways, reliably.
3. **Files:** copy a file on one machine, paste it on the other (Finder ↔ Explorer).
4. **Drag across the edge:** drag a file off the Mac screen edge and drop it on Windows, and back.

## Phase overview

| # | Phase | Machines changed | Rough size | Risk |
|---|---|---|---|---|
| 0 | Dev build isolation + Windows build | both | 0.5–1 day | low |
| 1 | Gestures | Mac only | 1–2 days | low (research done) |
| 2 | Clipboard text + images (adopt upstream work) | both | 1–2 days | medium (unmerged upstream branch) |
| 3 | File copy/paste | both + protocol | 4–6 days | medium-high |
| 4 | Drag across the edge | both + protocol | 1–2 weeks | high (upstream removed this as broken) |

Order rationale: Phase 1 needs no Windows build, so it ships while Phase 0's Windows build is set up. Phases 3 and 4 share the file-transfer channel, so 4 comes after 3. Each phase ends with a hardware test by the owner and is its own commit set; any phase can stop without breaking the others.

---

## Phase 0 — Dev build isolation + Windows build

Problem: the installed Deskflow 1.26.0 uses the same app name, bundle id (`org.deskflow.deskflow`), config dir (`~/Library/Deskflow`) and IPC names (`deskflow-core`) as a dev build.

- `CMakeLists.txt:92` `project(deskflow …)` → `deskflow-dev`; `:102` proper name → `"Custom Deskflow"`; `:106` rev-FQDN → `org.deskflow.custom-deskflow`. This flows into `kAppName`, `kAppId`, `kCoreIpcName`, `kDaemonIpcName` (`src/lib/common/Constants.h.in`), the bundle id (`src/apps/deskflow-gui/CMakeLists.txt:23`) and config paths (`Settings.h:27-34`).
  - Put it behind a CMake option (`-DDESKFLOW_DEV_IDENTITY=ON`, default OFF) so upstream merges stay clean.
  - UNVERIFIED: other places hard-code the target name `Deskflow` (e.g. `src/unittests/CMakeLists.txt` `set(guiApp Deskflow)`, `TARGET_BUNDLE_CONTENT_DIR`). Must build and run tests to confirm.
- Separate TCC grants follow automatically from the new bundle id (Accessibility + Input Monitoring must be granted once for "Custom Deskflow").
- Windows client build: **open question for the owner** — build on the Windows PC (Qt 6 + MSVC + vcpkg, following upstream's `continuous-integration.yml`), or via GitHub Actions on a private fork (needs a push; the owner must authorise).
- Done when: Custom Deskflow and stock Deskflow can both be installed on the Mac; Dev server ↔ Dev client connect; unit tests pass (baseline: 29/30, `OSXKeyStateTests fakePoll*` fails on upstream too).

## Phase 1 — Gestures (Mac server only)

Design (decided): MultitouchSupport via `dlopen` (fail closed); `Server::m_active` is the authority; native Spaces swipe is already suppressed by stock Deskflow while a client is active (FEASIBILITY C, verified 2026-12-04).

1. **Recogniser** — new pure-C++ file, no OS deps, e.g. `src/lib/deskflow/GestureRecognizer.{h,cpp}`. Input: frames `{timestamp, fingers[{x,y,state}]}`. Output: `SwipeLeft/Right/Up/Down` once per gesture. Rules (as built: 3 or 4 fingers, see Result): centroid travel > threshold (start ~0.15 of pad width), dominant axis ratio > 2, fire once then wait until fingers < 3 (no repeat).
2. **Unit tests** — Qt Test `src/unittests/deskflow/GestureRecognizerTests.{h,cpp}`, registered with `create_test(...)`; synthetic frames for each direction, 2-finger and 4-finger ignored, diagonal ignored, one fire per gesture.
3. **Touch source** — `src/lib/platform/OSXMultitouch.{h,mm}`: port of `tools/gesture-probe/mt_probe.mm` (dlopen, symbol check, per-frame sanity check, start/stop). Callback thread feeds the recogniser; on a swipe it posts `EventTypes::PrimaryComputerGesture` (new entry next to `PrimaryComputerWheel`, `src/lib/base/EventTypes.h`) via `OSXComputer::sendEvent` (non-immediate; queue is mutex-safe, `EventQueue.cpp:192-213`).
   - Started in `OSXComputer::enable()` inside `if (m_isPrimary)` after the tap setup (`OSXComputer.mm:691-735`); stopped in `disable()` before tap teardown.
   - Does not read `m_isOnComputer` (plain bool, `OSXComputer.h:225`, existing race).
4. **Server handler** — `Server::handleGestureEvent` registered in the constructor like the wheel handler (`Server.cpp:70-122`, target `m_primaryClient->getEventTarget()`). On the core thread: if `m_active == m_primaryClient` → ignore. Else map direction → keystroke and call `m_active->keyDown/keyUp` (`BaseClientProxy.h:68-70`): Left → `kKeyLeft` + `KeyModifierSuper|KeyModifierControl`, Right → `kKeyRight` + same, Up → `kKeyTab` + `KeyModifierSuper` (Task View).
   - UNVERIFIED, test first: whether the Windows client synthesises modifiers from the mask alone, or needs explicit `kKeyControl_L` / `kKeySuper_L` down/up events around the key. Also which `KeyButton` value to send (0 is reserved). Check `KeyState::fakeKeyDown` and `MSWindowsKeyState`.
   - Stale-gesture guard: own activation generation counter bumped on `ServerComputerSwitched` and in `forceLeaveClient` (which does not bump `m_seqNum`, `Server.cpp:2027`); gestures carry the generation they started in.
5. **Setting** — `Server::EnableGestures` (`server/enableGestures`) in `Settings.h` struct `Server`, the valid-keys list, and `m_defaultFalseValues`; read with `Settings::value(...)` in `OSXComputer::enable()`. No GUI in v1.
- Done when: unit tests pass; on hardware, swipe left/right on the Mac with the cursor on Windows switches Windows virtual desktops, nothing happens on the Mac, and swipes with the cursor on the Mac still switch Mac Spaces.
- Result (2026-12-04, hardware): swipes left/right/up with the cursor on Windows send Win+Ctrl+Right/Left and Win+Tab; Windows switched desktops and opened Task View. Unit tests 30/31 (only the known `OSXKeyStateTests::fakePollShift` failure).
  - Mapping follows macOS feel: fingers left → desktop on the right (`Win+Ctrl+Right`).
  - 3 or 4 fingers both work (the owner uses 4-finger swipes on the Mac; Windows only knows 3 on its own pads). 5+ ignored. The start point resets when the finger count changes.
  - Swipe down → Escape, only while a swipe up opened Task View and no click or key press happened since (`Server::m_gestureTaskViewOpen`). Verified on hardware 2026-12-04.
  - MultitouchSupport delivers frames through the CFRunLoop of the thread that starts the devices; the core's main thread has no run loop, so `OSXMultitouch` runs its own run-loop thread (first hardware run got no frames without it).
  - Not done from the plan: the stale-gesture generation counter (a swipe is handled within ms, and the cursor cannot move while 3 fingers are down). Default is ON (`server/enableGestures`), since there is no GUI yet.
  - Not yet verified: swipes with the cursor on the Mac still switch Mac Spaces; behaviour after sleep/wake; a Magic Trackpad connected after start (devices are listed once at start).
- Out of scope v1: per-client enable (protocol has no client-OS field; `kMsgHelloBack`/`DINF` carry none), custom mappings, 4-finger gestures.

## Phase 2 — Clipboard text + images

Today (verified on `master`): formats are only `Text`, `HTML`, `Bitmap` (`IClipboard.h:49-55`); macOS only reads `com.microsoft.bmp` for images, so real Mac images (PNG/TIFF) are not sent; default limit 3 MiB (`Settings.cpp:387`); whole payload pushed on screen switch; chunks can block input.

Upstream has an **unmerged** branch `upstream/fix/clipboard-pacing` (34 commits ahead of `master`, tip `b7ce2c45d`) that fixes most of this:
- paces clipboard chunks so input isn't stuck behind them (`f07e7391d`)
- sends the clipboard ahead of a key press or click (`8028109fc`), waits for the mouse to rest before syncing on switch (`1ed8b455b`)
- macOS reads/writes PNG, JPEG and other image formats (`e85e28eab`); Windows reads PNG/JPEG (`5da273ee6`); sends images as files, not raw pixels (`62cf3ac1f`); GIF/SVG/RTF/WebP/TIFF passed unchanged
- polls the Mac clipboard every 100 ms while the pointer is on the Mac (`eae6087e5`); Windows reads off the main thread (`a50129f98`)
- default limit raised to 128 MB (`10c935e4c`); transfers shown in the status bar (`96f36910f`)

Plan:
1. Merge `upstream/fix/clipboard-pacing` into a fork branch (not cherry-pick: the commits depend on each other). Resolve conflicts; build Mac + Windows; run unit tests.
2. Hardware test matrix (the owner): text, rich text, screenshot (Cmd+Shift+Ctrl+4), image copied from browser, image from Windows Snipping Tool; each both directions; plus "copy, switch immediately, paste" timing.
3. Fix only what the matrix shows still failing; log reasons with the branch's transfer logging.
- Risk: the branch is upstream work in progress and may be rewritten; we pin to `b7ce2c45d` and re-merge later. Its protocol minor version is still 8 (stays compatible with stock clients).

## Phase 3 — File copy/paste

Nothing exists on `master`: drag-and-drop + file transfer were removed upstream in `5365e34f0` ("broken on all platforms"). Old Synergy code in git history is reference only, not revived. Its message codes `DFTR`/`DDRG` are still parsed and dropped by `ClientProxy1_5`; not reused.

### Design (revised 2026-12-04 after a code map; waiting for the owner's OK)

Change from the first draft: file bytes travel on the **existing connection, paced**, not on a second TLS connection.
- Why: every socket is served by one `SocketMultiplexer` thread (`net/SocketMultiplexer.cpp`), so a second connection does not isolate input; it would add a token router in `ClientProxyUnknown`, a second fingerprint check/IPC to the GUI per connection (`SecureSocket.cpp:636`), and the shared `static int retry` in `secureAccept/secureConnect` (`SecureSocket.cpp:421,476`).
- Pacing already exists from the merged upstream branch: `ClipboardSender` writes one 64 KiB chunk per `StreamOutputFlushed`, so input messages wait for at most one chunk (well under 1 ms on the LAN). File chunks use the same rule. Both senders share one flush handler (only one handler per event type and target).

1. **Protocol 1.9.** `kProtocolMinorVersion` 8 → 9; `ClientProxy1_9` (server, `ClientProxyUnknown::initProxy` case 9) and `ServerProxy1_9` (client, `Client::setupComputer` case 9). Older peers keep working without files (they negotiate ≤ 1.8; the server never offers files to them).
   New messages, both directions: `DFRQ` request files of clipboard seq N; `DFEN` entry header (index, relative path, size, is-dir); `DFCH` file chunk (index, bytes ≤ 64 KiB); `DFDN` transfer done; `DFER` error/cancel (reason).
2. **Clipboard format `FileList`**, appended before `TotalFormats` (`IClipboard.h`; old peers skip unknown ids). Content: UTF-8 absolute paths of the copied items, one per line. Not `isFile()` (that name already means image/RTF pass-through).
3. **Readers/writers.** macOS: new Obj-C++ helper with `NSPasteboard` (the existing `OSXClipboard` uses the single-item Carbon API) reads/writes multi-item `public.file-url`. Windows: `CF_HDROP` converter (`DROPFILES`) plus the existing Deskflow ownership marker, so our own write is not sent back.
4. **Flow (eager, on the paste side).** The copy side publishes only the path list. When the other side receives a remote `FileList` — server: when it is about to set the Mac clipboard on enter; client: when the clipboard arrives — it sends `DFRQ`. The copy side checks the request matches its current clipboard, walks folders, sends entries and paced chunks. The paste side writes into a staging folder (`~/Library/Caches/Custom Deskflow/incoming/<id>`, `%LOCALAPPDATA%\Custom Deskflow\incoming\<id>`), then sets its local clipboard to the staged top-level items. Paste is then a normal local copy.
   - Until the transfer finishes, pasting gives the previous clipboard. Progress and result go to the log (GUI status bar later).
5. **Safety.** Only the files currently on the copy side's clipboard are served. Received paths are relative and checked (no `..`, no absolute, no drive letters); size limit `server/fileTransferLimit` (MiB, default 2048) checked against the sum before starting; free-space check; partial files deleted on error; staging folders older than 24 h deleted at start.
6. **Scope v1:** Mac (server) ↔ one Windows client. Client-to-client copies are refused with a log line. No lazy/virtual files (v2: `CFSTR_FILEDESCRIPTORW`/`NSFilePromiseProvider`).
7. **Tests:** unit tests for path checks, the transfer state machines (fake stream, as `ServerProxyTests`), and the new proxies' bytes (`ClientProxyTests` pattern). Hardware: Finder → Explorer and back, file, folder, ~1 GB file while moving the mouse, stock client still works.

- Done when: copy file/folder in Finder → paste in Explorer and the reverse, up to the limit; a large copy does not lag the mouse; a stock (1.8) client still works (no files).

## Phase 4 — Drag across the edge

Highest risk; reuses the Phase 3 data connection and staging.
- **Mac → Windows:** when the cursor crosses to Windows with the mouse button held and a drag active (macOS drag pasteboard `NSPasteboardNameDrag` contains file URLs), server sends `DragBegin{FileList}`; client starts an OLE `DoDragDrop` with an `IDataObject` that offers `CF_HDROP` (files fetched first, v1) while the button is held; button release on Windows = drop. Mac side cancels its own drag.
- **Windows → Mac:** client needs to know a drag is in progress when the cursor leaves its screen. Plan: a transparent topmost drop-target window at the exit edge catches `DragEnter` and reads the file list (this is how the old Synergy code did it). Server then starts an `NSDraggingSession` on the Mac with file promises.
- Known hard parts: OLE drag runs its own modal loop on Windows; macOS needs a window to start a dragging session from the background core; timing between button release and drop.
- Start with a time-boxed spike (2–3 days) for Mac → Windows only; decide go/no-go with the owner before Windows → Mac.

### Decision 2026-12-07: native drag (option A), paused until the owner says "continue"

the owner chose native drag (drop lands where the button is released) over the simple "always drop on the Desktop" version. Build is paused until the owner says continue. Build order, each direction with a hardware check:
1. **Switch with a button held:** `Server::isSwitchOkay` locks while a button is down (`Server.cpp` ~855, via `Computer::isLockedToComputer`). Allow the switch only while a file drag is active; send the client a mouse-down after `enter`.
2. **Mac → Windows:** read file URLs from `NSPasteboardNameDrag` (unused helper `OSXPasteboardPeeker.m` shows the idea), cancel the Mac drag (planned: post Escape; untested), start the Phase 3 fetch at once. On Windows a small helper exe started as the session user (as the PowerShell clipboard reader is) runs `DoDragDrop` with `CF_HDROP` of the staged paths. The client delays injecting the mouse-up until the files are staged. Hardware check: Finder → Explorer folder.
3. **Windows → Mac, detect:** a transparent topmost drop-target window (owned by the user-run helper, since UIPI blocks Explorer → SYSTEM drops) appears at the exit edge while a button is held; `DragEnter` reads `CF_HDROP`. On release on the Mac the client injects mouse-up over that window, which returns `DROPEFFECT_NONE`, so Explorer cancels cleanly.
4. **Windows → Mac, drop:** start an `NSDraggingSession` on the core's main thread (QApplication owns NSApp) with `NSFilePromiseProvider`; Finder asks for the file at drop and shows progress while the transfer completes. Fallback if a background process cannot start the session: start it from the GUI app. Hardware check: Explorer → Mac desktop / Finder.
5. Tests, one commit per direction, no push.

Protocol 1.10 adds two drag messages (begin / files-in-drag); data still goes over the 1.9 file messages. Old `DDRG`/`DFTR` stubs stay unused. Estimate 1.5–2 days. Main risks: cancelling the Mac drag cleanly; starting a Mac drag while the physical button is already down.


### Status 2026-12-09: built, works both ways on hardware

Differences from the plan above, found on hardware:
- **Protocol:** stays 1.9; one message `DFDG` list, both directions (server → client: a drag crossed onto you; client → server: a drag is at your edge). Data goes over the file messages.
- **Edge lock on a client** follows the presses and releases the server relayed (`Server::m_heldButtons`), not the Mac's own button state, which is wrong while the cursor is on a client (keeps a button down after a release passed on; misses a press).
- **Windows helper** `deskflow-user-helper.exe` (run as the user): `files` (clipboard file list, ~50 ms, replaced PowerShell), `drag <list>` (DoDragDrop from a window under the cursor), `edge` (drop targets on the screen edges while the left button is held).
- **Mac drag of Windows files** is started by the app, not the core: windows of the background core get no clicks. The app shows a non-activating panel under the cursor, posts a press onto it once the window server shows it there, and starts `beginDraggingSession` from that press.
- **The real release is replaced on the Mac:** macOS discards a release whose press it never saw (the press went down on Windows), so the core's event tap posts a release in its place (and holds it until the files arrived).
- **Diagnosis logs:** `~/Library/Logs/Custom Deskflow/drag.log` (app side) and "drag watch" lines in the core log for 30 s after a drag starts.
- **Open:** a drop on top of a file icon or onto a name that already exists can be refused by Finder (seen once, not confirmed).

---

## Open questions

1. Windows build: on the Windows PC, or GitHub Actions on a private fork (needs a push)?
2. Phase order OK (gestures first because they need no Windows build)? Or clipboard first?
3. Phase 2: OK to merge the unmerged upstream branch `fix/clipboard-pacing` instead of writing our own clipboard fixes?
4. Phase 3: file size limit default (2 GB proposed) and v1 eager fetch OK?

## Repo rules

- `AGENTS.md`: no PRs, issues or comments on the upstream repository.
- Nothing is pushed or deployed without the owner's explicit OK.
