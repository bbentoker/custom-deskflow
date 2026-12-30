# Custom Deskflow

**One keyboard, mouse and trackpad for a Mac and a Windows PC, working as if they were one computer.**

<p align="center"><img src="docs/media/hero.webp" width="880" alt="A walnut desk with a Windows PC, a monitor and a MacBook sharing one keyboard and trackpad: the cursor crosses between the screens, a file is dragged over, a photo is copied and pasted, and a trackpad swipe opens Task View"></p>

- **Drag and drop files** between the Mac and Windows, both ways.
- **Copy and paste files**, images and text from one computer to the other.
- **Mac trackpad gestures on Windows:** swipe to switch desktops and open Task View; smooth scrolling.
- **A free screen layout:** place each screen where it stands on your desk, even diagonally; the cursor crosses only where they touch.

<sub>The animation is an illustration of the features, not a screen recording.</sub>

> **This is an unofficial, personal fork of [Deskflow](https://github.com/deskflow/deskflow).**
> It is not made, reviewed or supported by the Deskflow project. For the official app, downloads and
> support, go to [deskflow.org](https://deskflow.org) and [github.com/deskflow/deskflow](https://github.com/deskflow/deskflow).
> Please do not report problems with this fork to the Deskflow team.

Deskflow lets you use one keyboard and mouse across several computers. This fork adds the features I
was missing when working between a Mac and a Windows PC every day.

## What this fork adds

### Drag and drop files

Drag a file across the screen edge and drop it on the other computer: on the desktop or into a folder window. Works both ways.


### Copy and paste files

Copy files or folders in Finder or Explorer and paste them on the other computer. A notification tells you when they are ready to paste.


### Trackpad gestures

With the cursor on Windows, swipe on the Mac trackpad with 3 or 4 fingers: left and right switch Windows desktops, up opens Task View, down closes it. The Mission Control key (F3) opens and closes Task View too. It can also be a hotkey, for example to switch between the computers; ⌥Tab then opens Mission Control on the Mac.

In a browser or File Explorer on Windows, a quick flick with two fingers goes back (right) or forward (left). Slower sideways scrolling still scrolls.


### Faster clipboard and smooth scrolling

Text, rich text, HTML and images (PNG, JPEG, GIF, SVG, WebP, TIFF) copy both ways. Large copies are sent in small pieces, so the mouse never freezes while they travel. Trackpad scrolling on Windows follows your fingers in both directions, instead of jumping in wheel steps.


### Free screen layout

The server's layout is a canvas, like the displays in macOS Settings. Each computer is drawn at its real screen size and can be dragged anywhere: up and to the left, half over another, side by side. Where two screens touch, the seam glows, and that part is exactly where the cursor crosses; the rest of the edge stays a wall. Screens that meet only at a corner cross there when you push the cursor into that corner.

### Reconnect on a new address

When the server's IP address changes, type the new one and click Connect: the client restarts with it. Or let it find the server itself: with TLS and fingerprint checks on, the server announces itself on the local network (UDP, same port number as the connection), and a client that cannot connect for a few seconds switches to a server whose fingerprint it already trusts. Settings: `server/announce` and `client/autoFindServer`, both on by default.

### Mac-style shortcuts

A per-computer option for a Windows PC driven from a Mac keyboard (Computer settings, under Modifier keys). With it on, ⌘ works like on a Mac: ⌘Tab switches windows (Alt+Tab), ⌘C copies (Ctrl+C), ⌘Q closes a window (Alt+F4), ⌘Space opens search, ⌘M minimizes, ⌘⇧S takes a screenshot (Win+Shift+S). ⌥Tab opens Task View. ⌃ becomes the Windows key (⌃ alone opens Start, ⌃L locks). ⌃Tab stays Ctrl+Tab. It overrides the Ctrl, Alt and Super modifier settings; other ⌥ shortcuts and characters work as before. The client does the translation, so the PC needs this fork.

### Brightness keys on Windows

With the cursor on a Windows laptop, the Mac's brightness keys change that laptop's screen in steps of 10%. Only built-in displays are supported, not external monitors, and Windows shows no brightness bar.

## Status

This is a personal project, shared as is.

- **Tested:** a Mac on macOS 26 as the server, with one Windows 10 PC as the client.
- **Not tested:** Linux, Windows as the server, a Mac as the client, more than one client.
- **Works with official Deskflow:** yes, for everything Deskflow already does. Copying and dragging files needs this fork on both computers (it uses protocol 1.9; official Deskflow uses 1.8 and simply does not get the file features).
- **No prebuilt downloads.** You build it from source.

## Building

Follow Deskflow's own [build guide](docs/dev/build.md), then:

- Configure with `-DDESKFLOW_DEV_IDENTITY=ON` to name the app "Custom Deskflow", with its own settings, so it can live next to an official Deskflow install. Run only one of them at a time: their background services block each other.
- On a Mac, a stable code signature keeps the Accessibility permission across rebuilds; see [docs/fork/MAC-SETUP.md](docs/fork/MAC-SETUP.md).
- Notes on how I build the Windows client: [docs/fork/WINDOWS-SETUP.md](docs/fork/WINDOWS-SETUP.md).

## How the file features work

- Files travel over the existing Deskflow connection in 64 KiB pieces, between input events, so typing and moving the mouse stay smooth during a large copy.
- The receiving computer checks every path, the free space and a size limit (`core/fileTransferLimit`, 2048 MiB by default) before writing anything. Received files are kept in a staging folder for 24 hours.
- On Windows, a small helper (`deskflow-user-helper.exe`) runs as the logged-in user, because Windows hides copied files and drags from background services.
- Design notes: [docs/fork/PLAN.md](docs/fork/PLAN.md) and [docs/gestures](docs/gestures).
- The README animations are drawn in [tools/readme-gifs](tools/readme-gifs) and made with `node tools/readme-gifs/render.mjs` (needs Google Chrome and ffmpeg).

## Known limits

- Dropping a dragged file on top of another file's icon, or onto a name that already exists, can be refused.
- Network paths (`\\server\share`) are not copied from Windows.
- The gestures read the Mac trackpad through a private macOS framework, which a future macOS update could change.

## Credits and license

All the hard work is Deskflow's, and before it Synergy's and Barrier's. This fork only adds the features
above on top of [deskflow/deskflow](https://github.com/deskflow/deskflow), and it is not endorsed by
that project.

Licensed like Deskflow, under GPL-2.0-only with the OpenSSL exception. See [LICENSE](LICENSE).
Deskflow's own readme is kept in [docs/Readme.md](docs/Readme.md).
