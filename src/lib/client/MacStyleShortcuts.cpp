/*
 * Custom Deskflow -- Mac-style shortcuts for a Windows computer
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/MacStyleShortcuts.h"

namespace {

constexpr KeyButton kGestureControlButton = 0x1F0;
constexpr KeyButton kGestureSuperButton = 0x1F1;
constexpr KeyButton kGestureKeyButton = 0x1F2;

const KeyID kModId[] = {kKeyControl_L, kKeyAlt_L, kKeySuper_L};
const KeyModifierMask kModBit[] = {KeyModifierControl, KeyModifierAlt, KeyModifierSuper};

bool isSuper(KeyID id)
{
  return id == kKeySuper_L || id == kKeySuper_R;
}

bool isControl(KeyID id)
{
  return id == kKeyControl_L || id == kKeyControl_R;
}

bool isTab(KeyID id)
{
  return id == kKeyTab || id == kKeyLeftTab;
}

bool isAlt(KeyID id)
{
  return id == kKeyAlt_L || id == kKeyAlt_R;
}

// modifier and lock keys that ride along with a shortcut (⌘⇧S, ⌘⇧Tab, ⌥⇧ characters): they must not decide what a
// held ⌘, ⌃ or ⌥ becomes, the real key after them does
bool isRideAlongModifier(KeyID id)
{
  return id == kKeyShift_L || id == kKeyShift_R || id == kKeyCapsLock || id == kKeyAltGr || id == kKeyMeta_L ||
         id == kKeyMeta_R || id == kKeyHyper_L || id == kKeyHyper_R || id == kKeyNumLock || id == kKeyScrollLock;
}

bool isS(KeyID id)
{
  return id == 's' || id == 'S';
}

bool isQ(KeyID id)
{
  return id == 'q' || id == 'Q';
}

bool isM(KeyID id)
{
  return id == 'm' || id == 'M';
}

bool isSpace(KeyID id)
{
  return id == ' ';
}

} // namespace

bool MacStyleShortcuts::isGestureButton(KeyButton button)
{
  return button == kGestureControlButton || button == kGestureSuperButton || button == kGestureKeyButton;
}

bool MacStyleShortcuts::active() const
{
  return m_cmd != CmdState::None || m_ctrl != CtrlState::None || m_alt != AltState::None || !m_mapped.empty() || m_owners[0] || m_owners[1] ||
         m_owners[2];
}

KeyModifierMask MacStyleShortcuts::outMask(KeyModifierMask in) const
{
  KeyModifierMask mask = in & ~(KeyModifierSuper | KeyModifierControl);
  if (m_alt != AltState::None)
    mask &= ~KeyModifierAlt;
  switch (m_cmd) {
  case CmdState::Control:
    mask |= KeyModifierControl;
    break;
  case CmdState::Alt:
    mask |= KeyModifierAlt;
    break;
  case CmdState::Win:
    mask |= KeyModifierSuper;
    break;
  default:
    break;
  }
  if (m_ctrl == CtrlState::Win)
    mask |= KeyModifierSuper;
  else if (m_ctrl == CtrlState::RealCtrl)
    mask |= KeyModifierControl;
  if (m_alt == AltState::Win)
    mask |= KeyModifierSuper;
  else if (m_alt == AltState::Alt)
    mask |= KeyModifierAlt;
  return mask;
}

void MacStyleShortcuts::press(OutMod mod, Owner owner, KeyButton button, KeyModifierMask inMask, Outputs &out, KeyID id)
{
  const bool first = m_owners[mod] == 0;
  m_owners[mod] |= owner;
  if (first) {
    m_modButton[mod] = button;
    m_modId[mod] = id != 0 ? id : kModId[mod];
    out.push_back({Output::Type::Down, m_modId[mod], outMask(inMask) | kModBit[mod], button, 1, true});
  }
}

void MacStyleShortcuts::release(OutMod mod, Owner owner, KeyModifierMask inMask, Outputs &out)
{
  if ((m_owners[mod] & owner) == 0)
    return;
  m_owners[mod] &= ~owner;
  if (m_owners[mod] == 0)
    out.push_back({Output::Type::Up, m_modId[mod], outMask(inMask) & ~kModBit[mod], m_modButton[mod], 1, true});
}

void MacStyleShortcuts::releaseCmdMod(KeyModifierMask inMask, Outputs &out)
{
  switch (m_cmd) {
  case CmdState::Control:
    m_cmd = CmdState::Pending;
    release(ModControl, OwnerCmd, inMask, out);
    break;
  case CmdState::Alt:
    m_cmd = CmdState::Pending;
    release(ModAlt, OwnerCmd, inMask, out);
    break;
  case CmdState::Win:
    m_cmd = CmdState::Pending;
    release(ModSuper, OwnerCmd, inMask, out);
    break;
  default:
    break;
  }
}

void MacStyleShortcuts::setCmd(CmdState target, KeyModifierMask inMask, Outputs &out)
{
  if (m_cmd == target)
    return;
  releaseCmdMod(inMask, out); // m_cmd is Pending now
  m_cmd = target;
  const OutMod mod = target == CmdState::Alt ? ModAlt : (target == CmdState::Win ? ModSuper : ModControl);
  press(mod, OwnerCmd, m_cmdButton, inMask, out);
}

MacStyleShortcuts::Outputs MacStyleShortcuts::keyDown(KeyID id, KeyModifierMask mask, KeyButton button)
{
  Outputs out;

  // gesture keys from the server are injected as they are
  if (isGestureButton(button)) {
    out.push_back({Output::Type::Down, id, mask, button, 1, true});
    return out;
  }

  if (isSuper(id)) {
    if (m_cmd == CmdState::None) {
      m_cmd = CmdState::Pending;
      m_cmdButton = button;
    }
    return out;
  }

  if (isControl(id)) {
    if (m_ctrl == CtrlState::None) {
      m_ctrl = CtrlState::Pending;
      m_ctrlButton = button;
    }
    return out;
  }

  if (isAlt(id)) {
    if (m_alt == AltState::None) {
      m_alt = AltState::Pending;
      m_altButton = button;
      m_altId = id;
    }
    return out;
  }

  if (isRideAlongModifier(id)) {
    out.push_back({Output::Type::Down, id, outMask(mask), button, 1, false});
    return out;
  }

  KeyID outId = id;
  const bool touched = m_cmd != CmdState::None || m_ctrl != CtrlState::None || m_alt != AltState::None;

  if (m_cmd != CmdState::None) {
    if (isTab(id)) {
      setCmd(CmdState::Alt, mask, out);
    } else if (isQ(id)) {
      setCmd(CmdState::Alt, mask, out);
      outId = kKeyF4;
    } else if (isSpace(id)) {
      setCmd(CmdState::Win, mask, out);
      outId = 's';
    } else if (isM(id)) {
      setCmd(CmdState::Win, mask, out);
      outId = kKeyDown;
    } else if (isS(id) && (mask & KeyModifierShift)) {
      // keep the key as it came: a lowercase 's' would make Windows lift Shift and open search (Win+S) instead
      setCmd(CmdState::Win, mask, out);
    } else if (m_cmd == CmdState::Pending) {
      setCmd(CmdState::Control, mask, out);
    }
  }

  if (m_ctrl == CtrlState::Pending) {
    if (isTab(id)) {
      m_ctrl = CtrlState::RealCtrl;
      press(ModControl, OwnerCtrl, m_ctrlButton, mask, out);
    } else {
      m_ctrl = CtrlState::Win;
      press(ModSuper, OwnerCtrl, m_ctrlButton, mask, out);
    }
  }

  if (m_alt == AltState::Pending) {
    if (isTab(id)) {
      m_alt = AltState::Win;
      press(ModSuper, OwnerOpt, m_altButton, mask, out);
    } else {
      m_alt = AltState::Alt;
      press(ModAlt, OwnerOpt, m_altButton, mask, out, m_altId);
    }
  }

  if (touched)
    m_mapped[button] = {outId};

  out.push_back({Output::Type::Down, outId, outMask(mask), button, 1, false});
  return out;
}

MacStyleShortcuts::Outputs MacStyleShortcuts::keyRepeat(KeyID id, KeyModifierMask mask, int32_t count, KeyButton button)
{
  Outputs out;
  if (isGestureButton(button)) {
    out.push_back({Output::Type::Repeat, id, mask, button, count, true});
    return out;
  }
  if (isSuper(id) || isControl(id) || isAlt(id))
    return out;
  KeyID outId = id;
  if (auto it = m_mapped.find(button); it != m_mapped.end())
    outId = it->second.id;
  out.push_back({Output::Type::Repeat, outId, outMask(mask), button, count, false});
  return out;
}

MacStyleShortcuts::Outputs MacStyleShortcuts::keyUp(KeyID id, KeyModifierMask mask, KeyButton button)
{
  Outputs out;

  if (isGestureButton(button)) {
    out.push_back({Output::Type::Up, id, mask, button, 1, true});
    return out;
  }

  if (isSuper(id)) {
    if (m_cmd == CmdState::None || button != m_cmdButton)
      return out;
    releaseCmdMod(mask, out);
    m_cmd = CmdState::None;
    return out;
  }

  if (isControl(id)) {
    if (m_ctrl == CtrlState::None || button != m_ctrlButton)
      return out;
    const CtrlState was = m_ctrl;
    m_ctrl = CtrlState::None;
    if (was == CtrlState::Pending) {
      // Control tapped alone: tap the Windows key (opens Start)
      press(ModSuper, OwnerCtrl, button, mask, out);
      release(ModSuper, OwnerCtrl, mask, out);
    } else if (was == CtrlState::Win) {
      release(ModSuper, OwnerCtrl, mask, out);
    } else {
      release(ModControl, OwnerCtrl, mask, out);
    }
    return out;
  }

  if (isAlt(id)) {
    if (m_alt == AltState::None || button != m_altButton)
      return out;
    const AltState was = m_alt;
    m_alt = AltState::None;
    if (was == AltState::Pending) {
      // Option tapped alone: tap Alt (Windows menu-bar tap)
      m_alt = AltState::Alt;
      press(ModAlt, OwnerOpt, button, mask, out, m_altId);
      m_alt = AltState::None;
      release(ModAlt, OwnerOpt, mask, out);
    } else if (was == AltState::Win) {
      release(ModSuper, OwnerOpt, mask, out);
    } else {
      release(ModAlt, OwnerOpt, mask, out);
    }
    return out;
  }

  KeyID outId = id;
  if (auto it = m_mapped.find(button); it != m_mapped.end()) {
    outId = it->second.id;
    m_mapped.erase(it);
  }
  out.push_back({Output::Type::Up, outId, outMask(mask), button, 1, false});
  return out;
}

MacStyleShortcuts::Outputs MacStyleShortcuts::releaseAll()
{
  Outputs out;
  for (const auto &[button, mapped] : m_mapped)
    out.push_back({Output::Type::Up, mapped.id, 0, button, 1, true});
  for (int mod = 0; mod < ModCount; ++mod) {
    if (m_owners[mod] != 0)
      out.push_back({Output::Type::Up, m_modId[mod], 0, m_modButton[mod], 1, true});
    m_owners[mod] = 0;
  }
  m_mapped.clear();
  m_cmd = CmdState::None;
  m_ctrl = CtrlState::None;
  m_alt = AltState::None;
  return out;
}
