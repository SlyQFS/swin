#pragma once
#include <KWindowEffects>
#include <QApplication>
#include <QPainter>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSGRendererInterface>
#include <QSignalMapper>
#include <QSet>
#include <QTimer>
#include <QScopedValueRollback>
#include <utility>

#ifndef SLY_GLASS_VISIT
#define SLY_GLASS_VISIT() ((void)0)
#endif

// The sidebar clears its own scene. Transparent KCM pages use the host tint.
// Tinting those pages again can turn the whole content area opaque.
class SettingsGlass final : public QObject {
  QPointer<QWidget> host;
  QPointer<QWindow> blurred;
  QTimer pending;
  QSignalMapper colors;
  QSet<QQuickItem *> watched;
  QSet<QQuickItem *> dirty;
  QHash<QQuickItem *, QColor> changed;
  struct ClearColor {
    QColor original;
    QColor applied;
  };
  QHash<QQuickWidget *, ClearColor> clears;
  const int opacity;
  int retries = 0;
  bool fullScan = true;
  bool applying = false;

  QColor tint() const {
    auto color = host->palette().window().color();
    color.setAlphaF(opacity / 100.);
    return color;
  }

  void schedule() {
    if (applying)
      return;
    fullScan = true;
    if (!pending.isActive())
      pending.start(0);
  }

  void scheduleBranch(QQuickItem *item) {
    if (applying)
      return;
    dirty.insert(item);
    if (!pending.isActive())
      pending.start(0);
  }

  void scan(QQuickItem *item, int depth = 0) {
    SLY_GLASS_VISIT();
    if (!item || depth > 48 || !item->isVisible() ||
        item->inherits("QQuickItemView") || item->inherits("QQuickTableView") ||
        item->inherits("QQuickAbstractButton") || item->inherits("QQuickText"))
      return;
    const bool fresh = !watched.contains(item);
    if (fresh) {
      watched.insert(item);
      connect(item, &QObject::destroyed, this, [this, item] {
        watched.remove(item);
        dirty.remove(item);
        changed.remove(item);
      });
      connect(item, &QQuickItem::visibleChildrenChanged, this,
              [this, item] { scheduleBranch(item); });
    }
    if (item->z() <= 0 && item->inherits("QQuickRectangle")) {
      auto context = QQmlEngine::contextForObject(item);
      const auto path = context ? context->baseUrl().path() : QString();
      const bool background =
          path.endsWith("/AbstractKCM.qml") ||
          (item->z() < 0 &&
           (path.endsWith("/ApplicationItem.qml") || path.endsWith("/Page.qml") ||
            path.endsWith("/AbstractApplicationHeader.qml") ||
            path.endsWith("/ScrollView.qml") || path.endsWith("/OverlayDrawer.qml")));
      if (background) {
        auto color = item->property("color").value<QColor>();
        if (color.isValid() && color.alphaF() == 1 && color.lightness() < 100) {
          changed.insert(item, color);
          color.setAlphaF(0);
          item->setProperty("color", color);
        }
        if (fresh) {
          colors.setMapping(item, item);
          connect(item, SIGNAL(colorChanged()), &colors, SLOT(map()));
        }
      }
    }
    for (auto child : item->childItems())
      scan(child, depth + 1);
  }

  void restore() {
    if (blurred)
      KWindowEffects::enableBlurBehind(blurred, false);
    blurred.clear();
    for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
      auto transparent = it.value();
      transparent.setAlphaF(0);
      if (it.key()->property("color").value<QColor>() == transparent)
        it.key()->setProperty("color", it.value());
    }
    changed.clear();
    for (auto it = clears.begin(); it != clears.end(); ++it) {
      if (it->applied.isValid() && it.key()->quickWindow()->color() == it->applied)
        it.key()->setClearColor(it->original);
      it->applied = {};
    }
    if (host)
      host->update();
  }

  void apply() {
    if (!host || !host->isVisible() || !host->windowHandle())
      return;
    QScopedValueRollback<bool> guard(applying, true);
    auto win = host->windowHandle();
    if (host->palette().window().color().lightness() >= 100 ||
        win->format().alphaBufferSize() == 0) {
      if (blurred)
        restore();
      return;
    }
    if (blurred != win) {
      if (!KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind)) {
        if (++retries < 10)
          pending.start(200);
        return;
      }
      retries = 0;
      KWindowEffects::enableBlurBehind(win, true);
      blurred = win;
      host->update();
    }
    const bool scanAll = std::exchange(fullScan, false);
    const auto branches = std::exchange(dirty, QSet<QQuickItem *>{});
    for (auto widget : host->findChildren<QQuickWidget *>()) {
      if (!widget->isVisible() || widget->window() != host || !widget->rootObject())
        continue;
      const QByteArrayView name(widget->rootObject()->metaObject()->className());
      if (!name.startsWith("Main_QML") && !name.startsWith("ApplicationItem_QML"))
        continue;
      auto scene = widget->quickWindow();
      const bool newWidget = !clears.contains(widget);
      if (newWidget) {
        clears.insert(widget, ClearColor{});
        connect(widget, &QObject::destroyed, this, [this, widget] { clears.remove(widget); });
        connect(scene, &QQuickWindow::colorChanged, this, &SettingsGlass::schedule);
        connect(widget, &QQuickWidget::statusChanged, this, &SettingsGlass::schedule);
      }
      const auto software =
          scene->rendererInterface()->graphicsApi() == QSGRendererInterface::Software;
      auto &clear = clears[widget];
      if (scene->color() != clear.applied)
        clear.original = scene->color();
      clear.applied = clear.original;
      if (clear.original.alpha() == 255)
        clear.applied = software ? QColor(Qt::transparent) : tint();
      if (scene->color() != clear.applied)
        widget->setClearColor(clear.applied);
      auto root = widget->rootObject();
      if (scanAll || newWidget) {
        scan(root);
      } else {
        // A parent scan already covers its dirty descendants.
        for (auto item : branches) {
          if (item != root && !root->isAncestorOf(item))
            continue;
          bool covered = false;
          int depth = 0;
          for (auto parent = item->parentItem(); item != root && parent; parent = parent->parentItem()) {
            ++depth;
            if (branches.contains(parent)) {
              covered = true;
              break;
            }
            if (parent == root)
              break;
          }
          if (!covered)
            scan(item, depth);
        }
      }
    }
    pending.stop();
  }

  bool eventFilter(QObject *obj, QEvent *event) override {
    switch (event->type()) {
    case QEvent::Polish:
    case QEvent::Show: {
      auto widget = qobject_cast<QWidget *>(obj);
      if (widget && widget->isWindow() && widget->inherits("SettingsBase")) {
        host = widget;
        if (!widget->testAttribute(Qt::WA_WState_Created))
          widget->setAttribute(Qt::WA_TranslucentBackground);
        schedule();
      } else if (host && qobject_cast<QQuickWidget *>(obj)) {
        schedule();
      }
      break;
    }
    case QEvent::PaletteChange:
    case QEvent::WinIdChange:
      if (obj == host)
        schedule();
      break;
    case QEvent::Paint:
      if (obj == host && blurred) {
        QPainter painter(host);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(host->rect(), tint());
        // A second style pass on SettingsBase would replace this tint with
        // the theme's opacity. Child widgets receive their own paint events.
        return true;
      }
      break;
    default:
      break;
    }
    return false;
  }

public:
  SettingsGlass(QObject *app, int percent) : QObject(app), opacity(percent) {
    pending.setSingleShot(true);
    connect(&colors, &QSignalMapper::mappedObject, this, [this](QObject *obj) {
      scheduleBranch(static_cast<QQuickItem *>(obj));
    });
    connect(&pending, &QTimer::timeout, this, &SettingsGlass::apply);
    app->installEventFilter(this);
  }
};
