/*
 * Custom Deskflow -- a canvas to place the screens freely, like the displays in macOS Settings
 * SPDX-FileCopyrightText: (C) 2026 Custom Deskflow contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ScreenLayoutView.h"

#include "ComputerSetupModel.h"
#include "config/Computer.h"
#include "config/ScreenLayout.h"
#include "dialogs/ComputerSettingsDialog.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace layout = deskflow::gui::layout;

namespace {

constexpr int kPadding = 28;          // room around the screens, view pixels
constexpr double kSnapDistance = 12;  // how close an edge snaps, view pixels
constexpr double kRadius = 7;         // screen corner rounding, view pixels
constexpr double kSeam = 2;           // half the gap drawn between touching screens, view pixels
constexpr int kFitMs = 240;           // the view gliding to fit the screens
constexpr int kBackMs = 200;          // a refused drop gliding back

bool isPlaced(const Computer &c)
{
  return !c.isNull() && !c.layout().isEmpty();
}

QColor mix(const QColor &a, const QColor &b, double k)
{
  return QColor::fromRgbF(
      a.redF() + (b.redF() - a.redF()) * k, a.greenF() + (b.greenF() - a.greenF()) * k,
      a.blueF() + (b.blueF() - a.blueF()) * k, a.alphaF() + (b.alphaF() - a.alphaF()) * k
  );
}

} // namespace

ScreenLayoutView::ScreenLayoutView(QWidget *parent) : QWidget(parent)
{
  setAcceptDrops(true);
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(360, 220);

  m_fit.setDuration(kFitMs);
  m_fit.setEasingCurve(QEasingCurve::OutCubic);
  m_fit.setStartValue(0.0);
  m_fit.setEndValue(1.0);
  connect(&m_fit, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
    const double k = v.toDouble();
    m_scale = m_fromScale + (m_toScale - m_fromScale) * k;
    m_origin = m_fromOrigin + (m_toOrigin - m_fromOrigin) * k;
    update();
  });

  m_back.setDuration(kBackMs);
  m_back.setEasingCurve(QEasingCurve::OutCubic);
  m_back.setStartValue(0.0);
  m_back.setEndValue(1.0);
  connect(&m_back, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
    if (m_backIndex < 0 || m_backIndex >= computers().size()) {
      return;
    }
    const double k = v.toDouble();
    const QPoint at(
        qRound(m_backFrom.x() + (m_backTo.x() - m_backFrom.x()) * k),
        qRound(m_backFrom.y() + (m_backTo.y() - m_backFrom.y()) * k)
    );
    computers()[m_backIndex].setLayout(QRect(at, m_backTo.size()));
    update();
  });
  connect(&m_back, &QVariantAnimation::finished, this, [this] {
    m_backIndex = -1;
    refit();
  });
}

void ScreenLayoutView::setModel(ComputerSetupModel *model)
{
  m_model = model;
  reset();
}

void ScreenLayoutView::reset()
{
  m_selected = -1;
  m_dragging = -1;
  if (m_model != nullptr) {
    layout::placeUnplaced(computers(), m_model->m_NumColumns);
  }
  refit(true);
}

QList<Computer> &ScreenLayoutView::computers() const
{
  return m_model->m_computers;
}

// ---------- view transform ----------

void ScreenLayoutView::fitTarget(double &scale, QPointF &origin) const
{
  QRect bounds;
  if (m_model != nullptr) {
    for (const auto &c : computers()) {
      if (isPlaced(c)) {
        bounds = bounds.united(c.layout());
      }
    }
  }
  if (bounds.isEmpty()) {
    bounds = QRect(QPoint(0, 0), layout::kDefaultScreenSize);
  }
  // leave a screen's room around, so one can be dragged next to any side
  const double room = 0.35;
  const QRectF padded(
      bounds.x() - bounds.width() * room / 2, bounds.y() - bounds.height() * room / 2, bounds.width() * (1 + room),
      bounds.height() * (1 + room)
  );
  const double w = std::max(1, width() - 2 * kPadding);
  const double h = std::max(1, height() - 2 * kPadding);
  scale = std::min(w / padded.width(), h / padded.height());
  const QPointF centre = padded.center();
  origin = QPointF(width() / 2.0, height() / 2.0) - centre * scale;
}

void ScreenLayoutView::refit(bool now)
{
  double scale;
  QPointF origin;
  fitTarget(scale, origin);
  if (now || !isVisible()) {
    m_fit.stop();
    m_scale = m_toScale = scale;
    m_origin = m_toOrigin = origin;
    update();
    return;
  }
  if (std::abs(scale - m_toScale) < 1e-6 && (origin - m_toOrigin).manhattanLength() < 0.5) {
    return;
  }
  m_fit.stop();
  m_fromScale = m_scale;
  m_fromOrigin = m_origin;
  m_toScale = scale;
  m_toOrigin = origin;
  m_fit.start();
}

QRectF ScreenLayoutView::toView(const QRect &r) const
{
  return QRectF(m_origin + QPointF(r.x(), r.y()) * m_scale, QSizeF(r.width(), r.height()) * m_scale);
}

QPointF ScreenLayoutView::toView(const QPoint &p) const
{
  return m_origin + QPointF(p) * m_scale;
}

QPoint ScreenLayoutView::toLayout(const QPointF &v) const
{
  const QPointF p = (v - m_origin) / m_scale;
  return QPoint(qRound(p.x()), qRound(p.y()));
}

int ScreenLayoutView::indexAt(const QPointF &viewPoint) const
{
  if (m_model == nullptr) {
    return -1;
  }
  // the one drawn last is on top
  for (int i = static_cast<int>(computers().size()) - 1; i >= 0; --i) {
    if (isPlaced(computers()[i]) && toView(computers()[i].layout()).contains(viewPoint)) {
      return i;
    }
  }
  return -1;
}

// ---------- placing ----------

QRect ScreenLayoutView::snapped(int index, QRect rect) const
{
  const double reach = kSnapDistance / m_scale;
  int bestDx = 0;
  int bestDy = 0;
  double dxDistance = reach + 1;
  double dyDistance = reach + 1;
  const auto consider = [](int from, int to, double &best, int &bestDelta) {
    const int delta = to - from;
    if (std::abs(delta) < best) {
      best = std::abs(delta);
      bestDelta = delta;
    }
  };
  for (int i = 0; i < computers().size(); ++i) {
    const auto &other = computers()[i];
    if (i == index || !isPlaced(other)) {
      continue;
    }
    const QRect o = other.layout();
    const int oLeft = o.x();
    const int oRight = o.x() + o.width();
    const int oTop = o.y();
    const int oBottom = o.y() + o.height();
    const int left = rect.x();
    const int right = rect.x() + rect.width();
    const int top = rect.y();
    const int bottom = rect.y() + rect.height();
    // side by side, and lined up
    for (int target : {oLeft, oRight}) {
      consider(left, target, dxDistance, bestDx);
      consider(right, target, dxDistance, bestDx);
    }
    for (int target : {oTop, oBottom}) {
      consider(top, target, dyDistance, bestDy);
      consider(bottom, target, dyDistance, bestDy);
    }
  }
  if (dxDistance <= reach) {
    rect.translate(bestDx, 0);
  }
  if (dyDistance <= reach) {
    rect.translate(0, bestDy);
  }
  return rect;
}

bool ScreenLayoutView::overlapsOthers(int index, const QRect &rect) const
{
  const QRect inner = rect.adjusted(layout::kTouchTolerance, layout::kTouchTolerance, -layout::kTouchTolerance, -layout::kTouchTolerance);
  for (int i = 0; i < computers().size(); ++i) {
    if (i != index && isPlaced(computers()[i]) && computers()[i].layout().intersects(inner)) {
      return true;
    }
  }
  return false;
}

void ScreenLayoutView::changed()
{
  if (m_model != nullptr) {
    Q_EMIT m_model->computersChanged();
  }
}

// ---------- drawing ----------

void ScreenLayoutView::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QPalette &pal = palette();
  const QColor window = pal.color(QPalette::Window);
  const QColor text = pal.color(QPalette::WindowText);
  const QColor muted = mix(text, window, 0.45);
  const QColor accent = pal.color(QPalette::Highlight);
  const bool dark = window.lightnessF() < 0.5;

  // the canvas: a softly sunken panel
  QPainterPath canvas;
  canvas.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
  p.fillPath(canvas, mix(window, dark ? QColor(Qt::black) : QColor(Qt::white), dark ? 0.25 : 0.45));
  p.setPen(QPen(mix(window, text, 0.12), 1));
  p.drawPath(canvas);

  if (m_model == nullptr) {
    return;
  }

  const QColor screenFill = mix(window, text, dark ? 0.10 : 0.06);
  const QColor screenEdge = mix(window, text, 0.25);

  for (int i = 0; i < computers().size(); ++i) {
    const auto &c = computers()[i];
    if (!isPlaced(c)) {
      continue;
    }
    // a small gap between screens, so the seam where two touch stays visible
    const QRectF r = toView(c.layout()).adjusted(kSeam, kSeam, -kSeam, -kSeam);
    const bool active = i == m_selected || i == m_dragging;
    QPainterPath shape;
    shape.addRoundedRect(r, kRadius, kRadius);
    p.fillPath(shape, active ? mix(screenFill, accent, 0.10) : screenFill);
    p.setPen(QPen(active ? mix(screenEdge, accent, 0.6) : screenEdge, active ? 1.5 : 1));
    p.drawPath(shape);

    // name, size, and which one is the server
    QFont nameFont = font();
    nameFont.setBold(true);
    p.setFont(nameFont);
    p.setPen(text);
    const QRectF textArea = r.adjusted(8, 6, -8, -6);
    const QString name = p.fontMetrics().elidedText(c.name(), Qt::ElideMiddle, int(textArea.width()));
    p.drawText(textArea, Qt::AlignCenter, name);

    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.85);
    p.setFont(small);
    p.setPen(muted);
    const QString size = QStringLiteral("%1 × %2").arg(c.layout().width()).arg(c.layout().height());
    p.drawText(textArea.adjusted(0, p.fontMetrics().height() + 6, 0, 0), Qt::AlignCenter, size);

    if (c.isServer() && r.width() > 70 && r.height() > 40) {
      const QString badge = tr("Server");
      const QRectF pill(r.x() + 8, r.y() + 8, p.fontMetrics().horizontalAdvance(badge) + 14, p.fontMetrics().height() + 4);
      QPainterPath pillPath;
      pillPath.addRoundedRect(pill, pill.height() / 2, pill.height() / 2);
      p.fillPath(pillPath, mix(accent, window, 0.25));
      p.setPen(pal.color(QPalette::HighlightedText));
      p.drawText(pill, Qt::AlignCenter, badge);
    }
  }

  // where the cursor crosses: the touching parts of edges glow, corners get a dot
  for (const auto &crossing : layout::crossings(computers())) {
    if (crossing.kind == layout::Crossing::Kind::Edge) {
      // each edge comes twice (both directions): draw it once, on the seam, clear of the rounded
      // corners so it reads as one bar between the two screens
      if (crossing.from > crossing.to) {
        continue;
      }
      QPointF a = toView(crossing.p1);
      QPointF b = toView(crossing.p2);
      const QPointF along = b - a;
      const double length = std::hypot(along.x(), along.y());
      if (length < 2) {
        continue;
      }
      const double trim = std::min(kRadius, length / 4);
      const QPointF unit = along / length;
      a += unit * trim;
      b -= unit * trim;
      QColor glow = accent;
      glow.setAlphaF(0.22);
      p.setPen(QPen(glow, 9, Qt::SolidLine, Qt::RoundCap));
      p.drawLine(a, b);
      p.setPen(QPen(accent, 3, Qt::SolidLine, Qt::RoundCap));
      p.drawLine(a, b);
    } else {
      const QPointF at = toView(crossing.p1);
      p.setPen(Qt::NoPen);
      QColor halo = accent;
      halo.setAlphaF(0.25);
      p.setBrush(halo);
      p.drawEllipse(at, 11, 11);
      p.setBrush(accent);
      p.drawEllipse(at, 5, 5);
      p.setBrush(Qt::NoBrush);
    }
  }

  // how to use it, quietly at the bottom
  QFont hintFont = font();
  hintFont.setPointSizeF(font().pointSizeF() * 0.85);
  p.setFont(hintFont);
  p.setPen(muted);
  p.drawText(
      QRectF(rect()).adjusted(12, 0, -12, -8), Qt::AlignHCenter | Qt::AlignBottom,
      tr("Drag screens to where they are. The cursor crosses where they touch.")
  );
}

void ScreenLayoutView::resizeEvent(QResizeEvent *event)
{
  QWidget::resizeEvent(event);
  refit(true);
}

// ---------- mouse ----------

void ScreenLayoutView::mousePressEvent(QMouseEvent *event)
{
  if (event->button() != Qt::LeftButton || m_model == nullptr) {
    return;
  }
  m_back.stop();
  m_selected = indexAt(event->position());
  if (m_selected >= 0) {
    m_dragging = m_selected;
    m_dragStart = computers()[m_selected].layout();
    m_grabOffset = toLayout(event->position()) - m_dragStart.topLeft();
    m_moved = false;
  }
  update();
}

void ScreenLayoutView::mouseMoveEvent(QMouseEvent *event)
{
  if (m_dragging < 0) {
    setCursor(indexAt(event->position()) >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
    return;
  }
  // dragged out of the canvas: it may go to the trash
  if (!rect().contains(event->position().toPoint()) && !computers()[m_dragging].isServer()) {
    computers()[m_dragging].setLayout(m_dragStart);
    const int index = m_dragging;
    m_dragging = -1;
    startTrashDrag(index);
    return;
  }
  setCursor(Qt::ClosedHandCursor);
  QRect moved(toLayout(event->position()) - m_grabOffset, m_dragStart.size());
  computers()[m_dragging].setLayout(snapped(m_dragging, moved));
  m_moved = true;
  update();
}

void ScreenLayoutView::mouseReleaseEvent(QMouseEvent *event)
{
  if (event->button() != Qt::LeftButton || m_dragging < 0) {
    return;
  }
  const int index = m_dragging;
  m_dragging = -1;
  setCursor(Qt::OpenHandCursor);
  if (!m_moved) {
    update();
    return;
  }
  const QRect dropped = computers()[index].layout();
  if (overlapsOthers(index, dropped)) {
    // screens can't overlap: glide back
    m_backIndex = index;
    m_backFrom = dropped;
    m_backTo = m_dragStart;
    m_back.start();
    return;
  }
  changed();
  refit();
}

void ScreenLayoutView::mouseDoubleClickEvent(QMouseEvent *event)
{
  const int index = indexAt(event->position());
  if (index < 0) {
    return;
  }
  ComputerSettingsDialog dialog(this, &computers()[index], &m_model->m_computers);
  dialog.exec();
  changed();
  update();
}

void ScreenLayoutView::keyPressEvent(QKeyEvent *event)
{
  if ((event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) && m_selected >= 0 &&
      m_selected < computers().size() && !computers()[m_selected].isServer()) {
    computers()[m_selected] = Computer();
    m_selected = -1;
    changed();
    refit();
    return;
  }
  QWidget::keyPressEvent(event);
}

void ScreenLayoutView::startTrashDrag(int index)
{
  // the same data the grid used, so the trash takes it
  QByteArray data;
  QDataStream stream(&data, QIODevice::WriteOnly);
  stream << index % m_model->m_NumColumns << index / m_model->m_NumColumns << computers()[index];
  auto *mime = new QMimeData;
  mime->setData(ComputerSetupModel::mimeType(), data);
  auto *drag = new QDrag(this);
  drag->setMimeData(mime);
  drag->setPixmap(computers()[index].pixmap().scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
  if (drag->exec(Qt::MoveAction) == Qt::MoveAction) {
    computers()[index] = Computer();
    m_selected = -1;
    changed();
    refit();
  }
  update();
}

// ---------- adding a computer ----------

void ScreenLayoutView::dragEnterEvent(QDragEnterEvent *event)
{
  if (event->source() != this && event->mimeData()->hasFormat(ComputerSetupModel::mimeType()) && m_model != nullptr &&
      !m_model->isFull()) {
    event->acceptProposedAction();
  } else {
    event->ignore();
  }
}

void ScreenLayoutView::dragMoveEvent(QDragMoveEvent *event)
{
  dragEnterEvent(reinterpret_cast<QDragEnterEvent *>(event));
}

void ScreenLayoutView::dropEvent(QDropEvent *event)
{
  if (m_model == nullptr || event->source() == this || !event->mimeData()->hasFormat(ComputerSetupModel::mimeType())) {
    event->ignore();
    return;
  }
  QByteArray data = event->mimeData()->data(ComputerSetupModel::mimeType());
  QDataStream stream(&data, QIODevice::ReadOnly);
  int column = -1;
  int row = -1;
  Computer computer;
  stream >> column >> row >> computer;

  // the new screen is centred where it was dropped, then snapped and kept clear of the others
  const QSize size = computer.layout().isEmpty() ? layout::kDefaultScreenSize : computer.layout().size();
  QRect placed(toLayout(event->position()) - QPoint(size.width() / 2, size.height() / 2), size);
  placed = snapped(-1, placed);
  // no room there: it goes beside the others instead
  computer.setLayout(overlapsOthers(-1, placed) ? QRect() : placed);
  m_model->addComputer(computer);
  layout::placeUnplaced(computers(), m_model->m_NumColumns);
  event->acceptProposedAction();
  changed();
  refit();
}
