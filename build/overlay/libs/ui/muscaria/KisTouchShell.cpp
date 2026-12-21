/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchShell.h"

#include <functional>

#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QDateTime>
#include <QDir>
#include <QDockWidget>
#include <QDialog>
#include <QDebug>
#include <QPointer>
#include <QElapsedTimer>
#include <QApplication>
#include <QFile>
#include <QSet>
#include <QFileInfo>
#include <QKeyEvent>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHash>
#include <QLabel>
#include <QMdiArea>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QTouchEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSvgRenderer>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtMath>

#ifdef Q_OS_ANDROID
#include <KisAndroidScaling.h>
#include <QAndroidJniEnvironment>
#include <QAndroidJniObject>
#endif

#include <klocalizedstring.h>
#include <kactioncollection.h>
#include <KAcceleratorManager>

#include <KoCanvasController.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoResource.h>
#include <KoSelectedShapesProxy.h>
#include <KoSelection.h>
#include <KoToolBase.h>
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
#include <kis_config_notifier.h>
#include <kis_layer.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_selection.h>
#include <kis_paintop_box.h>
#include <kis_painting_assistant.h>
#include <kis_painting_assistants_decoration.h>
#include <canvas/kis_canvas2.h>
#include <brushengine/kis_paintop_preset.h>
#include <widgets/kis_preset_chooser.h>

#include "KisTouchWidgets.h"
#include "KisTouchBrushPanel.h"
#include "KisTouchColorPanel.h"
#include "KisTouchEffects.h"
#include "KisTouchExtras.h"
#include "KisTouchFiles.h"
#include "KisTouchFilterPanel.h"
#include "KisTouchGenerators.h"
#include "KisTouchMaterials.h"
#include "KisTouchFillPanel.h"
#include "KisTouchShapes.h"
#include "KisTouchShapeTool.h"
#include "KisTouchText.h"
#include <kis_image_config.h>
#include <KoColorSpace.h>
#include "KisTouchAnimation.h"
#include "KisTouchGallery.h"
#include "KisTouchLayerPanel.h"

using namespace MuscariaTouch;

namespace {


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
        {"KisToolEncloseAndFill", "lassofill", "Lasso fill"},
        {"muscaria:lassoeraser", "lassoerase", "Lasso eraser"},
        {"KritaFill/KisToolGradient", "hsbic", "Gradient"},
        {"KritaSelected/KisToolColorSampler", "drop", "Eyedropper"},
        {"KritaTransform/KisToolMove", "move", "Move"},
        {"KisToolTransform", "fit", "Transform"},
        {"muscaria:text", "text", "Text"},
        {"muscaria:shapes", "shape", "Shapes"},
        {"muscaria:vector", "vector", "Vector"},
        {"KisToolSelectRectangular", "select", "Select"},
        {"KisToolSelectOutline", "lasso", "Lasso"},
        {"KisToolSelectContiguous", "wand", "Magic wand"},
        {"KisToolSelectSimilar", "colorselect", "Colour select"},
        {"muscaria:frames", "frame", "Frames"},
        {"muscaria:materials", "material", "Materials"},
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

    KisTouchGallery *gallery {nullptr};
    KisTouchColorPanel *colorPanel {nullptr};
    KisTouchLayerPanel *layerPanel {nullptr};
    KisTouchFilterPanel *filterPanel {nullptr};
    KisTouchFilterPanel *adjustPanel {nullptr}; // for adjustment layers and filter masks
    bool adjustMask {false};
    QHash<int, KisTouchGeneratorPanel *> generators;
    QHash<QString, KisTouchEffectPanel *> effects;    // 8f, 8g
    KisTouchLayerStylePanel *stylePanel {nullptr};   // 8f
    MuscariaExtras::ArrayPanel *arrayPanel {nullptr}; // 8e
    KisTouchMaterialPanel *materialPanel {nullptr};
    KisTouchFillPanel *fillPanel {nullptr};
    KisTouchShapePanel *shapePanel {nullptr};
    KisTouchVectorPanel *vectorPanel {nullptr};
    PaintedWidget *shapeBar {nullptr};
    QList<TouchButton *> shapeEditButtons; // with the move and point tools
    QList<TouchButton *> shapeDrawButtons; // with polyline, polygon and curve
    QList<TouchButton *> shapeLiveButtons; // a live shape (phase 9): Edit shape, Done, Cancel
    QList<TouchButton *> shapeAltButtons;  // smart shape's other guesses
    TouchButton *shapeTopBtn {nullptr};
    std::function<void(QAbstractButton *)> openShapes;
    KisTouchTextPanel *textPanel {nullptr};
    std::function<void(KisTouchGeneratorPanel::Kind, TouchButton *)> showGenerator;
    std::function<void(const QString &)> showLayerStyle;
    PaintedWidget *selBar {nullptr};
    KisTouchAnimationStrip *animStrip {nullptr};
    TouchButton *animBtn {nullptr};
    TouchButton *backBtn {nullptr};
    QLabel *banner {nullptr};
    QTimer *bannerTimer {nullptr};
    bool memoryWarned {false};
    int ticks {0};
    bool animOn {false};
    bool selectionShown {false};
    bool shapeBarAboveSel {false};
    int shapeBarMode {0};

    PaintedWidget *scrim {nullptr};
    QFrame *panel {nullptr};
    QLabel *panelTitle {nullptr};
    QVBoxLayout *panelLayout {nullptr};
    QWidget *panelContent {nullptr};
    TouchButton *openBarButton {nullptr};
    QPointer<QWidget> toolGrid;
    QList<TouchButton *> toolTiles;
    QPointer<KisTouchBrushPanel> brushPanel;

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

namespace {

/// Free memory as Android reports it (MemAvailable), in bytes; -1 if unknown.
qint64 availableMemory()
{
    QFile f("/proc/meminfo");
    if (!f.open(QIODevice::ReadOnly)) return -1;
    // /proc files have no size, so atEnd() is true at once: read it all.
    const QList<QByteArray> lines = f.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("MemAvailable:")) {
            const QList<QByteArray> parts = line.simplified().split(' ');
            if (parts.size() >= 2) return parts[1].toLongLong() * 1024;
        }
    }
    return -1;
}

/// Krita's animation frame caches are temporary folders that stay behind when Android
/// stops the app. Removes the ones not touched for ten minutes.
void removeStaleFrameCaches()
{
    const QStringList roots = {QDir::tempPath(), QStandardPaths::writableLocation(QStandardPaths::CacheLocation),
                               KisImageConfig(true).swapDir()};
    QSet<QString> done;
    const QDateTime old = QDateTime::currentDateTime().addSecs(-600);
    for (const QString &root : roots) {
        if (root.isEmpty() || done.contains(root)) continue;
        done.insert(root);
        const QFileInfoList dirs = QDir(root).entryInfoList({"KritaFrameCache*"}, QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &info : dirs) {
            if (info.lastModified() < old) QDir(info.absoluteFilePath()).removeRecursively();
        }
    }
}

} // namespace

namespace {
// Krita's dialogs were made for desktop screens: some, like autosave recovery, ask to be
// wider than a phone, which leaves their OK button off the edge. Shrink a dialog that
// doesn't fit to the screen and centre it.
void fitDialogToScreen(QDialog *dialog)
{
    if (!dialog || !dialog->isVisible() || !dialog->isWindow()) return;
    QScreen *screen = dialog->screen() ? dialog->screen() : QGuiApplication::primaryScreen();
    if (!screen) return;
    const QRect avail = screen->availableGeometry();
    const int maxW = avail.width() - 16;
    const int maxH = avail.height() - 16;
    if (dialog->minimumWidth() > maxW) dialog->setMinimumWidth(maxW);
    if (dialog->minimumHeight() > maxH) dialog->setMinimumHeight(maxH);
    if (dialog->width() <= maxW && dialog->height() <= maxH && avail.contains(dialog->frameGeometry())) return;
    dialog->resize(qMin(dialog->width(), maxW), qMin(dialog->height(), maxH));
    dialog->move(avail.x() + (avail.width() - dialog->width()) / 2,
                 avail.y() + (avail.height() - dialog->height()) / 2);
}
}

KisTouchShell::KisTouchShell(KisMainWindow *mainWindow)
    : QObject(mainWindow)
    , d(new Private)
{
    s_instance = this;
    KisTouchFillPanel::applyDefaultsOnce(); // line-art friendly fills (8c)
    MuscariaShapes::applyDefaultsOnce();    // finger-sized shape handles (8a, 8b)
    d->mw = mainWindow;

    KisConfig cfg(true);
#ifdef Q_OS_ANDROID
    d->active = cfg.readEntry<bool>("MuscariaTouchShell", true);
#else
    d->active = cfg.readEntry<bool>("MuscariaTouchShell", false);
#endif

    QWidget *host = d->mw;
    MuscariaExtras::installPenHover(host); // the pen's hover crosshair (8l)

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
        menu.addSeparator();
        MuscariaExtras::addCanvasAidItems(&menu, d->vm(), d->mw);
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
        menu.addSeparator();
        MuscariaExtras::addSelectionItems(&menu, d->vm(), [this](const QString &a) { d->trigger(a); });
        menu.exec(b->mapToGlobal(QPoint(0, b->height() + 4)));
    });
    d->animBtn = addTop("film", i18n("Animation"), [this](TouchButton *b) {
        d->animOn = !d->animOn;
        b->setOpen(d->animOn);
        refresh();
        layoutWidgets();
    });
    addTop("ruler", i18n("Rulers"), [this](TouchButton *b) {
        KisCanvas2 *canvas = d->vm()->canvasBase();
        if (!canvas) return;
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        menu.addAction(i18n("Straight line"), [this]() { addRuler("infinite ruler"); });
        menu.addAction(i18n("Parallel lines"), [this]() { addRuler("parallel ruler"); });
        menu.addAction(i18n("Circle or ellipse"), [this]() { addRuler("ellipse"); });
        menu.addAction(i18n("Circles round a centre"), [this]() { addRuler("concentric ellipse"); });
        menu.addAction(i18n("Lines to a point (perspective)"), [this]() { addRuler("vanishing point"); });
        menu.addSeparator();
        for (const auto &m : {qMakePair(QString("hmirror_action"), i18n("Mirror left and right")),
                              qMakePair(QString("vmirror_action"), i18n("Mirror top and bottom"))}) {
            QAction *mirror = d->action(m.first);
            if (!mirror) continue;
            QAction *item = menu.addAction(m.second);
            item->setCheckable(true);
            item->setChecked(mirror->isChecked());
            connect(item, &QAction::triggered, mirror, [mirror]() { mirror->trigger(); });
        }
        const bool hasRulers = canvas->paintingAssistantsDecoration() && !canvas->paintingAssistantsDecoration()->assistants().isEmpty();
        if (hasRulers) {
            menu.addSeparator();
            menu.addAction(i18n("Move the ruler handles"), []() { KoToolManager::instance()->switchToolRequested("KisAssistantTool"); });
            menu.addAction(i18n("Remove all rulers"), [this, canvas]() {
                canvas->paintingAssistantsDecoration()->removeAll();
                setRulerSnap(false);
                canvas->updateCanvas();
            });
        }
        // Array rulers (8e): the stroke is repeated by Krita's multi-brush tool.
        menu.addSeparator();
        for (MuscariaExtras::ArrayMode mode : {MuscariaExtras::ArrayRow, MuscariaExtras::ArrayGrid, MuscariaExtras::ArrayPerspective}) {
            QAction *a = menu.addAction(MuscariaExtras::arrayModeName(mode), [this, mode]() {
                if (!d->arrayPanel) {
                    d->arrayPanel = new MuscariaExtras::ArrayPanel(d->vm());
                    d->arrayPanel->closePanel = [this]() { hidePanel(); };
                    d->arrayPanel->message = [this](const QString &t) { showBanner(t, 3500); };
                }
                d->arrayPanel->open(mode);
                showPanel(d->arrayPanel, MuscariaExtras::arrayModeName(mode), nullptr);
            });
            a->setCheckable(true);
            a->setChecked(MuscariaExtras::arrayMode() == mode && MuscariaExtras::isArrayTool(KoToolManager::instance()->activeToolId()));
        }
        if (MuscariaExtras::arrayMode() != MuscariaExtras::ArrayOff) {
            menu.addAction(i18n("Stop repeating"), []() { MuscariaExtras::stopArray(true); });
        }
        menu.exec(b->mapToGlobal(QPoint(0, b->height() + 4)));
    });
    // Shapes (9a): in the top row, as in ibis Paint X; its icon shows the chosen shape.
    d->openShapes = [this](QAbstractButton *from) {
        if (!d->shapePanel) {
            d->shapePanel = new KisTouchShapePanel(d->vm());
            d->shapePanel->back = [this]() { d->toolBtn->click(); };
            d->shapePanel->closePanel = [this]() { hidePanel(); };
            d->shapePanel->message = [this](const QString &text) { showBanner(text, 5000); };
            d->shapePanel->shapeChosen = [this]() { updateToolIcons(); };
        }
        showPanel(d->shapePanel, i18n("Shapes"), from);
    };
    d->shapeTopBtn = addTop("shape", i18n("Shapes"), [this](TouchButton *b) { d->openShapes(b); });

    d->animStrip = new KisTouchAnimationStrip(d->vm(), host);
    d->animStrip->hide();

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

    // ---- makers that draw a new layer (frames, focus and speed lines, line extraction)
    d->showLayerStyle = [this](const QString &turnOn) {
        if (!d->stylePanel) {
            d->stylePanel = new KisTouchLayerStylePanel(d->vm());
            d->stylePanel->closePanel = [this]() { hidePanel(); };
        }
        d->stylePanel->open(turnOn);
        showPanel(d->stylePanel, i18n("Layer style"), d->layerBtn);
    };
    d->showGenerator = [this](KisTouchGeneratorPanel::Kind kind, TouchButton *from) {
        KisTouchGeneratorPanel *g = d->generators.value(kind);
        if (!g) {
            g = new KisTouchGeneratorPanel(d->vm(), kind);
            g->closePanel = [this]() { hidePanel(); };
            d->generators.insert(kind, g);
        }
        if (d->panel->isVisible() && d->panelContent == g) {
            hidePanel();
            return;
        }
        g->open();
        showPanel(g, g->title(), from);
    };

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
                    if (QString(t.id) == "muscaria:text") {
                        if (!d->textPanel) {
                            d->textPanel = new KisTouchTextPanel(d->vm());
                            d->textPanel->closePanel = [this]() { hidePanel(); };
                        }
                        showPanel(d->textPanel, i18n("Text"), d->toolBtn);
                        return;
                    }
                    if (QString(t.id) == "muscaria:materials") {
                        if (!d->materialPanel) {
                            d->materialPanel = new KisTouchMaterialPanel(d->vm());
                            d->materialPanel->closePanel = [this]() { hidePanel(); };
                        }
                        showPanel(d->materialPanel, i18n("Materials"), d->toolBtn);
                        return;
                    }
                    if (QString(t.id) == "muscaria:shapes") {
                        d->openShapes(d->toolBtn);
                        return;
                    }
                    if (QString(t.id) == "muscaria:vector") {
                        if (!d->vectorPanel) {
                            d->vectorPanel = new KisTouchVectorPanel(d->vm());
                            d->vectorPanel->back = [this]() { d->toolBtn->click(); };
                            d->vectorPanel->closePanel = [this]() { hidePanel(); };
                            d->vectorPanel->trigger = [this](const QString &name) { d->trigger(name); };
                        }
                        showPanel(d->vectorPanel, i18n(t.label), d->toolBtn);
                        return;
                    }
                    // The fill tools open their settings (8c) rather than closing the panel.
                    const QString id(t.id);
                    if (id == "muscaria:lassoeraser" || KisTouchFillPanel::isFillTool(id)) {
                        const KisTouchFillPanel::Tool tool = id == "muscaria:lassoeraser" ? KisTouchFillPanel::LassoEraser
                                : id == KisTouchFillPanel::toolId(KisTouchFillPanel::Fill) ? KisTouchFillPanel::Fill
                                : KisTouchFillPanel::LassoFill;
                        if (!d->fillPanel) {
                            d->fillPanel = new KisTouchFillPanel(d->vm());
                            d->fillPanel->back = [this]() { d->toolBtn->click(); };
                        }
                        d->fillPanel->setTool(tool); // before the tool starts, so it reads them
                        const QString krita = KisTouchFillPanel::toolId(tool);
                        if (KoToolManager::instance()->activeToolId() != krita) {
                            KoToolManager::instance()->switchToolRequested(krita);
                        }
                        updateToolIcons();
                        showPanel(d->fillPanel, i18n(t.label), d->toolBtn);
                        return;
                    }
                    if (QString(t.id) == "muscaria:frames") {
                        d->showGenerator(KisTouchGeneratorPanel::Frames, d->toolBtn);
                        return;
                    }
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
        const bool erasing = KisTouchFillPanel::lassoErases();
        for (TouchButton *tile : d->toolTiles) {
            QString id = tile->property("toolId").toString();
            if (id == "muscaria:lassoeraser") id = erasing ? KisTouchFillPanel::toolId(KisTouchFillPanel::LassoFill) : QString();
            else if (id == KisTouchFillPanel::toolId(KisTouchFillPanel::LassoFill) && erasing) id.clear();
            else if (id == "muscaria:shapes" && KisTouchShapePanel::isShapeTool(active)) id = active;
            else if (id == "muscaria:vector" && KisTouchVectorPanel::isVectorTool(active)) id = active;
            tile->setOpen(id == active);
        }
        showPanel(d->toolGrid, i18n("Tools"), b);
    });

    d->brushBtn = addBar(QString(), i18n("Brushes"), [this](TouchButton *b) {
        if (!d->brushPanel) {
            d->brushPanel = new KisTouchBrushPanel(d->vm());
            // Until the simple settings (7b) exist, the › opens Krita's brush editor.
            d->brushPanel->openSettings = [this]() {
                hidePanel();
                d->trigger("show_brush_editor");
            };
        }
        showPanel(d->brushPanel, i18n("Brushes"), b);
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

    d->colorBtn = addBar(QString(), i18n("Colour"), [this](TouchButton *b) {
        if (!d->colorPanel) {
            d->colorPanel = new KisTouchColorPanel();
            d->colorPanel->colorChanged = [this](const QColor &c) {
                d->provider()->setFGColor(KoColor(c, d->provider()->fgColor().colorSpace()));
            };
        }
        if (!(d->panel->isVisible() && d->panelContent == d->colorPanel)) {
            d->colorPanel->open(d->provider()->fgColor().toQColor());
        }
        showPanel(d->colorPanel, i18n("Colour"), b);
    });
    d->colorBtn->painter = [this](QPainter &p, const QRectF &r) {
        const QRectF sw(r.center().x() - 16, r.center().y() - 16, 32, 32);
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(d->provider()->fgColor().toQColor());
        p.drawRoundedRect(sw, 5, 5);
    };

    addBar("down", i18n("Full screen"), [this](TouchButton *) { toggleFullScreen(); });

    d->layerBtn = addBar(QString(), i18n("Layers"), [this](TouchButton *b) {
        if (!d->layerPanel) {
            d->layerPanel = new KisTouchLayerPanel(d->vm());
            d->layerPanel->trigger = [this](const QString &name) { d->trigger(name); };
            d->layerPanel->closePanel = [this]() { hidePanel(); };
            d->layerPanel->setTitle = [this](const QString &t) {
                if (d->panelContent == d->layerPanel) d->panelTitle->setText(t);
            };
            d->layerPanel->showFilters = [this]() {
                if (!d->filterPanel) {
                    d->filterPanel = new KisTouchFilterPanel(d->vm());
                    d->filterPanel->chosen = [this](const QString &id) {
                        if (KisTouchEffectPanel::isEffect(id)) {
                            KisTouchEffectPanel *fx = d->effects.value(id);
                            if (!fx) {
                                fx = new KisTouchEffectPanel(d->vm(), id);
                                fx->closePanel = [this]() { hidePanel(); };
                                d->effects.insert(id, fx);
                            }
                            fx->open();
                            showPanel(fx, KisTouchEffectPanel::label(id), d->layerBtn);
                            return;
                        }
                        if (KisTouchLayerStylePanel::isStyle(id)) {
                            d->showLayerStyle(id);
                            return;
                        }
                        if (id.startsWith("muscaria:")) {
                            d->showGenerator(id == "muscaria:lines" ? KisTouchGeneratorPanel::LineExtraction
                                             : id == "muscaria:focus" ? KisTouchGeneratorPanel::FocusLines
                                                                      : KisTouchGeneratorPanel::SpeedLines,
                                             d->layerBtn);
                            return;
                        }
                        hidePanel();
                        d->trigger("krita_filter_" + id);
                    };
                }
                showPanel(d->filterPanel, i18n("Filters"), d->layerBtn);
            };
            d->layerPanel->showLayerStyle = [this]() { d->showLayerStyle(QString()); };
            d->layerPanel->showAdjustments = [this](bool mask) {
                if (!d->adjustPanel) {
                    d->adjustPanel = new KisTouchFilterPanel(d->vm(), nullptr, true);
                    d->adjustPanel->chosen = [this](const QString &id) {
                        hidePanel();
                        d->layerPanel->addAdjustment(id, KisTouchFilterPanel::filterLabel(id), d->adjustMask);
                    };
                }
                d->adjustMask = mask;
                showPanel(d->adjustPanel, mask ? i18n("Filter mask") : i18n("Adjustment layer"), d->layerBtn);
            };
        }
        showPanel(d->layerPanel, i18np("Layers (1)", "Layers (%1)", d->layerCount), b);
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

    d->backBtn = addBar("larrow", i18n("Back"), [this](TouchButton *b) {
        QMenu menu(d->mw);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        menu.addAction(i18n("Save and go to My Gallery"), [this]() { saveAndClose(); });
        menu.addSeparator();
        menu.addAction(i18n("Save"), [this]() { save(); });
        menu.addAction(i18n("Save as…"), [this]() { d->trigger("file_save_as"); });
        menu.addAction(i18n("Export as PNG or JPEG…"), [this]() { d->trigger("file_export_file"); });
        menu.addAction(i18n("Export as PSD…"), [this]() {
            if (d->hasView()) MuscariaFiles::sharePsd(d->mw->activeView()->document(), d->mw);
        });
#ifdef Q_OS_ANDROID
        menu.addAction(i18n("Share…"), [this]() { share(); });
#endif
        menu.addSeparator();
        if (QAction *record = d->action("recorder_record_toggle")) {
            QAction *item = menu.addAction(i18n("Record timelapse"));
            item->setCheckable(true);
            item->setChecked(record->isChecked());
            connect(item, &QAction::triggered, record, [record]() { record->trigger(); });
            menu.addAction(i18n("Export timelapse…"), [this]() { d->trigger("recorder_export"); });
        }
        menu.addAction(i18n("Export animation…"), [this]() { d->trigger("render_animation"); });
        menu.addSeparator();
        menu.addAction(i18n("Close without saving…"), [this]() { d->trigger("file_close"); });
        menu.addSeparator();
        MuscariaExtras::addPenItems(&menu, d->mw);
        QMenu *layoutMenu = menu.addMenu(i18n("Screen layout"));
        layoutMenu->setStyleSheet(MENU_STYLE);
        {
            const int mode = KisConfig(true).readEntry<int>("MuscariaLayout", 0);
            const QStringList names = {i18n("Automatic"), i18n("Phone"), i18n("Tablet")};
            for (int i = 0; i < names.size(); ++i) {
                QAction *a = layoutMenu->addAction(names[i], [this, i]() {
                    KisConfig(false).writeEntry("MuscariaLayout", i);
                    layoutWidgets();
                });
                a->setCheckable(true);
                a->setChecked(i == mode);
            }
        }
#ifdef Q_OS_ANDROID
        if (KisAndroidScaling *scaling = KisAndroidScaling::instance()) {
            if (scaling->isSupported()) {
                // Krita's own slider: everything, text included, grows or shrinks live.
                menu.addAction(i18n("Interface size…"), [scaling]() { scaling->showDialog(); });
            }
        }
#endif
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

    // ---- selection bar, shown while there is a selection
    d->selBar = new PaintedWidget(host);
    d->selBar->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 10, 10);
        p.fillPath(path, QColor(0x34, 0x36, 0x3b, 235));
    };
    QHBoxLayout *selLayout = new QHBoxLayout(d->selBar);
    selLayout->setContentsMargins(4, 2, 4, 2);
    selLayout->setSpacing(0);
    struct SelAction { const char *icon; QString label; const char *action; };
    const QList<SelAction> selActions = {
        {"close", i18n("Deselect"), "deselect"},
        {"invert", i18n("Invert selection"), "invert_selection"},
        {"fill", i18n("Fill with the colour"), "fill_selection_foreground_color"},
        {"clear", i18n("Clear"), "clear"},
        {"copy", i18n("Copy"), "edit_copy"},
        {"cut", i18n("Cut"), "edit_cut"},
        {"paste", i18n("Paste"), "edit_paste"},
        {"fit", i18n("Transform"), nullptr},
        {"dots", i18n("More"), nullptr},
    };
    for (const SelAction &a : selActions) {
        TouchButton *b = new TouchButton(d->selBar, TouchButton::Bar, a.icon, a.label);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        if (a.action) {
            const QString name = a.action;
            connect(b, &QAbstractButton::clicked, this, [this, name]() { d->trigger(name); });
        } else if (QString(a.icon) == "dots") {
            connect(b, &QAbstractButton::clicked, this, [this, b]() {
                QMenu menu(d->mw);
                menu.setStyleSheet(MENU_STYLE);
                KAcceleratorManager::setNoAccel(&menu);
                MuscariaExtras::addSelectionItems(&menu, d->vm(), [this](const QString &a) { d->trigger(a); });
                const QSize hint = menu.sizeHint();
                menu.exec(b->mapToGlobal(QPoint(b->width() - hint.width(), -hint.height() - 4)));
            });
        } else {
            connect(b, &QAbstractButton::clicked, this, []() { KoToolManager::instance()->switchToolRequested("KisToolTransform"); });
        }
        selLayout->addWidget(b);
    }

    // ---- shape bar: with the move and point tools (move, points, delete, done), and
    // with the polyline, polygon and curve tools (done, cancel)
    d->shapeBar = new PaintedWidget(host);
    d->shapeBar->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 10, 10);
        p.fillPath(path, QColor(0x34, 0x36, 0x3b, 235));
    };
    QHBoxLayout *shapeLayout = new QHBoxLayout(d->shapeBar);
    shapeLayout->setContentsMargins(4, 2, 4, 2);
    shapeLayout->setSpacing(0);
    auto shapeButton = [this, shapeLayout](const QString &icon, const QString &label, std::function<void()> onClick) {
        TouchButton *b = new TouchButton(d->shapeBar, TouchButton::Bar, icon, label);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        b->painter = [b, icon, label](QPainter &p, const QRectF &r) {
            drawIcon(p, QRectF(r.left(), r.top() + 2, r.width(), r.height() * 0.58), icon, 0.62, b->devicePixelRatioF());
            QFont f = p.font();
            f.setPixelSize(12);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(QRectF(r.left(), r.top() + r.height() * 0.58, r.width(), r.height() * 0.42), Qt::AlignHCenter | Qt::AlignTop, label);
        };
        connect(b, &QAbstractButton::clicked, this, [onClick]() { onClick(); });
        shapeLayout->addWidget(b);
        return b;
    };
    auto activeTool = [this]() -> KoToolBase * {
        KisCanvas2 *canvas = d->vm()->canvasBase();
        return canvas ? KoToolManager::instance()->toolById(canvas, KoToolManager::instance()->activeToolId()) : nullptr;
    };
    d->shapeEditButtons << shapeButton("move", i18n("Move"), [this]() {
        MuscariaShapes::applyHandleSize(d->vm());
        KoToolManager::instance()->switchToolRequested("InteractionTool");
    });
    d->shapeEditButtons << shapeButton("points", i18n("Points"), [this]() {
        MuscariaShapes::applyHandleSize(d->vm());
        KoToolManager::instance()->switchToolRequested("PathTool");
    });
    d->shapeEditButtons << shapeButton("trash", i18n("Delete"), [this]() { MuscariaShapes::deleteSelectedShapes(d->vm()); });
    d->shapeEditButtons << shapeButton("check", i18n("Done"), [this]() {
        if (KisCanvas2 *canvas = d->vm()->canvasBase()) {
            if (KoSelection *selection = canvas->selectedShapesProxy()->selection()) selection->deselectAll();
        }
        KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
    });
    // Done and Cancel while tapping points: Krita's polyline tools, or our live shapes (9c).
    auto ours = []() { return KoToolManager::instance()->activeToolId() == QLatin1String(MuscariaShapes::TOOL_ID); };
    d->shapeDrawButtons << shapeButton("check", i18n("Done"), [activeTool, ours]() {
        if (ours()) MuscariaShapes::finishLive();
        else if (KoToolBase *t = activeTool()) t->requestStrokeEnd();
    });
    d->shapeDrawButtons << shapeButton("close", i18n("Cancel"), [activeTool, ours]() {
        if (ours()) MuscariaShapes::cancelLive();
        else if (KoToolBase *t = activeTool()) t->requestStrokeCancellation();
    });
    d->shapeLiveButtons << shapeButton("points", i18n("Edit shape"), []() { MuscariaShapes::setEditing(!MuscariaShapes::editing()); });
    d->shapeLiveButtons << shapeButton("check", i18n("Done"), []() { MuscariaShapes::finishLive(); });
    d->shapeLiveButtons << shapeButton("close", i18n("Cancel"), []() { MuscariaShapes::cancelLive(); });
    for (int i = 0; i < 2; ++i) {
        TouchButton *b = new TouchButton(d->shapeBar, TouchButton::Bar, "shape", QString());
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        b->painter = [b](QPainter &p, const QRectF &r) {
            drawIcon(p, QRectF(r.left(), r.top() + 2, r.width(), r.height() * 0.58), b->property("icon").toString(), 0.62, b->devicePixelRatioF());
            QFont f = p.font();
            f.setPixelSize(12);
            p.setFont(f);
            p.setPen(QColor(0xb8, 0xd4, 0xff));
            p.drawText(QRectF(r.left(), r.top() + r.height() * 0.58, r.width(), r.height() * 0.42), Qt::AlignHCenter | Qt::AlignTop,
                       b->property("label").toString());
        };
        connect(b, &QAbstractButton::clicked, this, [i]() {
            const QVector<MuscariaShapes::Kind> alts = MuscariaShapes::alternatives();
            if (i < alts.size()) MuscariaShapes::chooseAlternative(alts[i]);
        });
        shapeLayout->addWidget(b);
        d->shapeAltButtons << b;
    }
    {
        QPointer<KisTouchShell> self(this);
        MuscariaShapes::stateChanged = [self]() {
            if (!self) return;
            self->refresh();
            self->updateToolIcons();
        };
        MuscariaShapes::message = [self](const QString &text) { if (self) self->showBanner(text, 4000); };
        MuscariaShapes::undoLastStroke = [self]() { if (self) self->d->trigger("edit_undo"); };
    }
    d->shapeBar->hide();

    // ---- home: the gallery, shown while no canvas is open
    d->gallery = new KisTouchGallery(host);
    d->gallery->openFile = [this](const QString &path) { d->mw->openDocument(path, KisMainWindow::None); };
    d->gallery->newCanvas = [this](int w, int h) { newCanvas(w, h); };
    d->gallery->openOther = [this]() { d->trigger("file_open"); };
    d->gallery->settings = [this]() { d->trigger("options_configure"); };
    d->gallery->advancedMode = [this]() { setActive(false); };

    // ---- keeping up with Krita
    d->mw->installEventFilter(this);
    qApp->installEventFilter(this); // Android's Back key, and dialogs too big for the screen
    // A dialog may already be up, such as autosave recovery at start-up.
    QTimer::singleShot(0, this, []() { fitDialogToScreen(qobject_cast<QDialog *>(QApplication::activeModalWidget())); });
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
    connect(d->timer, &QTimer::timeout, this, [this]() {
        refresh();
        if (++d->ticks % 10 == 0) checkMemory(); // every 4 seconds
    });
    d->timer->start();

    hideAll();
    QTimer::singleShot(0, this, [this]() { setActive(d->active); });
    QTimer::singleShot(8000, this, []() { removeStaleFrameCaches(); });
    QTimer::singleShot(1000, this, [this]() { installBackHandler(); });

    // A short message at the top, e.g. when memory runs low.
    d->banner = new QLabel(d->mw);
    d->banner->setWordWrap(true);
    d->banner->setAlignment(Qt::AlignCenter);
    d->banner->setStyleSheet("QLabel { background: #b5483f; color: #ffffff; font-size: 14px; border-radius: 8px; padding: 10px; }");
    d->banner->hide();
    d->bannerTimer = new QTimer(this);
    d->bannerTimer->setSingleShot(true);
    connect(d->bannerTimer, &QTimer::timeout, d->banner, &QWidget::hide);
}

void KisTouchShell::showBanner(const QString &text, int ms)
{
    d->banner->setText(text);
    const int w = qMin(d->mw->width() - 24, 520);
    d->banner->setFixedWidth(w);
    d->banner->adjustSize();
    d->banner->move((d->mw->width() - w) / 2, 64);
    d->banner->show();
    d->banner->raise();
    d->bannerTimer->start(ms);
}

void KisTouchShell::checkMemory()
{
    KisImageWSP image = d->mw->activeView() ? d->mw->activeView()->image() : KisImageWSP();
    if (!image) return;
    const qint64 free = availableMemory();
    if (free < 0) return;
    // Room for about three more layers of this canvas, and Android's own needs.
    const qint64 layer = qint64(image->width()) * image->height() * image->colorSpace()->pixelSize();
    const bool low = free < qMax<qint64>(300LL << 20, 3 * layer);
    if (low && !d->memoryWarned && !d->banner->isVisible()) {
        d->memoryWarned = true;
        showBanner(i18n("Memory is running low (%1 MB free). Save your work now; merging or deleting layers frees memory.",
                        free >> 20), 9000);
    } else if (!low && free > qMax<qint64>(450LL << 20, 5 * layer)) {
        d->memoryWarned = false;
    }
}

KisTouchShell::~KisTouchShell()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    // Once shown, the panel contents belong to the panel, which the window deletes.
    if (d->toolGrid && !d->toolGrid->parent()) delete d->toolGrid;
    if (d->brushPanel && !d->brushPanel->parent()) delete d->brushPanel;
    if (d->colorPanel && !d->colorPanel->parent()) delete d->colorPanel;
    if (d->layerPanel && !d->layerPanel->parent()) delete d->layerPanel;
    if (d->filterPanel && !d->filterPanel->parent()) delete d->filterPanel;
    if (d->adjustPanel && !d->adjustPanel->parent()) delete d->adjustPanel;
    if (d->shapePanel && !d->shapePanel->parent()) delete d->shapePanel;
    if (d->vectorPanel && !d->vectorPanel->parent()) delete d->vectorPanel;
    if (d->materialPanel && !d->materialPanel->parent()) delete d->materialPanel;
    if (d->textPanel && !d->textPanel->parent()) delete d->textPanel;
    for (KisTouchGeneratorPanel *g : d->generators) {
        if (!g->parent()) delete g;
    }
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
    // The shell has its own selection bar; Krita's floating one is for the desktop window.
    if (cfg.selectionActionBar() == active) {
        cfg.setSelectionActionBar(!active);
        KisConfigNotifier::instance()->notifyConfigChanged();
    }
    d->lastState = -1;
    hideAll();
    if (active) {
        refresh();
    } else {
        d->mw->setContentsMargins(0, 0, 0, 0);
        d->mw->createSkippedDockers(); // left out at start-up to start faster (patch 0009)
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

void KisTouchShell::handleBack()
{
    if (!d->active) return;
    // One press can arrive twice (Android's callback and Qt's key): count it once.
    static QElapsedTimer last;
    if (last.isValid() && last.elapsed() < 300) return;
    last.start();
    // One step back: a menu, a dialog, Krita's brush editor, a panel, full screen, then
    // the back menu.
    QWidget *brushEditor = nullptr;
    if (!QApplication::activePopupWidget() && !QApplication::activeModalWidget()) {
        for (QWidget *w : QApplication::allWidgets()) {
            if (w->isVisible() && w->inherits("KisPaintOpPresetsEditor")) {
                brushEditor = w;
                break;
            }
        }
    }
    if (brushEditor) {
        d->trigger("show_brush_editor"); // the editor's own toggle, so its button stays in step
    } else if (QWidget *popup = QApplication::activePopupWidget()) {
        popup->close();
    } else if (QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
        dialog->reject();
    } else if (d->panel->isVisible()) {
        if (!(d->brushPanel && d->brushPanel->isVisible() && d->brushPanel->back())) hidePanel();
    } else if (!d->mw->activeView() && d->gallery->canGoBack()) {
        d->gallery->goBack();
    } else if (!d->mw->activeView()) {
#ifdef Q_OS_ANDROID
        // The gallery: leave the app, as Back does elsewhere.
        QAndroidJniObject::callStaticMethod<void>("org/soupfly/muscaria/BackHandler", "leave");
#endif
    } else if (d->fullScreen) {
        toggleFullScreen();
    } else if (d->backBtn) {
        // Later: the menu runs its own event loop.
        QTimer::singleShot(0, d->backBtn, [this]() { d->backBtn->click(); });
    }
}

#ifdef Q_OS_ANDROID
namespace {
void muscariaNativeBack(JNIEnv *, jclass)
{
    // From Android's UI thread: run on Qt's.
    QMetaObject::invokeMethod(qApp, []() {
        if (KisTouchShell *shell = KisTouchShell::instance()) shell->handleBack();
    }, Qt::QueuedConnection);
}
}
#endif

void KisTouchShell::installBackHandler()
{
#ifdef Q_OS_ANDROID
    QAndroidJniObject handler("org/soupfly/muscaria/BackHandler");
    if (!handler.isValid()) return;
    QAndroidJniEnvironment env;
    jclass cls = env->GetObjectClass(handler.object());
    JNINativeMethod methods[] = {{const_cast<char *>("nativeBack"), const_cast<char *>("()V"), reinterpret_cast<void *>(muscariaNativeBack)}};
    if (env->RegisterNatives(cls, methods, 1) < 0) {
        env->ExceptionClear();
        return;
    }
    env->DeleteLocalRef(cls);
    QAndroidJniObject::callStaticMethod<void>("org/soupfly/muscaria/BackHandler", "install");
#endif
}

bool KisTouchShell::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Show && d->active) {
        if (QDialog *dialog = qobject_cast<QDialog *>(watched)) {
            QPointer<QDialog> guard(dialog);
            QTimer::singleShot(0, this, [guard]() { fitDialogToScreen(guard.data()); });
        }
    }
    if ((event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)
        && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Back && d->active) {
        // Always ours: an unhandled Back makes Qt close the main window, which ends the
        // app the next time it is opened. In the gallery handleBack() sends it to the background.
        if (event->type() == QEvent::KeyPress || static_cast<QKeyEvent *>(event)->isAutoRepeat()) {
            return true;
        }
        handleBack();
        return true;
    }
    if (d->active && MuscariaShapes::smartShape()) feedSmartShape(watched, event);
    if (watched == d->mw && event->type() == QEvent::Resize) {
        QTimer::singleShot(0, this, [this]() { layoutWidgets(); });
    }
    return QObject::eventFilter(watched, event);
}

void KisTouchShell::feedSmartShape(QObject *watched, QEvent *event)
{
    const QEvent::Type t = event->type();
    const bool pointer = t == QEvent::TouchBegin || t == QEvent::TouchUpdate || t == QEvent::TouchEnd || t == QEvent::TouchCancel
                         || t == QEvent::TabletPress || t == QEvent::TabletMove || t == QEvent::TabletRelease
                         || t == QEvent::MouseButtonPress || t == QEvent::MouseMove || t == QEvent::MouseButtonRelease;
    if (!pointer || !d->hasView()) return;
    KisCanvas2 *canvas = d->vm()->canvasBase();
    if (!canvas || watched != canvas->canvasWidget()) return;
    KisViewManager *vm = d->vm();
    if (KoToolManager::instance()->activeToolId() != "KritaShape/KisToolBrush" || d->provider()->eraserMode()) {
        MuscariaShapes::smartAbort(vm);
        return;
    }
    switch (t) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd: {
        const QList<QTouchEvent::TouchPoint> points = static_cast<QTouchEvent *>(event)->touchPoints();
        if (points.size() != 1) {
            MuscariaShapes::smartAbort(vm);
            return;
        }
        const QPointF pos = points.first().pos();
        if (t == QEvent::TouchBegin) MuscariaShapes::smartPress(vm, pos);
        else if (t == QEvent::TouchUpdate) MuscariaShapes::smartMove(vm, pos);
        else MuscariaShapes::smartRelease(vm, pos);
        return;
    }
    case QEvent::TouchCancel:
        MuscariaShapes::smartAbort(vm);
        return;
    case QEvent::TabletPress: MuscariaShapes::smartPress(vm, static_cast<QTabletEvent *>(event)->posF()); return;
    case QEvent::TabletMove: MuscariaShapes::smartMove(vm, static_cast<QTabletEvent *>(event)->posF()); return;
    case QEvent::TabletRelease: MuscariaShapes::smartRelease(vm, static_cast<QTabletEvent *>(event)->posF()); return;
    default: {
        QMouseEvent *m = static_cast<QMouseEvent *>(event);
        if (m->source() != Qt::MouseEventNotSynthesized) return; // already seen as touch
        if (t == QEvent::MouseButtonPress && m->button() == Qt::LeftButton) MuscariaShapes::smartPress(vm, m->localPos());
        else if (t == QEvent::MouseMove && (m->buttons() & Qt::LeftButton)) MuscariaShapes::smartMove(vm, m->localPos());
        else if (t == QEvent::MouseButtonRelease && m->button() == Qt::LeftButton) MuscariaShapes::smartRelease(vm, m->localPos());
        return;
    }
    }
}

void KisTouchShell::hideAll()
{
    for (QWidget *w : canvasWidgets()) {
        w->hide();
    }
    d->gallery->hide();
    d->selBar->hide();
    d->animStrip->hide();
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
        d->gallery->setVisible(!hasView);
        if (!hasView) {
            hidePanel();
            d->gallery->reload();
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
        int count = 0;
        if (image && image->rootLayer()) {
            for (KisNodeSP n = image->rootLayer()->firstChild(); n; n = n->nextSibling()) {
                if (qobject_cast<KisLayer *>(n.data())) ++count; // not the selection mask
            }
        }
        if (count != d->layerCount) {
            d->layerCount = count;
            d->layerBtn->update();
        }

        const bool selection = image && image->globalSelection();
        const bool showSel = selection && !d->fullScreen && !d->panel->isVisible();
        if (showSel != d->selBar->isVisible()) d->selBar->setVisible(showSel);
        const QString tool = KoToolManager::instance()->activeToolId();
        const bool editing = tool == "InteractionTool" || tool == "PathTool";
        const bool ours = tool == QLatin1String(MuscariaShapes::TOOL_ID);
        const MuscariaShapes::State liveState = ours ? MuscariaShapes::liveState() : MuscariaShapes::Idle;
        const bool drawing = tool == "KisToolPolyline" || tool == "KisToolPolygon" || tool == "KisToolPath"
                             || liveState == MuscariaShapes::Collecting;
        const bool live = liveState == MuscariaShapes::Live;
        const QVector<MuscariaShapes::Kind> alts = live ? MuscariaShapes::alternatives() : QVector<MuscariaShapes::Kind>();
        const bool showShape = (editing || drawing || live) && !d->fullScreen && !d->panel->isVisible();
        for (TouchButton *b : d->shapeEditButtons) b->setVisible(editing);
        for (TouchButton *b : d->shapeDrawButtons) b->setVisible(drawing);
        for (TouchButton *b : d->shapeLiveButtons) b->setVisible(live);
        d->shapeLiveButtons[0]->setOpen(MuscariaShapes::editing());
        for (int i = 0; i < d->shapeAltButtons.size(); ++i) {
            TouchButton *b = d->shapeAltButtons[i];
            b->setVisible(i < alts.size());
            if (i < alts.size()) {
                b->setProperty("icon", MuscariaShapes::kindIcon(alts[i]));
                b->setProperty("label", MuscariaShapes::kindName(alts[i]));
                b->update();
            }
        }
        d->shapeEditButtons[0]->setOpen(tool == "InteractionTool");
        d->shapeEditButtons[1]->setOpen(tool == "PathTool");
        const int mode = editing ? 1 : drawing ? 2 : live ? 3 + 10 * int(alts.size()) : 0;
        if (showShape != d->shapeBar->isVisible() || showSel != d->shapeBarAboveSel || mode != d->shapeBarMode) {
            d->shapeBarAboveSel = showSel;
            d->shapeBarMode = mode;
            d->shapeBar->setVisible(showShape);
            layoutWidgets();
        }
        const bool showAnim = d->animOn && !d->fullScreen;
        if (showAnim != d->animStrip->isVisible()) {
            d->animStrip->setVisible(showAnim);
            layoutWidgets();
        }
    } else {
        if (d->selBar->isVisible()) d->selBar->hide();
        if (d->shapeBar->isVisible()) d->shapeBar->hide();
        if (d->animStrip->isVisible()) d->animStrip->hide();
    }
}

bool KisTouchShell::isTabletLayout() const
{
    KisConfig cfg(true);
    const int mode = cfg.readEntry<int>("MuscariaLayout", 0); // 0 automatic, 1 phone, 2 tablet
    if (mode == 1) return false;
    if (mode == 2) return true;
    return qMin(d->mw->width(), d->mw->height()) >= 600;
}

void KisTouchShell::layoutWidgets()
{
    const int w = d->mw->width();
    const int h = d->mw->height();
    const bool tablet = isTabletLayout();
    // On a tablet the bars near the bottom keep a hand's width; panels open at the side.
    const int barW = tablet ? qMin(w - 8, 560) : w - 8;

    int x = 6;
    for (TouchButton *b : d->topButtons) {
        b->setGeometry(x, 6, TOP_BTN, TOP_BTN);
        x += TOP_BTN + 8;
    }
    d->bar->setGeometry(0, h - BAR_H, w, BAR_H);
    d->sizeSlider->setGeometry(4, h - BAR_H - 2 * SLIDER_H - 6, barW, SLIDER_H);
    d->opacitySlider->setGeometry(4, h - BAR_H - SLIDER_H - 4, barW, SLIDER_H);
    d->restoreBtn->setGeometry(w - TOP_BTN - 10, h - TOP_BTN - 10, TOP_BTN, TOP_BTN);
    d->touchModeBtn->setGeometry(w - TOP_BTN - 12, h - TOP_BTN - 60, TOP_BTN, TOP_BTN);
    d->gallery->setGeometry(0, 0, w, h);
    const int stripY = h - BAR_H - 2 * SLIDER_H - 8 - KisTouchAnimationStrip::HEIGHT;
    d->animStrip->setGeometry(6, stripY, tablet ? qMin(w - 12, 900) : w - 12, KisTouchAnimationStrip::HEIGHT);
    const int selY = d->animStrip->isVisible() ? stripY - 54 : h - BAR_H - 2 * SLIDER_H - 6 - 54;
    d->selBar->setGeometry(8, selY, barW - 8, 50);
    int shown = 0;
    for (TouchButton *b : d->shapeEditButtons + d->shapeDrawButtons + d->shapeLiveButtons + d->shapeAltButtons) shown += b->isVisibleTo(d->shapeBar) ? 1 : 0;
    const int shapeW = qMin(barW - 8, qMax(2, shown) * 84);
    d->shapeBar->setGeometry(8, (d->selBar->isVisible() ? selY - 54 : selY) - 6, shapeW, 56);
    d->scrim->setGeometry(0, 0, w, h - BAR_H);
    if (tablet) {
        // At least as wide as a phone, so brush names and the colour wheel fit.
        const int panelW = qBound(420, w * 9 / 20, 520);
        d->panel->setGeometry(w - panelW, 60, panelW, h - BAR_H - 60);
    } else {
        const int panelH = qMin(h - BAR_H - 60, qMax(320, h * 11 / 20));
        d->panel->setGeometry(0, h - BAR_H - panelH, w, panelH);
    }
    for (QWidget *wd : canvasWidgets()) {
        wd->raise();
    }
    d->selBar->raise();
    d->shapeBar->raise();
    d->animStrip->raise();
    d->restoreBtn->raise();
    d->touchModeBtn->raise();
    d->scrim->raise();
    d->panel->raise();
    d->bar->raise();
    d->gallery->raise();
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
    if (KisTouchShapePanel::isShapeTool(active)) icon = "shape";
    if (KisTouchVectorPanel::isVectorTool(active)) icon = "vector";
    if (active == KisTouchFillPanel::toolId(KisTouchFillPanel::LassoFill) && KisTouchFillPanel::lassoErases()) {
        icon = "lassoerase";
    }
    d->toolBtn->setIconName(icon);
    if (d->shapeTopBtn) {
        d->shapeTopBtn->setIconName(active == QLatin1String(MuscariaShapes::TOOL_ID)
                                        ? MuscariaShapes::kindIcon(MuscariaShapes::currentKind()) : QString("shape"));
    }
    // A fill has its own opacity, in the fill settings, and no size (8c).
    const bool filling = KisTouchFillPanel::isFillTool(active);
    d->sizeSlider->setVisible(!filling);
    d->opacitySlider->setVisible(!filling);
    const bool erasing = d->provider()->eraserMode() && active == "KritaShape/KisToolBrush";
    d->brushEraserBtn->setIconName(erasing ? "eraser" : "brush");
}

void KisTouchShell::share()
{
#ifdef Q_OS_ANDROID
    KisImageSP image = d->vm()->image().toStrongRef();
    if (!image || !d->hasView()) return;
    image->waitForDone();
    // The whole picture as it looks, saved as a PNG, then handed to Android's share sheet
    // by our ShareProvider (packaging/android/apk/src/org/soupfly/muscaria).
    const QImage picture = image->projection()->convertToQImage(KoColorSpaceRegistry::instance()->rgb8()->profile(), image->bounds());
    if (picture.isNull()) return;
    const QString path = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/muscaria-share.png";
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!picture.save(path, "PNG")) return;
    const QString docPath = d->mw->activeView()->document()->path();
    QString name = docPath.isEmpty() ? QString("Muscaria") : QFileInfo(docPath).completeBaseName();
    name.replace('/', '-');
    QAndroidJniObject::callStaticMethod<void>("org/soupfly/muscaria/ShareProvider", "share",
                                              "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
                                              QAndroidJniObject::fromString(path).object<jstring>(),
                                              QAndroidJniObject::fromString(name + ".png").object<jstring>(),
                                              QAndroidJniObject::fromString(i18n("Share")).object<jstring>());
#endif
}

void KisTouchShell::addRuler(const QString &id)
{
    KisCanvas2 *canvas = d->vm()->canvasBase();
    KisImageWSP image = d->vm()->image();
    KisPaintingAssistantFactory *factory = KisPaintingAssistantFactoryRegistry::instance()->get(id);
    if (!canvas || !image || !factory || !canvas->paintingAssistantsDecoration()) return;
    KisPaintingAssistantSP ruler(factory->createPaintingAssistant());

    // Placed round the middle of the canvas; "Move the ruler handles" adjusts it.
    const QRectF bounds = image->bounds();
    const QPointF c = bounds.center();
    const qreal r = qMin(bounds.width(), bounds.height()) * 0.3;
    QList<QPointF> points;
    if (id == "ellipse" || id == "concentric ellipse") {
        points << c - QPointF(r, 0) << c + QPointF(r, 0) << c - QPointF(0, r);
    } else if (id == "vanishing point") {
        points << c - QPointF(0, r);
    } else {
        points << c - QPointF(r, 0) << c + QPointF(r, 0);
    }
    for (const QPointF &p : points) {
        ruler->addHandle(new KisPaintingAssistantHandle(image->pixelToDocument(p)), HandleType::NORMAL);
    }
    canvas->paintingAssistantsDecoration()->addAssistant(ruler);
    canvas->paintingAssistantsDecoration()->setVisible(true);
    ruler->uncache();
    setRulerSnap(true);
    if (KoToolManager::instance()->activeToolId() != "KritaShape/KisToolBrush") {
        KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
    }
    canvas->updateCanvas();
}

void KisTouchShell::setRulerSnap(bool on)
{
    // The brush tool keeps "Snap to Assistants" as a checkbox in its options; ticking that
    // keeps Krita's own options in step.
    KoToolBase *tool = KoToolManager::instance()->toolById(d->vm()->canvasBase(), "KritaShape/KisToolBrush");
    if (!tool) return;
    bool found = false;
    for (const QPointer<QWidget> &w : tool->optionWidgets()) {
        if (!w) continue;
        for (QCheckBox *box : w->findChildren<QCheckBox *>()) {
            if (box->text() == i18n("Snap to Assistants")) {
                box->setChecked(on);
                found = true;
            }
        }
    }
    if (!found) QMetaObject::invokeMethod(tool, "setAssistant", Q_ARG(bool, on));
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
    if (d->stylePanel && d->panelContent == d->stylePanel) d->stylePanel->finish(true);
    if (d->colorPanel && d->panelContent == d->colorPanel && d->panel->isVisible()) {
        d->colorPanel->remember();
    }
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

void KisTouchShell::newCanvas(int w, int h)
{
    // By default a canvas the size of the screen, upright.
    if (w <= 0 || h <= 0) {
        QScreen *screen = QGuiApplication::primaryScreen();
        QSize px = screen ? screen->size() * screen->devicePixelRatio() : QSize(1080, 1920);
        w = qMin(px.width(), px.height());
        h = qMax(px.width(), px.height());
        if (w < 600) {
            w = 1080;
            h = 1920;
        }
    }
    // A canvas needs a few copies of itself (layers, the projection, undo); warn when
    // that does not fit, but let the artist decide.
    const qint64 free = availableMemory();
    const qint64 layer = qint64(w) * h * 4;
    const bool tight = free > 0 && free < 8 * layer;
    KisDocument *doc = KisPart::instance()->createDocument();
    const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
    if (!doc->newImage(i18n("Untitled"), w, h, cs, KoColor(Qt::white, cs), KisConfig::CANVAS_COLOR, 1, QString(), 300.0 / 72.0)) {
        delete doc;
        return;
    }
    if (KisNodeSP first = doc->image()->rootLayer()->firstChild()) {
        first->setName(i18n("Layer 1"));
    }
    doc->setModified(false);
    KisPart::instance()->addDocument(doc);
    d->mw->addViewAndNotifyLoadingCompleted(doc);
    if (tight) {
        const int layers = int(qMax<qint64>(1, free / layer / 2));
        QTimer::singleShot(600, this, [this, layers]() {
            showBanner(i18n("This canvas is large for the free memory: keep to about %1 layers, or pick a smaller size.", layers), 9000);
        });
    }
}

void KisTouchShell::save()
{
    KisDocument *doc = d->hasView() ? d->mw->activeView()->document() : nullptr;
    if (!doc) return;
    if (!doc->path().isEmpty() && doc->path().endsWith(".kra", Qt::CaseInsensitive)) {
        d->trigger("file_save");
        return;
    }
    // A new canvas, or an imported picture (PNG, PSD...), goes straight into Muscaria's
    // own folder as a .kra, with no file dialogs, so nothing is lost and the original is untouched.
    const QString dir = KisTouchGallery::currentFolder();
    QDir().mkpath(dir);
    QString base = doc->path().isEmpty() ? QString() : QFileInfo(doc->path()).completeBaseName();
    if (base.isEmpty() || base.contains('%') || base.contains(':') || base.endsWith("-autosave")) base = QDateTime::currentDateTime().toString("yyyy-MM-dd HH.mm.ss");
    QString path = dir + "/" + base + ".kra";
    for (int n = 2; QFile::exists(path) && n < 1000; ++n) path = dir + "/" + base + QString(" (%1).kra").arg(n);
    if (doc->saveAs(path, "application/x-krita", true)) {
        d->vm()->showFloatingMessage(i18n("Saved"), QIcon(), 2000);
    }
}

void KisTouchShell::saveAndClose()
{
    KisDocument *doc = d->hasView() ? d->mw->activeView()->document() : nullptr;
    if (!doc) return;
    if (doc->isModified() || doc->path().isEmpty()) {
        save();
    }
    // Saving runs in the background; close once it has finished, and only if it worked.
    QPointer<KisDocument> guard(doc);
    QTimer *wait = new QTimer(this);
    wait->setInterval(150);
    int *tries = new int(0);
    connect(wait, &QTimer::timeout, this, [this, guard, wait, tries]() {
        if (guard && guard->isSaving() && ++*tries < 400) return;
        wait->stop();
        wait->deleteLater();
        delete tries;
        if (guard && !guard->isModified() && d->hasView() && d->mw->activeView()->document() == guard) {
            d->trigger("file_close");
        }
    });
    wait->start();
}
