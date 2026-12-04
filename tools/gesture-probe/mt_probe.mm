// SPDX-FileCopyrightText: 2026 Deskflow Developers
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
//
// Feasibility probe A (private API): can MultitouchSupport.framework deliver
// raw contact frames (finger count + normalised positions) on this macOS?
//
// The framework is loaded with dlopen and every symbol is checked before use.
// The contact struct below is a minimal, self-written declaration of the
// widely observed layout; the probe sanity-checks every frame and reports
// frames that look wrong instead of trusting the layout.
//
// Usage: mt_probe [--seconds N]   (default 20)
// Development tool only; not shipped.

#import <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>

namespace {

struct MTPoint
{
  float x, y;
};
struct MTVector
{
  MTPoint position, velocity;
};
struct MTContact // observed layout, 96 bytes on arm64/x86_64
{
  int32_t frame;
  double timestamp;
  int32_t identifier;
  int32_t state;
  int32_t fingerId;
  int32_t handId;
  MTVector normalized;
  float size;
  int32_t reserved1;
  float angle;
  float majorAxis;
  float minorAxis;
  MTVector absolute;
  int32_t reserved2[2];
  float density;
};
static_assert(sizeof(MTContact) == 96, "unexpected MTContact size");

using MTDeviceRef = void *;
using ContactCallback = int (*)(MTDeviceRef, const MTContact *, int32_t, double, int32_t);
using FnCreateList = CFArrayRef (*)();
using FnRegister = void (*)(MTDeviceRef, ContactCallback);
using FnUnregister = void (*)(MTDeviceRef, ContactCallback);
using FnStart = int32_t (*)(MTDeviceRef, int32_t);
using FnStop = int32_t (*)(MTDeviceRef);

std::atomic<long> g_frames{0}, g_bad{0};
int g_lastCount = -1;
float g_startX = 0, g_startY = 0;

bool plausible(const MTContact *c, int n)
{
  if (n < 0 || n > 20)
    return false;
  for (int i = 0; i < n; ++i) {
    const auto &p = c[i].normalized.position;
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || p.x < -0.1f || p.x > 1.1f || p.y < -0.1f || p.y > 1.1f)
      return false;
    if (c[i].state < 0 || c[i].state > 7)
      return false;
  }
  return true;
}

int onFrame(MTDeviceRef, const MTContact *contacts, int32_t n, double ts, int32_t)
{
  g_frames++;
  if (!plausible(contacts, n)) {
    g_bad++;
    return 0;
  }
  float cx = 0, cy = 0;
  for (int i = 0; i < n; ++i) {
    cx += contacts[i].normalized.position.x;
    cy += contacts[i].normalized.position.y;
  }
  if (n > 0) {
    cx /= n;
    cy /= n;
  }
  // Log only on finger-count changes (no per-frame logging).
  if (n != g_lastCount) {
    if (g_lastCount >= 3 && n < g_lastCount)
      printf("%.3f   %d-finger move: dx=%+.3f dy=%+.3f\n", ts, g_lastCount, cx - g_startX, cy - g_startY);
    printf("%.3f fingers=%d centroid=(%.3f,%.3f) states=", ts, n, cx, cy);
    for (int i = 0; i < n; ++i)
      printf("%d", contacts[i].state);
    printf("\n");
    fflush(stdout);
    g_lastCount = n;
    g_startX = cx;
    g_startY = cy;
  }
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  int seconds = 20;
  for (int i = 1; i < argc; ++i)
    if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
      seconds = atoi(argv[++i]);
  if (seconds <= 0 || seconds > 120)
    seconds = 20;

  void *h = dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport", RTLD_NOW);
  if (!h) {
    printf("RESULT: framework not loadable: %s\n", dlerror());
    return 2;
  }
  auto createList = reinterpret_cast<FnCreateList>(dlsym(h, "MTDeviceCreateList"));
  auto reg = reinterpret_cast<FnRegister>(dlsym(h, "MTRegisterContactFrameCallback"));
  auto unreg = reinterpret_cast<FnUnregister>(dlsym(h, "MTUnregisterContactFrameCallback"));
  auto start = reinterpret_cast<FnStart>(dlsym(h, "MTDeviceStart"));
  auto stop = reinterpret_cast<FnStop>(dlsym(h, "MTDeviceStop"));
  printf(
      "symbols: createList=%d register=%d unregister=%d start=%d stop=%d\n", !!createList, !!reg, !!unreg, !!start,
      !!stop
  );
  if (!createList || !reg || !unreg || !start || !stop) {
    printf("RESULT: missing symbols\n");
    return 3;
  }
  CFArrayRef devices = createList();
  CFIndex count = devices ? CFArrayGetCount(devices) : 0;
  printf("devices: %ld\n", (long)count);
  for (CFIndex i = 0; i < count; ++i) {
    auto dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
    reg(dev, onFrame);
    printf("device %ld start=%d\n", (long)i, start(dev, 0));
  }
  printf("mt_probe: running %d s. Do 2-, 3- and 4-finger swipes now.\n", seconds);
  fflush(stdout);
  CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
  for (CFIndex i = 0; i < count; ++i) {
    auto dev = (MTDeviceRef)CFArrayGetValueAtIndex(devices, i);
    unreg(dev, onFrame);
    stop(dev);
  }
  printf("RESULT: frames=%ld implausible=%ld\n", g_frames.load(), g_bad.load());
  if (devices)
    CFRelease(devices);
  return 0;
}
