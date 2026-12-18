#include "../glass/src/glass.cpp"
#include <QPalette>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTest>
#include <cmath>
#include <cstdio>
#include <memory>

// Exercise the real Qt objects. Only the compositor is a stand-in.
static bool available = true;
static int enabled = 0, disabled = 0;
namespace KWindowEffects {
bool isEffectAvailable(Effect) { return available; }
void enableBlurBehind(QWindow *, bool on, const QRegion &) {
  on ? ++enabled : ++disabled;
}
} // namespace KWindowEffects

static const QColor dark("#242936"), light("#eeeeee");
static void palette(const QColor &value) {
  auto p = QGuiApplication::palette();
  p.setColor(QPalette::Window, value);
  QGuiApplication::setPalette(p);
}

static QColor color(QQuickItem *item) {
  return item->property("color").value<QColor>();
}

static void settle() { QTest::qWait(160); }

// Exercise the QWidget host used by System Settings, including its embedded
// Quick scene. The application-specific class name is part of the filter.
class SettingsBase : public QWidget {
  Q_OBJECT
public:
  int basePaints = 0;
  void paintEvent(QPaintEvent *) override {
    ++basePaints;
    QPainter(this).fillRect(rect(), QColor(30, 30, 46, 204));
  }
};

int main(int argc, char **argv) {
  QApplication app(argc, argv);
  if (!QQuickWindow::hasDefaultAlphaBuffer()) {
    std::fprintf(stderr, "Glass did not request alpha before window creation.\n");
    return 1;
  }
  palette(dark);
  QQmlEngine engine;
  QQmlComponent page(&engine);
  page.setData(R"(
    import QtQuick
    Window {
      width: 800
      height: 600
      visible: true
      SystemPalette { id: theme }
      color: theme.window
      Rectangle { objectName: "first"; z: -1; width: 800; height: 600; color: theme.window }
      Rectangle { objectName: "next"; z: -1; width: 800; height: 600; color: theme.window; visible: false }
      Rectangle { objectName: "translucent"; z: -1; anchors.fill: parent; color: "#70242936" }
      Rectangle { objectName: "front"; anchors.fill: parent; color: theme.window }
    }
  )", QUrl("qrc:/GlassPage.qml"));
  if (!page.isReady()) {
    std::fprintf(stderr, "%s\n", qPrintable(page.errorString()));
    return 1;
  }
  std::unique_ptr<QQuickWindow> window(qobject_cast<QQuickWindow *>(page.create()));
  if (!window || window->format().alphaBufferSize() < 1) {
    std::fprintf(stderr, "Glass test requires an alpha-capable Qt Quick window.\n");
    return 1;
  }
  auto first = window->findChild<QQuickItem *>("first");
  auto next = window->findChild<QQuickItem *>("next");
  auto translucent = window->findChild<QQuickItem *>("translucent");
  auto front = window->findChild<QQuickItem *>("front");
  QSignalSpy changes(first, SIGNAL(colorChanged()));
  QSignalSpy unrelated(translucent, SIGNAL(colorChanged()));
  int failed = 0;
  auto check = [&](bool ok, const char *description) {
    if (!ok) {
      std::fprintf(stderr, "Glass: %s\n", description);
      ++failed;
    }
  };
  auto target = [&](std::initializer_list<QQuickItem *> layers) {
    double through = 1. - window->color().alphaF();
    for (auto item : layers)
      through *= 1. - color(item).alphaF();
    return std::abs(1. - through - .90) < .001;
  };

  new Glass(window.get(), 90);
  settle();
  check(enabled == 1 && target({first}), "initial dark page");
  first->setWidth(799);
  settle();
  check(changes.count() == 1 && enabled == 1, "stable color on idle and resize");
  check(unrelated.isEmpty() && color(front) == dark, "unrelated colors unchanged");

  first->setVisible(false);
  next->setVisible(true);
  settle();
  check(color(first) == dark && target({next}), "hidden page restored");
  next->setWidth(400);
  first->setWidth(400);
  first->setX(400);
  first->setVisible(true);
  settle();
  check(target({first}) && target({next}), "adjacent layers");
  first->setX(0);
  settle();
  check(target({first, next}), "overlapping layers");
  next->setVisible(false);
  settle();
  check(target({first}) && color(next) == dark, "overlap removed");

  auto custom = dark;
  custom.setAlphaF(.999);
  next->setVisible(true);
  next->setProperty("color", custom);
  next->setWidth(450);
  settle();
  check(color(next) == custom, "preserve application alpha before rounding");
  custom.setAlpha(113);
  next->setProperty("color", custom);
  next->setVisible(false);
  settle();
  check(color(next) == custom && unrelated.isEmpty(), "preserve application alpha when hidden");

  palette(light);
  settle();
  check(window->color() == light && color(first) == light && disabled == 1,
        "light palette disables blur");
  palette(dark);
  settle();
  check(enabled == 2 && target({first}), "dark palette restores blur");

  auto plain = [&] {
    return std::unique_ptr<QQuickWindow>(qobject_cast<QQuickWindow *>(page.create()));
  };
  auto opaque = plain();
  new Glass(opaque.get(), 100);
  settle();
  check(opaque->color() == dark && enabled == 2, "100% opacity needs no blur");
  auto delayed = plain();
  available = false;
  new Glass(delayed.get(), 90);
  settle();
  check(delayed->color() == dark && enabled == 2, "unavailable effect");
  available = true;
  QTest::qWait(400);
  check(delayed->color().alphaF() < 1 && enabled == 3, "retry after effect becomes available");

  // Match the KSysGuard delegate contract without depending on its QML plugin.
  QStandardItemModel rows;
  for (int i = 0; i < 200; ++i)
    rows.appendRow(new QStandardItem(QString::number(i)));
  QQmlEngine tableEngine;
  tableEngine.rootContext()->setContextProperty("testModel", &rows);
  QQmlComponent grid(&tableEngine);
  grid.setData(R"(
    import QtQuick
    import QtQuick.Controls
    import QtQml.Models
    Window {
      visible: true; width: 440; height: 300; color: "#242936"
      TreeView {
        id: tree; objectName: "tree"; anchors.fill: parent; model: testModel
        selectionModel: ItemSelectionModel { model: testModel }
        delegate: TreeViewDelegate {
          id: cell
          readonly property bool rowHovered: hovered
          text: model.display
          implicitWidth: 200; implicitHeight: 25
          background: Rectangle {
            color: cell.selected ? "#b6a3fe" : (cell.row % 2 ? "#242936" : "#1d212c")
          }
        }
      }
    }
  )", QUrl("qrc:/GlassTable.qml"));
  if (!grid.isReady()) {
    std::fprintf(stderr, "%s\n", qPrintable(grid.errorString()));
    return 1;
  }
  auto testTable = [&](bool native) {
    qputenv("SLY_TABLE_BACKGROUND", native ? "native" : "glass");
    std::unique_ptr<QQuickWindow> table(qobject_cast<QQuickWindow *>(grid.create()));
    auto tree = table->findChild<QQuickItem *>("tree");
    new Glass(table.get(), 90);
    settle();
    auto content = tree->property("contentItem").value<QQuickItem *>();
    int frames = 0, cells = 0, mismatches = 0;
    auto sample = [&] {
      ++frames;
      for (auto cell : content->childItems()) {
        if (!cell->isVisible() || !cell->inherits("QQuickTreeViewDelegate"))
          continue;
        auto bg = cell->property("background").value<QQuickItem *>();
        if (!bg)
          continue;
        ++cells;
        mismatches += color(bg).alpha() != (native ? 255 : 0);
      }
    };
    auto connection = QObject::connect(table.get(), &QQuickWindow::beforeSynchronizing,
                                       tree, sample, Qt::DirectConnection);
    for (int i = 1; i <= 12; ++i) {
      tree->setProperty("contentY", i * 57);
      QTest::qWait(35);
    }
    QObject::disconnect(connection);
    std::fprintf(stderr, "Table native=%d frames=%d cells=%d mismatches=%d\n",
                 native, frames, cells, mismatches);
    check(frames > 1 && cells > 0 && !mismatches,
          native ? "native table keeps its stripes" : "fixed glass during delegate reuse");
    table->setColor(light);
    settle();
    for (auto cell : content->childItems()) {
      auto bg = cell->property("background").value<QQuickItem *>();
      if (bg && cell->isVisible())
        check(color(bg).alpha() == 255, "table restored after theme switch");
    }
  };
  testTable(false);
  testTable(true);
  {
    SettingsGlass plugin(&app, 80);
    SettingsBase host;
    host.resize(430, 310);
    auto setHostColor = [&](QColor color) {
      auto p = host.palette();
      p.setColor(QPalette::Window, color);
      host.setPalette(p);
    };
    setHostColor(dark);
    QQuickWidget view(&host);
    view.resize(400, 280);
    view.setClearColor(Qt::white);
    QQmlComponent module(view.engine());
    const QUrl url("qrc:/ApplicationItem.qml");
    module.setData(R"(
      import QtQuick
      Item {
        property bool pageLoaded: true
        width: 400; height: 280
        Rectangle { objectName: "base"; anchors.fill: parent; z: -1; color: "#242936" }
        Rectangle { objectName: "control"; width: 60; height: 30; color: "#242936" }
      }
    )", url);
    if (!module.isReady()) {
      std::fprintf(stderr, "%s\n", qPrintable(module.errorString()));
      return 1;
    }
    view.setContent(url, &module, module.create());
    auto base = view.rootObject()->findChild<QQuickItem *>("base");
    auto control = view.rootObject()->findChild<QQuickItem *>("control");
    const int start = enabled;
    host.show();
    settle();
    check(enabled == start + 1 && color(base).alpha() == 0, "Settings page reveals the base");
    check(color(control) == dark, "Settings controls stay opaque");
    check(view.quickWindow()->color().alpha() == 0, "Settings clear color");
    QSignalSpy mutations(base, SIGNAL(colorChanged()));
    const int paints = host.basePaints;
    host.resize(465, 350);
    host.update();
    settle();
    check(mutations.isEmpty() && enabled == start + 1, "Settings steady and resized");
    check(host.basePaints == paints, "Settings blocks the second style fill on the host only");
    setHostColor(light);
    settle();
    check(host.basePaints > paints, "Settings restores host paint on a light theme");
    check(color(base) == dark && view.quickWindow()->color() == Qt::white,
          "Settings restores original backgrounds on a light theme");
    setHostColor(dark);
    settle();
    check(enabled == start + 2 && color(base).alpha() == 0, "Settings dark theme reactivation");
    view.setClearColor(QColor("#fcfcfc"));
    settle();
    check(view.quickWindow()->color().alpha() == 0, "Settings handles a new page clear color");
    setHostColor(light);
    settle();
    check(view.quickWindow()->color() == QColor("#fcfcfc"), "Settings keeps the new page color");
    // KCMs can own a transparent or partially transparent scene from the start.
    // Both must keep their clear color, including across a second palette change.
    const QColor customClear(22, 29, 48, 113);
    view.setClearColor(customClear);
    setHostColor(dark);
    settle();
    check(view.quickWindow()->color() == customClear, "Settings preserves a custom clear alpha");
    view.setClearColor(Qt::transparent);
    settle();
    check(view.quickWindow()->color() == Qt::transparent, "Settings preserves a transparent KCM");
  }
  if (failed)
    return 1;
  std::puts("Glass: Monitor and Settings, overlap, palette, original alpha and blur passed.");
}

#include "glass.moc"
