# Custom Deskflow

**Use your Mac's keyboard and trackpad on your Windows PC.**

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

## Download

Get the files from the [latest release](https://github.com/bbentoker/custom-deskflow/releases/latest).
Install Custom Deskflow on **both** computers.

| Your computer | File | Needs |
| --- | --- | --- |
| Mac with Apple Silicon (M1 or newer) | `custom-deskflow-…-macos-arm64.dmg` | macOS 15 or newer |
| Mac with an Intel chip | `custom-deskflow-…-macos-x86_64.dmg` | macOS 15 or newer |
| Windows PC (64-bit) | `custom-deskflow-…-win-x64.msi` | Microsoft Visual C++ Redistributable |

The apps are not signed, so your computer asks you to confirm the first time.

### Mac

1. Open the dmg and drag **Custom Deskflow** to Applications.
2. Open it. macOS blocks it.
3. Go to **System Settings → Privacy & Security** and click **Open Anyway**.
   Or run this in Terminal instead, then open the app:

   ```bash
   xattr -dr com.apple.quarantine "/Applications/Custom Deskflow.app"
   ```

4. Allow the Accessibility permission in **System Settings → Privacy & Security → Accessibility**, then open
   the app again. If macOS asks for access to the local network, allow it.

### Windows

1. Install the latest [Microsoft Visual C++ Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe).
2. Run the `.msi`. If SmartScreen appears, choose **More info**, then **Run anyway**.
3. Open **Custom Deskflow** from the Start menu.

There is also a `-portable.zip`. It needs no installation, but it has no background service, so it does not work
over administrator windows or the login screen.

### Updates

The app can check for new versions and links to the download. It does not update itself: download the new file
and install it on both computers. After an update, macOS can forget the Accessibility permission: remove Custom
Deskflow from that list and add it again.

## Connect the two computers

Both computers must be on the same network.

1. **On the Mac**, select **Use this computer's keyboard and mouse**, then click **Start**. The window shows the
   Mac's address as **Suggested IP**.
2. **On Windows**, select **Use another computer's mouse and keyboard**, type that IP address into
   **Connect to**, then click **Connect**.
3. Each computer shows a fingerprint the first time. Check that it matches the one on the other computer, then
   click **Yes**.
4. The Mac tells you that a new client was accepted. Close that message, and in **Server Configuration** drag
   the Windows screen to where it stands on your desk. Click **OK**.
5. Move the cursor over the edge where the two screens touch.

If it does not connect, check that the firewall on the Mac allows Custom Deskflow and that nothing blocks
port 24800.

## What works where

| Setup | What works |
| --- | --- |
| Mac server + Windows client | Everything. Tested. |
| Windows server + Mac client | Keyboard, mouse and clipboard. File copy is expected to work, but is untested. No file drag, gestures or brightness keys. |
| Linux | Basic sharing only. Untested. No file features. |
| Several clients | Untested. Files cannot be copied from one client to another. |
| Official Deskflow on the other computer | Basic sharing. No file features. |

The **server** is the computer whose keyboard and trackpad you use. The **client** is the other one.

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

When the server's IP address changes, type the new one and click Connect: the client restarts with it. Or let it find the server itself: with TLS and fingerprint checks on, the server announces itself on the local network (UDP, same port number as the connection), and a client that cannot connect for a few seconds switches to a server whose fingerprint it already trusts. The first connection always needs the IP address. Settings: `server/announce` and `client/autoFindServer`, both on by default.

### Mac-style shortcuts

A per-computer option for a Windows PC driven from a Mac keyboard (Computer settings, under Modifier keys). With it on, ⌘ works like on a Mac: ⌘Tab switches windows (Alt+Tab), ⌘C copies (Ctrl+C), ⌘Q closes a window (Alt+F4), ⌘Space opens search, ⌘M minimizes, ⌘⇧S takes a screenshot (Win+Shift+S). ⌥Tab opens Task View. ⌃ becomes the Windows key (⌃ alone opens Start, ⌃L locks). ⌃Tab stays Ctrl+Tab. It overrides the Ctrl, Alt and Super modifier settings; other ⌥ shortcuts and characters work as before. The client does the translation, so the PC needs this fork.

### Brightness keys on Windows

With the cursor on a Windows laptop, the Mac's brightness keys change that laptop's screen in steps of 10%. Only built-in displays are supported, not external monitors, and Windows shows no brightness bar.

## Status

This is a personal project, shared as is. It is tested with a Mac on macOS 26 as the server and one Windows 10
PC as the client. It uses protocol 1.9 and official Deskflow uses 1.8, so the two still connect, without the
file features.

## Build from source

You do not need this if you use the [download](#download). Build the app on each computer, then
[connect them](#connect-the-two-computers).

`-DDESKFLOW_DEV_IDENTITY=ON` names the app "Custom Deskflow" and gives it its own settings, so it can stay
next to an official Deskflow. Run only one of the two at a time: their background services block each other.

### Mac

You need [Homebrew](https://brew.sh) and Apple's command line tools (`xcode-select --install`).

1. Install the build tools. Qt is a large download.

   ```bash
   brew install cmake ninja openssl@3 qt
   ```

2. Get the source and build it:

   ```bash
   git clone https://github.com/bbentoker/custom-deskflow.git
   cd custom-deskflow
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DDESKFLOW_DEV_IDENTITY=ON -DSKIP_BUILD_TESTS=ON \
     -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix openssl@3)"
   cmake --build build
   ```

3. Install it to Applications:

   ```bash
   rm -rf "/Applications/Custom Deskflow.app"
   ditto "build/bin/Custom Deskflow.app" "/Applications/Custom Deskflow.app"
   ```

   The app uses the Qt from Homebrew, so keep `qt` installed. Do not use `cmake --install` with Homebrew's Qt:
   it leaves out the part that draws the icons, and the buttons stay empty.

4. Open **Custom Deskflow**. macOS asks for the Accessibility permission and the app closes. Turn it on in
   **System Settings → Privacy & Security → Accessibility**, then open the app again. If macOS also asks
   for access to the local network, allow it.

After a rebuild, macOS can forget the Accessibility permission. Remove Custom Deskflow from that list and add
it again, or sign your builds with your own certificate: see
[macOS codesign](docs/dev/build.md#macos-codesign).

### Windows

1. Install the tools, in PowerShell:

   ```powershell
   winget install Git.Git
   winget install Microsoft.DotNet.SDK.9
   winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Runtimes.x86.x64.Spectre --includeRecommended"
   ```

2. Install Qt 6.7 or newer with the [Qt online installer](https://www.qt.io/download-qt-installer-oss)
   (needs a free Qt account). Choose the **MSVC 2022 64-bit** kit.

3. Open a new PowerShell window. Install vcpkg, which builds OpenSSL, and WiX, which makes the installer:

   ```powershell
   git clone https://github.com/microsoft/vcpkg C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   dotnet tool install --global wix --version 5.0.2
   wix extension add --global WixToolset.UI.wixext/5.0.2
   wix extension add --global WixToolset.Util.wixext/5.0.2
   wix extension add --global WixToolset.Firewall.wixext/5.0.2
   ```

4. Open **x64 Native Tools Command Prompt for VS 2022** from the Start menu. Put your Qt version in the first
   line, then get the source and build it. Keep the folder path short. The first run also builds OpenSSL, so it
   takes longer.

   ```bat
   set PATH=C:\Qt\6.12.1\msvc2022_64\bin;%PATH%
   mkdir C:\src
   cd /d C:\src
   git clone https://github.com/bbentoker/custom-deskflow.git
   cd custom-deskflow
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
     -DDESKFLOW_DEV_IDENTITY=ON -DSKIP_BUILD_TESTS=ON ^
     -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake ^
     -DVCPKG_TARGET_TRIPLET=x64-windows-release
   cmake --build build --target package
   ```

5. Run the installer `build\custom-deskflow-…-win-x64.msi`. It also adds the background service, which lets
   the mouse work over administrator windows and the login screen, and the firewall rules. Then open
   **Custom Deskflow** from the Start menu.

   Without WiX, the last command stops with `Could not find the 'wix' executable`, but it has already made
   `build\custom-deskflow-…-win-x64-portable.zip`. Unpack that and run `custom-deskflow.exe`. It has no
   service, so the cursor can stop over administrator windows.

### Update a source build

Quit the app on that computer, then in the `custom-deskflow` folder:

```bash
git checkout -- translations
git pull
```

Then repeat the build and install steps. The first command drops changes the build makes to the translation
files. Update both computers, so that they have the same features.

### Other systems and details

Linux is not tested with this fork; Deskflow's own [build guide](docs/dev/build.md) covers its packages and all
build options. My own setup notes are in [MAC-SETUP.md](docs/fork/MAC-SETUP.md) and
[WINDOWS-SETUP.md](docs/fork/WINDOWS-SETUP.md).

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

## Report a problem

Open an [issue on this fork](https://github.com/bbentoker/custom-deskflow/issues). For security problems, do not
open an issue: follow the [security policy](docs/Security.md).

## Credits and license

All the hard work is Deskflow's, and before it Synergy's and Barrier's. This fork only adds the features
above on top of [deskflow/deskflow](https://github.com/deskflow/deskflow), and it is not endorsed by
that project.

Licensed like Deskflow, under GPL-2.0-only with the OpenSSL exception. See [LICENSE](LICENSE).
Deskflow's own readme is kept in [docs/Readme.md](docs/Readme.md).
