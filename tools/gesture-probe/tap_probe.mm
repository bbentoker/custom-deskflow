// SPDX-FileCopyrightText: 2026 Deskflow Developers
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
//
// Feasibility probe A/C (public API): which trackpad gesture events reach a
// session-level CGEventTap, and can the tap swallow them?
//
// Usage: tap_probe [--block] [--seconds N]
//   default : log every non-mouse-move event type; dump fields of gesture types.
//   --block : additionally return NULL for gesture-type events (29, 30, 31,
//             and any type >= 29). Auto-exits after N seconds (default 20) so
//             a broken probe can never leave the system without gestures.
//
// Needs Accessibility (and on recent macOS, Input Monitoring) permission for
// the terminal that runs it. Development tool only; not shipped.

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static bool g_block = false;
static CFMachPortRef g_tap = nullptr;

static bool isGestureType(CGEventType t)
{
  return static_cast<int>(t) >= 29 && static_cast<int>(t) < 0x7fffffff && t != kCGEventTapDisabledByTimeout &&
         t != kCGEventTapDisabledByUserInput;
}

static CGEventRef callback(CGEventTapProxy, CGEventType type, CGEventRef event, void *)
{
  if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
    printf("!! tap disabled (%s) - re-enabling\n", type == kCGEventTapDisabledByTimeout ? "timeout" : "user");
    CGEventTapEnable(g_tap, true);
    return event;
  }
  if (type == kCGEventMouseMoved)
    return event;

  const double t = CGEventGetTimestamp(event) / 1e9;
  if (!isGestureType(type)) {
    printf("%.3f type=%d\n", t, type);
    return event;
  }

  NSEvent *ns = nil;
  @try {
    ns = [NSEvent eventWithCGEvent:event];
  } @catch (...) {
  }
  printf(
      "%.3f GESTURE type=%d ns.type=%ld phase=%ld momentum=%ld", t, type, ns ? (long)ns.type : -1L,
      ns ? (long)ns.phase : -1L, ns ? (long)ns.momentumPhase : -1L
  );
  if (ns && ns.type == NSEventTypeGesture) {
    @try {
      printf(" touches=%lu", (unsigned long)[ns touchesMatchingPhase:NSTouchPhaseAny inView:nil].count);
    } @catch (...) {
    }
  }
  printf("\n   fields:");
  // Dump non-zero integer/double fields in the private gesture range.
  for (int f = 40; f < 200; ++f) {
    int64_t iv = CGEventGetIntegerValueField(event, (CGEventField)f);
    double dv = CGEventGetDoubleValueField(event, (CGEventField)f);
    if (iv != 0 || dv != 0.0)
      printf(" [%d]=%lld/%.4f", f, (long long)iv, dv);
  }
  printf("%s\n", g_block ? "  -> BLOCKED" : "");
  fflush(stdout);
  return g_block ? nullptr : event;
}

int main(int argc, char **argv)
{
  int seconds = 20;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--block"))
      g_block = true;
    else if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
      seconds = atoi(argv[++i]);
  }
  if (seconds <= 0 || seconds > 120)
    seconds = 20;

  @autoreleasepool {
    [NSApplication sharedApplication]; // NSEvent eventWithCGEvent needs AppKit initialised.
    g_tap = CGEventTapCreate(
        kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, kCGEventMaskForAllEvents, callback, nullptr
    );
    if (!g_tap) {
      fprintf(stderr, "CGEventTapCreate failed: grant Accessibility/Input Monitoring to this terminal.\n");
      return 1;
    }
    CFRunLoopSourceRef src = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, g_tap, 0);
    CFRunLoopAddSource(CFRunLoopGetCurrent(), src, kCFRunLoopCommonModes);
    CGEventTapEnable(g_tap, true);
    printf("tap_probe: %s mode, running %d s. Do 3-finger swipes now.\n", g_block ? "BLOCK" : "observe", seconds);
    fflush(stdout);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
    CGEventTapEnable(g_tap, false);
    printf("tap_probe: done, tap removed.\n");
  }
  return 0;
}
