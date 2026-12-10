#!/usr/bin/env node
// Custom Deskflow: renders the README GIFs from scenes.html with headless Chrome and ffmpeg.
// Usage: node tools/readme-gifs/render.mjs [scene ...]     (default: the hero, which plays every scene;
//        name a scene, e.g. drag, to also get its own GIF)
// Needs Google Chrome and ffmpeg; no npm packages (Chrome is driven over its DevTools protocol).
// SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

import { spawn, execFileSync } from 'node:child_process';
import { mkdtempSync, mkdirSync, writeFileSync, rmSync, statSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const root = resolve(here, '../..');
const outDir = join(root, 'docs/media');
const CHROME = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
const PORT = 9333;
const FPS = { scene: 25, hero: 20 };
const WIDTH = { scene: 760, hero: 880 };
const SCENES = { drag: 'drag-and-drop', copy: 'copy-paste-files', swipe: 'trackpad-gestures', clip: 'clipboard-and-scroll', layout: 'screen-layout' };

const work = mkdtempSync(join(tmpdir(), 'deskflow-gifs-'));
const chrome = spawn(CHROME, [
  '--headless=new', `--remote-debugging-port=${PORT}`, `--user-data-dir=${join(work, 'profile')}`,
  '--hide-scrollbars', '--force-device-scale-factor=1', '--no-first-run', 'about:blank',
], { stdio: 'ignore' });

const sleep = ms => new Promise(r => setTimeout(r, ms));
async function target() {
  for (let i = 0; i < 50; i++) {
    try {
      const list = await (await fetch(`http://127.0.0.1:${PORT}/json/list`)).json();
      const page = list.find(t => t.type === 'page');
      if (page) return page.webSocketDebuggerUrl;
    } catch {}
    await sleep(200);
  }
  throw new Error('Chrome did not start');
}

const ws = new WebSocket(await target());
await new Promise(r => ws.addEventListener('open', r, { once: true }));
let nextId = 1;
const pending = new Map();
ws.addEventListener('message', e => {
  const msg = JSON.parse(e.data);
  if (msg.id && pending.has(msg.id)) {
    const { ok, fail } = pending.get(msg.id);
    pending.delete(msg.id);
    msg.error ? fail(new Error(msg.error.message)) : ok(msg.result);
  }
});
const send = (method, params = {}) =>
  new Promise((ok, fail) => {
    const id = nextId++;
    pending.set(id, { ok, fail });
    ws.send(JSON.stringify({ id, method, params }));
  });
const evaluate = async expression => (await send('Runtime.evaluate', { expression, returnByValue: true })).result.value;

await send('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });
await send('Page.navigate', { url: pathToFileURL(join(here, 'scenes.html')).href });
for (let i = 0; i < 50 && (await evaluate('typeof renderFrame')) !== 'function'; i++) await sleep(100);
const durations = await evaluate('sceneDurations');

async function frames(name, fps) {
  const dir = join(work, name);
  mkdirSync(dir, { recursive: true });
  const count = Math.round(durations[name] * fps);
  for (let i = 0; i < count; i++) {
    await evaluate(`renderFrame(${JSON.stringify(name)}, ${i / fps})`);
    const shot = await send('Page.captureScreenshot', { format: 'png', clip: { x: 0, y: 0, width: 1280, height: 720, scale: 1 } });
    writeFileSync(join(dir, `f${String(i).padStart(4, '0')}.png`), Buffer.from(shot.data, 'base64'));
  }
  return dir;
}

function gif(input, inputArgs, width, fps, out) {
  // one palette for the whole loop, few colours change between frames, so the file stays small
  const filter = `fps=${fps},scale=${width}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=128:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle`;
  execFileSync('ffmpeg', ['-v', 'error', '-y', ...inputArgs, '-i', input, '-filter_complex', filter, '-loop', '0', out]);
  console.log(`${out.replace(root + '/', '')}: ${(statSync(out).size / 1024 / 1024).toFixed(2)} MB`);
}

mkdirSync(outDir, { recursive: true });
const wanted = process.argv.slice(2).length ? process.argv.slice(2) : ['hero'];
try {
  for (const name of wanted.filter(n => n !== 'hero')) {
    const dir = await frames(name, FPS.scene);
    gif(join(dir, 'f%04d.png'), ['-framerate', String(FPS.scene)], WIDTH.scene, FPS.scene, join(outDir, `${SCENES[name]}.gif`));
  }
  if (wanted.includes('hero')) {
    // each scene as a short video, joined with a soft crossfade, so nothing jumps between them
    const parts = [];
    for (const name of Object.keys(SCENES)) {
      const dir = await frames(`${name}`, FPS.hero);
      const mp4 = join(work, `${name}.mp4`);
      execFileSync('ffmpeg', ['-v', 'error', '-y', '-framerate', String(FPS.hero), '-i', join(dir, 'f%04d.png'), '-pix_fmt', 'yuv444p', '-c:v', 'libx264', '-crf', '8', mp4]);
      parts.push({ mp4, d: durations[name] });
    }
    const X = 0.5;
    const inputs = parts.flatMap(p => ['-i', p.mp4]);
    let chain = '', last = '[0:v]', offset = 0;
    parts.slice(1).forEach((p, i) => {
      offset += parts[i].d - X;
      const label = `[x${i}]`;
      chain += `${last}[${i + 1}:v]xfade=transition=fade:duration=${X}:offset=${offset.toFixed(3)}${label};`;
      last = label;
    });
    const joined = join(work, 'hero.mp4');
    execFileSync('ffmpeg', ['-v', 'error', '-y', ...inputs, '-filter_complex', chain.slice(0, -1), '-map', last, '-pix_fmt', 'yuv444p', '-c:v', 'libx264', '-crf', '8', joined]);
    gif(joined, [], WIDTH.hero, FPS.hero, join(outDir, 'hero.gif'));
  }
} finally {
  ws.close();
  chrome.kill();
  rmSync(work, { recursive: true, force: true });
}
