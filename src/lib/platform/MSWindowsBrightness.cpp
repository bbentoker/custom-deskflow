/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/MSWindowsBrightness.h"

#include "base/Log.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <WbemIdl.h>
#include <comutil.h>
#include <wrl/client.h>

#include <algorithm>
#include <utility>

#pragma comment(lib, "wbemuuid.lib")

using Microsoft::WRL::ComPtr;

namespace {

constexpr int kStep = 10;
constexpr int kMinLevel = 1; // the lowest level panels report
constexpr int kMaxLevel = 100;
constexpr long kQueryTimeoutMs = 2000;

HRESULT connect(ComPtr<IWbemServices> &services)
{
  ComPtr<IWbemLocator> locator;
  HRESULT hr = CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&locator));
  if (FAILED(hr)) {
    return hr;
  }

  ComPtr<IWbemServices> connected;
  hr = locator->ConnectServer(
      _bstr_t(L"ROOT\\WMI"), nullptr, nullptr, nullptr, WBEM_FLAG_CONNECT_USE_MAX_WAIT, nullptr, nullptr, &connected
  );
  if (FAILED(hr)) {
    return hr;
  }

  hr = CoSetProxyBlanket(
      connected.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL,
      RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE
  );
  if (SUCCEEDED(hr)) {
    services = connected;
  }
  return hr;
}

// a property of the first active instance of a class
HRESULT readProperty(IWbemServices *services, const wchar_t *className, const wchar_t *property, _variant_t &value)
{
  const _bstr_t query = _bstr_t(L"SELECT * FROM ") + className + L" WHERE Active = TRUE";
  ComPtr<IEnumWbemClassObject> found;
  HRESULT hr = services->ExecQuery(
      _bstr_t(L"WQL"), query, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &found
  );
  if (FAILED(hr)) {
    return hr;
  }

  ComPtr<IWbemClassObject> object;
  ULONG count = 0;
  hr = found->Next(kQueryTimeoutMs, 1, &object, &count);
  if (FAILED(hr)) {
    return hr;
  }
  if (count == 0) {
    return WBEM_E_NOT_FOUND;
  }
  return object->Get(property, 0, &value, nullptr, nullptr);
}

HRESULT writeLevel(IWbemServices *services, int level)
{
  const _bstr_t className(L"WmiMonitorBrightnessMethods");
  const _bstr_t methodName(L"WmiSetBrightness");

  _variant_t path;
  HRESULT hr = readProperty(services, className, L"__PATH", path);
  if (FAILED(hr)) {
    return hr;
  }
  if (path.vt != VT_BSTR) {
    return WBEM_E_NOT_FOUND;
  }

  ComPtr<IWbemClassObject> methods;
  ComPtr<IWbemClassObject> signature;
  ComPtr<IWbemClassObject> arguments;
  if (FAILED(hr = services->GetObject(className, 0, nullptr, &methods, nullptr)) ||
      FAILED(hr = methods->GetMethod(methodName, 0, &signature, nullptr)) ||
      FAILED(hr = signature->SpawnInstance(0, &arguments))) {
    return hr;
  }

  _variant_t timeout(0L);
  _variant_t brightness(static_cast<BYTE>(level));
  if (FAILED(hr = arguments->Put(L"Timeout", 0, &timeout, 0)) ||
      FAILED(hr = arguments->Put(L"Brightness", 0, &brightness, 0))) {
    return hr;
  }
  return services->ExecMethod(path.bstrVal, methodName, 0, nullptr, arguments.Get(), nullptr, nullptr);
}

HRESULT applySteps(ComPtr<IWbemServices> &services, int steps)
{
  HRESULT hr = S_OK;
  if (!services && FAILED(hr = connect(services))) {
    return hr;
  }

  _variant_t value;
  if (FAILED(hr = readProperty(services.Get(), L"WmiMonitorBrightness", L"CurrentBrightness", value))) {
    return hr;
  }
  if (FAILED(hr = VariantChangeType(&value, &value, 0, VT_I4))) {
    return hr;
  }

  const int current = value.lVal;
  const int level = MSWindowsBrightness::levelAfter(current, steps);
  if (level != current && FAILED(hr = writeLevel(services.Get(), level))) {
    return hr;
  }
  LOG_DEBUG("display brightness: %d%% to %d%%", current, level);
  return S_OK;
}

} // namespace

MSWindowsBrightness::~MSWindowsBrightness()
{
  {
    std::scoped_lock lock(m_mutex);
    m_stop = true;
  }
  m_wake.notify_one();
  if (m_thread.joinable()) {
    m_thread.join();
  }
}

void MSWindowsBrightness::step(bool up)
{
  {
    std::scoped_lock lock(m_mutex);
    m_pendingSteps += up ? 1 : -1;
    if (!m_thread.joinable()) {
      m_thread = std::thread([this] { run(); });
    }
  }
  m_wake.notify_one();
}

int MSWindowsBrightness::levelAfter(int current, int steps)
{
  if (steps == 0) {
    return current;
  }
  // from a level between two steps, the first step only goes to the nearest multiple in that direction
  const int base = steps > 0 ? current / kStep : (current + kStep - 1) / kStep;
  return std::clamp((base + steps) * kStep, kMinLevel, kMaxLevel);
}

void MSWindowsBrightness::run()
{
  const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  {
    ComPtr<IWbemServices> services;
    std::unique_lock lock(m_mutex);
    while (true) {
      m_wake.wait(lock, [this] { return m_stop || m_pendingSteps != 0; });
      if (m_stop) {
        break;
      }
      const int steps = std::exchange(m_pendingSteps, 0);
      lock.unlock();

      if (const HRESULT hr = applySteps(services, steps); FAILED(hr)) {
        LOG_WARN("can't change the display brightness, error=0x%08lx", static_cast<unsigned long>(hr));
        services.Reset(); // connect again on the next key
      }

      lock.lock();
    }
  }
  if (SUCCEEDED(initialized)) {
    CoUninitialize();
  }
}
