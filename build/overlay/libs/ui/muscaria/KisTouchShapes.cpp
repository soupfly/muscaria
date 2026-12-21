/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchShapes.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainterPath>
#include <QPointer>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColorBackground.h>
#include <KoDocumentResourceManager.h>
#include <KoPathShape.h>
#include <KoSelectedShapesProxy.h>
#include <KoSelection.h>
#include <KoShapeBackgroundCommand.h>
#include <KoShapeController.h>
#include <KoShapeControllerBase.h>
#include <KoShapeStroke.h>
#include <KoShapeStrokeCommand.h>
#include <KoToolBase.h>
#include <KoToolManager.h>
#include <KisViewManager.h>
#include <canvas/kis_canvas2.h>
#include <canvas/kis_coordinates_converter.h>
#include <kis_canvas_resource_provider.h>
#include <kis_config.h>
#include <kis_image.h>
#include <kis_node_manager.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int ROW = 44;

const QString RECT_TOOL = "KritaShape/KisToolRectangle";
const QString ELLIPSE_TOOL = "KritaShape/KisToolEllipse";
const QString LINE_TOOL = "KritaShape/KisToolLine";
const QString POLYLINE_TOOL = "KisToolPolyline";
const QString POLYGON_TOOL = "KisToolPolygon";
const QString BEZIER_TOOL = "KisToolPath";
const QString PENCIL_TOOL = "KisToolPencil";
const QString SELECT_TOOL = "InteractionTool";
const QString POINTS_TOOL = "PathTool";

QFont sized(QFont f, int px)
{
    f.setPixelSize(px);
    return f;
}

QLabel *heading(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setFont(sized(l->font(), 15));
    l->setStyleSheet("color: #d3d5da; font-weight: bold; padding: 4px 2px 0 2px;");
    return l;
}

QLabel *note(const QString &text, QWidget *parent)
{
    QLabel *l = new QLabel(text, parent);
    l->setFont(sized(l->font(), 14));
    l->setStyleSheet("color: #d3d5da; padding: 2px;");
    l->setWordWrap(true);
    return l;
}

QWidget *labelled(const QString &text, QWidget *control, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    row->setFixedHeight(ROW);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(4, 0, 0, 0);
    l->setSpacing(4);
    QLabel *label = new QLabel(text, row);
    label->setFont(sized(label->font(), 17));
    label->setStyleSheet("color: white;");
    label->setFixedWidth(96);
    l->addWidget(label);
    l->addWidget(control, 1);
    return row;
}

KisCanvas2 *canvasOf(KisViewManager *vm) { return vm ? vm->canvasBase() : nullptr; }

QList<KoShape *> selectedShapes(KisViewManager *vm)
{
    KisCanvas2 *canvas = canvasOf(vm);
    if (!canvas) return {};
    KoSelection *selection = canvas->selectedShapesProxy()->selection();
    return selection ? selection->selectedEditableShapes() : QList<KoShape *>();
}

/// Pixels per point of the picture: shapes are sized in points.
qreal pxPerPt(KisViewManager *vm)
{
    KisImageSP image = vm->image().toStrongRef();
    return image && image->xRes() > 0 ? image->xRes() : 1.0;
}

// ---- the shapes we add

enum Addable { RoundBubble, CloudBubble, SpikyBubble, ThinArrow, ThickArrow };

/// A point on an ellipse, at a Qt angle (degrees, anticlockwise from 3 o'clock).
QPointF onEllipse(const QPointF &c, qreal a, qreal b, qreal deg, qreal scale = 1.0)
{
    const qreal r = qDegreesToRadians(deg);
    return c + QPointF(a * scale * qCos(r), -b * scale * qSin(r));
}

/**
 * The outline of one of our shapes around c, a and b being the half width and height of
 * the bubble's body. Bubbles get a tail towards the bottom left whose tip is a single
 * point, so the point tool can drag it.
 */
QPainterPath shapePath(Addable kind, const QPointF &c, qreal a, qreal b)
{
    QPainterPath path;
    const qreal tailDeg = 240;
    const QPointF tip = onEllipse(c, a, b, tailDeg, 1.6);
    switch (kind) {
    case RoundBubble: {
        const qreal half = 10;
        const QRectF rect(c.x() - a, c.y() - b, 2 * a, 2 * b);
        path.arcMoveTo(rect, tailDeg + half);
        path.arcTo(rect, tailDeg + half, 360 - 2 * half);
        path.lineTo(tip);
        path.closeSubpath();
        break;
    }
    case CloudBubble: {
        const qreal half = 9;
        const int bumps = 11;
        const qreal step = (360 - 2 * half) / bumps;
        qreal deg = tailDeg + half;
        path.moveTo(onEllipse(c, a, b, deg));
        for (int i = 0; i < bumps; ++i) {
            const qreal next = deg + step;
            path.cubicTo(onEllipse(c, a, b, deg + step * 0.1, 1.3), onEllipse(c, a, b, next - step * 0.1, 1.3), onEllipse(c, a, b, next));
            deg = next;
        }
        path.lineTo(tip);
        path.closeSubpath();
        break;
    }
    case SpikyBubble: {
        const qreal half = 8;
        const int spikes = 16;
        const qreal step = (360 - 2 * half) / spikes;
        qreal deg = tailDeg + half;
        path.moveTo(onEllipse(c, a, b, deg, 0.92));
        for (int i = 0; i < spikes; ++i) {
            path.lineTo(onEllipse(c, a, b, deg + step / 2, i % 2 ? 1.12 : 1.22));
            deg += step;
            path.lineTo(onEllipse(c, a, b, deg, 0.92));
        }
        path.lineTo(onEllipse(c, a, b, tailDeg, 1.75));
        path.closeSubpath();
        break;
    }
    case ThinArrow: {
        const QPointF from = c + QPointF(-a, b * 0.6);
        const QPointF to = c + QPointF(a, -b * 0.6);
        const QLineF shaft(to, from);
        const qreal head = qMin(a, b) * 0.5;
        QLineF side1 = QLineF::fromPolar(head, shaft.angle() + 28).translated(to);
        QLineF side2 = QLineF::fromPolar(head, shaft.angle() - 28).translated(to);
        path.moveTo(from);
        path.lineTo(to);
        path.moveTo(side1.p2());
        path.lineTo(to);
        path.lineTo(side2.p2());
        break;
    }
    case ThickArrow: {
        const qreal t = b * 0.28, hw = b * 0.7, hl = a * 0.55;
        const QPolygonF poly({c + QPointF(-a, -t), c + QPointF(a - hl, -t), c + QPointF(a - hl, -hw), c + QPointF(a, 0),
                              c + QPointF(a - hl, hw), c + QPointF(a - hl, t), c + QPointF(-a, t)});
        path.addPolygon(poly);
        path.closeSubpath();
        break;
    }
    }
    return path;
}

/// The middle and the size of what's on screen, in points, inside the picture.
QRectF visibleDocRect(KisViewManager *vm)
{
    KisImageSP image = vm->image().toStrongRef();
    KisCanvas2 *canvas = canvasOf(vm);
    if (!image || !canvas) return QRectF();
    QRectF px = canvas->coordinatesConverter()->widgetToImage(QRectF(canvas->canvasWidget()->rect()));
    px = px.intersected(QRectF(image->bounds()));
    if (px.isEmpty()) px = QRectF(image->bounds());
    return image->pixelToDocument(px);
}

/// Puts shape on the current vector layer (adding one first if needed), selected for
/// the move tool.
void addToVectorLayer(KisViewManager *vm, KoShape *shape, const KUndo2MagicString &name, std::function<void()> after)
{
    KisCanvas2 *canvas = canvasOf(vm);
    if (!canvas) {
        delete shape;
        return;
    }
    KUndo2Command *command = new KUndo2Command(name);
    KoShapeContainer *parent = canvas->shapeController()->documentBase()->createParentForShapes({shape}, false, command);
    canvas->shapeController()->addShape(shape, parent, command);
    canvas->addCommand(command);

    QPointer<KisCanvas2> guard(canvas);
    QTimer::singleShot(200, vm, [guard, shape, after]() {
        if (!guard) return;
        KoSelection *selection = guard->selectedShapesProxy()->selection();
        if (selection) {
            selection->deselectAll();
            selection->select(shape);
        }
        KoToolManager::instance()->switchToolRequested(SELECT_TOOL);
        if (after) after();
    });
}

void addShape(KisViewManager *vm, Addable kind, std::function<void()> after)
{
    const QRectF view = visibleDocRect(vm);
    if (view.isEmpty()) return;
    const qreal s = qMin(view.width(), view.height());
    const bool bubble = kind == RoundBubble || kind == CloudBubble || kind == SpikyBubble;
    const qreal a = s * (bubble ? 0.26 : 0.3);
    const qreal b = s * (bubble ? 0.17 : 0.18);
    // A little above the middle, so the tail and the bottom of the bubble show.
    const QPointF c = view.center() - QPointF(0, bubble ? s * 0.06 : 0);

    KoPathShape *shape = KoPathShape::createShapeFromPainterPath(shapePath(kind, c, a, b));
    if (!shape) return;
    shape->normalize();
    const QColor ink = vm->canvasResourceProvider()->fgColor().toQColor();
    // About 12 px on a 2048 px canvas, and never under 2 px.
    const qreal width = qMax(s * 0.006, 2.0 / pxPerPt(vm));
    if (bubble) {
        KoShapeStrokeSP stroke(new KoShapeStroke(width, Qt::black));
        stroke->setJoinStyle(kind == SpikyBubble ? Qt::MiterJoin : Qt::RoundJoin);
        shape->setStroke(stroke);
        shape->setBackground(QSharedPointer<KoColorBackground>(new KoColorBackground(Qt::white)));
    } else if (kind == ThinArrow) {
        KoShapeStrokeSP stroke(new KoShapeStroke(width * 1.5, ink));
        stroke->setJoinStyle(Qt::RoundJoin);
        stroke->setCapStyle(Qt::RoundCap);
        shape->setStroke(stroke);
    } else {
        shape->setStroke(KoShapeStrokeModelSP());
        shape->setBackground(QSharedPointer<KoColorBackground>(new KoColorBackground(ink)));
    }
    const QString names[] = {i18n("Round bubble"), i18n("Cloud bubble"), i18n("Spiky bubble"), i18n("Arrow"), i18n("Thick arrow")};
    shape->setName(names[kind]);
    addToVectorLayer(vm, shape, kundo2_i18n("Add a shape"), after);
}

/**
 * Puts the saved outline, fill and corner settings in the active shape tool's options,
 * which pass them to the tool. Only for the active tool: Krita's tools open their
 * settings when activated, and making their options earlier crashes.
 */
void syncActiveToolOptions(KisViewManager *vm)
{
    KisCanvas2 *canvas = canvasOf(vm);
    const QString id = KoToolManager::instance()->activeToolId();
    KoToolBase *tool = canvas ? KoToolManager::instance()->toolById(canvas, id) : nullptr;
    if (!tool || !KisTouchShapePanel::isShapeTool(id)) return;
    KConfigGroup cfg = KSharedConfig::openConfig()->group(id);
    for (const QPointer<QWidget> &w : tool->optionWidgets()) {
        if (!w) continue;
        if (QComboBox *combo = w->findChild<QComboBox *>("cmbOutline")) {
            const int i = cfg.readEntry("outlineType", 1);
            if (i < combo->count()) combo->setCurrentIndex(i);
        }
        if (QComboBox *combo = w->findChild<QComboBox *>("cmbFill")) {
            const int i = cfg.readEntry("fillType", 0);
            if (i < combo->count()) combo->setCurrentIndex(i);
        }
        if (id == RECT_TOOL) {
            const int radius = cfg.readEntry("roundCornersX", 0);
            QSpinBox *x = w->findChild<QSpinBox *>("intRoundCornersX");
            QSpinBox *y = w->findChild<QSpinBox *>("intRoundCornersY");
            if (x && y) {
                x->setMaximum(qMax(x->maximum(), radius));
                y->setMaximum(qMax(y->maximum(), radius));
                x->setValue(radius);
                y->setValue(radius);
            }
        }
    }
    if (id == RECT_TOOL) {
        const int radius = cfg.readEntry("roundCornersX", 0);
        QMetaObject::invokeMethod(tool, "roundCornersChanged", Q_ARG(int, radius), Q_ARG(int, radius));
    }
}

/// A grid of icon tiles.
class TileGrid : public QWidget
{
public:
    struct Tile {
        QString key;
        QString icon;
        QString label;
    };
    std::function<void(const QString &)> chosen;
    std::function<bool(const QString &)> isOpen;
    QList<TouchButton *> buttons;

    TileGrid(const QList<Tile> &tiles, QWidget *parent) : QWidget(parent)
    {
        QGridLayout *grid = new QGridLayout(this);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(4);
        for (int i = 0; i < tiles.size(); ++i) {
            const Tile t = tiles[i];
            TouchButton *b = new TouchButton(this, TouchButton::Tile, t.icon, t.label);
            b->setMinimumSize(72, 76);
            b->setProperty("key", t.key);
            connect(b, &QAbstractButton::clicked, this, [this, t]() { if (chosen) chosen(t.key); });
            grid->addWidget(b, i / 4, i % 4);
            buttons << b;
        }
    }

    void refresh()
    {
        for (TouchButton *b : buttons) b->setOpen(isOpen && isOpen(b->property("key").toString()));
    }
};

QWidget *backRow(QWidget *parent, std::function<void()> *back)
{
    ChoiceRow *tabs = new ChoiceRow(parent);
    tabs->options = QStringList() << i18n("‹ Tools");
    tabs->momentary = true;
    tabs->chosen = [back](int) { if (*back) (*back)(); };
    QWidget *row = new QWidget(parent);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(8, 0, 8, 0);
    l->addWidget(tabs);
    l->addStretch(1);
    tabs->setFixedWidth(130);
    return row;
}

} // namespace

// ================= helpers

namespace MuscariaShapes {

void applyDefaultsOnce()
{
    KisConfig cfg(true);
    if (cfg.readEntry<bool>("MuscariaShapeDefaults", false)) return;
    KisConfig(false).writeEntry<bool>("MuscariaShapeDefaults", true);
    KConfigGroup misc = KSharedConfig::openConfig()->group("Misc");
    misc.writeEntry("HandleRadius", 9);
    misc.writeEntry("GrabSensitivity", 24);
    // Shapes start as an outline in the brush colour.
    for (const QString &tool : {RECT_TOOL, ELLIPSE_TOOL, POLYGON_TOOL, BEZIER_TOOL}) {
        KConfigGroup g = KSharedConfig::openConfig()->group(tool);
        g.writeEntry("outlineType", 1);
        g.writeEntry("fillType", 0);
    }
    KSharedConfig::openConfig()->sync();
}

void applyHandleSize(KisViewManager *vm)
{
    KisCanvas2 *canvas = canvasOf(vm);
    if (!canvas) return;
    KConfigGroup misc = KSharedConfig::openConfig()->group("Misc");
    canvas->resourceManager()->setHandleRadius(misc.readEntry("HandleRadius", 9));
    if (KoDocumentResourceManager *doc = canvas->shapeController()->resourceManager()) {
        doc->setGrabSensitivity(misc.readEntry("GrabSensitivity", 24));
    }
}

bool deleteSelectedShapes(KisViewManager *vm)
{
    KisCanvas2 *canvas = canvasOf(vm);
    const QList<KoShape *> shapes = selectedShapes(vm);
    if (!canvas || shapes.isEmpty()) return false;
    canvas->addCommand(canvas->shapeController()->removeShapes(shapes));
    return true;
}

bool onVectorLayer(KisViewManager *vm)
{
    KisNodeSP node = vm ? vm->nodeManager()->activeNode() : KisNodeSP();
    return node && node->inherits("KisShapeLayer");
}

} // namespace MuscariaShapes

// ================= Shapes panel (8b)

struct KisTouchShapePanel::Private
{
    KisViewManager *vm {nullptr};
    TileGrid *draw {nullptr};
    TileGrid *add {nullptr};
    ChoiceRow *style {nullptr};
};

bool KisTouchShapePanel::isShapeTool(const QString &toolId)
{
    return QStringList({RECT_TOOL, ELLIPSE_TOOL, LINE_TOOL, POLYLINE_TOOL, POLYGON_TOOL, BEZIER_TOOL}).contains(toolId);
}

KisTouchShapePanel::KisTouchShapePanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(backRow(this, &back));

    layout->addWidget(heading(i18n("Draw"), this));
    d->draw = new TileGrid({{RECT_TOOL, "rect", i18n("Rectangle")},
                            {"rounded", "roundrect", i18n("Rounded")},
                            {ELLIPSE_TOOL, "ellipse", i18n("Ellipse")},
                            {LINE_TOOL, "line", i18n("Line")},
                            {POLYLINE_TOOL, "polyline", i18n("Polyline")},
                            {POLYGON_TOOL, "polygon", i18n("Polygon")},
                            {BEZIER_TOOL, "bezier", i18n("Curve")}},
                           this);
    d->draw->isOpen = [](const QString &key) {
        const QString active = KoToolManager::instance()->activeToolId();
        const bool rounded = KSharedConfig::openConfig()->group(RECT_TOOL).readEntry("roundCornersX", 0) > 0;
        if (key == "rounded") return active == RECT_TOOL && rounded;
        if (key == RECT_TOOL) return active == RECT_TOOL && !rounded;
        return active == key;
    };
    d->draw->chosen = [this](const QString &key) {
        QString tool = key;
        if (key == "rounded" || key == RECT_TOOL) {
            tool = RECT_TOOL;
            int radius = 0;
            if (key == "rounded") {
                KisImageSP image = d->vm->image().toStrongRef();
                radius = image ? qMax(8, qMin(image->width(), image->height()) / 25) : 40;
            }
            KConfigGroup cfg = KSharedConfig::openConfig()->group(RECT_TOOL);
            cfg.writeEntry("roundCornersX", radius);
            cfg.writeEntry("roundCornersY", radius);
        }
        KoToolManager::instance()->switchToolRequested(tool);
        KisViewManager *vm = d->vm;
        QTimer::singleShot(300, vm, [vm]() { syncActiveToolOptions(vm); });
        if (tool == POLYLINE_TOOL || tool == POLYGON_TOOL || tool == BEZIER_TOOL) {
            if (message) message(i18n("Tap the points, then Done."));
        }
        if (closePanel) closePanel();
    };
    layout->addWidget(d->draw);

    d->style = new ChoiceRow(this);
    d->style->options = QStringList() << i18n("Outline") << i18n("Filled") << i18n("Both");
    d->style->current = []() {
        KConfigGroup g = KSharedConfig::openConfig()->group(RECT_TOOL);
        const bool outline = g.readEntry("outlineType", 1) != 0;
        const bool filled = g.readEntry("fillType", 0) != 0;
        return outline && filled ? 2 : filled ? 1 : 0;
    };
    d->style->chosen = [this](int i) {
        const int outline = i == 1 ? 0 : 1;
        const int fill = i == 0 ? 0 : 1; // the brush colour
        for (const QString &tool : {RECT_TOOL, ELLIPSE_TOOL, POLYGON_TOOL, BEZIER_TOOL}) {
            KConfigGroup g = KSharedConfig::openConfig()->group(tool);
            g.writeEntry("outlineType", outline);
            g.writeEntry("fillType", fill);
        }
        syncActiveToolOptions(d->vm);
        d->style->update();
    };
    layout->addWidget(labelled(i18n("Style"), d->style, this));

    layout->addWidget(heading(i18n("Add"), this));
    d->add = new TileGrid({{"round", "bubble", i18n("Bubble")},
                           {"cloud", "cloud", i18n("Cloud")},
                           {"spiky", "spiky", i18n("Spiky")},
                           {"arrow", "arrow", i18n("Arrow")},
                           {"thick", "thickarrow", i18n("Thick arrow")}},
                          this);
    d->add->chosen = [this](const QString &key) {
        const Addable kind = key == "round" ? RoundBubble : key == "cloud" ? CloudBubble : key == "spiky" ? SpikyBubble
                           : key == "arrow" ? ThinArrow : ThickArrow;
        const bool bubble = kind == RoundBubble || kind == CloudBubble || kind == SpikyBubble;
        auto after = [this, bubble]() {
            if (message) {
                message(bubble ? i18n("Drag to move, corners to size. Points drags the tail; Text adds words.")
                               : i18n("Drag to move, corners to size and turn."));
            }
        };
        MuscariaShapes::applyHandleSize(d->vm);
        addShape(d->vm, kind, after);
        if (closePanel) closePanel();
    };
    layout->addWidget(d->add);
    layout->addWidget(note(i18n("Bubbles and arrows go on a vector layer, so they stay editable."), this));
    layout->addStretch(1);
}

KisTouchShapePanel::~KisTouchShapePanel()
{
    delete d;
}

void KisTouchShapePanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    d->draw->refresh();
    d->style->update();
}

// ================= Vector panel (8a)

struct KisTouchVectorPanel::Private
{
    KisViewManager *vm {nullptr};
    ChoiceRow *tool {nullptr};
    TouchSlider *width {nullptr};
    QWidget *addLayerRow {nullptr};
    qreal dragWidth {-1};
};

bool KisTouchVectorPanel::isVectorTool(const QString &toolId)
{
    return toolId == PENCIL_TOOL || toolId == SELECT_TOOL || toolId == POINTS_TOOL;
}

KisTouchVectorPanel::KisTouchVectorPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(backRow(this, &back));

    // Shown when the current layer isn't a vector layer.
    d->addLayerRow = new QWidget(this);
    {
        QVBoxLayout *l = new QVBoxLayout(d->addLayerRow);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(note(i18n("Vector lines and shapes need a vector layer."), d->addLayerRow));
        ChoiceRow *add = new ChoiceRow(d->addLayerRow);
        add->momentary = true;
        add->options = QStringList() << i18n("Add a vector layer");
        add->chosen = [this](int) {
            if (trigger) trigger("add_new_shape_layer");
            QTimer::singleShot(150, this, [this]() { if (isVisible()) showEvent(nullptr); });
        };
        l->addWidget(add);
    }
    layout->addWidget(d->addLayerRow);

    d->tool = new ChoiceRow(this);
    d->tool->options = QStringList() << i18n("Draw") << i18n("Select") << i18n("Points");
    d->tool->current = []() {
        const QString active = KoToolManager::instance()->activeToolId();
        return active == PENCIL_TOOL ? 0 : active == SELECT_TOOL ? 1 : active == POINTS_TOOL ? 2 : -1;
    };
    d->tool->chosen = [this](int i) {
        MuscariaShapes::applyHandleSize(d->vm);
        KoToolManager::instance()->switchToolRequested(i == 0 ? PENCIL_TOOL : i == 1 ? SELECT_TOOL : POINTS_TOOL);
        if (closePanel) closePanel();
    };
    layout->addWidget(labelled(i18n("Tool"), d->tool, this));

    // The width of the chosen shapes' lines, and of new lines (the brush size).
    d->width = new TouchSlider(this);
    d->width->setFixedHeight(ROW);
    d->width->value = [this]() -> qreal {
        if (d->dragWidth >= 0) return d->dragWidth;
        for (KoShape *shape : selectedShapes(d->vm)) {
            if (KoShapeStrokeSP s = qSharedPointerDynamicCast<KoShapeStroke>(shape->stroke())) return s->lineWidth() * pxPerPt(d->vm);
        }
        return d->vm->canvasResourceProvider()->resourceManager()->resource(KoCanvasResource::Size).toReal();
    };
    d->width->setValue = [this](qreal v) {
        d->dragWidth = qBound(1.0, v, 200.0);
        d->width->update();
    };
    d->width->released = [this]() {
        if (d->dragWidth < 0) return;
        const qreal px = d->dragWidth;
        d->dragWidth = -1;
        d->vm->canvasResourceProvider()->resourceManager()->setResource(KoCanvasResource::Size, px);
        const QList<KoShape *> shapes = selectedShapes(d->vm);
        KisCanvas2 *canvas = canvasOf(d->vm);
        if (!shapes.isEmpty() && canvas) {
            QList<KoShapeStrokeModelSP> strokes;
            const QColor ink = d->vm->canvasResourceProvider()->fgColor().toQColor();
            for (KoShape *shape : shapes) {
                KoShapeStrokeSP old = qSharedPointerDynamicCast<KoShapeStroke>(shape->stroke());
                KoShapeStrokeSP s(old ? new KoShapeStroke(*old) : new KoShapeStroke(1, ink));
                s->setLineWidth(px / pxPerPt(d->vm));
                strokes << s;
            }
            canvas->addCommand(new KoShapeStrokeCommand(shapes, strokes));
        }
        d->width->update();
    };
    d->width->toT = [](qreal v) { return qSqrt((v - 1) / 199.0); };
    d->width->fromT = [](qreal t) { return 1 + t * t * 199.0; };
    d->width->step = [](qreal v, int dir) { return v + dir; };
    d->width->format = [](qreal v) -> QString { return QString::number(qRound(v)) + " px"; };
    layout->addWidget(labelled(i18n("Width"), d->width, this));

    ChoiceRow *colour = new ChoiceRow(this);
    colour->momentary = true;
    colour->options = QStringList() << i18n("Line") << i18n("Fill") << i18n("No fill");
    colour->chosen = [this](int i) {
        const QList<KoShape *> shapes = selectedShapes(d->vm);
        KisCanvas2 *canvas = canvasOf(d->vm);
        if (shapes.isEmpty() || !canvas) return;
        const QColor ink = d->vm->canvasResourceProvider()->fgColor().toQColor();
        if (i == 0) {
            QList<KoShapeStrokeModelSP> strokes;
            for (KoShape *shape : shapes) {
                KoShapeStrokeSP old = qSharedPointerDynamicCast<KoShapeStroke>(shape->stroke());
                KoShapeStrokeSP s(old ? new KoShapeStroke(*old) : new KoShapeStroke(qMax(0.5, d->width->value() / pxPerPt(d->vm)), ink));
                s->setColor(ink);
                strokes << s;
            }
            canvas->addCommand(new KoShapeStrokeCommand(shapes, strokes));
        } else {
            QSharedPointer<KoShapeBackground> fill;
            if (i == 1) fill.reset(new KoColorBackground(ink));
            canvas->addCommand(new KoShapeBackgroundCommand(shapes, fill));
        }
    };
    layout->addWidget(labelled(i18n("Colour"), colour, this));
    layout->addWidget(note(i18n("Line, Fill and the width change the chosen shapes; Line and Fill use the brush colour."), this));

    ChoiceRow *edit = new ChoiceRow(this);
    edit->momentary = true;
    edit->options = QStringList() << i18n("Delete chosen");
    edit->chosen = [this](int) { MuscariaShapes::deleteSelectedShapes(d->vm); };
    layout->addWidget(labelled(QString(), edit, this));
    layout->addStretch(1);
}

KisTouchVectorPanel::~KisTouchVectorPanel()
{
    delete d;
}

void KisTouchVectorPanel::showEvent(QShowEvent *e)
{
    if (e) QWidget::showEvent(e);
    d->addLayerRow->setVisible(!MuscariaShapes::onVectorLayer(d->vm));
    d->tool->update();
    d->width->update();
}
