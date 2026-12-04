/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXMultitouch.h"

#include "base/Log.h"

#include <CoreFoundation/CoreFoundation.h>

#include <array>
#include <dispatch/dispatch.h>
#include <cmath>
#include <dlfcn.h>
#include <mutex>

namespace {

// Minimal declaration of the private MultitouchSupport contact record (observed
// layout, 96 bytes on arm64 and x86_64; see tools/gesture-probe/mt_probe.mm).
struct MTPoint
{
  float x, y;
};
struct MTVector
{
  MTPoint position, velocity;
};
struct MTContact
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

struct Api
{
  FnCreateList createList = nullptr;
  FnRegister registerCallback = nullptr;
  FnUnregister unregisterCallback = nullptr;
  FnStart start = nullptr;
  FnStop stop = nullptr;
};

const Api *loadApi()
{
  static const Api api = [] {
    Api a;
    void *h = dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport", RTLD_NOW);
    if (!h) {
      LOG_WARN("gestures: MultitouchSupport not loadable: %s", dlerror());
      return a;
    }
    a.createList = reinterpret_cast<FnCreateList>(dlsym(h, "MTDeviceCreateList"));
    a.registerCallback = reinterpret_cast<FnRegister>(dlsym(h, "MTRegisterContactFrameCallback"));
    a.unregisterCallback = reinterpret_cast<FnUnregister>(dlsym(h, "MTUnregisterContactFrameCallback"));
    a.start = reinterpret_cast<FnStart>(dlsym(h, "MTDeviceStart"));
    a.stop = reinterpret_cast<FnStop>(dlsym(h, "MTDeviceStop"));
    return a;
  }();
  if (!api.createList || !api.registerCallback || !api.unregisterCallback || !api.start || !api.stop) {
    return nullptr;
  }
  return &api;
}

constexpr int32_t kMaxContacts = 20;

// Shared with the framework thread; guarded by s_mutex.
std::mutex s_mutex;
OSXMultitouch::Callback s_callback;
deskflow::GestureRecognizer s_recognizer;
bool s_active = false;
int32_t s_lastCount = 0;

bool plausible(const MTContact *contacts, int32_t n)
{
  if (n < 0 || n > kMaxContacts || (n > 0 && contacts == nullptr)) {
    return false;
  }
  for (int32_t i = 0; i < n; ++i) {
    const auto &p = contacts[i].normalized.position;
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || p.x < -0.1f || p.x > 1.1f || p.y < -0.1f || p.y > 1.1f) {
      return false;
    }
    if (contacts[i].state < 0 || contacts[i].state > 7) {
      return false;
    }
  }
  return true;
}

int onContactFrame(MTDeviceRef, const MTContact *contacts, int32_t n, double, int32_t)
{
  if (!plausible(contacts, n)) {
    return 0;
  }

  std::array<deskflow::GestureTouch, kMaxContacts> touches{};
  for (int32_t i = 0; i < n; ++i) {
    // MultitouchSupport: origin bottom-left, y grows upwards (same as GestureTouch)
    touches[i] = {contacts[i].normalized.position.x, contacts[i].normalized.position.y};
  }

  // The callback runs under the lock so stop() cannot return while a gesture
  // is still being delivered. It must be quick and must not call stop().
  std::scoped_lock lock(s_mutex);
  if (!s_active) {
    return 0;
  }
  if (n != s_lastCount && (n >= 3 || s_lastCount >= 3)) {
    LOG_DEBUG("gestures: %d touches", n);
  }
  s_lastCount = n;
  const auto direction = s_recognizer.addFrame(touches.data(), static_cast<std::size_t>(n));
  if (direction != deskflow::GestureDirection::None && s_callback) {
    s_callback(direction);
  }
  return 0;
}

} // namespace

OSXMultitouch::~OSXMultitouch()
{
  stop();
}

bool OSXMultitouch::start(Callback callback)
{
  stop();

  const Api *api = loadApi();
  if (api == nullptr) {
    LOG_WARN("gestures: MultitouchSupport symbols missing, trackpad gestures disabled");
    return false;
  }

  {
    std::scoped_lock lock(s_mutex);
    if (s_active) {
      LOG_WARN("gestures: another multitouch reader is running");
      return false;
    }
    s_callback = std::move(callback);
    s_recognizer.reset();
    s_lastCount = 0;
    s_active = true;
  }

  // Start the devices on a dedicated run-loop thread; wait until it reports.
  m_stopRequested = false;
  auto ready = dispatch_semaphore_create(0);
  CFIndex deviceCount = 0;
  m_thread = std::thread([this, api, ready, &deviceCount]() {
    CFRunLoopRef runLoop = CFRunLoopGetCurrent();
    CFArrayRef devices = api->createList();
    const CFIndex count = devices ? CFArrayGetCount(devices) : 0;
    for (CFIndex i = 0; i < count; ++i) {
      auto device = const_cast<void *>(CFArrayGetValueAtIndex(devices, i));
      api->registerCallback(device, onContactFrame);
      api->start(device, 0);
    }
    // keeps CFRunLoopRun() from returning while the framework's source is the only one
    CFRunLoopTimerRef keepAlive =
        CFRunLoopTimerCreate(kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + 1e9, 1e9, 0, 0, nullptr, nullptr);
    CFRunLoopAddTimer(runLoop, keepAlive, kCFRunLoopDefaultMode);

    m_runLoop = runLoop;
    deviceCount = count;
    dispatch_semaphore_signal(ready); // `deviceCount` must not be touched after this

    // CFRunLoopStop is lost if it comes before the loop runs, so also check a flag
    while (count > 0 && !m_stopRequested) {
      CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.5, false);
    }

    for (CFIndex i = 0; i < count; ++i) {
      auto device = const_cast<void *>(CFArrayGetValueAtIndex(devices, i));
      api->unregisterCallback(device, onContactFrame);
      api->stop(device);
    }
    CFRunLoopRemoveTimer(runLoop, keepAlive, kCFRunLoopDefaultMode);
    CFRelease(keepAlive);
    if (devices) {
      CFRelease(devices);
    }
  });
  dispatch_semaphore_wait(ready, DISPATCH_TIME_FOREVER);
  dispatch_release(ready);

  if (deviceCount == 0) {
    LOG_WARN("gestures: no multitouch device found, trackpad gestures disabled");
    m_thread.join();
    m_runLoop = nullptr;
    std::scoped_lock lock(s_mutex);
    s_active = false;
    s_callback = nullptr;
    return false;
  }

  LOG_INFO("gestures: reading %ld multitouch device(s)", static_cast<long>(deviceCount));
  return true;
}

void OSXMultitouch::stop()
{
  if (!m_thread.joinable()) {
    return;
  }

  {
    // after this no frame reaches the recogniser or the callback
    std::scoped_lock lock(s_mutex);
    s_active = false;
  }

  m_stopRequested = true;
  CFRunLoopStop(static_cast<CFRunLoopRef>(m_runLoop));
  m_thread.join();
  m_runLoop = nullptr;

  std::scoped_lock lock(s_mutex);
  s_callback = nullptr;
  LOG_DEBUG("gestures: multitouch reading stopped");
}
