/*
 * Custom Deskflow -- Mac-style shortcuts for a Windows computer
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/KeyTypes.h"

#include <cstdint>
#include <map>
#include <vector>

/**
 * @brief Turns Mac keyboard shortcuts into the matching Windows ones. Pure logic: no I/O.
 *
 * Input is what the server sends (Mac side: Command arrives as Super, Option as Alt).
 * Output is the list of key events to inject on the client.
 *
 * Command (Super) is lazy: it sends nothing until a key follows, then it becomes
 *  - Alt for Tab / Shift+Tab and Q (Q becomes F4), held until Command is released,
 *  - the Windows key for Space (Win+S) and M (Win+Down),
 *  - Control for every other key (Cmd+C is Ctrl+C).
 * Control is the Windows key, also lazy: Control alone taps Win (Start), Control+Tab
 * keeps a real Control, any other key gets Win.
 *
 * Option (plain Alt, not AltGr) is lazy too: Option+Tab / Option+Shift+Tab turns Option into
 * the Windows key (Win+Tab = Task View, Alt+Tab belongs to Command+Tab). Any other key
 * presses a real Alt first (same Alt_L / Alt_R as it arrived), so Option characters
 * (Option+Q = '@' on a Turkish layout) and Option+arrows work as before. Option tapped
 * alone presses and releases Alt (Windows' menu-bar tap). AltGr is never touched.
 * Command+Shift+S turns Command into the Windows key (Win+Shift+S = screenshot);
 * Command+S without Shift stays Ctrl+S. Control+Shift+S is unchanged (Win+Shift+S).
 *
 * If Command, Control and Option are held, each is resolved by the rules above for the
 * same key, in the order Command, Control, Option. If several resolve to the same output
 * modifier it is pressed once and released when its last owner is released. Example:
 * Command+Option+Tab gives Alt (Command) plus Win (Option), so Win+Alt+Tab.
 */
class MacStyleShortcuts
{
public:
  struct Output
  {
    enum class Type
    {
      Down,
      Repeat,
      Up
    };
    Type type = Type::Down;
    KeyID id = 0;
    KeyModifierMask mask = 0;
    KeyButton button = 0;
    int32_t count = 1;
    //! true: id and mask are final, the caller must not apply its modifier translation table
    bool final = false;

    bool operator==(const Output &) const = default;
  };
  using Outputs = std::vector<Output>;

  Outputs keyDown(KeyID id, KeyModifierMask mask, KeyButton button);
  Outputs keyRepeat(KeyID id, KeyModifierMask mask, int32_t count, KeyButton button);
  Outputs keyUp(KeyID id, KeyModifierMask mask, KeyButton button);

  //! Up events for everything this class pressed on the output side; clears all state
  Outputs releaseAll();

  //! true when something is held on the output side or Command / Control / Option is waiting
  bool active() const;

  //! Fake buttons used by the server's gesture code (Win+Tab, Win+Ctrl+arrows)
  static bool isGestureButton(KeyButton button);

private:
  enum class CmdState
  {
    None,
    Pending,
    Control,
    Alt,
    Win
  };
  enum class CtrlState
  {
    None,
    Pending,
    Win,
    RealCtrl
  };
  enum class AltState
  {
    None,
    Pending,
    Win,
    Alt
  };
  enum OutMod
  {
    ModControl,
    ModAlt,
    ModSuper,
    ModCount
  };
  enum Owner : uint8_t
  {
    OwnerCmd = 1,
    OwnerCtrl = 2,
    OwnerOpt = 4
  };
  struct Mapped
  {
    KeyID id;
  };

  void press(OutMod mod, Owner owner, KeyButton button, KeyModifierMask inMask, Outputs &out, KeyID id = 0);
  void release(OutMod mod, Owner owner, KeyModifierMask inMask, Outputs &out);
  KeyModifierMask outMask(KeyModifierMask in) const;
  void setCmd(CmdState target, KeyModifierMask inMask, Outputs &out);
  void releaseCmdMod(KeyModifierMask inMask, Outputs &out);

  CmdState m_cmd = CmdState::None;
  KeyButton m_cmdButton = 0;
  CtrlState m_ctrl = CtrlState::None;
  KeyButton m_ctrlButton = 0;
  AltState m_alt = AltState::None;
  KeyButton m_altButton = 0;
  KeyID m_altId = kKeyAlt_L;
  KeyID m_modId[ModCount] = {kKeyControl_L, kKeyAlt_L, kKeySuper_L};
  uint8_t m_owners[ModCount] = {0, 0, 0};
  KeyButton m_modButton[ModCount] = {0, 0, 0};
  std::map<KeyButton, Mapped> m_mapped;
};
