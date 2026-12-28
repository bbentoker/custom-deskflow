/*
 * Custom Deskflow -- Mac-style shortcuts for a Windows computer
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MacStyleShortcutsTests.h"

#include "client/MacStyleShortcuts.h"

#include <QString>

namespace {

using Out = MacStyleShortcuts::Output;
using Type = Out::Type;

const KeyButton kCmd = 55;
const KeyButton kCtrl = 59;
const KeyButton kTab = 48;
const KeyButton kC = 8;
const KeyButton kShift = 56;
const KeyModifierMask kSuper = KeyModifierSuper;
const KeyModifierMask kCtl = KeyModifierControl;
const KeyModifierMask kAlt = KeyModifierAlt;
const KeyModifierMask kShf = KeyModifierShift;

QString name(KeyID id)
{
  switch (id) {
  case kKeyControl_L:
    return "Ctrl";
  case kKeyAlt_L:
    return "Alt";
  case kKeySuper_L:
    return "Win";
  case kKeyTab:
    return "Tab";
  case kKeyLeftTab:
    return "LeftTab";
  case kKeyF4:
    return "F4";
  case kKeyDown:
    return "Down";
  case kKeyShift_L:
    return "Shift";
  default:
    return QString(QChar(static_cast<char16_t>(id)));
  }
}

// One line per event: "v Ctrl m02", "^ Tab m04", "r C m02 x3". v down, ^ up, r repeat; m is the mask in hex
QStringList fmt(const MacStyleShortcuts::Outputs &outs)
{
  QStringList list;
  for (const auto &o : outs) {
    const char *t = o.type == Type::Down ? "v" : (o.type == Type::Up ? "^" : "r");
    auto s = QString("%1 %2 m%3").arg(t, name(o.id), QString::number(o.mask, 16).rightJustified(2, '0'));
    if (o.type == Type::Repeat)
      s += QString(" x%1").arg(o.count);
    list << s;
  }
  return list;
}

QStringList lines(std::initializer_list<const char *> l)
{
  QStringList list;
  for (auto s : l)
    list << QString(s);
  return list;
}

} // namespace

void MacStyleShortcutsTests::test_cmdTabHoldsAlt()
{
  MacStyleShortcuts m;
  QCOMPARE(fmt(m.keyDown(kKeySuper_L, kSuper, kCmd)), QStringList());
  QCOMPARE(fmt(m.keyDown(kKeyTab, kSuper, kTab)), lines({"v Alt m04", "v Tab m04"}));
  QCOMPARE(fmt(m.keyUp(kKeyTab, kSuper, kTab)), lines({"^ Tab m04"}));
  // second Tab: Alt stays held, not pressed again
  QCOMPARE(fmt(m.keyDown(kKeyTab, kSuper, kTab)), lines({"v Tab m04"}));
  QCOMPARE(fmt(m.keyUp(kKeyTab, kSuper, kTab)), lines({"^ Tab m04"}));
  // Shift+Tab goes back
  QCOMPARE(fmt(m.keyDown(kKeyLeftTab, kSuper | kShf, kTab)), lines({"v LeftTab m05"}));
  QCOMPARE(fmt(m.keyUp(kKeyLeftTab, kSuper | kShf, kTab)), lines({"^ LeftTab m05"}));
  // releasing Command releases Alt
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Alt m00"}));
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_cmdC()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown('c', kSuper, kC)), lines({"v Ctrl m02", "v c m02"}));
  QCOMPARE(fmt(m.keyRepeat('c', kSuper, 3, kC)), lines({"r c m02 x3"}));
  // key up may come with a different mask
  QCOMPARE(fmt(m.keyUp('c', 0, kC)), lines({"^ c m02"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Ctrl m00"}));
}

void MacStyleShortcutsTests::test_cmdQ()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown('q', kSuper, 12)), lines({"v Alt m04", "v F4 m04"}));
  QCOMPARE(fmt(m.keyUp('q', kSuper, 12)), lines({"^ F4 m04"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Alt m00"}));
}

void MacStyleShortcutsTests::test_cmdSpace()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown(' ', kSuper, 49)), lines({"v Win m10", "v s m10"}));
  QCOMPARE(fmt(m.keyUp(' ', kSuper, 49)), lines({"^ s m10"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Win m00"}));
}

void MacStyleShortcutsTests::test_cmdM()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown('m', kSuper, 46)), lines({"v Win m10", "v Down m10"}));
  QCOMPARE(fmt(m.keyUp('m', kSuper, 46)), lines({"^ Down m10"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Win m00"}));
}

void MacStyleShortcutsTests::test_cmdTapSendsNothing()
{
  MacStyleShortcuts m;
  QCOMPARE(fmt(m.keyDown(kKeySuper_L, kSuper, kCmd)), QStringList());
  QCOMPARE(fmt(m.keyRepeat(kKeySuper_L, kSuper, 1, kCmd)), QStringList());
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), QStringList());
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_ctrlTapIsStart()
{
  MacStyleShortcuts m;
  QCOMPARE(fmt(m.keyDown(kKeyControl_L, kCtl, kCtrl)), QStringList());
  QCOMPARE(fmt(m.keyUp(kKeyControl_L, 0, kCtrl)), lines({"v Win m10", "^ Win m00"}));
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_ctrlL()
{
  MacStyleShortcuts m;
  m.keyDown(kKeyControl_L, kCtl, kCtrl);
  QCOMPARE(fmt(m.keyDown('l', kCtl, 37)), lines({"v Win m10", "v l m10"}));
  QCOMPARE(fmt(m.keyUp('l', kCtl, 37)), lines({"^ l m10"}));
  QCOMPARE(fmt(m.keyUp(kKeyControl_L, 0, kCtrl)), lines({"^ Win m00"}));
}

void MacStyleShortcutsTests::test_ctrlTabKeepsControl()
{
  MacStyleShortcuts m;
  m.keyDown(kKeyControl_L, kCtl, kCtrl);
  QCOMPARE(fmt(m.keyDown(kKeyTab, kCtl, kTab)), lines({"v Ctrl m02", "v Tab m02"}));
  QCOMPARE(fmt(m.keyUp(kKeyTab, kCtl, kTab)), lines({"^ Tab m02"}));
  QCOMPARE(fmt(m.keyUp(kKeyControl_L, 0, kCtrl)), lines({"^ Ctrl m00"}));
}

void MacStyleShortcutsTests::test_releaseAllOnLeave()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  m.keyDown(kKeyTab, kSuper, kTab);
  QVERIFY(m.active());
  // cursor leaves while Command and Tab are held
  const auto out = m.releaseAll();
  QCOMPARE(fmt(out), lines({"^ Tab m00", "^ Alt m00"}));
  QVERIFY(!m.active());
  QCOMPARE(fmt(m.releaseAll()), QStringList());
  // later events start from a clean state
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), QStringList());
}

void MacStyleShortcutsTests::test_gestureButtonsBypass()
{
  MacStyleShortcuts m;
  // server gesture: Win+Tab with the fake buttons 0x1F1 (Super) and 0x1F2 (key)
  QCOMPARE(fmt(m.keyDown(kKeySuper_L, kSuper, 0x1F1)), lines({"v Win m10"}));
  QCOMPARE(fmt(m.keyDown(kKeyTab, kSuper, 0x1F2)), lines({"v Tab m10"}));
  QCOMPARE(fmt(m.keyUp(kKeyTab, kSuper, 0x1F2)), lines({"^ Tab m10"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, 0x1F1)), lines({"^ Win m00"}));
  QVERIFY(!m.active());
  // Win+Ctrl+arrow: Control with the fake button 0x1F0
  QCOMPARE(fmt(m.keyDown(kKeyControl_L, kCtl | kSuper, 0x1F0)), lines({"v Ctrl m12"}));
  QCOMPARE(fmt(m.keyUp(kKeyControl_L, kSuper, 0x1F0)), lines({"^ Ctrl m10"}));
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_optionCharsGetAlt()
{
  // Changed: Option is lazy now, so Alt goes down right before the first key (was pass-through).
  // Option+Q on a Turkish layout types '@': Alt then the key, Alt up at release.
  MacStyleShortcuts m;
  QCOMPARE(fmt(m.keyDown(kKeyAlt_L, kAlt, 58)), lines({}));
  QVERIFY(m.active());
  QCOMPARE(fmt(m.keyDown('@', kAlt, 12)), lines({"v Alt m04", "v @ m04"}));
  QCOMPARE(fmt(m.keyUp('@', kAlt, 12)), lines({"^ @ m04"}));
  QCOMPARE(fmt(m.keyUp(kKeyAlt_L, 0, 58)), lines({"^ Alt m00"}));
  QVERIFY(!m.active());
  // Alt_R keeps its side
  m.keyDown(kKeyAlt_R, kAlt, 61);
  const auto out = m.keyDown(kKeyLeft, kAlt, 123);
  QCOMPARE(out.size(), size_t(2));
  QCOMPARE(out.front().id, kKeyAlt_R);
  QCOMPARE(m.keyUp(kKeyAlt_R, 0, 61).front().id, kKeyAlt_R);
  m.releaseAll();
  // Shift passes through
  QCOMPARE(fmt(m.keyDown(kKeyShift_L, kShf, kShift)), lines({"v Shift m01"}));
}

void MacStyleShortcutsTests::test_optionTabIsTaskView()
{
  MacStyleShortcuts m;
  m.keyDown(kKeyAlt_L, kAlt, 58);
  QCOMPARE(fmt(m.keyDown(kKeyTab, kAlt, kTab)), lines({"v Win m10", "v Tab m10"}));
  QCOMPARE(fmt(m.keyUp(kKeyTab, kAlt, kTab)), lines({"^ Tab m10"}));
  QCOMPARE(fmt(m.keyUp(kKeyAlt_L, 0, 58)), lines({"^ Win m00"}));
  QVERIFY(!m.active());
  // with Shift
  m.keyDown(kKeyAlt_L, kAlt, 58);
  QCOMPARE(fmt(m.keyDown(kKeyLeftTab, kAlt | kShf, kTab)), lines({"v Win m11", "v LeftTab m11"}));
  QCOMPARE(fmt(m.keyUp(kKeyLeftTab, kAlt | kShf, kTab)), lines({"^ LeftTab m11"}));
  QCOMPARE(fmt(m.keyUp(kKeyAlt_L, kShf, 58)), lines({"^ Win m01"}));
}

void MacStyleShortcutsTests::test_optionTapIsAltTap()
{
  MacStyleShortcuts m;
  QCOMPARE(fmt(m.keyDown(kKeyAlt_L, kAlt, 58)), lines({}));
  QCOMPARE(fmt(m.keyUp(kKeyAlt_L, 0, 58)), lines({"v Alt m04", "^ Alt m00"}));
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_altGrUntouched()
{
  MacStyleShortcuts m;
  auto out = m.keyDown(kKeyAltGr, KeyModifierAltGr, 61);
  QCOMPARE(out.size(), size_t(1));
  QCOMPARE(out.front().id, kKeyAltGr);
  QCOMPARE(out.front().mask, KeyModifierAltGr);
  QVERIFY(!out.front().final);
  QVERIFY(!m.active());
  out = m.keyDown('q', KeyModifierAltGr, 12);
  QCOMPARE(out.size(), size_t(1));
  QCOMPARE(out.front().mask, KeyModifierAltGr);
  QCOMPARE(m.keyUp(kKeyAltGr, 0, 61).size(), size_t(1));
}

void MacStyleShortcutsTests::test_cmdShiftSIsScreenshot()
{
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown('S', kSuper | kShf, 1)), lines({"v Win m11", "v S m11"}));
  QCOMPARE(fmt(m.keyUp('S', kSuper | kShf, 1)), lines({"^ S m11"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Win m00"}));
  QVERIFY(!m.active());
  // the real order from the Mac: ⌘ down, ⇧ down, S down. The Shift key must not turn ⌘ into Ctrl first.
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown(kKeyShift_L, kSuper | kShf, kShift)), lines({"v Shift m01"}));
  QCOMPARE(fmt(m.keyDown('S', kSuper | kShf, 1)), lines({"v Win m11", "v S m11"}));
  QCOMPARE(fmt(m.keyUp('S', kSuper | kShf, 1)), lines({"^ S m11"}));
  m.keyUp(kKeyShift_L, kSuper, kShift);
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Win m00"}));
  QVERIFY(!m.active());
  // same for ⌘⇧Tab pressed Shift first: straight to Alt, no Ctrl in between
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown(kKeyShift_L, kSuper | kShf, kShift)), lines({"v Shift m01"}));
  QCOMPARE(fmt(m.keyDown(kKeyLeftTab, kSuper | kShf, kTab)), lines({"v Alt m05", "v LeftTab m05"}));
  m.keyUp(kKeyLeftTab, kSuper | kShf, kTab);
  m.keyUp(kKeyShift_L, kSuper, kShift);
  m.keyUp(kKeySuper_L, 0, kCmd);
  QVERIFY(!m.active());
  // without Shift it stays Ctrl+S
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  QCOMPARE(fmt(m.keyDown('s', kSuper, 1)), lines({"v Ctrl m02", "v s m02"}));
  QCOMPARE(fmt(m.keyUp('s', kSuper, 1)), lines({"^ s m02"}));
  m.keyUp(kKeySuper_L, 0, kCmd);
  // Control+Shift+S is unchanged: Control becomes Win
  m.keyDown(kKeyControl_L, kCtl, kCtrl);
  QCOMPARE(fmt(m.keyDown('S', kCtl | kShf, 1)), lines({"v Win m11", "v S m11"}));
  m.releaseAll();
}

void MacStyleShortcutsTests::test_cmdAndOptionTab()
{
  // Command becomes Alt, Option becomes Win: Win+Alt+Tab. Each is released by its own key.
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  m.keyDown(kKeyAlt_L, kSuper | kAlt, 58);
  QCOMPARE(fmt(m.keyDown(kKeyTab, kSuper | kAlt, kTab)), lines({"v Alt m04", "v Win m14", "v Tab m14"}));
  QCOMPARE(fmt(m.keyUp(kKeyAlt_L, kSuper, 58)), lines({"^ Win m04"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Alt m00"}));
  m.releaseAll();
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_releaseAllWhileOptionIsWin()
{
  MacStyleShortcuts m;
  m.keyDown(kKeyAlt_L, kAlt, 58);
  m.keyDown(kKeyTab, kAlt, kTab);
  QCOMPARE(fmt(m.releaseAll()), lines({"^ Tab m00", "^ Win m00"}));
  QVERIFY(!m.active());
}

void MacStyleShortcutsTests::test_cmdAndCtrlTogether()
{
  // Rule: each of Command and Control is resolved for the same key. Command+Control+C:
  // Command becomes Ctrl, Control becomes Win, so the key arrives as Ctrl+Win+C.
  MacStyleShortcuts m;
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  m.keyDown(kKeyControl_L, kSuper | kCtl, kCtrl);
  QCOMPARE(fmt(m.keyDown('c', kSuper | kCtl, kC)), lines({"v Ctrl m02", "v Win m12", "v c m12"}));
  QCOMPARE(fmt(m.keyUp('c', 0, kC)), lines({"^ c m12"}));
  QCOMPARE(fmt(m.keyUp(kKeyControl_L, 0, kCtrl)), lines({"^ Win m02"}));
  QCOMPARE(fmt(m.keyUp(kKeySuper_L, 0, kCmd)), lines({"^ Ctrl m00"}));
  QVERIFY(!m.active());

  // Tab: Command becomes Alt, Control keeps a real Control (Ctrl+Alt+Tab)
  m.keyDown(kKeySuper_L, kSuper, kCmd);
  m.keyDown(kKeyControl_L, kSuper | kCtl, kCtrl);
  QCOMPARE(fmt(m.keyDown(kKeyTab, kSuper | kCtl, kTab)), lines({"v Alt m04", "v Ctrl m06", "v Tab m06"}));
  QCOMPARE(fmt(m.releaseAll()), lines({"^ Tab m00", "^ Ctrl m00", "^ Alt m00"}));
}

// "disabled = passthrough" is covered by ServerProxy: with the option off this class is never called
QTEST_MAIN(MacStyleShortcutsTests)
