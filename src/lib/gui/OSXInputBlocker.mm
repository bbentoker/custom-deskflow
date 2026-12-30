/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#import "OSXInputBlocker.h"

#import <Cocoa/Cocoa.h>
#import <IOKit/hidsystem/IOLLEvent.h>

#import <QWidget>

#import <future>
#import <thread>

namespace deskflow::gui {

namespace {
int64_t nowMs()
{
  return static_cast<int64_t>([[NSProcessInfo processInfo] systemUptime] * 1000);
}
} // namespace

struct OSXInputBlocker::Private
{
  CleaningExitHold hold;
  std::thread thread;
  CFMachPortRef tap = nullptr;
  CFRunLoopRef runLoop = nullptr;
  id<NSObject> activity = nil;

  static CGEventRef onEvent(CGEventTapProxy, CGEventType type, CGEventRef event, void *context)
  {
    auto *self = static_cast<Private *>(context);
    switch (type) {
    case kCGEventTapDisabledByTimeout:
    case kCGEventTapDisabledByUserInput:
      CGEventTapEnable(self->tap, true);
      return event;
    case kCGEventFlagsChanged: {
      const auto flags = CGEventGetFlags(event);
      const auto others = kCGEventFlagMaskShift | kCGEventFlagMaskControl | kCGEventFlagMaskAlternate;
      self->hold.onModifiers(
          (flags & NX_DEVICELCMDKEYMASK) != 0, (flags & NX_DEVICERCMDKEYMASK) != 0, (flags & others) != 0, nowMs()
      );
      break;
    }
    case kCGEventKeyDown:
      self->hold.onOtherKey(nowMs());
      break;
    default:
      break;
    }
    return nullptr;
  }

  // Own thread: a busy window must never make macOS time the tap out and let input through.
  void run(std::promise<bool> &ready)
  {
    @autoreleasepool {
      // Head of the HID level, so the core's own tap (which sends input to other computers) sees nothing either.
      tap = CGEventTapCreate(
          kCGHIDEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, kCGEventMaskForAllEvents, onEvent, this
      );
      if (tap == nullptr) {
        ready.set_value(false);
        return;
      }
      auto source = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, tap, 0);
      runLoop = CFRunLoopGetCurrent();
      CFRunLoopAddSource(runLoop, source, kCFRunLoopCommonModes);
      CGEventTapEnable(tap, true);

      // Report ready from inside the loop: a stop before the loop runs would be lost.
      CFRunLoopPerformBlock(runLoop, kCFRunLoopCommonModes, ^{
        ready.set_value(true);
      });
      CFRunLoopRun();

      CGEventTapEnable(tap, false);
      CFRunLoopRemoveSource(runLoop, source, kCFRunLoopCommonModes);
      CFRelease(source);
      CFMachPortInvalidate(tap);
      CFRelease(tap);
      tap = nullptr;
      runLoop = nullptr;
    }
  }
};

OSXInputBlocker::OSXInputBlocker() : d(std::make_unique<Private>())
{
  // do nothing
}

OSXInputBlocker::~OSXInputBlocker()
{
  stop();
}

bool OSXInputBlocker::start()
{
  if (d->thread.joinable()) {
    return true;
  }

  d->hold.reset();
  std::promise<bool> ready;
  auto started = ready.get_future();
  d->thread = std::thread([this, &ready] { d->run(ready); });
  if (!started.get()) {
    d->thread.join();
    return false;
  }

  // Swallowed input does not count as activity: keep the display from sleeping, which could lock the Mac.
  d->activity = [[[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityIdleDisplaySleepDisabled
                                                                reason:@"Cleaning mode"] retain];
  // A swallowed move still moves the cursor: freeze it, away from hot corners.
  CGAssociateMouseAndMouseCursorPosition(false);
  CGDisplayHideCursor(kCGDirectMainDisplay);
  return true;
}

void OSXInputBlocker::stop()
{
  if (!d->thread.joinable()) {
    return;
  }

  CFRunLoopStop(d->runLoop);
  d->thread.join();
  CGDisplayShowCursor(kCGDirectMainDisplay);
  CGAssociateMouseAndMouseCursorPosition(true);
  [[NSProcessInfo processInfo] endActivity:d->activity];
  [d->activity release];
  d->activity = nil;
}

double OSXInputBlocker::exitProgress() const
{
  return d->hold.progress(nowMs());
}

void raiseAboveEverything(QWidget *window)
{
  auto *view = reinterpret_cast<NSView *>(window->winId());
  NSWindow *native = [view window];
  [native setLevel:CGShieldingWindowLevel()];
  [native setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces |
                                NSWindowCollectionBehaviorFullScreenAuxiliary |
                                NSWindowCollectionBehaviorStationary];
  [native setAnimationBehavior:NSWindowAnimationBehaviorNone];
}

} // namespace deskflow::gui
