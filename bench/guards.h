#pragma once
#include <QQuickItem>
#include <QQuickWidget>
#include <QWheelEvent>
#include <QApplication>
// Swallow fallback events at the widget boundary so controls cannot change.
struct CatchWheel : QObject {
  int count = 0;
  bool eventFilter(QObject *, QEvent *e) override {
    if (e->type() != QEvent::Wheel)
      return false;
    ++count;
    return true;
  }
};
QQuickItem *sliderAt(QQuickItem *r) {
  if (!r || !r->isVisible())
    return nullptr;
  if (r->inherits("QQuickSlider"))
    return r;
  for (auto child : r->childItems())
    if (auto s = sliderAt(child))
      return s;
  return nullptr;
}
void verifyGuards(QQuickWidget *w, QQuickItem *item) {
  CatchWheel filter;
  w->installEventFilter(&filter);
  auto pos = item->mapToScene(item->boundingRect().center());
  pos.setX(12);
  auto send = [&](QPointF p, QPoint pixel, QPoint angle,
                  Qt::KeyboardModifiers mods, Qt::ScrollPhase phase) {
    QWheelEvent ev(p, w->mapToGlobal(p.toPoint()), pixel, angle, Qt::NoButton,
                   mods, phase, false);
    QApplication::sendEvent(w, &ev);
  };
  QPoint down(0, -120);
  send(pos, {}, down, Qt::ControlModifier, Qt::NoScrollPhase);
  send(pos, {}, down, Qt::ShiftModifier, Qt::NoScrollPhase);
  send(pos, {0, -5}, {}, Qt::NoModifier, Qt::NoScrollPhase);
  send(pos, {0, -5}, {0, -23}, Qt::NoModifier, Qt::NoScrollPhase);
  send(pos, {0, -5}, down, Qt::NoModifier, Qt::ScrollUpdate);
  send(pos, {1, -5}, down, Qt::NoModifier, Qt::NoScrollPhase);
  send(pos, {}, down, Qt::NoModifier, Qt::ScrollUpdate);
  send(pos, {}, QPoint(120, 0), Qt::NoModifier, Qt::NoScrollPhase);
  auto slider = sliderAt(w->rootObject());
  if (slider)
    send(slider->mapToScene(slider->boundingRect().center()), {}, down,
         Qt::NoModifier, Qt::NoScrollPhase);
  auto passed = filter.count;
  send(pos, {}, down, Qt::NoModifier, Qt::NoScrollPhase);
  send(pos, {0, -5}, down, Qt::NoModifier, Qt::NoScrollPhase);
  send(pos, {0, 5}, {0, 120}, Qt::NoModifier, Qt::NoScrollPhase);
  fprintf(stderr, "TEST guards passed=%d slider=%d positive=%d\n", passed,
          slider != nullptr, filter.count == passed);
  w->removeEventFilter(&filter);
  qApp->exit(passed == 9 && slider && filter.count == passed ? 0 : 4);
}
