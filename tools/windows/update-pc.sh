#!/usr/bin/env bash
# Custom Deskflow: send the committed code to the Windows PC, build it there and restart the app.
# Usage: tools/windows/update-pc.sh        (PC_HOST overrides the SSH target)
# Sends HEAD only: uncommitted changes are NOT sent. Setup: docs/fork/WINDOWS-SETUP.md.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
PC_HOST="${PC_HOST:-<user>@<pc-address>}"

if [[ -n "$(git status --porcelain --untracked-files=no)" ]]; then
  echo "Note: uncommitted changes are not sent; the PC builds $(git rev-parse --short HEAD)." >&2
fi

git push -q -f pc HEAD:refs/heads/mac
ssh "$PC_HOST" 'cd C:\src\deskflow; git reset -q --hard mac; powershell -NoProfile -ExecutionPolicy Bypass -File C:\src\deskflow\tools\windows\update.ps1'
