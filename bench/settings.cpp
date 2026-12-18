#include "gpu.h"
#include "p.h"
#include <KWindowEffects>
#include <QApplication>
#include <QPainter>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>
#include <algorithm>
#include <atomic>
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
std::vector<double> times, delay, offsets, inputs;
struct Mark {
  double at, y;
};
std::vector<int> directions;
std::atomic<int> dropped = 0;
struct wp_presentation_feedback_listener listener = {
    [](void *, F *, wl_output *) {},
    [](void *data, F *f, uint32_t h, uint32_t l, uint32_t ns, uint32_t,
       uint32_t, uint32_t, uint32_t) {
      double t = (h * 4294967296. + l) * 1000 + ns / 1e6;
      times.push_back(t);
      delay.push_back(t - ((Mark *)data)->at);
      offsets.push_back(((Mark *)data)->y);
      delete (Mark *)data;
      wp_presentation_feedback_destroy(f);
    },
    [](void *data, F *f) {
      dropped++;
      delete (Mark *)data;
      wp_presentation_feedback_destroy(f);
    }};
void sample(double y) {
  if (surf) {
    auto f = wp_presentation_feedback(pres, surf);
    wp_presentation_feedback_add_listener(f, &listener, new Mark{now(), y});
  }
}
#include "guards.h"
#include <QPropertyAnimation>
#include <QQuickItem>
#include <QQuickWidget>
#include <QWheelEvent>
QQuickItem *findList(QQuickItem *it) {
  if (!it || !it->isVisible())
    return nullptr;
  if (it->inherits("QQuickFlickable") &&
      it->property("contentHeight").toDouble() - it->height() > 20)
    return it;
  for (auto child : it->childItems())
    if (auto item = findList(child))
      return item;
  return nullptr;
}
void tree(QQuickItem *i, int depth = 0) {
  if (!i->isVisible() || depth > 42 || i->width() < 160 || i->height() < 180)
    return;
  if (i->inherits("QQuickFlickable"))
    fprintf(stderr, "TEST Flick %s %.0f %.0f content=%.0f\n",
            i->metaObject()->className(), i->width(), i->height(),
            i->property("contentHeight").toDouble());
  if (auto ctx = QQmlEngine::contextForObject(i))
    fprintf(stderr, "TEST url %s %s\n", i->metaObject()->className(),
            qPrintable(ctx->baseUrl().toString()));
  auto c = i->property("color").value<QColor>();
  fprintf(stderr, "TEST %*s%s %.0fx%.0f %s z=%.1f opacity=%.3f children=%lld\n",
          depth, "", i->metaObject()->className(), i->width(), i->height(),
          c.isValid() ? qPrintable(c.name(QColor::HexArgb)) : "", i->z(),
          i->opacity(), (long long)i->childItems().size());
  for (auto ch : i->childItems())
    tree(ch, depth + 1);
}
struct TestWheel : QObject {
  QQuickItem *view;
  QTimer timer;
  double target, start, at, limit;
  TestWheel(QQuickItem *v, double range) : QObject(v), view(v), limit(range) {
    target = view->property("contentY").toDouble();
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, [this] {
      double u = std::clamp((now() - at) / 120., 0., 1.);
      view->setProperty("contentY",
                        start + (target - start) * u * u * (3 - 2 * u));
      if (u >= 1)
        timer.stop();
    });
  }
  bool eventFilter(QObject *, QEvent *e) override {
    if (e->type() != QEvent::Wheel || e->spontaneous())
      return false;
    auto wh = static_cast<QWheelEvent *>(e);
    start = view->property("contentY").toDouble();
    target = std::clamp(target - wh->angleDelta().y() * .5, 0., limit);
    at = now();
    if (!timer.isActive())
      timer.start(10);
    wh->accept();
    return true;
  }
};
void setupTest() {
  qunsetenv("LD_PRELOAD");
  QTimer::singleShot(2300, [] {
    QTimer::singleShot(5200, qApp, &QCoreApplication::quit);
    auto wa = qApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wa)
      return;
    auto d = wa->display();
    auto r = wl_display_get_registry(d);
    static uint32_t clock_id = UINT32_MAX;
    static wp_presentation_listener clk = {
        [](void *, wp_presentation *, uint32_t id) { clock_id = id; }};
    wl_registry_listener reg = {
        [](void *, wl_registry *r, uint32_t id, const char *n, uint32_t) {
          if (!strcmp(n, "wp_presentation")) {
            pres = (wp_presentation *)wl_registry_bind(
                r, id, &wp_presentation_interface, 1);
            wp_presentation_add_listener(pres, &clk, nullptr);
          }
        },
        [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(r, &reg, nullptr);
    wl_display_roundtrip(d);
    if (!pres)
      return;
    wl_display_roundtrip(d);
    if (clock_id != CLOCK_MONOTONIC) {
      fprintf(stderr, "TEST unsupported clock %u\n", clock_id);
      qApp->quit();
      return;
    }
    for (auto w : QApplication::allWidgets()) {
      auto q = qobject_cast<QQuickWidget *>(w);
      if (!q || !q->isVisible())
        continue;
      if (qEnvironmentVariableIsSet("TREE")) {
        fprintf(stderr, "TEST %s %dx%d\n",
                qPrintable(q->window()->windowTitle()), q->width(),
                q->height());
        tree(q->rootObject());
        continue;
      }
      if (qEnvironmentVariableIsSet("SIDE") != (q->width() < 350))
        continue;
      auto item = findList(q->rootObject());
      if (!item)
        continue;
      if (qEnvironmentVariableIsSet("GUARDS")) {
        verifyGuards(q, item);
        return;
      }
      auto win = q->window()->windowHandle();
      if (qEnvironmentVariableIsSet("NO_BLUR")) {
        KWindowEffects::enableBlurBehind(win, false);
        win->requestUpdate();
        fprintf(stderr, "TEST blur-off requested\n");
      }
      auto nw =
          win->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
      if (!nw)
        return;
      surf = nw->surface();
      if (!surf)
        return;
      auto length = std::min(2400., item->property("contentHeight").toDouble() -
                                        item->height());
      fprintf(stderr, "TEST %s QuickWidget %.2f Hz %.0f px\n",
              item->metaObject()->className(), win->screen()->refreshRate(),
              length);
      QObject::connect(
          q->quickWindow(), &QQuickWindow::afterRendering, q,
          [item] { sample(item->property("contentY").toDouble()); },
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
      QObject::connect(q->quickWindow(), &QQuickWindow::afterAnimating, q, [=] {
        *high = std::max(*high, item->property("contentY").toDouble());
      });
      auto anim = new QPropertyAnimation(item, "contentY", item);
      anim->setDuration(4000);
      anim->setStartValue(0.);
      anim->setEndValue(length);
      if (q->width() > 350) {
        anim->setDuration(1600);
        anim->setKeyValueAt(0.5, length);
        anim->setEndValue(0.);
        anim->setLoopCount(3);
      }
      if (!qEnvironmentVariableIsSet("WHEEL"))
        anim->start();
      else {
        if (qEnvironmentVariableIsSet("SHORT"))
          item->setProperty("contentY", length * .2);
        if (qEnvironmentVariableIsSet("INTERPOLATE"))
          q->installEventFilter(new TestWheel(item, length));
        auto timer = new QTimer(item);
        timer->setTimerType(Qt::PreciseTimer);
        QObject::connect(timer, &QTimer::timeout, item, [=] {
          auto center = item->mapToScene(item->boundingRect().center());
          center.setX(12);
          static int tick = 0;
          const bool dual=qEnvironmentVariableIsSet("DUAL");
          const bool half=qEnvironmentVariableIsSet("SHORT");
          // Reverse before the 113px landing page reaches its boundary.
          const int group=half || (dual && !qEnvironmentVariableIsSet("SIDE")) ? 1 : 4;
          const int sign=(tick/group)%2 ? 1 : -1;
          QWheelEvent ev(
              center, q->mapToGlobal(center.toPoint()),
              dual ? QPoint(0,sign*15) : QPoint(),
              QPoint(0,sign*(half?60:120)),
              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
          ev.setTimestamp(ulong(now()));
          ++tick;
          directions.push_back(ev.angleDelta().y() < 0 ? 1 : -1);
          inputs.push_back(now());
          QApplication::sendEvent(q, &ev);
          if (tick == 32)
            timer->stop();
        });
        timer->start(qEnvironmentVariableIsSet("BURST") ? 55 : 125);
      }
      QTimer::singleShot(4550, q, [=] {
        fprintf(stderr, "TEST cpu-ms %.1f peak %.0f\n",
                1000. * (clock() - cpuStart) / CLOCKS_PER_SEC, *high);
        std::vector<double> gaps, steps;
        std::vector<double> response;
        for (size_t k = 0; k < inputs.size(); ++k) {
          if (k && directions[k] == directions[k - 1])
            continue;
          for (size_t j = 1; j < times.size(); ++j) {
            if (times[j] - delay[j] < inputs[k])
              continue;
            if (times[j] - inputs[k] >= 125)
              break;
            if ((offsets[j] - offsets[j - 1]) * directions[k] > .1) {
              response.push_back(times[j] - inputs[k]);
              break;
            }
          }
        }
        int expected = 0;
        for (size_t k = 0; k < directions.size(); ++k)
          if (!k || directions[k] != directions[k - 1])
            expected++;
        fprintf(stderr, "TEST expected=%d missing=%d\n", expected,
                expected - int(response.size()));
        if (!response.empty()) {
          std::sort(response.begin(), response.end());
          fprintf(stderr, "TEST response n=%zu median=%.2f p95=%.2f ms\n",
                  response.size(), response[response.size() / 2],
                  response[response.size() * 95 / 100]);
        }
        double last = 0, maximum = 0;
        double first = -1;
        int still = 0, changes = 0;
        for (size_t j = 1; j < times.size(); ++j) {
          if (!inputs.empty() && times[j] - delay[j] < inputs.front())
            continue;
          double dy = std::abs(offsets[j] - offsets[j - 1]);
          if (dy < 0.01) {
            still++;
            continue;
          }
          if (first < 0 && !inputs.empty())
            first = times[j] - inputs.front();
          changes++;
          maximum = std::max(maximum, dy);
          if (last)
            steps.push_back(times[j] - last);
          last = times[j];
        }
        if (!steps.empty()) {
          std::sort(steps.begin(), steps.end());
          fprintf(stderr,
                  "TEST motion changes=%d still=%d stepMax=%.1f p95gap=%.1f "
                  "worst=%.1f firstWheel=%.1f\n",
                  changes, still, maximum, steps[steps.size() * 95 / 100],
                  steps.back(), first);
        }
        for (size_t i = 1; i < times.size(); i++)
          if ((inputs.empty() ||
               times[i - 1] - delay[i - 1] >= inputs.front()) &&
              times[i] <=
                  begin + (qEnvironmentVariableIsSet("BURST") ? 1900 : 4000) &&
              times[i] - times[i - 1] > 1)
            gaps.push_back(times[i] - times[i - 1]);
        if (gaps.size() > 10) {
          delay.resize(
              std::upper_bound(
                  times.begin(), times.end(),
                  begin + (qEnvironmentVariableIsSet("BURST") ? 1900 : 4000)) -
              times.begin());
          std::sort(gaps.begin(), gaps.end());
          std::sort(delay.begin(), delay.end());
          fprintf(
              stderr,
              "TEST end=%.0f frames=%zu span=%.1f p95=%.2f max=%.2f "
              "over15=%ld render-to-present=%.2f discarded=%d\n",
              item->property("contentY").toDouble(), gaps.size() + 1,
              std::min(times.back(),
                       begin +
                           (qEnvironmentVariableIsSet("BURST") ? 1900 : 4000)) -
                  times.front(),
              gaps[gaps.size() * 95 / 100], gaps.back(),
              std::count_if(gaps.begin(), gaps.end(),
                            [](double x) { return x > 15; }),
              delay[delay.size() / 2], int(dropped));
        }
        qApp->quit();
      });
      return;
    }
    fprintf(stderr, "TEST no matching scroll target\n");
    qApp->quit();
  });
}
Q_COREAPP_STARTUP_FUNCTION(setupTest)
