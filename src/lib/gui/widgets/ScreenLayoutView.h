/*
 * Custom Deskflow -- a canvas to place the screens freely, like the displays in macOS Settings
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QRect>
#include <QRectF>
#include <QVariantAnimation>
#include <QWidget>

class ComputerSetupModel;
class Computer;

//! Shows the computers' screens to scale; dragging one places it
/*!
Screens snap to each other's edges. Where two touch the edge glows: that is where the cursor
crosses. Screens that meet only at a corner show a dot there: pushing into that corner crosses.
A screen dropped onto another goes back. Double-click edits a computer, Delete or the trash removes
one, the new computer icon adds one where it is dropped.
*/
class ScreenLayoutView : public QWidget
{
  Q_OBJECT

public:
  explicit ScreenLayoutView(QWidget *parent = nullptr);

  void setModel(ComputerSetupModel *model);
  //! The computers changed outside: place new ones and redraw
  void reset();

protected:
  void paintEvent(QPaintEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dragMoveEvent(QDragMoveEvent *event) override;
  void dropEvent(QDropEvent *event) override;

private:
  QList<Computer> &computers() const;
  int indexAt(const QPointF &viewPoint) const;
  QRectF toView(const QRect &layout) const;
  QPointF toView(const QPoint &layout) const;
  QPoint toLayout(const QPointF &view) const;
  QRect snapped(int index, QRect rect) const;
  bool overlapsOthers(int index, const QRect &rect) const;
  //! the transform that fits every screen, with room around them
  void fitTarget(double &scale, QPointF &origin) const;
  //! moves the view to fit the screens, smoothly unless \p now
  void refit(bool now = false);
  void startTrashDrag(int index);
  void changed();

  ComputerSetupModel *m_model = nullptr;

  // the view: layout pixel p is drawn at m_origin + p * m_scale
  double m_scale = 0.1;
  QPointF m_origin;
  double m_fromScale = 0.1;
  QPointF m_fromOrigin;
  double m_toScale = 0.1;
  QPointF m_toOrigin;
  QVariantAnimation m_fit;

  int m_selected = -1;
  int m_dragging = -1;
  QPoint m_grabOffset;
  QRect m_dragStart;
  bool m_moved = false;

  // a screen dropped onto another glides back to where it was
  QVariantAnimation m_back;
  QRect m_backFrom;
  QRect m_backTo;
  int m_backIndex = -1;
};
