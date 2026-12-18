/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchShell.h"

#include <functional>

#include <QAbstractButton>
#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QDockWidget>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHash>
#include <QLabel>
#include <QMdiArea>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QStatusBar>
#include <QSvgRenderer>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>
#include <kactioncollection.h>
#include <KAcceleratorManager>

#include <KoCanvasController.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoResource.h>
#include <KoToolManager.h>
#include <KisResourceLocator.h>
#include <KisResourceServerProvider.h>
#include <kis_workspace_resource.h>

#include <KisDlgInternalColorSelector.h>
#include <KisDocument.h>
#include <KisMainWindow.h>
#include <KisPart.h>
#include <KisView.h>
#include <KisViewManager.h>
#include <kis_action.h>
#include <kis_action_manager.h>
#include <kis_canvas_resource_provider.h>
#include <kis_config.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_paintop_box.h>
#include <brushengine/kis_paintop_preset.h>
#include <widgets/kis_preset_chooser.h>

namespace {

// Sizes in logical pixels, as in the prototype.
const int BAR_H = 56;
const int TOP_BTN = 46;
const int SLIDER_H = 40;

const QColor BAR_BG(0x34, 0x36, 0x3b);
const QColor PANEL_BG(0x46, 0x48, 0x4d);
const QColor OPEN_BG(0x4b, 0x4d, 0x53);
const QColor ROUND_BG(120, 122, 128, 158);
const QColor ACCENT(0x48, 0x59, 0xb5);

// The prototype's icons: stroked paths on a 24x24 grid.
const QHash<QString, QString> &iconPaths()
{
    static const QHash<QString, QString> paths = {
        {"plus", "M12 5v14M5 12h14"},
        {"minus", "M5 12h14"},
        {"larrow", "M21 12H4M10 5l-7 7 7 7"},
        {"down", "M12 4v15M6 13l6 6 6-6"},
        {"up", "M12 20V5M6 11l6-6 6 6"},
        {"brush", "M14.5 4.5l5 5L11 18l-5-5zM6 13c-2 0-3 1.5-3 3.5S2 20 2 20s4 .5 5.5-1 1.5-3 1.5-3"},
        {"eraser", "M4 15l8-8 7 7-6 6H8zM9 21h11M8 11l7 7"},
        {"fill", "M5 11l6-6 7 7-6 6a2 2 0 01-2.8 0L5 13.8a2 2 0 010-2.8zM5 12h13M19.5 15s1.8 2.2 1.8 3.4a1.8 1.8 0 01-3.6 0c0-1.2 1.8-3.4 1.8-3.4z"},
        {"drop", "M14 4.5a2.1 2.1 0 013 0l2.5 2.5a2.1 2.1 0 010 3L17 12.5 11.5 7zM12.5 8l-7.5 7.5-1 4.5 4.5-1 7.5-7.5"},
        {"move", "M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3"},
        {"undo", "M8 6L4 10l4 4M4 10h10a5 5 0 010 10h-3"},
        {"redo", "M16 6l4 4-4 4M20 10H10a5 5 0 000 10h3"},
        {"stack", "M8 8h12v12H8zM5 5h12M5 5v12"},
        {"fit", "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5M9 9h6v6H9z"},
        {"pen", "M4 20h4L19 9l-4-4L4 16zM13.5 6.5l4 4"},
        {"wand", "M4 20L14 10M16 3v3M21 8h-3M19.5 4.5l-2 2M11 5l1 1M19 13l-1-1"},
        {"lasso", "M12 4c5 0 8 2.5 8 5.5S16.4 15 12 15s-8-2.5-8-5.5S7 4 12 4zM6 13.5c-1.5 1.5-1 3.5 1 4s2 2.5 0 3.5"},
        {"vector", "M5 19C9 5 15 19 19 5M3 17h4v4H3zM17 3h4v4h-4z"},
        {"text", "M5 6V4h14v2M12 4v16M9 20h6"},
        {"view", "M10 4a6 6 0 100 12 6 6 0 000-12zM15 15l5 5"},
        {"select", "M4 4h3M10 4h4M17 4h3v3M20 10v4M20 17v3h-3M14 20h-4M7 20H4v-3M4 14v-4M4 7V4"},
        {"shape", "M4 4h8v8H4zM17 13a4 4 0 100 8 4 4 0 000-8z"},
        {"hsbic", "M12 3a9 9 0 100 18 9 9 0 000-18zM12 7a5 5 0 100 10 5 5 0 000-10z"},
    };
    return paths;
}

QPixmap iconPixmap(const QString &name, int size, qreal dpr, const QColor &color = Qt::white)
{
    static QHash<QString, QPixmap> cache;
    const QString key = QString("%1/%2/%3/%4").arg(name).arg(size).arg(dpr).arg(color.rgba());
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) {
        return *it;
    }
    const QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
                                "<path d='%1' fill='none' stroke='%2' stroke-width='1.8' "
                                "stroke-linecap='round' stroke-linejoin='round'/></svg>")
                            .arg(iconPaths().value(name), color.name());
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pm(QSize(size, size) * dpr);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        renderer.render(&p);
    }
    pm.setDevicePixelRatio(dpr);
    cache.insert(key, pm);
    return pm;
}

void drawIcon(QPainter &p, const QRectF &r, const QString &name, qreal fraction, qreal dpr)
{
    const int s = qRound(qMin(r.width(), r.height()) * fraction);
    p.drawPixmap(QPointF(r.center().x() - s / 2.0, r.center().y() - s / 2.0), iconPixmap(name, s, dpr));
}

/// A button drawn in the prototype's style.
class TouchButton : public QAbstractButton
{
public:
    enum Style { Bar, Round, Tile };

    TouchButton(QWidget *parent, Style style, const QString &icon, const QString &label = QString())
        : QAbstractButton(parent), m_style(style), m_icon(icon), m_label(label)
    {
        setFocusPolicy(Qt::NoFocus);
        setAccessibleName(label);
    }

    std::function<void(QPainter &, const QRectF &)> painter;

    void setIconName(const QString &icon) { if (icon != m_icon) { m_icon = icon; update(); } }
    void setOpen(bool open) { if (open != m_open) { m_open = open; update(); } }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        if (m_style == Round) {
            p.setPen(Qt::NoPen);
            p.setBrush(isDown() ? ROUND_BG.lighter(140) : ROUND_BG);
            p.drawEllipse(r.adjusted(1, 1, -1, -1));
        } else if (isDown() || m_open) {
            p.fillRect(r, m_style == Tile ? QColor(0x5b, 0x5d, 0x63) : OPEN_BG);
        }
        p.setOpacity(isEnabled() ? 1.0 : 0.35);
        const qreal dpr = devicePixelRatioF();
        if (painter) {
            painter(p, r);
        } else if (m_style == Tile) {
            const QRectF iconRect(r.left(), r.top() + 6, r.width(), r.height() * 0.55);
            drawIcon(p, iconRect, m_icon, 0.75, dpr);
            p.setPen(Qt::white);
            QFont f = font();
            f.setPixelSize(13);
            p.setFont(f);
            p.drawText(QRectF(r.left(), iconRect.bottom(), r.width(), r.bottom() - iconRect.bottom()),
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_label);
        } else if (!m_icon.isEmpty()) {
            drawIcon(p, r, m_icon, m_style == Round ? 0.58 : 0.5, dpr);
        }
    }

private:
    Style m_style;
    QString m_icon;
    QString m_label;
    bool m_open {false};
};

/// The prototype's slider: value, minus, track with a knob, plus.
class TouchSlider : public QWidget
{
public:
    std::function<qreal()> value;
    std::function<void(qreal)> setValue;
    std::function<qreal(qreal)> toT;     // value -> 0..1
    std::function<qreal(qreal)> fromT;   // 0..1 -> value
    std::function<qreal(qreal, int)> step;
    std::function<QString(qreal)> format;
    bool checker {false};

    explicit TouchSlider(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_NoSystemBackground);
    }

protected:
    QRectF minusRect() const { return QRectF(44, (height() - 30) / 2.0, 30, 30); }
    QRectF plusRect() const { return QRectF(width() - 34, (height() - 30) / 2.0, 30, 30); }
    QRectF trackRect() const { return QRectF(minusRect().right() + 10, height() / 2.0 - 6, plusRect().left() - minusRect().right() - 20, 12); }

    qreal tFromX(qreal x) const
    {
        const QRectF t = trackRect();
        return qBound(0.0, (x - t.left() - 15) / qMax(1.0, t.width() - 30), 1.0);
    }

    void paintEvent(QPaintEvent *) override
    {
        if (!value) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal v = value();
        const qreal t = qBound(0.0, toT(v), 1.0);

        QFont f = font();
        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(Qt::black);
        p.drawText(QRectF(0, 0, 41, height()).translated(1, 1), Qt::AlignCenter, format(v));
        p.setPen(Qt::white);
        p.drawText(QRectF(0, 0, 41, height()), Qt::AlignCenter, format(v));

        const qreal dpr = devicePixelRatioF();
        for (const QRectF &b : {minusRect(), plusRect()}) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1d, 0x1e, 0x21));
            p.drawEllipse(b);
        }
        drawIcon(p, minusRect(), "minus", 0.62, dpr);
        drawIcon(p, plusRect(), "plus", 0.62, dpr);

        const QRectF tr = trackRect();
        const qreal knobX = tr.left() + 15 + t * (tr.width() - 30);
        QPainterPath track;
        track.addRoundedRect(tr, 6, 6);
        if (checker) {
            p.save();
            p.setClipPath(track);
            const int c = 6;
            for (int x = 0; x * c < tr.width(); ++x) {
                for (int y = 0; y * c < tr.height(); ++y) {
                    p.fillRect(QRectF(tr.left() + x * c, tr.top() + y * c, c, c),
                               (x + y) % 2 ? QColor(0xcf, 0xd0, 0xd4) : QColor(0xf4, 0xf4, 0xf6));
                }
            }
            QLinearGradient g(tr.topLeft(), tr.topRight());
            g.setColorAt(0, QColor(0, 0, 0, 0));
            g.setColorAt(1, QColor(0, 0, 0, 255));
            p.fillRect(tr, g);
            p.restore();
        } else {
            p.fillPath(track, QColor(0x9a, 0x9c, 0xa3));
            QPainterPath fill;
            fill.addRoundedRect(QRectF(tr.left(), tr.top(), knobX - tr.left(), tr.height()), 6, 6);
            p.fillPath(fill, ACCENT);
        }
        p.setPen(QPen(QColor(0, 0, 0, 60), 1));
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(knobX, height() / 2.0), 15, 15);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (!value) return;
        if (minusRect().adjusted(-6, -6, 6, 6).contains(e->pos())) {
            setValue(step(value(), -1));
        } else if (plusRect().adjusted(-6, -6, 6, 6).contains(e->pos())) {
            setValue(step(value(), 1));
        } else if (e->pos().x() > minusRect().right()) {
            m_dragging = true;
            setValue(fromT(tFromX(e->pos().x())));
        }
        update();
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_dragging) {
            setValue(fromT(tFromX(e->pos().x())));
            update();
        }
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        m_dragging = false;
        e->accept();
    }

private:
    bool m_dragging {false};
};

/// A plain painted area: the bottom bar's background, the scrim behind panels, the start screen.
class PaintedWidget : public QWidget
{
public:
    explicit PaintedWidget(QWidget *parent) : QWidget(parent) {}
    std::function<void(QPainter &, const QRect &)> painter;
    std::function<void()> pressed;

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (painter) {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            painter(p, rect());
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        if (pressed) pressed();
    }
};

const char *MENU_STYLE =
    "QMenu { background: #46484d; color: #ffffff; font-size: 16px; padding: 6px; border: 1px solid #5b5d63; }"
    "QMenu::item { padding: 12px 32px 12px 20px; }"
    "QMenu::item:selected { background: #5b5d63; }"
    "QMenu::item:disabled { color: #a4a6ad; }"
    "QMenu::separator { height: 1px; background: #5b5d63; margin: 4px 8px; }";

const char *START_BUTTON_STYLE =
    "QPushButton { background: rgba(255,255,255,30); color: #ffffff; font-size: 18px;"
    " border: 1px solid rgba(255,255,255,90); border-radius: 26px; padding: 14px; min-height: 24px; }"
    "QPushButton:pressed { background: rgba(255,255,255,70); }";

struct ToolInfo {
    const char *id;
    const char *icon;
    const char *label;
};

const QList<ToolInfo> &tools()
{
    static const QList<ToolInfo> list = {
        {"KritaShape/KisToolBrush", "brush", "Brush"},
        {"KritaFill/KisToolFill", "fill", "Fill"},
        {"KritaFill/KisToolGradient", "hsbic", "Gradient"},
        {"KritaSelected/KisToolColorSampler", "drop", "Eyedropper"},
        {"KritaTransform/KisToolMove", "move", "Move"},
        {"KisToolTransform", "fit", "Transform"},
        {"SvgTextTool", "text", "Text"},
        {"KritaShape/KisToolRectangle", "shape", "Shapes"},
        {"KritaShape/KisToolLine", "vector", "Line"},
        {"KisToolSelectRectangular", "select", "Select"},
        {"KisToolSelectOutline", "lasso", "Lasso"},
        {"KisToolSelectContiguous", "wand", "Magic wand"},
    };
    return list;
}

KisTouchShell *s_instance = nullptr;

} // namespace

struct KisTouchShell::Private
{
    KisMainWindow *mw {nullptr};
    bool active {true};
    bool fullScreen {false};
    int lastState {-1};
    int layerCount {0};

    QList<TouchButton *> topButtons;
    TouchButton *undoBtn {nullptr};
    TouchButton *redoBtn {nullptr};
    TouchSlider *sizeSlider {nullptr};
    TouchSlider *opacitySlider {nullptr};
    PaintedWidget *bar {nullptr};
    TouchButton *brushEraserBtn {nullptr};
    TouchButton *toolBtn {nullptr};
    TouchButton *brushBtn {nullptr};
    TouchButton *colorBtn {nullptr};
    TouchButton *layerBtn {nullptr};
    TouchButton *restoreBtn {nullptr};
    TouchButton *touchModeBtn {nullptr};

    PaintedWidget *start {nullptr};
    QImage startPicture;

    PaintedWidget *scrim {nullptr};
    QFrame *panel {nullptr};
    QLabel *panelTitle {nullptr};
    QVBoxLayout *panelLayout {nullptr};
    QWidget *panelContent {nullptr};
    TouchButton *openBarButton {nullptr};
    QPointer<QWidget> toolGrid;
    QList<TouchButton *> toolTiles;
    QPointer<KisPresetChooser> presetChooser;
    QPointer<KisDlgInternalColorSelector> colorDialog;

    QTimer *timer {nullptr};

    // The desktop window's parts we hid, to bring back in advanced mode.
    bool desktopHidden {false};
    bool menuWasVisible {true};
    bool statusWasVisible {true};
    QByteArray desktopState;
    QList<QPointer<QWidget>> hiddenWidgets;

    KisViewManager *vm() const { return mw->viewManager(); }
    KisCanvasResourceProvider *provider() const { return vm()->canvasResourceProvider(); }

    QAction *action(const QString &name) const
    {
        if (KisAction *a = vm()->actionManager()->actionByName(name)) {
            return a;
        }
        return vm()->actionCollection()->action(name);
    }

    void trigger(const QString &name) const
    {
        if (QAction *a = action(name)) {
            a->trigger();
        }
    }

    bool hasView() const { return mw->activeView() && mw->activeView()->document(); }
};

KisTouchShell::KisTouchShell(KisMainWindow *mainWindow)
    : QObject(mainWindow)
    , d(new Private)
{
    s_instance = this;
    d->mw = mainWindow;

    KisConfig cfg(true);
#ifdef Q_OS_ANDROID
    d->active = cfg.readEntry<bool>("MuscariaTouchShell", true);
#else
    d->active = cfg.readEntry<bool>("MuscariaTouchShell", false);
#endif

    QWidget *host = d->mw;

    // ---- top row
    auto addTop = [&](const QString &icon, const QString &label, std::function<void(TouchButton *)> onClick) {
        TouchButton *b = new TouchButton(host, TouchButton::Round, icon, label);
        connect(b, &QAbstractButton::clicked, this, [b, onClick]() { onClick(b); });
        d->topButtons << b;
        return b;
    };
    d->undoBtn = addTop("undo", i18n("Undo"), [this](TouchButton *) { d->trigger("edit_undo"); });
    d->redoBtn = addTop("redo", i18n("Redo"), [this](TouchButton *) { d->trigger("edit_redo"); });
    addTop("view", i18n("View"), [this](TouchButton *b) {
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        menu.addAction(i18n("Fit page"), [this]() { d->trigger("zoom_to_fit"); });
        menu.addAction(i18n("Fit width"), [this]() { d->trigger("zoom_to_fit_width"); });
        menu.addAction(i18n("Actual pixels (100%)"), [this]() { d->trigger("zoom_to_100pct"); });
        menu.addSeparator();
        menu.addAction(i18n("Rotate left"), [this]() { d->trigger("rotate_canvas_left"); });
        menu.addAction(i18n("Reset rotation"), [this]() { d->trigger("reset_canvas_rotation"); });
        menu.addAction(i18n("Mirror view"), [this]() { d->trigger("mirror_canvas"); });
        menu.exec(b->mapToGlobal(QPoint(0, b->height() + 4)));
    });
    addTop("select", i18n("Selection"), [this](TouchButton *b) {
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        menu.addAction(i18n("Select all"), [this]() { d->trigger("select_all"); });
        menu.addAction(i18n("Deselect"), [this]() { d->trigger("deselect"); });
        menu.addAction(i18n("Invert selection"), [this]() { d->trigger("invert_selection"); });
        menu.addSeparator();
        menu.addAction(i18n("Rectangle select tool"), []() { KoToolManager::instance()->switchToolRequested("KisToolSelectRectangular"); });
        menu.addAction(i18n("Lasso tool"), []() { KoToolManager::instance()->switchToolRequested("KisToolSelectOutline"); });
        menu.addAction(i18n("Magic wand tool"), []() { KoToolManager::instance()->switchToolRequested("KisToolSelectContiguous"); });
        menu.exec(b->mapToGlobal(QPoint(0, b->height() + 4)));
    });

    // ---- sliders
    d->sizeSlider = new TouchSlider(host);
    d->sizeSlider->value = [this]() { return d->provider()->size(); };
    d->sizeSlider->setValue = [this](qreal v) { d->provider()->setSize(qBound(1.0, v < 10 ? qRound(v * 10) / 10.0 : qRound(v), 1000.0)); };
    d->sizeSlider->toT = [](qreal v) { return qLn(qMax(1.0, v)) / qLn(1000.0); };
    d->sizeSlider->fromT = [](qreal t) { return qPow(1000.0, t); };
    d->sizeSlider->step = [](qreal v, int dir) { return v + dir * (v < 10 ? 0.5 : v < 50 ? 1 : 5); };
    d->sizeSlider->format = [](qreal v) { return v < 10 ? QString::number(v, 'f', 1) : QString::number(qRound(v)); };

    d->opacitySlider = new TouchSlider(host);
    d->opacitySlider->checker = true;
    d->opacitySlider->value = [this]() { return d->provider()->opacity() * 100.0; };
    d->opacitySlider->setValue = [this](qreal v) { d->provider()->setOpacity(qBound(0, qRound(v), 100) / 100.0); };
    d->opacitySlider->toT = [](qreal v) { return v / 100.0; };
    d->opacitySlider->fromT = [](qreal t) { return t * 100.0; };
    d->opacitySlider->step = [](qreal v, int dir) { return v + dir; };
    d->opacitySlider->format = [](qreal v) { return QString::number(qRound(v)); };

    // ---- bottom bar
    d->bar = new PaintedWidget(host);
    d->bar->painter = [](QPainter &p, const QRect &r) { p.fillRect(r, BAR_BG); };
    QHBoxLayout *barLayout = new QHBoxLayout(d->bar);
    barLayout->setContentsMargins(0, 1, 0, 1);
    barLayout->setSpacing(0);
    auto addBar = [&](const QString &icon, const QString &label, std::function<void(TouchButton *)> onClick) {
        TouchButton *b = new TouchButton(d->bar, TouchButton::Bar, icon, label);
        b->setMinimumHeight(BAR_H - 2);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(b, &QAbstractButton::clicked, this, [b, onClick]() { onClick(b); });
        barLayout->addWidget(b);
        return b;
    };

    d->brushEraserBtn = addBar("brush", i18n("Brush or eraser"), [this](TouchButton *) {
        if (KoToolManager::instance()->activeToolId() != "KritaShape/KisToolBrush") {
            KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
            d->provider()->setEraserMode(false);
        } else {
            d->provider()->setEraserMode(!d->provider()->eraserMode());
        }
    });

    d->toolBtn = addBar("brush", i18n("Tools"), [this](TouchButton *b) {
        if (!d->toolGrid) {
            d->toolGrid = new QWidget();
            QGridLayout *grid = new QGridLayout(d->toolGrid);
            grid->setSpacing(4);
            int i = 0;
            for (const ToolInfo &t : tools()) {
                TouchButton *tile = new TouchButton(d->toolGrid, TouchButton::Tile, t.icon, i18n(t.label));
                tile->setMinimumSize(72, 76);
                tile->setProperty("toolId", QString(t.id));
                connect(tile, &QAbstractButton::clicked, this, [this, t]() {
                    KoToolManager::instance()->switchToolRequested(t.id);
                    hidePanel();
                });
                grid->addWidget(tile, i / 4, i % 4);
                d->toolTiles << tile;
                ++i;
            }
            grid->setRowStretch(grid->rowCount(), 1);
        }
        const QString active = KoToolManager::instance()->activeToolId();
        for (TouchButton *tile : d->toolTiles) {
            tile->setOpen(tile->property("toolId").toString() == active);
        }
        showPanel(d->toolGrid, i18n("Tools"), b);
    });

    d->brushBtn = addBar(QString(), i18n("Brushes"), [this](TouchButton *b) {
        if (!d->presetChooser) {
            d->presetChooser = new KisPresetChooser();
            d->presetChooser->showTaggingBar(true);
            d->presetChooser->setViewModeToThumbnail();
            connect(d->presetChooser, &KisPresetChooser::resourceClicked, this, [this](KoResourceSP resource) {
                if (!resource) return;
                if (KoToolManager::instance()->activeToolId() != "KritaShape/KisToolBrush") {
                    KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
                }
                d->vm()->paintOpBox()->resourceSelected(resource);
                hidePanel();
            });
        }
        if (d->provider()->currentPreset()) {
            d->presetChooser->setCurrentResource(d->provider()->currentPreset());
        }
        showPanel(d->presetChooser, i18n("Brushes"), b);
    });
    d->brushBtn->painter = [this](QPainter &p, const QRectF &r) {
        const qreal radius = 18;
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(r.center(), radius, radius);
        QFont f = p.font();
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        const qreal v = d->provider()->size();
        p.drawText(QRectF(r.center().x() - radius, r.center().y() - radius, 2 * radius, 2 * radius), Qt::AlignCenter,
                   v < 10 ? QString::number(v, 'f', 1) : QString::number(qRound(v)));
    };

    d->colorBtn = addBar(QString(), i18n("Colour"), [this](TouchButton *) {
        if (d->colorDialog) {
            d->colorDialog->raise();
            return;
        }
        KisDlgInternalColorSelector::Config config;
        config.modal = false;
        config.screenColorSampler = false;
        KisDlgInternalColorSelector *dlg =
            new KisDlgInternalColorSelector(d->mw, d->provider()->fgColor(), config, i18n("Colour"));
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        connect(dlg, &KisDlgInternalColorSelector::signalForegroundColorChosen, this,
                [this](KoColor color) { d->provider()->setFGColor(color); });
        d->colorDialog = dlg;
        dlg->show();
    });
    d->colorBtn->painter = [this](QPainter &p, const QRectF &r) {
        const QRectF sw(r.center().x() - 16, r.center().y() - 16, 32, 32);
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(d->provider()->fgColor().toQColor());
        p.drawRoundedRect(sw, 5, 5);
    };

    addBar("down", i18n("Full screen"), [this](TouchButton *) { toggleFullScreen(); });

    d->layerBtn = addBar(QString(), i18n("Layers"), [this](TouchButton *b) {
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        QAction *title = menu.addAction(i18np("1 layer", "%1 layers", d->layerCount));
        title->setEnabled(false);
        menu.addSeparator();
        menu.addAction(i18n("Add layer"), [this]() { d->trigger("add_new_paint_layer"); });
        menu.addAction(i18n("Duplicate layer"), [this]() { d->trigger("duplicatelayer"); });
        menu.addAction(i18n("Merge down"), [this]() { d->trigger("merge_layer"); });
        menu.addAction(i18n("Clear layer"), [this]() { d->trigger("clear"); });
        menu.addAction(i18n("Delete layer"), [this]() { d->trigger("remove_layer"); });
        b->setOpen(true);
        menu.exec(b->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
        b->setOpen(false);
    });
    d->layerBtn->painter = [this](QPainter &p, const QRectF &r) {
        drawIcon(p, r, "stack", 0.5, d->layerBtn->devicePixelRatioF());
        QFont f = p.font();
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        const qreal s = qMin(r.width(), r.height()) * 0.5;
        // The front square of the icon spans 8..20 of 24.
        const QRectF front(r.center().x() - s / 2 + s * 8 / 24, r.center().y() - s / 2 + s * 8 / 24, s * 12 / 24, s * 12 / 24);
        p.drawText(front, Qt::AlignCenter, QString::number(d->layerCount));
    };

    addBar("larrow", i18n("Back"), [this](TouchButton *b) {
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        menu.addAction(i18n("Save"), [this]() { save(); });
        menu.addAction(i18n("Save as…"), [this]() { d->trigger("file_save_as"); });
        menu.addAction(i18n("Export as PNG or JPEG…"), [this]() { d->trigger("file_export_file"); });
        menu.addSeparator();
        menu.addAction(i18n("New canvas"), [this]() { newCanvas(); });
        menu.addAction(i18n("Open…"), [this]() { d->trigger("file_open"); });
        menu.addAction(i18n("Close canvas"), [this]() { d->trigger("file_close"); });
        menu.addSeparator();
        menu.addAction(i18n("Settings"), [this]() { d->trigger("options_configure"); });
        menu.addAction(i18n("Advanced mode (Krita's desktop window)"), [this]() { setActive(false); });
        b->setOpen(true);
        menu.exec(b->mapToGlobal(QPoint(b->width() - menu.sizeHint().width(), -menu.sizeHint().height())));
        b->setOpen(false);
    });

    // ---- small round buttons: leave full screen, return from advanced mode
    d->restoreBtn = new TouchButton(host, TouchButton::Round, "up", i18n("Show the bars"));
    connect(d->restoreBtn, &QAbstractButton::clicked, this, [this]() { toggleFullScreen(); });
    d->touchModeBtn = new TouchButton(host, TouchButton::Round, "pen", i18n("Back to touch mode"));
    connect(d->touchModeBtn, &QAbstractButton::clicked, this, [this]() { setActive(true); });

    // ---- panels (tools, brushes) over a scrim that closes them
    d->scrim = new PaintedWidget(host);
    d->scrim->painter = [](QPainter &p, const QRect &r) { p.fillRect(r, QColor(0, 0, 0, 70)); };
    d->scrim->pressed = [this]() { hidePanel(); };
    d->panel = new QFrame(host);
    d->panel->setAutoFillBackground(true);
    QPalette pal = d->panel->palette();
    pal.setColor(QPalette::Window, PANEL_BG);
    d->panel->setPalette(pal);
    d->panelLayout = new QVBoxLayout(d->panel);
    d->panelLayout->setContentsMargins(10, 8, 10, 8);
    d->panelTitle = new QLabel(d->panel);
    d->panelTitle->setStyleSheet("color: #ffffff; font-size: 17px; font-weight: bold; padding: 4px 2px 8px 2px;");
    d->panelLayout->addWidget(d->panelTitle);

    // ---- start screen, shown while no canvas is open
    d->startPicture = QImage(":/splash/hd.jpg");
    d->start = new PaintedWidget(host);
    d->start->painter = [this](QPainter &p, const QRect &r) {
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        g.setColorAt(0, QColor(0x2a, 0x2e, 0x4a));
        g.setColorAt(1, QColor(0x16, 0x18, 0x24));
        p.fillRect(r, g);
        if (!d->startPicture.isNull()) {
            const int w = qMin(r.width() - 40, 520);
            const int h = w * d->startPicture.height() / d->startPicture.width();
            const QRect pic(r.center().x() - w / 2, qMax(24, r.height() / 8), w, h);
            QPainterPath clip;
            clip.addRoundedRect(pic, 18, 18);
            p.setClipPath(clip);
            p.drawImage(pic, d->startPicture);
        }
    };
    QVBoxLayout *startLayout = new QVBoxLayout(d->start);
    startLayout->setSpacing(16);
    startLayout->addStretch(3);
    auto addStart = [&](const QString &text, std::function<void()> onClick) {
        QPushButton *b = new QPushButton(text, d->start);
        b->setStyleSheet(START_BUTTON_STYLE);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, onClick);
        startLayout->addWidget(b);
    };
    addStart(i18n("New canvas"), [this]() { newCanvas(); });
    addStart(i18n("Open image…"), [this]() { d->trigger("file_open"); });
    addStart(i18n("Advanced mode"), [this]() { setActive(false); });
    startLayout->addStretch(1);

    // ---- keeping up with Krita
    d->mw->installEventFilter(this);
    connect(d->mw, &KisMainWindow::activeViewChanged, this, [this]() { refresh(); });
    connect(d->provider()->resourceManager(), &KoCanvasResourceProvider::canvasResourceChanged, this,
            [this](int key, const QVariant &) {
                if (key == KoCanvasResource::Size || key == KoCanvasResource::CurrentPaintOpPreset) {
                    d->sizeSlider->update();
                    d->brushBtn->update();
                }
                if (key == KoCanvasResource::Opacity || key == KoCanvasResource::CurrentPaintOpPreset) {
                    d->opacitySlider->update();
                }
                if (key == KoCanvasResource::ForegroundColor) {
                    d->colorBtn->update();
                }
                if (key == KoCanvasResource::EraserMode) {
                    updateToolIcons();
                }
            });
    connect(KoToolManager::instance(), &KoToolManager::changedTool, this, [this]() { updateToolIcons(); });

    d->timer = new QTimer(this);
    d->timer->setInterval(400);
    connect(d->timer, &QTimer::timeout, this, [this]() { refresh(); });
    d->timer->start();

    hideAll();
    QTimer::singleShot(0, this, [this]() { setActive(d->active); });
}

KisTouchShell::~KisTouchShell()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    // Once shown, the panel contents belong to the panel, which the window deletes.
    if (d->toolGrid && !d->toolGrid->parent()) delete d->toolGrid;
    if (d->presetChooser && !d->presetChooser->parent()) delete d->presetChooser;
    delete d;
}

KisTouchShell *KisTouchShell::instance()
{
    return s_instance;
}

bool KisTouchShell::isActive() const
{
    return d->active;
}

void KisTouchShell::setActive(bool active)
{
    d->active = active;
    KisConfig cfg(false);
    cfg.writeEntry("MuscariaTouchShell", active);
    d->lastState = -1;
    hideAll();
    if (active) {
        refresh();
    } else {
        d->mw->setContentsMargins(0, 0, 0, 0);
        setDesktopUiHidden(false);
        d->touchModeBtn->show();
        layoutWidgets();
    }
}

void KisTouchShell::toggleFullScreen()
{
    if (!d->active) return;
    d->fullScreen = !d->fullScreen;
    hidePanel();
    refresh();
}

bool KisTouchShell::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == d->mw && event->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, [this]() { layoutWidgets(); });
    }
    return QObject::eventFilter(watched, event);
}

void KisTouchShell::hideAll()
{
    for (QWidget *w : canvasWidgets()) {
        w->hide();
    }
    d->start->hide();
    d->restoreBtn->hide();
    d->touchModeBtn->hide();
    d->scrim->hide();
    d->panel->hide();
}

QList<QWidget *> KisTouchShell::canvasWidgets() const
{
    QList<QWidget *> list;
    for (TouchButton *b : d->topButtons) {
        list << b;
    }
    list << d->sizeSlider << d->opacitySlider << d->bar;
    return list;
}

void KisTouchShell::refresh()
{
    if (!d->active) return;

    const bool hasView = d->hasView();
    const int state = (hasView ? 1 : 0) | (d->fullScreen ? 2 : 0);
    if (state != d->lastState) {
        d->lastState = state;
        const bool bars = hasView && !d->fullScreen;
        for (QWidget *w : canvasWidgets()) {
            w->setVisible(bars);
        }
        d->restoreBtn->setVisible(hasView && d->fullScreen);
        d->start->setVisible(!hasView);
        if (!hasView) {
            hidePanel();
        }
        d->mw->setContentsMargins(0, 0, 0, bars ? BAR_H : 0);
        layoutWidgets();
        updateToolIcons();
    }

    if (hasView) {
        setDesktopUiHidden(true);

        QAction *undo = d->action("edit_undo");
        QAction *redo = d->action("edit_redo");
        d->undoBtn->setEnabled(!undo || undo->isEnabled());
        d->redoBtn->setEnabled(!redo || redo->isEnabled());

        KisImageWSP image = d->mw->activeView()->image();
        const int count = image && image->rootLayer() ? int(image->rootLayer()->childCount()) : 0;
        if (count != d->layerCount) {
            d->layerCount = count;
            d->layerBtn->update();
        }
    }
}

void KisTouchShell::layoutWidgets()
{
    const int w = d->mw->width();
    const int h = d->mw->height();

    int x = 6;
    for (TouchButton *b : d->topButtons) {
        b->setGeometry(x, 6, TOP_BTN, TOP_BTN);
        x += TOP_BTN + 8;
    }
    d->bar->setGeometry(0, h - BAR_H, w, BAR_H);
    d->sizeSlider->setGeometry(4, h - BAR_H - 2 * SLIDER_H - 6, w - 8, SLIDER_H);
    d->opacitySlider->setGeometry(4, h - BAR_H - SLIDER_H - 4, w - 8, SLIDER_H);
    d->restoreBtn->setGeometry(w - TOP_BTN - 10, h - TOP_BTN - 10, TOP_BTN, TOP_BTN);
    d->touchModeBtn->setGeometry(w - TOP_BTN - 12, h - TOP_BTN - 60, TOP_BTN, TOP_BTN);
    d->start->setGeometry(0, 0, w, h);
    d->scrim->setGeometry(0, 0, w, h - BAR_H);
    const int panelH = qMin(h - BAR_H - 60, qMax(320, h * 11 / 20));
    d->panel->setGeometry(0, h - BAR_H - panelH, w, panelH);

    // Keep the start screen's buttons below its picture.
    if (!d->startPicture.isNull()) {
        const int pw = qMin(w - 40, 520);
        const int ph = pw * d->startPicture.height() / d->startPicture.width();
        d->start->layout()->setContentsMargins(qMax(24, (w - 420) / 2), qMax(24, h / 8) + ph + 40,
                                               qMax(24, (w - 420) / 2), 40);
    }

    for (QWidget *wd : canvasWidgets()) {
        wd->raise();
    }
    d->restoreBtn->raise();
    d->touchModeBtn->raise();
    d->scrim->raise();
    d->panel->raise();
    d->bar->raise();
    d->start->raise();
}

void KisTouchShell::updateToolIcons()
{
    const QString active = KoToolManager::instance()->activeToolId();
    QString icon = "brush";
    for (const ToolInfo &t : tools()) {
        if (active == t.id) {
            icon = t.icon;
        }
    }
    d->toolBtn->setIconName(icon);
    const bool erasing = d->provider()->eraserMode() && active == "KritaShape/KisToolBrush";
    d->brushEraserBtn->setIconName(erasing ? "eraser" : "brush");
}

void KisTouchShell::showPanel(QWidget *content, const QString &title, QAbstractButton *fromButton)
{
    if (d->panelContent && d->panelContent != content) {
        d->panelLayout->removeWidget(d->panelContent);
        d->panelContent->hide();
    }
    if (d->panel->isVisible() && d->panelContent == content) {
        hidePanel();
        return;
    }
    d->panelContent = content;
    content->setParent(d->panel);
    d->panelLayout->addWidget(content, 1);
    content->show();
    d->panelTitle->setText(title);
    TouchButton *from = static_cast<TouchButton *>(fromButton);
    if (d->openBarButton) d->openBarButton->setOpen(false);
    d->openBarButton = from;
    if (from) from->setOpen(true);
    layoutWidgets();
    d->scrim->show();
    d->panel->show();
}

void KisTouchShell::hidePanel()
{
    d->scrim->hide();
    d->panel->hide();
    if (d->openBarButton) {
        d->openBarButton->setOpen(false);
        d->openBarButton = nullptr;
    }
}

void KisTouchShell::setDesktopUiHidden(bool hidden)
{
    KisMainWindow *mw = d->mw;
    if (hidden) {
        const QList<QToolBar *> toolBars = mw->findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly);
        const QList<QDockWidget *> docks = mw->findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly);
        if (!d->desktopHidden) {
            d->desktopHidden = true;
            d->menuWasVisible = mw->menuBar()->isVisible();
            d->statusWasVisible = mw->statusBar() && mw->statusBar()->isVisible();
        }
        // Krita hides the dockers on its start page and brings them back with the first canvas, so the
        // layout worth keeping is the one just before we hide parts Krita has shown again.
        bool anyShown = d->desktopState.isEmpty();
        for (QToolBar *t : toolBars) anyShown |= t->isVisible();
        for (QDockWidget *dock : docks) anyShown |= dock->isVisible() && !dock->isFloating();
        if (anyShown) {
            d->desktopState = mw->saveState();
        }
        // Krita may show these again (loading a view restores the layout), so this runs on every refresh.
        auto hide = [this](QWidget *w) {
            if (w && w->isVisible()) {
                w->hide();
                if (!d->hiddenWidgets.contains(w)) d->hiddenWidgets << w;
            }
        };
        if (mw->menuBar()->isVisible()) mw->menuBar()->hide();
        if (mw->statusBar() && mw->statusBar()->isVisible()) mw->statusBar()->hide();
        for (QToolBar *t : toolBars) hide(t);
        for (QDockWidget *dock : docks) {
            if (dock->isVisible() && !dock->isFloating()) dock->hide();
        }
        for (QMdiArea *area : mw->findChildren<QMdiArea *>()) {
            for (QTabBar *tabs : area->findChildren<QTabBar *>(QString(), Qt::FindDirectChildrenOnly)) hide(tabs);
        }
    } else if (d->desktopHidden) {
        d->desktopHidden = false;
        mw->menuBar()->setVisible(d->menuWasVisible);
        if (mw->statusBar()) mw->statusBar()->setVisible(d->statusWasVisible);
        for (const QPointer<QWidget> &w : d->hiddenWidgets) {
            if (w) w->show();
        }
        d->hiddenWidgets.clear();
        if (!d->desktopState.isEmpty()) mw->restoreState(d->desktopState);
        for (QToolBar *t : mw->findChildren<QToolBar *>(QString(), Qt::FindDirectChildrenOnly)) t->show();

        // Krita may have saved its layout while we had the dockers hidden; then bring back the
        // current workspace, as Krita does after canvas-only mode.
        bool anyDock = false;
        for (QDockWidget *dock : mw->findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            anyDock |= !dock->isHidden();
        }
        if (!anyDock) {
            KisConfig cfg(true);
            const QString name = cfg.readEntry<QString>("CurrentWorkspace", "Default");
            KoResourceServer<KisWorkspaceResource> *server = KisResourceServerProvider::instance()->workspaceServer();
            KisWorkspaceResourceSP workspace = server->resource("", "", name);
            if (!workspace) workspace = server->resource("", "", "Default");
            if (workspace) mw->restoreWorkspace(workspace);
        }
    }
}

void KisTouchShell::newCanvas()
{
    // A canvas the size of the screen, upright, with a white background.
    QScreen *screen = QGuiApplication::primaryScreen();
    QSize px = screen ? screen->size() * screen->devicePixelRatio() : QSize(1080, 1920);
    int w = qMin(px.width(), px.height());
    int h = qMax(px.width(), px.height());
    if (w < 600) {
        w = 1080;
        h = 1920;
    }
    KisDocument *doc = KisPart::instance()->createDocument();
    const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
    if (!doc->newImage(i18n("Untitled"), w, h, cs, KoColor(Qt::white, cs), KisConfig::RASTER_LAYER, 1, QString(), 300.0)) {
        delete doc;
        return;
    }
    doc->setModified(false);
    KisPart::instance()->addDocument(doc);
    d->mw->addViewAndNotifyLoadingCompleted(doc);
}

void KisTouchShell::save()
{
    KisDocument *doc = d->hasView() ? d->mw->activeView()->document() : nullptr;
    if (!doc) return;
    if (!doc->path().isEmpty()) {
        d->trigger("file_save");
        return;
    }
    // A new canvas goes straight into Muscaria's own folder, with no file dialogs.
    const QString dir = KisResourceLocator::instance()->resourceLocationBase() + "/artworks";
    QDir().mkpath(dir);
    const QString path = dir + "/" + QDateTime::currentDateTime().toString("yyyy-MM-dd HH.mm.ss") + ".kra";
    if (doc->saveAs(path, "application/x-krita", true)) {
        d->vm()->showFloatingMessage(i18n("Saved"), QIcon(), 2000);
    }
}
