# Mac dev build (server)

## Signing (keeps Accessibility across rebuilds)

- An ad-hoc signature changes with every build, and macOS then drops the app's Accessibility grant ("assistive devices does not trust this process").
- Fix (2026-12-04): a self-signed code-signing certificate **Custom Deskflow Dev** in the login keychain (key usable by `/usr/bin/codesign` only), passed to upstream's dev signing hook: `cmake -S . -B build -DAPPLE_CODESIGN_DEV="Custom Deskflow Dev"` (`cmake/MacCodesign.cmake`).
- The designated requirement becomes `identifier "org.deskflow.custom-deskflow" and certificate leaf = H"0e4b…19f0"`, which is stable across builds. Verified: after a rebuild the core started with no Accessibility error and without re-granting.
- `security find-identity` shows the certificate as `CSSMERR_TP_NOT_TRUSTED`; signing works anyway.

## Logs

- Core log file (set 2026-12-04 in `~/Library/Custom Deskflow/Custom Deskflow.conf`, `[log]`): `~/Library/Logs/Custom Deskflow/core.log`, level Debug.
- Gesture lines: `gestures: reading N multitouch device(s)` at start; `gesture: swipe <dir> -> key … on "<client>"` per swipe.
- Edit the conf only while the GUI is not running: closing the window hides it in the menu bar, it keeps running.
