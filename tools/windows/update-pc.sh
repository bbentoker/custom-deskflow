#!/usr/bin/env bash
# SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
# SPDX-License-Identifier: MIT
# Custom Deskflow: send the committed code to the Windows PC, build it there and restart the app.
# Usage: tools/windows/update-pc.sh        (the SSH target: PC_HOST or git config custom.pcHost)
# Sends HEAD only: uncommitted changes are NOT sent. Setup: docs/fork/WINDOWS-SETUP.md.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
# the PC to update, as user@address: PC_HOST, or once per clone: git config custom.pcHost user@address
PC_HOST="${PC_HOST:-$(git config --get custom.pcHost || true)}"
if [[ -z "$PC_HOST" ]]; then
  echo "Set the PC to update: PC_HOST=user@address $0, or git config custom.pcHost user@address" >&2
  exit 1
fi

if [[ -n "$(git status --porcelain --untracked-files=no)" ]]; then
  echo "Note: uncommitted changes are not sent; the PC builds $(git rev-parse --short HEAD)." >&2
fi

git push -q -f pc HEAD:refs/heads/mac
ssh "$PC_HOST" 'cd C:\src\deskflow; git reset -q --hard mac; powershell -NoProfile -ExecutionPolicy Bypass -File C:\src\deskflow\tools\windows\update.ps1'
