#include <QApplication>
#include <QChronoTimer>
#include <QElapsedTimer>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QScreen>
#include <QStyleHints>
#include <QVarLengthArray>
#include <algorithm>
#include <QWheelEvent>
#include <cmath>
#include <vector>
extern "C" double sly_target(double, double, double, double, double);
extern "C" double sly_position(double, double, double, double, double);
class Scroll final : public QObject {
  QPointer<QQuickItem> view;
  QPointer<QQuickWindow> window;
  QMetaObject::Connection frame;
  const bool monitor;
  const int wheelStep;
  QPointer<QWindow> widgetHost;
  bool waitingForFrame = false;
  QChronoTimer timer;
  QElapsedTimer clock;
  struct Pulse {
    double at, distance;
  };
  std::vector<Pulse> pulses;
  double target = 0, last = 0, period = 10, duration = 120;
  double phase = 0;
  double sampleTime = -1;
  struct Hit {
    QQuickItem *item = nullptr;
    bool blocked = false;
  };
  static bool contains(QQuickItem *item, const QPointF &point) {
    return item->isVisible() && item->isEnabled() && item->opacity() >= .01 &&
           item->contains(item->mapFromScene(point));
  }
  static double upperBound(QQuickItem *item, double origin) {
    return origin + item->property("contentHeight").toDouble() - item->height() +
           item->property("bottomMargin").toDouble();
  }
  Hit pick(QQuickItem *root, const QPointF &point) const {
    for (auto type :
         {"QQuickSlider", "QQuickSpinBox", "QQuickComboBox", "QQuickTextInput",
          "QQuickTextEdit", "QQuickScrollBar", "QQuickDial", "QQuickPopupItem",
          "QQuickRangeSlider", "QQuickHorizontalHeaderView"})
      if (root->inherits(type))
        return {nullptr, true};
    // Sort only siblings under the pointer, never the full table of delegates.
    QVarLengthArray<QQuickItem *, 8> children;
    for (auto child : root->childItems())
      if (contains(child, point))
        children.append(child);
    if (children.size() > 1)
      std::stable_sort(children.begin(), children.end(),
                       [](auto a, auto b) { return a->z() < b->z(); });
    for (auto i = children.size(); i > 0; --i) {
      auto hit = pick(children[i - 1], point);
      if (hit.blocked || hit.item)
        return hit;
    }
    if (!root->inherits("QQuickFlickable") ||
        upperBound(root, 0) <= 0)
      return {};
    if (!root->property("interactive").toBool() ||
        root->property("dragging").toBool() || root->property("flicking").toBool())
      return {nullptr, true};
    return {root, false};
  }
  void stop() {
    timer.stop();
    disconnect(frame);
    frame = {};
    window.clear();
    widgetHost.clear();
    waitingForFrame = false;
    view.clear();
    pulses.clear();
  }
  void tick() {
    if (!view || !view->isVisible() || !view->isEnabled() ||
        !view->property("interactive").toBool() ||
        view->property("dragging").toBool() || view->property("flicking").toBool() ||
        std::abs(view->property("contentY").toDouble() - last) > 0.6) {
      stop();
      return;
    }
    auto lo = view->property("originY").toDouble();
    auto hi = upperBound(view, lo);
    if (!std::isfinite(lo) || !std::isfinite(hi) || hi <= lo) {
      stop();
      return;
    }
    const auto actual = clock.nsecsElapsed() / 1e6;
    // Let the first wheel event move the view immediately. Once rendering,
    // filter small variations in callback time but never replay missed frames.
    const double gap = actual - sampleTime;
    // Quick can render its second frame early. Apply the same bounded
    // phase correction there to avoid repeating the first table offset.
    const bool starting = monitor && sampleTime < period * .55;
    if (sampleTime >= 0 && (starting || gap > period * .55) && gap < period * 1.45)
      phase = std::clamp(phase + period + .2 * (actual - phase - period),
                         actual - period * .35, actual + period * .35);
    else
      phase = qMax(phase, actual);
    sampleTime = actual;
    const auto now = phase;
    double remaining = 0;
    for (const auto &p : pulses)
      remaining += p.distance -
                   sly_position(0, p.distance, now - p.at, period, duration);
    std::erase_if(pulses, [&](const Pulse &p) {
      return now - p.at + qMin(period, 10.) >= duration;
    });
    const double next = qBound(lo, target - remaining, hi);
    const bool done = pulses.empty() || (next <= lo && target <= lo) ||
                      (next >= hi && target >= hi);
    if (next != last) {
      last = next;
      view->setProperty("contentY", last);
    }
    if (done || !view || (monitor && (!window || !window->isVisible()))) {
      stop();
    } else if (window) {
      if (monitor)
        window->update();
      timer.start();
    } else if (widgetHost) {
      waitingForFrame = true;
      widgetHost->requestUpdate();
      timer.start();
    }
  }
  bool eventFilter(QObject *obj, QEvent *e) override {
    if (e->type() == QEvent::UpdateRequest && waitingForFrame && obj == widgetHost) {
      waitingForFrame = false;
      tick();
      return false;
    }
    if (e->type() == QEvent::MouseButtonPress ||
        e->type() == QEvent::TouchBegin ||
        e->type() == QEvent::KeyPress ||
        e->type() == QEvent::WindowDeactivate) {
      if (view)
        stop();
      return false;
    }
    if (e->type() != QEvent::Wheel)
      return false;
    auto w = monitor ? nullptr : qobject_cast<QQuickWidget *>(obj);
    auto q = monitor ? qobject_cast<QQuickWindow *>(obj) : nullptr;
    if (!w && !q)
      return false;
    auto cancel = qScopeGuard([&] { if (view) stop(); });
    if (q && (q->type() != Qt::Window || q->transientParent()))
      return false;
    auto ev = static_cast<QWheelEvent *>(e);
    if (qEnvironmentVariableIsSet("SLY_DEBUG") && ev->spontaneous())
      fprintf(
          stderr,
          "SlyScroll: input angle=%d pixel=%d phase=%d source=%d px=%d py=%d\n",
          ev->angleDelta().y(), !ev->pixelDelta().isNull(), int(ev->phase()),
          int(ev->source()), ev->pixelDelta().x(), ev->pixelDelta().y());
    // Qt Wayland may deliver both deltas for a discrete wheel notch.
    // Use the angle once. Leave continuous pixel gestures to Qt.
    const auto pixel = ev->pixelDelta();
    const bool continuous =
        !pixel.isNull() && (pixel.x() != 0 || ev->angleDelta().y() % 120 != 0);
    if ((w && QApplication::activePopupWidget()) ||
        ev->source() != Qt::MouseEventNotSynthesized || ev->modifiers() ||
        ev->buttons() || continuous || ev->phase() != Qt::NoScrollPhase ||
        ev->angleDelta().x() || !ev->angleDelta().y()) {
      return false;
    }
    auto root = w ? w->rootObject() : q->contentItem();
    if (!root || !contains(root, ev->position()))
      return false;
    QByteArray name = root->metaObject()->className();
    if (w && !name.startsWith("Main_QML") && !name.startsWith("ApplicationItem_QML"))
      return false;
    auto v = pick(root, ev->position()).item;
    if (!v)
      return false;
    const bool list = v->inherits("QQuickListView");
    const bool table = v->inherits("QQuickTableView");
    bool allowed = q && (list || table);
    for (auto parent = v; parent && !allowed; parent = parent->parentItem()) {
      auto ctx = QQmlEngine::contextForObject(parent);
      if (!ctx)
        continue;
      auto path = ctx->baseUrl().path();
      if (parent == v && path.endsWith("/kirigami/controls/ScrollablePage.qml") &&
          (q || name.startsWith("ApplicationItem_QML")))
        allowed = true;
      if (q)
        break;
      if (path.endsWith("/org/kde/systemsettings/CategoriesPage.qml") &&
          v->inherits("QQuickListView"))
        allowed = true;
      if (name.startsWith("ApplicationItem_QML") &&
          (path.endsWith("/kcm/kcm_landingpage/main.qml") ||
           ((list || table) && path.contains("/kcm/"))))
        allowed = true;
    }
    if (!allowed)
      return false;
    if (w && name.startsWith("ApplicationItem_QML") && !list && !table &&
        QByteArray(v->metaObject()->className()) != "QQuickFlickable")
      return false;
    double y = v->property("contentY").toDouble(),
           lo = v->property("originY").toDouble(),
           hi = upperBound(v, lo);
    if (!std::isfinite(y) || !std::isfinite(lo) || !std::isfinite(hi) ||
        hi <= lo || y < lo - .5 || y > hi + .5)
      return false;
    const auto lines = QGuiApplication::styleHints()->wheelScrollLines();
    if (lines <= 0)
      return false;
    const double pixels = wheelStep >= 15 && wheelStep <= 150 ? wheelStep : lines * 20.;
    const double step = -ev->angleDelta().y() * pixels / 120.;
    if (!step)
      return false;
    bool running = view == v && std::abs(y - last) < .6;
    double next = sly_target(y, running ? target : y, step, lo, hi);
    if (next == y)
      return false;
    bool continuing = running && (target - y) * step > 0;
    if (!continuing) {
      stop();
      clock.start();
      phase = 0;
      sampleTime = -1;
    }
    const double delta = next - (continuing ? target : y);
    if (delta != 0)
      pulses.push_back({clock.nsecsElapsed() / 1e6, delta});
    last = y;
    target = next;
    view = v;
    auto screen = w ? w->screen() : q->screen();
    double hz = screen ? screen->refreshRate() : 60.;
    period = 1000. / (hz >= 24 && hz <= 500 ? hz : 60.);
    if (w && !continuing && QGuiApplication::platformName() == "wayland") {
      if (list)
        window = w->quickWindow();
      else
        widgetHost = w->window()->windowHandle();
    }
    // QQuickWidget is rendered into a texture. Its top-level Wayland window
    // owns the frame callback. Lists already schedule updates as delegates are
    // recycled, so avoid a second host update for each of their frames.
    const bool paced = q || widgetHost || window;
    timer.setSingleShot(paced);
    auto interval = std::chrono::nanoseconds(qRound64(period * 1e6 * (paced ? 3 : 1)));
    if (interval != timer.interval())
      timer.setInterval(interval);
    const int ms = qEnvironmentVariableIntValue("SLY_DURATION");
    duration = ms ? qBound(85, ms, 160) : (monitor ? 150 : 120);
    cancel.dismiss();
    if (!continuing) {
      if (q)
        window = q;
      if (window) {
        frame = connect(window, &QQuickWindow::afterAnimating, this, &Scroll::tick);
      } else if (!widgetHost) {
        timer.start();
      }
      tick();
      // The immediate wheel response is not a rendered Quick frame.
      if (q)
        sampleTime = -1;
    }
    if (qEnvironmentVariableIsSet("SLY_DEBUG"))
      fprintf(stderr,
              "SlyScroll: accepted hz=%.1f duration=%.0f spontaneous=%d\n", hz,
              duration, ev->spontaneous());
    ev->accept();
    return true;
  }

public:
  explicit Scroll(QObject *o, bool native)
      : QObject(o), monitor(native),
        wheelStep(native ? qEnvironmentVariableIntValue("SLY_MONITOR_STEP") : 0) {
    timer.setSingleShot(native);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QChronoTimer::timeout, this, &Scroll::tick);
  }
};
static void initScroll() {
  qunsetenv("LD_PRELOAD");
  QTimer::singleShot(0, [] {
    auto app = QCoreApplication::instance();
    const bool monitor = app->applicationName() == "plasma-systemmonitor";
    if (monitor || app->applicationName() == "systemsettings")
      app->installEventFilter(new Scroll(app, monitor));
  });
}
Q_COREAPP_STARTUP_FUNCTION(initScroll)
