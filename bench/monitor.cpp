#include "gpu.h"
#include "p.h"
#include <QApplication>
#include <QPainter>
#include <QQuickWindow>
#include <QScreen>
#include <QStyleHints>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <qpa/qplatformwindow_p.h>
#include <vector>
using F = struct wp_presentation_feedback;
wp_presentation *pres = nullptr;
wl_surface *surf = nullptr;
double now() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return 1000. * t.tv_sec + t.tv_nsec / 1e6;
}
struct Sample {
  double at, y;
};
std::vector<double> times, delay, positions;
double frameY = 0;
std::atomic<int> dropped = 0;
struct wp_presentation_feedback_listener listener = {
    [](void *, F *, wl_output *) {},
    [](void *data, F *f, uint32_t h, uint32_t l, uint32_t ns, uint32_t,
       uint32_t, uint32_t, uint32_t) {
      double t = (h * 4294967296. + l) * 1000 + ns / 1e6;
      times.push_back(t);
      auto sample = static_cast<Sample *>(data);
      delay.push_back(t - sample->at);
      positions.push_back(sample->y);
      delete static_cast<Sample *>(data);
      wp_presentation_feedback_destroy(f);
    },
    [](void *data, F *f) {
      dropped++;
      delete static_cast<Sample *>(data);
      wp_presentation_feedback_destroy(f);
    }};
void sample() {
  if (surf) {
    auto f = wp_presentation_feedback(pres, surf);
    wp_presentation_feedback_add_listener(f, &listener, new Sample{now(), frameY});
  }
}
#include <QPropertyAnimation>
#include <QQuickItem>
#include <QQuickWidget>
#include <QWheelEvent>
struct Wheel {
  double at, start, step;
};
std::vector<Wheel> inputs;

void reportMotion(double begin, double hz) {
  if (qEnvironmentVariableIsSet("TRACE")) {
    for (size_t i = 0; i < times.size(); ++i)
      fprintf(stderr, "TEST FRAME %.3f %.3f %.3f\n", times[i] - begin,
              positions[i], delay[i]);
    for (auto input : inputs)
      fprintf(stderr, "TEST INPUT %.3f %.3f %.3f\n", input.at - begin,
              input.start, input.step);
  }
  if (inputs.empty())
    return;

  // Include settling after the final detent. Ignore idle frames at both ends.
  std::vector<double> gaps, steps, changes, response;
  size_t repeated = 0, pending = 0, moved = 0, turn = 0;
  double prev = inputs.front().start, lastTime = 0, lastStep = 0, path = 0;
  double requested = 0, first = -1;
  for (auto input : inputs)
    requested += std::abs(input.step);
  for (size_t i = 0; i < times.size(); ++i) {
    double t = times[i];
    if (t < inputs.front().at || (i && t == times[i - 1]))
      continue;
    double step = positions[i] - prev;
    if (std::abs(step) < .01) {
      if (moved)
        ++pending;
      continue;
    }
    if (!moved) {
      first = t - inputs.front().at;
    } else {
      gaps.push_back(t - lastTime);
      repeated += pending;
      if (pending)
        changes.push_back(std::abs(lastStep));
      changes.push_back(std::abs(step - (pending ? 0 : lastStep)));
    }
    // Same-direction pulses overlap. Measure only starts and reversals.
    while (turn + 1 < inputs.size() && inputs[turn + 1].at <= t)
      ++turn;
    if (turn < inputs.size() && inputs[turn].at <= t &&
        (!turn || inputs[turn].step * inputs[turn - 1].step < 0) &&
        step * inputs[turn].step > 0) {
      response.push_back(t - inputs[turn].at);
      ++turn;
    }
    ++moved;
    pending = 0;
    prev = positions[i];
    lastTime = t;
    lastStep = step;
    steps.push_back(std::abs(step));
    path += std::abs(step);
  }
  auto p95 = [](std::vector<double> &v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? -1. : v[v.size() * 95 / 100];
  };
  auto limit = 1500. / (hz > 0 ? hz : 60.);
  auto slow = std::count_if(gaps.begin(), gaps.end(),
                            [=](double x) { return x > limit; });
  auto gap95 = p95(gaps);
  auto change95 = p95(changes);
  fprintf(stderr,
          "TEST wheel=%zu moved=%zu repeat=%zu (%.2f%%) gap-p95=%.2f "
          "gap-max=%.2f over-1.5-period=%ld (%.2f%%) step-p95=%.2f "
          "step-change-p95=%.2f step-change-max=%.2f path=%.2f requested=%.2f first-ms=%.2f "
          "starts=%zu start-p95-ms=%.2f\n",
          inputs.size(), moved, repeated,
          moved ? 100. * repeated / (moved + repeated) : 0., gap95,
          gaps.empty() ? -1. : gaps.back(), slow,
          gaps.empty() ? 0. : 100. * slow / gaps.size(), p95(steps),
          change95, changes.empty() ? -1. : changes.back(), path, requested,
          first, response.size(), p95(response));
}

QQuickItem *findList(QQuickItem *it, bool processes) {
  if (!it || !it->isVisible())
    return nullptr;
  if (it->inherits(processes ? "QQuickTreeView" : "QQuickFlickable") &&
      it->property("contentHeight").toDouble() - it->height() > 300)
    return it;
  for (auto child : it->childItems())
    if (auto item = findList(child, processes))
      return item;
  return nullptr;
}
void tree(QQuickItem *i, int depth = 0) {
  if (!i->isVisible() || depth > 42 || i->width() < 160 || i->height() < 180)
    return;
  auto c = i->property("color").value<QColor>();
  fprintf(stderr, "TEST %*s%s %.0fx%.0f %s z=%.1f opacity=%.3f children=%lld\n", depth, "",
          i->metaObject()->className(), i->width(), i->height(),
          c.isValid() ? qPrintable(c.name(QColor::HexArgb)) : "", i->z(),i->opacity(),(long long)i->childItems().size());
  for (auto ch : i->childItems())
    tree(ch, depth + 1);
}
void startTest(int retries) {
    // Processes is populated asynchronously by KSystemStats on a cold start.
    if (retries && !qEnvironmentVariableIsSet("TREE")) {
      const auto page = qgetenv("PAGE");
      bool ready = false;
      for (auto w : QGuiApplication::topLevelWindows()) {
        auto q = qobject_cast<QQuickWindow *>(w);
        if (q && q->isVisible() &&
            findList(q->contentItem(), page.isEmpty() || page == "processes.page")) {
          ready = true;
          break;
        }
      }
      if (!ready) {
        QTimer::singleShot(250, [retries] { startTest(retries - 1); });
        return;
      }
    }
    QTimer::singleShot(5200, qApp, &QCoreApplication::quit);
    auto wa = qApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wa)
      return;
    auto d = wa->display();
    auto r = wl_display_get_registry(d);
    wl_registry_listener reg = {
        [](void *, wl_registry *r, uint32_t id, const char *n, uint32_t) {
          if (!strcmp(n, "wp_presentation"))
            pres = (wp_presentation *)wl_registry_bind(
                r, id, &wp_presentation_interface, 1);
        },
        [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(r, &reg, nullptr);
    wl_display_roundtrip(d);
    wl_registry_destroy(r);
    if (!pres)
      return;
    for (auto w : QGuiApplication::topLevelWindows()) {
      auto q = qobject_cast<QQuickWindow *>(w);
      if (!q || !q->isVisible())
        continue;
      if (qEnvironmentVariableIsSet("TREE")) {
        tree(q->contentItem());
        fprintf(stderr, "TEST alpha %d win %s\n", q->format().alphaBufferSize(),
                qPrintable(q->color().name(QColor::HexArgb)));
        qApp->quit();
        return;
      }
      auto page = qgetenv("PAGE");
      auto item = findList(q->contentItem(), page.isEmpty() || page == "processes.page");
      if (!item)
        continue;
      auto win = q;
      auto nw =
          win->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
      if (!nw)
        return;
      surf = nw->surface();
      if (!surf)
        return;
      auto length = std::min(2400., item->property("contentHeight").toDouble() -
                                        item->height());
      fprintf(stderr, "TEST %s QQuickWindow %.2f Hz %.0f px\n",
              item->metaObject()->className(), win->screen()->refreshRate(),
              length);
      auto origin = item->mapToScene(QPointF());
      fprintf(stderr, "TEST scrollable x=%.0f y=%.0f width=%.0f height=%.0f "
                      "contentHeight=%.0f\n",
              origin.x(), origin.y(), item->width(), item->height(),
              item->property("contentHeight").toDouble());
      // The GUI thread is blocked during scene graph synchronization.
      QObject::connect(q, &QQuickWindow::beforeSynchronizing, item, [item] {
        frameY = item->property("contentY").toDouble();
      }, Qt::DirectConnection);
      QObject::connect(
          q, &QQuickWindow::afterRendering, q, [] { sample(); },
          Qt::DirectConnection);
      auto cpuStart = clock();
      auto gpu = std::make_shared<Gpu>();
      auto met = new QTimer(q);
      met->setTimerType(Qt::PreciseTimer);
      QObject::connect(met, &QTimer::timeout, q, [gpu] { gpu->sample(); });
      met->start(100);
      auto begin = now();
      QTimer::singleShot(4000, Qt::PreciseTimer, q, [=] {
        met->stop();
        gpu->report();
      });
      auto high = std::make_shared<double>(0);
      QObject::connect(q, &QQuickWindow::afterAnimating, item, [=] {
        *high = std::max(*high, item->property("contentY").toDouble());
      });
      auto anim = new QPropertyAnimation(item, "contentY", item);
      anim->setDuration(4000);
      anim->setStartValue(0.);
      anim->setEndValue(length);
      if (!qEnvironmentVariableIsSet("WHEEL"))
        anim->start();
      else {
        bool fast = qgetenv("WHEEL") == "fast";
        auto timer = new QTimer(item);
        timer->setTimerType(Qt::PreciseTimer);
        QObject::connect(timer, &QTimer::timeout, item, [=] {
          auto center = item->mapToScene(item->boundingRect().center());
          static int tick = 0;
          QWheelEvent ev(center, q->mapToGlobal(center.toPoint()), {},
                         QPoint(0, (tick++ / (fast ? 8 : 4)) % 2 ? 120 : -120), Qt::NoButton,
                         Qt::NoModifier, Qt::NoScrollPhase, false);
          ev.setTimestamp(ulong(now()));
          double step = -double(ev.angleDelta().y()) *
                        QGuiApplication::styleHints()->wheelScrollLines() / 6.;
          inputs.push_back({now(), item->property("contentY").toDouble(), step});
          QApplication::sendEvent(q, &ev);
          if (tick == (fast ? 64 : 32))
            timer->stop();
        });
        timer->start(fast ? 60 : 125);
      }
      QTimer::singleShot(4550, Qt::PreciseTimer, item, [=] {
        fprintf(stderr, "TEST cpu-ms %.1f peak %.0f\n",
                1000. * (clock() - cpuStart) / CLOCKS_PER_SEC, *high);
        reportMotion(begin, q->screen()->refreshRate());
        std::vector<double> gaps;
        for (size_t i = 1; i < times.size(); i++)
          if (times[i] <= begin + 4000 && times[i] - times[i - 1] > 1)
            gaps.push_back(times[i] - times[i - 1]);
        if (gaps.size() > 10) {
          delay.resize(
              std::upper_bound(times.begin(), times.end(), begin + 4000) -
              times.begin());
          std::sort(gaps.begin(), gaps.end());
          std::sort(delay.begin(), delay.end());
          fprintf(stderr,
                  "TEST end=%.0f frames=%zu span=%.1f p95=%.2f max=%.2f "
                  "over15=%ld render-to-present=%.2f discarded=%d\n",
                  item->property("contentY").toDouble(), gaps.size() + 1,
                  std::min(times.back(), begin + 4000) - times.front(),
                  gaps[gaps.size() * 95 / 100], gaps.back(),
                  std::count_if(gaps.begin(), gaps.end(),
                                [](double x) { return x > 15; }),
                  delay[delay.size() / 2], int(dropped));
        }
        qApp->quit();
      });
      return;
    }
    fprintf(stderr, "TEST no visible scrollable QQuickWindow view\n");
    qApp->quit();
}
void setupTest() {
  qunsetenv("LD_PRELOAD");
  QTimer::singleShot(2300, [] { startTest(12); });
}
Q_COREAPP_STARTUP_FUNCTION(setupTest)
