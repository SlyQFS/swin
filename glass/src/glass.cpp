#include <KWindowEffects>
#include <QGuiApplication>
#include <QHash>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QSignalMapper>
#include <QTimer>
#include <utility>
#include "settings.h"

extern "C" double sly_layer_alpha(unsigned, unsigned);

// KSysGuard paints an opaque alternating rectangle in every recycled cell.
// Keep the tint on the stationary page. The cell's label, hover overlay and
// selection are separate items and must retain the application's own colors.
class TableGlass final : public QQuickItem {
  QPointer<QQuickItem> content;
  QSignalMapper changes;
  QHash<QQuickItem *, QColor> owned;
  QSet<QQuickItem *> watched;

  void tint(QQuickItem *bg) {
    auto cell = bg->parentItem();
    if (!cell)
      return;
    auto c = bg->property("color").value<QColor>();
    auto previous = owned.value(bg);
    if (previous.isValid() && previous == c)
      return;
    owned.remove(bg);
    if (!c.isValid() || c.alphaF() != 1 || c.lightness() >= 100 ||
        cell->property("selected").toBool())
      return;
    c.setAlphaF(0);
    owned.insert(bg, c);
    bg->setProperty("color", c);
  }

  void updatePolish() override {
    if (!content)
      return;
    for (auto cell : content->childItems()) {
      if (!cell->inherits("QQuickTreeViewDelegate") ||
          cell->metaObject()->indexOfProperty("rowHovered") < 0)
        continue;
      auto bg = cell->property("background").value<QQuickItem *>();
      if (!bg || !bg->inherits("QQuickRectangle") || watched.contains(bg))
        continue;
      watched.insert(bg);
      connect(bg, &QObject::destroyed, this, [this, bg] {
        watched.remove(bg);
        owned.remove(bg);
      });
      changes.setMapping(bg, bg);
      connect(bg, SIGNAL(colorChanged()), &changes, SLOT(map()));
      tint(bg);
    }
  }

public:
  explicit TableGlass(QQuickItem *tree)
      : QQuickItem(tree), content(tree->property("contentItem").value<QQuickItem *>()) {
    if (!content)
      return;
    connect(&changes, &QSignalMapper::mappedObject, this, [this](QObject *obj) {
      tint(static_cast<QQuickItem *>(obj));
    });
    // Polish coalesces a whole row of new delegates before scene graph sync.
    connect(content, &QQuickItem::childrenChanged, this, &QQuickItem::polish);
    polish();
  }

  void restore() {
    changes.blockSignals(true);
    for (auto it = owned.cbegin(); it != owned.cend(); ++it) {
      auto c = it.value();
      if (it.key()->property("color").value<QColor>() == c) {
        c.setAlphaF(1);
        it.key()->setProperty("color", c);
      }
    }
  }
};

class Glass final : public QObject {
  QQuickWindow *win;
  QTimer debounce;
  QSet<QQuickItem *> observed;
  QHash<QQuickItem *, QColor> applied;
  QSet<QQuickItem *> cards;
  QHash<QQuickItem *, TableGlass *> tables;
  QColor windowTint;
  const unsigned opacity;
  const bool tableGlass = qgetenv("SLY_TABLE_BACKGROUND") != "native";
  bool enabled = false;
  bool alphaCapable = false;
  int retries = 0;

  void schedule() {
    if (!debounce.isActive())
      debounce.start();
  }

  void observe(QQuickItem *item, bool background) {
    if (observed.contains(item))
      return;
    observed.insert(item);
    connect(item, &QObject::destroyed, this, [this, item] {
      observed.remove(item);
      applied.remove(item);
      cards.remove(item);
      schedule();
    });
    connect(item, &QQuickItem::visibleChildrenChanged, this, &Glass::schedule);
    if (background) {
      connect(item, &QQuickItem::widthChanged, this, &Glass::schedule);
      connect(item, &QQuickItem::heightChanged, this, &Glass::schedule);
      connect(item, &QQuickItem::xChanged, this, &Glass::schedule);
      connect(item, &QQuickItem::yChanged, this, &Glass::schedule);
      connect(item, &QQuickItem::zChanged, this, &Glass::schedule);
      connect(item, &QQuickItem::opacityChanged, this, &Glass::schedule);
      // Rectangle's color signal is available through QML, without private headers.
      if (item->metaObject()->indexOfSignal("colorChanged()") >= 0)
        connect(item, SIGNAL(colorChanged()), &debounce, SLOT(start()));
    }
  }

  static QColor color(QQuickItem *item) {
    return item->property("color").value<QColor>();
  }

  static QString source(QQuickItem *item) {
    auto context = QQmlEngine::contextForObject(item);
    return context ? context->baseUrl().path() : QString();
  }

  struct Backgrounds {
    QHash<QQuickItem *, QRectF> layers;
    QSet<QQuickItem *> cards;
    QSet<QQuickItem *> overlays;
  };

  void collect(QQuickItem *item, Backgrounds &found, int depth = 0) {
    if (depth > 64 || !item->isVisible())
      return;
    if (tableGlass && item->inherits("QQuickTreeView") && !tables.contains(item)) {
      tables.insert(item, new TableGlass(item));
      connect(item, &QObject::destroyed, this, [this, item] { tables.remove(item); });
    }
    // Table content must never invalidate the stationary blur layers.
    if (item->inherits("QQuickItemView") || item->inherits("QQuickTableView"))
      return;
    const QByteArrayView name(item->metaObject()->className());
    // Chart values change even at rest. They cannot own a page background.
    if (name.startsWith("FullRepresentation_") &&
        !source(item).contains("table/contents/ui/"))
      return;
    if (item->inherits("QQuickText") || item->inherits("QQuickTextInput") ||
        item->inherits("QQuickTextEdit") ||
        (item->inherits("QQuickAbstractButton") && !name.startsWith("AbstractCard_")))
      return;
    const bool card = name.startsWith("DefaultCardBackground_") && item->z() < 0;
    const bool toolbar = name.startsWith("DefaultToolBarBackground_");
    const bool rectangle = item->inherits("QQuickRectangle");
    const bool background = card || toolbar || rectangle;
    observe(item, background);
    if (card) {
      // Kirigami draws a second, 60% opaque shadow rectangle below this
      // primitive. Fade the entire backing item, never its sibling content.
      if ((item->opacity() == 1 || cards.contains(item)) &&
          color(item).lightness() < 100)
        found.cards.insert(item);
      return;
    }
    if (background && item->z() < 0 && item->opacity() == 1) {
      auto current = color(item);
      if (current.isValid() && current.lightness() < 100 &&
          (current.alphaF() == 1 || applied.value(item) == current)) {
        const auto path = source(item);
        const bool overlay = path.endsWith("/BaseTableView.qml") ||
            (path.contains("table/contents/ui/") && path.endsWith("/FullRepresentation.qml"));
        const bool panel = toolbar || path.endsWith("/AbstractApplicationHeader.qml") ||
                           path.endsWith("/OverlayDrawer.qml") || path.endsWith("/Page.qml");
        if (overlay || panel ||
            (item->width() >= 110 && item->height() >= win->height() * .55)) {
          found.layers.insert(item, item->mapRectToScene(item->boundingRect()));
          if (overlay)
            found.overlays.insert(item);
        }
      }
    }
    // PageRow uses zero-sized slots for headers. Pruning by size here would
    // skip both those headers and every small card on Overview.
    for (auto child : item->childItems())
      collect(child, found, depth + 1);
  }

  void updateLayers(const Backgrounds &found) {
    const auto &layers = found.layers;
    constexpr qreal cardOpacity = .12;
    for (auto item : std::as_const(cards))
      if (!found.cards.contains(item) && qFuzzyCompare(item->opacity(), cardOpacity))
        item->setOpacity(1.);
    for (auto item : found.cards)
      if (!cards.contains(item))
        item->setOpacity(cardOpacity);
    cards = found.cards;
    for (auto it = applied.begin(); it != applied.end();) {
      if (layers.contains(it.key())) {
        ++it;
        continue;
      }
      // A newer color belongs to the application, including a new alpha.
      if (color(it.key()) == it.value()) {
        auto original = it.value();
        original.setAlphaF(1);
        it.key()->setProperty("color", original);
      }
      it = applied.erase(it);
    }
    for (auto it = layers.cbegin(); it != layers.cend(); ++it) {
      const auto center = it.value().center();
      int count = 0;
      for (auto other = layers.cbegin(); other != layers.cend(); ++other)
        if (!found.overlays.contains(other.key()))
          count += other.value().contains(center);
      auto current = color(it.key());
      auto next = current;
      // Never change a stationary layer because a scrolled table crosses it.
      next.setAlphaF(found.overlays.contains(it.key()) ? 0. :
                     sly_layer_alpha(opacity, qMax(1, count)));
      if (next != current)
        it.key()->setProperty("color", next);
      applied.insert(it.key(), next);
    }
    // Own colorChanged signals must not schedule an extra pass.
    debounce.stop();
  }

  void apply() {
    if (!win->isVisible())
      return;
    // An opaque palette can reset Qt's reported buffer size to "unspecified".
    const auto alpha = win->format().alphaBufferSize();
    if (alpha >= 0)
      alphaCapable = alpha > 0;
    auto tint = win->color();
    if (!alphaCapable || tint.lightness() >= 100 ||
        (tint.alphaF() != 1 && tint != windowTint)) {
      if (enabled) {
        enabled = false;
        if (tint == windowTint) {
          tint.setAlphaF(1);
          win->setColor(tint);
        }
        windowTint = {};
        KWindowEffects::enableBlurBehind(win, false);
        for (auto table : std::as_const(tables)) {
          table->restore();
          delete table;
        }
        tables.clear();
        updateLayers({});
      }
      return;
    }
    if (!enabled) {
      if (!KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind)) {
        if (++retries < 10)
          debounce.start(250);
        return;
      }
      retries = 0;
      debounce.setInterval(50);
      KWindowEffects::enableBlurBehind(win, true);
      enabled = true;
    }
    tint.setAlphaF(sly_layer_alpha(opacity, 0));
    windowTint = tint;
    if (win->color() != tint)
      win->setColor(tint);
    Backgrounds found;
    collect(win->contentItem(), found);
    updateLayers(found);
    if (qEnvironmentVariableIsSet("SLY_DEBUG"))
      fprintf(stderr, "Glass: alpha=%d target=%u backgrounds=%lld cards=%lld\n",
              win->format().alphaBufferSize(), opacity, (long long)found.layers.size(),
              (long long)found.cards.size());
  }

public:
  Glass(QQuickWindow *w, unsigned pct) : QObject(w), win(w), opacity(pct) {
    if (opacity >= 100)
      return;
    debounce.setSingleShot(true);
    debounce.setInterval(50);
    connect(&debounce, &QTimer::timeout, this, &Glass::apply);
    connect(w, &QQuickWindow::colorChanged, this, &Glass::schedule);
    connect(w, &QWindow::visibleChanged, this, [this] {
      retries = 0;
      schedule();
    });
    schedule();
  }
};

static void initGlass() {
  qunsetenv("LD_PRELOAD");
  if (qEnvironmentVariableIsSet("SLY_SETTINGS_OPACITY") &&
      QCoreApplication::applicationName() == "systemsettings") {
    const int pct = qEnvironmentVariableIntValue("SLY_SETTINGS_OPACITY");
    if (pct >= 65 && pct < 100)
      new SettingsGlass(QCoreApplication::instance(), pct);
    return;
  }
  bool ok = false;
  const int value = qEnvironmentVariableIntValue("SLY_OPACITY", &ok);
  const unsigned pct = ok ? qBound(65, value, 100) : 90;
  if (pct == 100)
    return;
  // This module is loaded only by the System Monitor launcher. Request alpha
  // before the first wl_surface is created. Setting the color later alone
  // leaves Qt's full-window opaque region in place across partial repaints.
  QQuickWindow::setDefaultAlphaBuffer(true);
  QTimer::singleShot(0, [pct] {
    if (QCoreApplication::applicationName() != "plasma-systemmonitor")
      return;
    auto attach = [pct](QWindow *w) {
      auto q = qobject_cast<QQuickWindow *>(w);
      if (!q || q->type() != Qt::Window || q->transientParent() ||
          q->property("slyGlass").toBool())
        return;
      q->setProperty("slyGlass", true);
      new Glass(q, pct);
    };
    QObject::connect(qGuiApp, &QGuiApplication::focusWindowChanged, qGuiApp,
                     attach);
    for (auto w : QGuiApplication::topLevelWindows())
      attach(w);
  });
}
Q_COREAPP_STARTUP_FUNCTION(initGlass)
