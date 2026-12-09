/*
 * Custom Deskflow -- file drag from another computer onto the Mac (started by the app, which gets clicks)
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "OSXFileDrag.h"

#include <QDebug>

#import <AppKit/AppKit.h>
#include <ApplicationServices/ApplicationServices.h>
#include <dispatch/dispatch.h>

// The view a drag of another computer's files starts from: a small clear window under the cursor.
// The button went down on the other computer, so this computer never saw the press: one is
// posted onto this window, and the drag starts from it, then follows the button that is held.
@interface DeskflowFileDragSource : NSView <NSDraggingSource>
@property(nonatomic, copy) NSArray<NSString *> *pendingPaths;
@end

namespace {
void beginDrag(DeskflowFileDragSource *source, NSEvent *event);

// each step of a drag, in ~/Library/Logs/Custom Deskflow/drag.log (diagnosis of drags from Windows)
void dragLog(NSString *format, ...) NS_FORMAT_FUNCTION(1, 2);
void dragLog(NSString *format, ...)
{
  va_list args;
  va_start(args, format);
  NSString *text = [[[NSString alloc] initWithFormat:format arguments:args] autorelease];
  va_end(args);
  static NSDateFormatter *clock = nil;
  if (clock == nil) {
    clock = [[NSDateFormatter alloc] init];
    clock.dateFormat = @"HH:mm:ss.SSS";
  }
  NSString *line = [NSString stringWithFormat:@"%@ %@\n", [clock stringFromDate:[NSDate date]], text];
  NSString *path = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Logs/Custom Deskflow/drag.log"];
  NSFileHandle *file = [NSFileHandle fileHandleForWritingAtPath:path];
  if (file == nil) {
    [[NSFileManager defaultManager] createFileAtPath:path contents:nil attributes:nil];
    file = [NSFileHandle fileHandleForWritingAtPath:path];
  }
  [file seekToEndOfFile];
  [file writeData:[line dataUsingEncoding:NSUTF8StringEncoding]];
  [file closeFile];
  qInfo().noquote() << "file drag:" << QString::fromNSString(text);
}

id s_localMonitor = nil;
id s_globalMonitor = nil;
CFMachPortRef s_sessionTap = nullptr;
CFRunLoopSourceRef s_sessionTapSource = nullptr;

// what reaches the session, past the core's tap: listens only
CGEventRef watchSession(CGEventTapProxy, CGEventType type, CGEventRef event, void *)
{
  if (type == kCGEventLeftMouseDown || type == kCGEventLeftMouseUp) {
    const CGPoint at = CGEventGetLocation(event);
    dragLog(@"session tap: %@ number %lld click %lld from pid %lld at %.0f,%.0f, button held (hid %d, session %d)",
            type == kCGEventLeftMouseDown ? @"press" : @"release",
            static_cast<long long>(CGEventGetIntegerValueField(event, kCGMouseEventNumber)),
            static_cast<long long>(CGEventGetIntegerValueField(event, kCGMouseEventClickState)),
            static_cast<long long>(CGEventGetIntegerValueField(event, kCGEventSourceUnixProcessID)), at.x, at.y,
            CGEventSourceButtonState(kCGEventSourceStateHIDSystemState, kCGMouseButtonLeft),
            CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft));
  }
  return event;
}

void watchEvents(bool on)
{
  if (s_localMonitor != nil) {
    [NSEvent removeMonitor:s_localMonitor];
    s_localMonitor = nil;
  }
  if (s_globalMonitor != nil) {
    [NSEvent removeMonitor:s_globalMonitor];
    s_globalMonitor = nil;
  }
  if (s_sessionTap != nullptr) {
    CFRunLoopRemoveSource(CFRunLoopGetMain(), s_sessionTapSource, kCFRunLoopCommonModes);
    CFRelease(s_sessionTapSource);
    CFMachPortInvalidate(s_sessionTap);
    CFRelease(s_sessionTap);
    s_sessionTap = nullptr;
    s_sessionTapSource = nullptr;
  }
  if (!on) {
    return;
  }
  s_sessionTap = CGEventTapCreate(
      kCGSessionEventTap, kCGTailAppendEventTap, kCGEventTapOptionListenOnly,
      CGEventMaskBit(kCGEventLeftMouseDown) | CGEventMaskBit(kCGEventLeftMouseUp), watchSession, nullptr
  );
  if (s_sessionTap != nullptr) {
    s_sessionTapSource = CFMachPortCreateRunLoopSource(nullptr, s_sessionTap, 0);
    CFRunLoopAddSource(CFRunLoopGetMain(), s_sessionTapSource, kCFRunLoopCommonModes);
  } else {
    dragLog(@"cannot watch the session's events");
  }
  const NSEventMask mouse = NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp | NSEventMaskLeftMouseDragged;
  s_localMonitor = [[NSEvent addLocalMonitorForEventsMatchingMask:mouse handler:^NSEvent *(NSEvent *event) {
    if (event.type != NSEventTypeLeftMouseDragged) {
      dragLog(@"app got event type %lu number %ld in window %ld at %@", static_cast<unsigned long>(event.type),
              static_cast<long>(event.eventNumber), static_cast<long>(event.windowNumber),
              NSStringFromPoint(NSEvent.mouseLocation));
    }
    return event;
  }] retain];
  s_globalMonitor = [[NSEvent addGlobalMonitorForEventsMatchingMask:mouse handler:^(NSEvent *event) {
    if (event.type != NSEventTypeLeftMouseDragged) {
      dragLog(@"other app got event type %lu number %ld at %@", static_cast<unsigned long>(event.type),
              static_cast<long>(event.eventNumber), NSStringFromPoint(NSEvent.mouseLocation));
    }
  }] retain];
}
}

@implementation DeskflowFileDragSource

- (void)dealloc
{
  [_pendingPaths release];
  [super dealloc];
}

- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
  return YES;
}

- (void)drawRect:(NSRect)dirtyRect
{
  // nearly clear, yet not see-through for clicks
  [[NSColor colorWithWhite:0 alpha:0.01] set];
  NSRectFill(dirtyRect);
}

- (void)mouseDown:(NSEvent *)event
{
  dragLog(@"drag window got the press, pending %d", self.pendingPaths != nil);
  if (self.pendingPaths == nil) {
    return;
  }
  beginDrag(self, event);
}

- (void)draggingSession:(NSDraggingSession *)session willBeginAtPoint:(NSPoint)screenPoint
{
  dragLog(@"drag begins at %@", NSStringFromPoint(screenPoint));
  // the window sits above everything: out of the way, so it never takes the drop or a click
  self.window.ignoresMouseEvents = YES;
  [self.window setFrame:NSMakeRect(screenPoint.x, screenPoint.y, 1, 1) display:NO];
}

- (NSDragOperation)draggingSession:(NSDraggingSession *)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context
{
  // a copy: the received files stay in the staging folder until it is cleaned
  return NSDragOperationCopy;
}

- (void)draggingSession:(NSDraggingSession *)session
           endedAtPoint:(NSPoint)screenPoint
              operation:(NSDragOperation)operation
{
  dragLog(@"drag ended at %@, operation %lu", NSStringFromPoint(screenPoint), static_cast<unsigned long>(operation));
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
    watchEvents(false);
  });
  [self.window orderOut:nil];
}

@end

namespace {

// who owns a window, for the log
NSString *ownerOf(long windowNumber)
{
  NSString *owner = @"?";
  CFArrayRef info = CGWindowListCopyWindowInfo(kCGWindowListOptionIncludingWindow, static_cast<CGWindowID>(windowNumber));
  if (info != nullptr) {
    if (CFArrayGetCount(info) > 0) {
      NSDictionary *window = (NSDictionary *)CFArrayGetValueAtIndex(info, 0);
      owner = [NSString stringWithFormat:@"%@ (layer %@)", window[(id)kCGWindowOwnerName], window[(id)kCGWindowLayer]];
    }
    CFRelease(info);
  }
  return owner;
}

} // namespace

namespace {

NSPanel *s_window = nil;
DeskflowFileDragSource *s_source = nil;
constexpr CGFloat kWindowSize = 240;
constexpr CGFloat kIconSize = 64;
unsigned s_attempt = 0;
int64_t s_pressNumber = 0;

NSImage *iconFor(NSArray<NSString *> *paths)
{
  NSImage *icon = nil;
  if (paths.count == 1) {
    NSString *path = paths.firstObject;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    icon = [[NSWorkspace sharedWorkspace] iconForFileType:path.pathExtension.length > 0 ? path.pathExtension
                                                                                          : NSFileTypeForHFSTypeCode(kGenericDocumentIcon)];
#pragma clang diagnostic pop
  } else {
    icon = [NSImage imageNamed:NSImageNameMultipleDocuments];
  }
  icon = [[icon copy] autorelease];
  icon.size = NSMakeSize(kIconSize, kIconSize);
  return icon;
}

void beginDrag(DeskflowFileDragSource *source, NSEvent *event)
{
  NSArray<NSString *> *paths = [[source.pendingPaths retain] autorelease];
  source.pendingPaths = nil;

  NSImage *icon = iconFor(paths);
  const NSPoint at = [source convertPoint:event.locationInWindow fromView:nil];
  NSMutableArray<NSDraggingItem *> *items = [NSMutableArray array];
  for (NSString *path in paths) {
    NSURL *url = [NSURL fileURLWithPath:path];
    NSDraggingItem *item = [[[NSDraggingItem alloc] initWithPasteboardWriter:url] autorelease];
    [item setDraggingFrame:NSMakeRect(at.x - kIconSize / 2, at.y - kIconSize / 2, kIconSize, kIconSize) contents:icon];
    [items addObject:item];
  }
  NSDraggingSession *session = [source beginDraggingSessionWithItems:items event:event source:source];
  if (session == nil) {
    dragLog(@"beginDraggingSession returned nothing");
    [source.window orderOut:nil];
    return;
  }
  session.animatesToStartingPositionsOnCancelOrFail = NO;
  dragLog(@"session started for %lu files", static_cast<unsigned long>(paths.count));
}

void pressWhenUnderCursor(unsigned attempt, int tries)
{
  if (attempt != s_attempt || s_source.pendingPaths == nil) {
    return;
  }
  const NSPoint now = [NSEvent mouseLocation];
  const long top = [NSWindow windowNumberAtPoint:now belowWindowWithWindowNumber:0];
  if (top == s_window.windowNumber) {
    CGEventRef current = CGEventCreate(nullptr);
    CGPoint at = CGEventGetLocation(current);
    CFRelease(current);
    // the cursor may have left the window since the check: press inside it all the same
    const NSRect frame = s_window.frame;
    const CGFloat screenHeight = NSScreen.screens.firstObject.frame.size.height;
    const NSPoint cocoaAt = NSMakePoint(at.x, screenHeight - at.y);
    if (!NSPointInRect(cocoaAt, NSInsetRect(frame, 8, 8))) {
      at = CGPointMake(NSMidX(frame), screenHeight - NSMidY(frame));
    }
    if (CGEventRef down = CGEventCreateMouseEvent(nullptr, kCGEventLeftMouseDown, at, kCGMouseButtonLeft); down != nullptr) {
      CGEventSetIntegerValueField(down, kCGMouseEventNumber, s_pressNumber);
      CGEventSetIntegerValueField(down, kCGMouseEventClickState, 1);
      CGEventPost(kCGSessionEventTap, down);
      CFRelease(down);
    }
    dragLog(@"posted a press numbered %lld at %@ after %d moves", static_cast<long long>(s_pressNumber),
            NSStringFromPoint(NSPointFromCGPoint(at)), tries);
    return;
  }
  if (tries >= 40) {
    dragLog(@"the drag window never got under the cursor (top there: %ld, %@)", top, ownerOf(top));
    return;
  }
  [s_window setFrameOrigin:NSMakePoint(now.x - kWindowSize / 2, now.y - kWindowSize / 2)];
  [s_window orderFrontRegardless];
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 8 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
    pressWhenUnderCursor(attempt, tries + 1);
  });
}

void startOnMain(const std::vector<std::string> &paths)
{
  if (s_window == nil) {
    // a panel that never activates the app, so the press on it leaves the focus where it was
    s_window = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, kWindowSize, kWindowSize)
                                          styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    s_window.becomesKeyOnlyIfNeeded = YES;
    s_window.hidesOnDeactivate = NO;
    s_window.releasedWhenClosed = NO;
    s_window.opaque = NO;
    s_window.backgroundColor = [NSColor clearColor];
    s_window.hasShadow = NO;
    s_window.ignoresMouseEvents = NO;
    s_window.level = NSScreenSaverWindowLevel; // above everything the press could land on instead
    s_window.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorTransient;
    s_source = [[DeskflowFileDragSource alloc] initWithFrame:NSMakeRect(0, 0, kWindowSize, kWindowSize)];
    s_window.contentView = s_source;
  }

  NSMutableArray<NSString *> *list = [NSMutableArray array];
  for (const auto &path : paths) {
    [list addObject:[NSString stringWithUTF8String:path.c_str()]];
  }
  s_source.pendingPaths = list;

  const NSPoint mouse = [NSEvent mouseLocation];
  [s_window setFrameOrigin:NSMakePoint(mouse.x - kWindowSize / 2, mouse.y - kWindowSize / 2)];
  s_window.ignoresMouseEvents = NO;
  [s_window setFrame:NSMakeRect(mouse.x - kWindowSize / 2, mouse.y - kWindowSize / 2, kWindowSize, kWindowSize) display:NO];
  [s_window orderFrontRegardless];
  [s_source setNeedsDisplay:YES];
  watchEvents(true);
  dragLog(
      @"request for %lu files: cursor %@, window %ld at %@, visible %d, top window at cursor %ld, buttons %lu, "
      @"trusted %d, active %d",
      static_cast<unsigned long>(list.count), NSStringFromPoint(mouse), static_cast<long>(s_window.windowNumber),
      NSStringFromRect(s_window.frame), s_window.visible,
      static_cast<long>([NSWindow windowNumberAtPoint:mouse belowWindowWithWindowNumber:0]),
      static_cast<unsigned long>(NSEvent.pressedMouseButtons), AXIsProcessTrusted(), NSApp.active
  );

  // press on the window where the cursor is (past the event tap), once the window server shows
  // the window there: a move takes effect a moment later, and the finger keeps moving
  const unsigned attempt = ++s_attempt;
  pressWhenUnderCursor(attempt, 0);

  // the press never came: take the window away
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 1500 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
    if (attempt == s_attempt && s_source.pendingPaths != nil) {
      dragLog(@"no press reached the drag window in 1.5 s, giving up");
      watchEvents(false);
      s_source.pendingPaths = nil;
      [s_window orderOut:nil];
    }
  });
}

} // namespace

namespace deskflow::gui {

void startMacFileDrag(const std::vector<std::string> &paths, int64_t pressNumber)
{
  s_pressNumber = pressNumber;
  auto copy = paths;
  dispatch_async(dispatch_get_main_queue(), ^{
    @autoreleasepool {
      startOnMain(copy);
    }
  });
}

} // namespace deskflow::gui
