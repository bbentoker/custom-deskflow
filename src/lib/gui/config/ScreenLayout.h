/*
 * Custom Deskflow -- screens placed freely, and the crossings between them
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QList>
#include <QRect>
#include <QString>

class Computer;

namespace deskflow::gui::layout {

//! Size given to a screen whose real size is not known yet
inline constexpr QSize kDefaultScreenSize{1920, 1080};

//! How far apart (in layout pixels) two edges may be and still count as touching
inline constexpr int kTouchTolerance = 2;

//! A crossing from one screen to another: part of one edge, or a corner
struct Crossing
{
  enum class Kind
  {
    Edge,
    Corner
  };

  Kind kind = Kind::Edge;
  QString from;
  QString to;
  //! "left", "right", "up", "down" for an edge; "up-left", "up-right", "down-left", "down-right" for a corner
  QString side;
  //! the touching part, in percent of the edge of \c from and of the edge of \c to (edges only)
  double fromStart = 0;
  double fromEnd = 100;
  double toStart = 0;
  double toEnd = 100;
  //! where it is in the layout: a segment for an edge, a point for a corner (for drawing)
  QPoint p1;
  QPoint p2;
};

//! Every crossing between the placed screens in \p computers, in both directions
QList<Crossing> crossings(const QList<Computer> &computers);

//! The server config's links for \p computers ("\t<name>:" then "\t\t<side>(<s>,<e>) = <name>(<s>,<e>)")
QString linksSection(const QList<Computer> &computers);

//! Places every screen in \p computers that has no place yet
/*!
With none placed, each goes where its old grid cell was (\p columns wide), at its size or the default
size. Otherwise each unplaced one goes right of all placed screens, level with the top of the server.
*/
void placeUnplaced(QList<Computer> &computers, int columns);

//! Gives \p name's screen the size \p size, keeping it against the screens it touched before
/*!
Returns false when the size is unchanged or no such screen is placed.
*/
bool resizeScreen(QList<Computer> &computers, const QString &name, const QSize &size);

} // namespace deskflow::gui::layout
