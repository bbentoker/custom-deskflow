/*
 * Custom Deskflow -- screens placed freely, and the crossings between them
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ScreenLayout.h"

#include "Computer.h"

#include <QMap>
#include <QTextStream>

#include <algorithm>
#include <cmath>

namespace deskflow::gui::layout {

namespace {

// edges as half-open ranges: a screen at x with width w covers [x, x + w)
int left(const QRect &r)
{
  return r.x();
}
int right(const QRect &r)
{
  return r.x() + r.width();
}
int top(const QRect &r)
{
  return r.y();
}
int bottom(const QRect &r)
{
  return r.y() + r.height();
}

bool near(int a, int b)
{
  return std::abs(a - b) <= kTouchTolerance;
}

double percent(int at, int start, int length)
{
  const double value = 100.0 * (at - start) / length;
  return std::clamp(std::round(value * 100.0) / 100.0, 0.0, 100.0);
}

bool placed(const Computer &c)
{
  return !c.isNull() && c.layout().width() > 0 && c.layout().height() > 0;
}

// the part of edge a..b of `from` shared with c..d of `to` (along the same axis), as a crossing
void addEdge(
    QList<Crossing> &out, const Computer &from, const Computer &to, const QString &side, bool vertical, int lineAt
)
{
  const auto &a = from.layout();
  const auto &b = to.layout();
  const int start = vertical ? std::max(top(a), top(b)) : std::max(left(a), left(b));
  const int end = vertical ? std::min(bottom(a), bottom(b)) : std::min(right(a), right(b));
  if (end - start <= kTouchTolerance) {
    return;
  }
  Crossing c;
  c.kind = Crossing::Kind::Edge;
  c.from = from.name();
  c.to = to.name();
  c.side = side;
  if (vertical) {
    c.fromStart = percent(start, top(a), a.height());
    c.fromEnd = percent(end, top(a), a.height());
    c.toStart = percent(start, top(b), b.height());
    c.toEnd = percent(end, top(b), b.height());
    c.p1 = QPoint(lineAt, start);
    c.p2 = QPoint(lineAt, end);
  } else {
    c.fromStart = percent(start, left(a), a.width());
    c.fromEnd = percent(end, left(a), a.width());
    c.toStart = percent(start, left(b), b.width());
    c.toEnd = percent(end, left(b), b.width());
    c.p1 = QPoint(start, lineAt);
    c.p2 = QPoint(end, lineAt);
  }
  out.append(c);
}

int overlapX(const QRect &a, const QRect &b)
{
  return std::min(right(a), right(b)) - std::max(left(a), left(b));
}

int overlapY(const QRect &a, const QRect &b)
{
  return std::min(bottom(a), bottom(b)) - std::max(top(a), top(b));
}

QString formatPercent(double value)
{
  return QString::number(value, 'g', 6);
}

} // namespace

QList<Crossing> crossings(const QList<Computer> &computers)
{
  QList<Crossing> out;
  for (const auto &from : computers) {
    if (!placed(from)) {
      continue;
    }
    const auto &a = from.layout();
    for (const auto &to : computers) {
      if (!placed(to) || &to == &from || to.name() == from.name()) {
        continue;
      }
      const auto &b = to.layout();
      // edges: the part where the two screens touch
      if (near(right(a), left(b))) {
        addEdge(out, from, to, QStringLiteral("right"), true, right(a));
      }
      if (near(left(a), right(b))) {
        addEdge(out, from, to, QStringLiteral("left"), true, left(a));
      }
      if (near(bottom(a), top(b))) {
        addEdge(out, from, to, QStringLiteral("down"), false, bottom(a));
      }
      if (near(top(a), bottom(b))) {
        addEdge(out, from, to, QStringLiteral("up"), false, top(a));
      }

      // corners: the two screens meet only at a point
      if (overlapX(a, b) > kTouchTolerance || overlapY(a, b) > kTouchTolerance) {
        continue;
      }
      const auto corner = [&](const char *side, QPoint at) {
        Crossing c;
        c.kind = Crossing::Kind::Corner;
        c.from = from.name();
        c.to = to.name();
        c.side = QString::fromLatin1(side);
        c.p1 = at;
        c.p2 = at;
        out.append(c);
      };
      if (near(left(a), right(b)) && near(top(a), bottom(b))) {
        corner("up-left", QPoint(left(a), top(a)));
      } else if (near(right(a), left(b)) && near(top(a), bottom(b))) {
        corner("up-right", QPoint(right(a), top(a)));
      } else if (near(left(a), right(b)) && near(bottom(a), top(b))) {
        corner("down-left", QPoint(left(a), bottom(a)));
      } else if (near(right(a), left(b)) && near(bottom(a), top(b))) {
        corner("down-right", QPoint(right(a), bottom(a)));
      }
    }
  }
  return out;
}

QString linksSection(const QList<Computer> &computers)
{
  const auto all = crossings(computers);
  QString text;
  QTextStream out(&text);
  for (const auto &computer : computers) {
    if (computer.isNull()) {
      continue;
    }
    out << "\t" << computer.name() << ":\n";
    // the server refuses overlapping ranges on one side: keep the first of overlapping screens
    QMap<QString, QList<QPair<double, double>>> used;
    for (const auto &c : all) {
      if (c.from != computer.name()) {
        continue;
      }
      if (c.kind == Crossing::Kind::Corner) {
        out << "\t\t" << c.side << " = " << c.to << "\n";
        continue;
      }
      auto &ranges = used[c.side];
      const bool overlapping = std::ranges::any_of(ranges, [&](const auto &r) {
        return c.fromStart < r.second && r.first < c.fromEnd;
      });
      if (overlapping) {
        continue;
      }
      ranges.append({c.fromStart, c.fromEnd});
      const bool whole = c.fromStart == 0 && c.fromEnd == 100 && c.toStart == 0 && c.toEnd == 100;
      if (whole) {
        out << "\t\t" << c.side << " = " << c.to << "\n";
      } else {
        out << "\t\t" << c.side << "(" << formatPercent(c.fromStart) << "," << formatPercent(c.fromEnd) << ") = " << c.to
            << "(" << formatPercent(c.toStart) << "," << formatPercent(c.toEnd) << ")\n";
      }
    }
  }
  out.flush();
  return text;
}

void placeUnplaced(QList<Computer> &computers, int columns)
{
  const bool anyPlaced = std::ranges::any_of(computers, placed);
  if (!anyPlaced) {
    // where the old grid had them: neighbouring cells touch along their whole edge
    for (int i = 0; i < computers.size(); ++i) {
      auto &c = computers[i];
      if (c.isNull()) {
        continue;
      }
      const int col = columns > 0 ? i % columns : i;
      const int row = columns > 0 ? i / columns : 0;
      c.setLayout(QRect(QPoint(col * kDefaultScreenSize.width(), row * kDefaultScreenSize.height()), kDefaultScreenSize));
    }
    return;
  }

  int rightmost = 0;
  int serverTop = 0;
  bool first = true;
  for (const auto &c : computers) {
    if (!placed(c)) {
      continue;
    }
    rightmost = first ? right(c.layout()) : std::max(rightmost, right(c.layout()));
    first = false;
    if (c.isServer()) {
      serverTop = top(c.layout());
    }
  }
  for (auto &c : computers) {
    if (c.isNull() || placed(c)) {
      continue;
    }
    const auto size = c.layout().size().isEmpty() ? kDefaultScreenSize : c.layout().size();
    c.setLayout(QRect(QPoint(rightmost, serverTop), size));
    rightmost += size.width();
  }
}

bool resizeScreen(QList<Computer> &computers, const QString &name, const QSize &size)
{
  auto it = std::ranges::find_if(computers, [&](const Computer &c) { return !c.isNull() && c.name() == name; });
  if (it == computers.end() || size.isEmpty() || it->layout().size() == size) {
    return false;
  }
  const QRect old = it->layout();
  if (!placed(*it)) {
    it->setLayout(QRect(old.topLeft(), size));
    return true;
  }

  // which of its edges touch other screens: those stay where they are
  bool leftTouches = false;
  bool rightTouches = false;
  bool topTouches = false;
  bool bottomTouches = false;
  for (const auto &other : computers) {
    if (!placed(other) || other.name() == name) {
      continue;
    }
    const auto &b = other.layout();
    leftTouches |= near(left(old), right(b)) && overlapY(old, b) > 0;
    rightTouches |= near(right(old), left(b)) && overlapY(old, b) > 0;
    topTouches |= near(top(old), bottom(b)) && overlapX(old, b) > 0;
    bottomTouches |= near(bottom(old), top(b)) && overlapX(old, b) > 0;
  }
  QRect resized(old.topLeft(), size);
  if (rightTouches && !leftTouches) {
    resized.moveLeft(right(old) - size.width());
  }
  if (bottomTouches && !topTouches) {
    resized.moveTop(bottom(old) - size.height());
  }
  it->setLayout(resized);
  return true;
}

} // namespace deskflow::gui::layout
