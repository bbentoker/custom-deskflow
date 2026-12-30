/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CleaningModeTests.h"

#include "gui/CleaningExitHold.h"
#include "gui/widgets/CleaningMode.h"

#include <QApplication>
#include <QSignalSpy>

using namespace deskflow::gui;

namespace {
struct FakeBlocker
{
  bool allowed = true;
  double progress = 0.0;
  int starts = 0;
  int stops = 0;

  CleaningMode::Blocker functions()
  {
    return {
        [this] {
          starts++;
          return allowed;
        },
        [this] { stops++; }, [this] { return progress; }, [](QWidget *) {}
    };
  }
};

CleaningScreen *visibleScreen()
{
  const auto widgets = QApplication::topLevelWidgets();
  for (auto *widget : widgets) {
    if (auto *screen = qobject_cast<CleaningScreen *>(widget); screen && screen->isVisible()) {
      return screen;
    }
  }
  return nullptr;
}
} // namespace

void CleaningModeTests::exitNeedsBothKeysAlone()
{
  CleaningExitHold hold;
  hold.onModifiers(true, false, false, 100);
  QCOMPARE(hold.progress(9000), 0.0);

  hold.onModifiers(true, true, false, 1000);
  QCOMPARE(hold.progress(2000), 0.5);
  hold.onOtherKey(2500); // the cloth touches another key: start over
  QCOMPARE(hold.progress(3500), 0.5);
  QCOMPARE(hold.progress(4500), 1.0);

  hold.onModifiers(true, true, true, 4600);
  QCOMPARE(hold.progress(9000), 0.0);
  hold.onModifiers(true, true, false, 10000);
  hold.onModifiers(false, true, false, 11000);
  QCOMPARE(hold.progress(20000), 0.0);
}

void CleaningModeTests::comesBackByItself()
{
  FakeBlocker blocker;
  CleaningMode mode(blocker.functions(), nullptr, 100, 300);
  mode.start();
  mode.start(); // a second click changes nothing
  QVERIFY(visibleScreen());
  QCOMPARE(blocker.starts, 0);
  QTRY_COMPARE(blocker.starts, 1);
  QCOMPARE(blocker.stops, 0);
  QTRY_COMPARE(blocker.stops, 1);
  QVERIFY(!mode.isActive());
  QTRY_VERIFY(!visibleScreen());
}

void CleaningModeTests::comesBackWithExitKeys()
{
  FakeBlocker blocker;
  CleaningMode mode(blocker.functions(), nullptr, 50, 60000);
  mode.start();
  QTRY_COMPARE(blocker.starts, 1);
  blocker.progress = 1.0;
  QTRY_COMPARE(blocker.stops, 1);
  QTRY_VERIFY(!visibleScreen());
}

void CleaningModeTests::keyCancelsCountdown()
{
  FakeBlocker blocker;
  CleaningMode mode(blocker.functions(), nullptr, 60000, 60000);
  mode.start();
  QTest::keyClick(visibleScreen(), Qt::Key_Escape);
  QVERIFY(!mode.isActive());
  QTRY_VERIFY(!visibleScreen());
  QCOMPARE(blocker.starts, 0);
  QCOMPARE(blocker.stops, 0);
}

void CleaningModeTests::reportsWhenBlocked()
{
  FakeBlocker blocker;
  blocker.allowed = false;
  CleaningMode mode(blocker.functions(), nullptr, 50, 60000);
  QSignalSpy spy(&mode, &CleaningMode::blocked);
  mode.start();
  QTRY_COMPARE(spy.count(), 1);
  QCOMPARE(blocker.stops, 0);
  QTRY_VERIFY(!visibleScreen());
}

void CleaningModeTests::screenLooks()
{
  CleaningScreen screen;
  screen.resize(1470, 956);
  const auto save = [&screen](const QString &name) {
    const auto image = screen.grab().toImage();
    QCOMPARE(image.pixelColor(5, 5), QColor(Qt::black));
    if (const auto folder = qEnvironmentVariable("CLEANING_SHOTS"); !folder.isEmpty()) {
      QVERIFY(image.save(folder + QLatin1Char('/') + name));
    }
  };
  screen.showCountdown(3);
  save(QStringLiteral("countdown.png"));
  screen.showLocked(60, 0.0);
  save(QStringLiteral("locked.png"));
  screen.showLocked(47, 0.6);
  save(QStringLiteral("leaving.png"));
}

int main(int argc, char *argv[])
{
  // The real thing would black out the display of whoever runs the tests.
  if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
  }
  QApplication app(argc, argv);
  CleaningModeTests tests;
  return QTest::qExec(&tests, argc, argv);
}
