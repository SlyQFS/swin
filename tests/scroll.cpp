// Real Qt wheel delivery with the offscreen platform. No private Qt headers.
#include <QApplication>
#include <QChronoTimer>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWidget>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <algorithm>
#include <cmath>

static int failures;
static void check(bool ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL %s\n", what);
    ++failures;
  }
}
static void waitMs(int ms) {
  QEventLoop loop;
  QTimer::singleShot(ms, Qt::PreciseTimer, &loop, &QEventLoop::quit);
  loop.exec();
}
static double y(QQuickItem *v) { return v->property("contentY").toDouble(); }
static double endY(QQuickItem *v) {
  return v->property("originY").toDouble() +
         v->property("contentHeight").toDouble() - v->height();
}
static bool near(double a, double b) { return std::abs(a - b) < .1; }
static double notch() {
  return qgetenv("SLY_MONITOR_STEP") == "45" ? 45. : 60.;
}
static QQuickItem *get(QQuickItem *root, const char *name) {
  auto *item = root ? root->findChild<QQuickItem *>(name) : nullptr;
  if (!item)
    qFatal("Missing scene item %s", name);
  return item;
}

// A widget/window filter runs *after* application filters. Swallow only the
// fallbacks here, so Qt cannot scroll instead of the library and mask a
// failure.
struct Fallback : QObject {
  int count = 0;
  bool eventFilter(QObject *, QEvent *e) override {
    if (e->type() != QEvent::Wheel)
      return false;
    ++count;
    return true;
  }
};
struct Fixture : QObject {
  QWindow *window;
  QQuickWindow *scene;
  Fallback fallback;
  int real = 0, timers = 0;
  Fixture(QWindow *window, QQuickWindow *scene, QObject *receiver)
      : window(window), scene(scene) {
    receiver->installEventFilter(&fallback);
    qApp->installEventFilter(this);
  }
  bool eventFilter(QObject *obj, QEvent *e) override {
    if (e->type() == QEvent::Wheel && obj == window && e->spontaneous())
      ++real;
    if (e->type() == QEvent::Timer && qobject_cast<QChronoTimer *>(obj))
      ++timers;
    return false;
  }
  bool wheel(QPointF p, QPoint angle = {0, -120}, QPoint pixel = {},
             Qt::KeyboardModifiers mods = {},
             Qt::ScrollPhase phase = Qt::NoScrollPhase) {
    const int before = fallback.count, seen = real;
    QTest::wheelEvent(window, p, angle, pixel, mods, phase);
    check(real > seen, "missing spontaneous wheel delivery");
    return fallback.count == before;
  }
  void guards(QPointF p) {
    const QPoint down(0, -120);
    check(!wheel(p, down, {}, Qt::ControlModifier), "Ctrl+wheel");
    check(!wheel(p, down, {}, Qt::ShiftModifier), "Shift+wheel");
    check(!wheel(p, {120, 0}), "horizontal wheel");
    check(!wheel(p, {}, {0, -7}), "pixel-only gesture");
    check(!wheel(p, {0, -23}, {0, -5}), "fractional pixel gesture");
    check(!wheel(p, down, {1, -5}), "diagonal gesture");
    check(!wheel(p, down, {0, -15}, {}, Qt::ScrollUpdate), "phased gesture");
    check(!wheel(p, down, {}, {}, Qt::ScrollMomentum), "momentum");
  }
  void idle(QQuickItem *v) {
    QSignalSpy rendered(scene, &QQuickWindow::afterRendering);
    QSignalSpy changes(v, SIGNAL(contentYChanged()));
    timers = 0;
    waitMs(225);
    check(changes.isValid() && changes.isEmpty() && rendered.isEmpty() &&
              !timers,
          "idle content, frames and timers");
    fprintf(stderr, "%s idle changes=%lld renders=%lld chrono=%d\n",
            qPrintable(v->objectName()), (long long)changes.size(),
            (long long)rendered.size(), timers);
  }
  void exercise(QQuickItem *v, QPoint p, QQuickItem *outer = nullptr) {
    const auto lo = v->property("originY").toDouble(), hi = endY(v);
    const auto down = QPoint(0, -120), up = QPoint(0, 120);
    const auto reset = [&](double value) {
      v->setProperty("contentY", value);
      waitMs(25);
    };
    reset(lo);
    guards(p);
    check(!wheel(p, up), "top boundary");
    check(near(y(v), lo), "guards moved content");
    QElapsedTimer clock;
    QVector<double> positions, gaps;
    QObject track;
    auto content = v->property("contentItem").value<QQuickItem *>();
    if (!content)
      qFatal("Missing Flickable contentItem");
    connect(content, &QQuickItem::yChanged, &track, [&] {
      positions.append(-content->y());
      gaps.append(clock.nsecsElapsed() / 1e6);
      clock.restart();
    });
    QSignalSpy animated(scene, &QQuickWindow::afterAnimating);
    timers = 0;
    clock.start();
    if (!wheel(p, down, {0, -15})) {
      fprintf(stderr, "%s -> native Qt fallback\n",
              qPrintable(v->objectName()));
      check(false, "discrete wheel did not reach Scroll");
      return;
    }
    const double first = y(v) - lo;
    waitMs(220);
    fprintf(stderr, "%s afterAnimating=%lld chrono=%d\n",
            qPrintable(v->objectName()), (long long)animated.size(), timers);
    check(near(y(v), lo + notch()), "dual angle/pixel wheel must count once");
    check(first > 0 && first < notch(), "immediate partial first step");
    if (window == scene) {
      check(first <= notch() / 4, "oversized initial Monitor step");
      check(!animated.isEmpty(), "missing Quick animation frames");
    }
    check(positions.size() >= 3 &&
              std::is_sorted(positions.begin(), positions.end()),
          "monotone intermediate positions");
    fprintf(stderr, "%s first=%.2f end=%.2f changes=%lld maxGap=%.2fms\n",
            qPrintable(v->objectName()), first, y(v),
            (long long)positions.size(),
            gaps.isEmpty() ? 0. : *std::max_element(gaps.begin(), gaps.end()));

    idle(v);
    reset(lo);
    check(wheel(p), "burst start");
    waitMs(22);
    check(wheel(p), "burst continuation");
    waitMs(22);
    check(wheel(p, {0, -60}), "half notch");
    waitMs(220);
    check(near(y(v), std::min(lo + 2.5 * notch(), hi)), "burst endpoint");

    reset(hi - 8);
    check(wheel(p), "near lower edge");
    waitMs(220);
    check(near(y(v), hi) && !wheel(p), "bottom boundary");
    reset(lo + 65);
    check(wheel(p), "pre-reversal");
    waitMs(35);
    const double reverse = y(v);
    positions.clear();
    check(wheel(p, up), "reverse");
    waitMs(220);
    check(near(y(v), reverse - notch()) &&
              std::is_sorted(positions.crbegin(), positions.crend()),
          "reverse from displayed position");
    idle(v);

    check(wheel(p), "start before external jump");
    v->setProperty("contentY", lo + 24);
    waitMs(205);
    check(near(y(v), lo + 24), "external contentY change");
    idle(v);
    check(wheel(p), "start before disabling interaction");
    v->setProperty("interactive", false);
    const auto disabled = y(v);
    waitMs(205);
    check(near(y(v), disabled), "disabled interaction cancels animation");
    check(!wheel(p), "wheel on disabled view");
    idle(v);
    v->setProperty("interactive", true);
    check(wheel(p), "start before drag");
    if (outer) {
      check(near(y(outer), 0), "wheel moved parent instead of child");
      // A genuine TableView drag can transfer to its parent. Isolate that
      // native gesture only after verifying the nested wheel routing.
      outer->setProperty("interactive", false);
    }
    QTest::mousePress(window, Qt::LeftButton, {}, p);
    const auto held = y(v);
    waitMs(165);
    check(near(y(v), held), "press cancels animation");
    for (int i = 1; i <= 4; i++)
      QTest::mouseMove(window, p - QPoint(0, 12 * i), 12);
    check(v->property("dragging").toBool(), "actual Flickable drag");
    check(!wheel(p), "wheel during drag");
    QTest::mouseRelease(window, Qt::LeftButton, {}, p - QPoint(0, 48));
    QMetaObject::invokeMethod(v, "cancelFlick");
    waitMs(120);
    if (outer)
      outer->setProperty("interactive", true);
  }
};
static QUrl save(const QTemporaryDir &dir, QString path, QByteArray body) {
  QFile f(dir.filePath(path));
  if (!QDir().mkpath(QFileInfo(f).path()) || !f.open(QIODevice::WriteOnly) ||
      f.write(body) != body.size())
    qFatal("Could not write fixture");
  return QUrl::fromLocalFile(f.fileName());
}
static void settings(const QTemporaryDir &dir, bool side) {
  const QByteArray path = side ? "org/kde/systemsettings/CategoriesPage.qml"
                               : "kcm/kcm_landingpage/main.qml";
  save(dir, path,
       side ? R"(import QtQuick
Item {
  ListView { objectName: "categories"; anchors.fill: parent; model: 250
    boundsBehavior: Flickable.StopAtBounds
    delegate: Text { height: 30; text: "Category " + index }
  }
})"
            : R"(import QtQuick
Item {
  Flickable { objectName: "landing"; anchors.fill: parent; contentHeight: 513
    boundsBehavior: Flickable.StopAtBounds
    Rectangle { width: 250; height: 500; color: "red" }
  }
})");
  QQuickWidget w;
  w.setSource(
      save(dir, side ? "Main.qml" : "ApplicationItem.qml", R"(import QtQuick
Item {
  width: 300; height: 400; property int fixture: 1
  Loader { anchors.fill: parent; source: ")" + path + R"(" }
})"));
  w.show();
  waitMs(90);
  Fixture probe(w.windowHandle(), w.quickWindow(), &w);
  probe.exercise(get(w.rootObject(), side ? "categories" : "landing"),
                 {24, 210});
  if (!side) {
    auto *page = get(w.rootObject(), "landing");
    page->setProperty("contentHeight", page->height() + 37);
    page->setProperty("bottomMargin", 6);
    page->setProperty("contentY", 0);
    waitMs(25);
    check(probe.wheel({24, 210}), "Quick Settings wheel");
    waitMs(220);
    check(near(y(page), 43) && page->property("atYEnd").toBool(),
          "Quick Settings must reach its bottom margin in one notch");
  }
}

static void monitor(const QTemporaryDir &dir) {
  QStandardItemModel model(160, 2);
  for (int row = 0; row < model.rowCount(); ++row) {
    model.setData(model.index(row, 0), QString("Process %1").arg(row));
    model.setData(model.index(row, 1), QString("%1 %").arg(row % 100));
  }
  QQuickView w;
  save(dir, "org/kde/kirigami/controls/ScrollablePage.qml", R"(import QtQuick
Item {
  Flickable {
    objectName: "overview"; anchors.fill: parent; contentHeight: 500
    boundsBehavior: Flickable.StopAtBounds
    Rectangle { width: 120; height: 45; color: "#181825" }
  }
})");
  w.rootContext()->setContextProperty("processes", &model);
  w.setSource(save(dir, "Monitor.qml", R"(import QtQuick
import QtQuick.Controls
Item {
  width: 640; height: 400
  Loader {
    x: 200; y: 354; z: 10; width: 180; height: 44
    source: "org/kde/kirigami/controls/ScrollablePage.qml"
  }
  ListView {
    objectName: "outer"; anchors.fill: parent; clip: true
    model: 40
    delegate: Item { width: 640; height: 40 }
    Flickable { x: 400; y: 355; width: 220; height: 42; contentHeight: 200 }
    ListView {
      objectName: "list"; x: 10; y: 20; width: 290; height: 320; clip: true
      boundsBehavior: Flickable.StopAtBounds
      model: 220
      delegate: Text { height: 28; text: "Sensor " + index }
      Slider { objectName: "slider"; x: 10; y: 10; z: 5; width: 180 }
      SpinBox { objectName: "spin"; x: 10; y: 70; z: 5 }
      ScrollBar.vertical: ScrollBar { objectName: "bar"; policy: ScrollBar.AlwaysOn }
    }
    TableView {
      objectName: "table"; x: 315; y: 20; width: 300; height: 320; clip: true
      boundsBehavior: Flickable.StopAtBounds
      model: processes
      delegate: Item { implicitWidth: 140; implicitHeight: 28; Text { text: display } }
    }
  }
})"));
  w.show();
  waitMs(90);
  Fixture probe(&w, &w, &w);
  auto root = w.rootObject(), outer = get(root, "outer"),
       list = get(root, "list"), table = get(root, "table");
  for (auto name : {"slider", "spin", "bar"}) {
    auto item = get(root, name);
    check(!probe.wheel(item->mapToScene(item->boundingRect().center())), name);
  }
  check(!probe.wheel({440, 375}), "plain Flickable");
  auto overview = get(root, "overview");
  check(probe.wheel({250, 375}), "overview card wheel");
  waitMs(220);
  check(near(y(overview), notch()) && near(y(outer), 0), "Kirigami page wheel routing");
  check(probe.wheel({110, 375}), "parent list outside children");
  waitMs(220);
  check(near(y(outer), notch()) && near(y(list), 0) && near(y(table), 0),
        "parent wheel routing");
  outer->setProperty("contentY", 0);
  waitMs(30);
  list->setProperty("interactive", false);
  check(!probe.wheel({100, 245}), "non-interactive list");
  list->setProperty("interactive", true);
  probe.exercise(list, {100, 245}, outer);
  check(near(y(outer), 0) && near(y(table), 0), "only nested list moved");
  const auto left = y(list);
  probe.exercise(table, {400, 245}, outer);
  check(near(y(outer), 0) && near(y(list), left), "only nested table moved");
}
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  QCoreApplication::setApplicationName(argv[1]);
  QApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  app.setWheelScrollLines(3);
  QTemporaryDir dir;
  if (app.applicationName() == "systemsettings") {
    settings(dir, true);
    settings(dir, false);
  } else
    monitor(dir);
  return failures ? 1 : 0;
}
