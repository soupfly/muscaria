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
#include <QStackedWidget>
#include <QPainter>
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

#include "KisTouchColorPanel.h"
#include "KisTouchShapeTool.h"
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
    QStackedWidget *pages {nullptr};
    ChoiceRow *tabs {nullptr};
    QList<QWidget *> refreshers;
    KisTouchColorPanel *colour {nullptr};
    int lastTab {0};
};

bool KisTouchShapePanel::isShapeTool(const QString &toolId)
{
    return toolId == QLatin1String(MuscariaShapes::TOOL_ID)
        || QStringList({RECT_TOOL, ELLIPSE_TOOL, LINE_TOOL, POLYLINE_TOOL, POLYGON_TOOL, BEZIER_TOOL}).contains(toolId);
}

namespace {

/// A round sample of the fill colour.
class FillSwatch : public QWidget
{
public:
    explicit FillSwatch(QWidget *parent) : QWidget(parent) { setFixedSize(40, 40); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(MuscariaShapes::fillColour());
        p.drawEllipse(QRectF(rect()).adjusted(4, 4, -4, -4));
    }
};

TouchSlider *slider(QWidget *parent, qreal lo, qreal hi, qreal stepBy, std::function<qreal()> get,
                    std::function<void(qreal)> set, std::function<QString(qreal)> format)
{
    TouchSlider *s = new TouchSlider(parent);
    s->setFixedHeight(ROW);
    s->value = get;
    s->setValue = [s, set, lo, hi](qreal v) {
        set(qBound(lo, v, hi));
        s->update();
    };
    s->toT = [lo, hi](qreal v) { return (v - lo) / (hi - lo); };
    s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
    s->step = [stepBy](qreal v, int dir) { return v + dir * stepBy; };
    s->format = format;
    return s;
}

} // namespace

KisTouchShapePanel::KisTouchShapePanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    using namespace MuscariaShapes;
    d->vm = viewManager;
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(backRow(this, &back));

    d->tabs = new ChoiceRow(this);
    d->tabs->options = QStringList() << i18n("Draw") << i18n("Settings") << i18n("Smart") << i18n("Bubbles");
    d->tabs->current = [this]() { return qMin(d->pages->currentIndex(), 3); };
    d->tabs->chosen = [this](int i) {
        d->pages->setCurrentIndex(i);
        d->lastTab = i;
        d->tabs->update();
    };
    QWidget *tabRow = new QWidget(this);
    QHBoxLayout *tl = new QHBoxLayout(tabRow);
    tl->setContentsMargins(8, 0, 8, 0);
    tl->addWidget(d->tabs);
    layout->addWidget(tabRow);

    d->pages = new QStackedWidget(this);
    layout->addWidget(d->pages, 1);

    // ---- Draw: the shapes, as in ibis Paint X's Shape window (9a, 9b)
    QWidget *drawPage = new QWidget(d->pages);
    {
        QVBoxLayout *l = new QVBoxLayout(drawPage);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        QList<TileGrid::Tile> tiles;
        tiles << TileGrid::Tile{"off", "brush", i18n("Off")};
        for (int k = 0; k < KindCount; ++k) {
            tiles << TileGrid::Tile{kindKey(Kind(k)), kindIcon(Kind(k)), kindName(Kind(k))};
        }
        d->draw = new TileGrid(tiles, drawPage);
        d->draw->isOpen = [](const QString &key) {
            const bool ours = KoToolManager::instance()->activeToolId() == QLatin1String(TOOL_ID);
            if (key == "off") return !ours;
            return ours && kindKey(currentKind()) == key;
        };
        d->draw->chosen = [this](const QString &key) {
            if (key == "off") {
                KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
            } else {
                for (int k = 0; k < KindCount; ++k) {
                    if (kindKey(Kind(k)) == key) setCurrentKind(Kind(k));
                }
                MuscariaShapes::applyHandleSize(d->vm);
                KoToolManager::instance()->switchToolRequested(TOOL_ID);
                if (message) {
                    message(byPoints(currentKind()) ? i18n("Tap the points, then Done.")
                                                    : i18n("Drag to draw the shape."));
                }
            }
            d->draw->refresh();
            if (shapeChosen) shapeChosen();
            if (closePanel) closePanel();
        };
        l->addWidget(d->draw);
        l->addWidget(note(i18n("A shape stays live after drawing: Edit shape changes it, ✓ puts it down."), drawPage));
        l->addStretch(1);
    }
    d->pages->addWidget(drawPage);

    // ---- Settings (9f)
    QWidget *setPage = new QWidget(d->pages);
    {
        QVBoxLayout *l = new QVBoxLayout(setPage);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        ChoiceRow *line = new ChoiceRow(setPage);
        line->options = QStringList() << i18n("By brush") << i18n("Plain");
        line->current = []() { return lineByBrush() ? 0 : 1; };
        line->chosen = [line](int i) { setLineByBrush(i == 0); line->update(); };
        l->addWidget(labelled(i18n("Line"), line, setPage));
        d->refreshers << line;

        ChoiceRow *fill = new ChoiceRow(setPage);
        fill->options = QStringList() << i18n("Off") << i18n("Brush colour") << i18n("Chosen");
        fill->current = []() { return int(fillMode()); };
        fill->chosen = [fill](int i) { setFillMode(FillMode(i)); fill->update(); };
        l->addWidget(labelled(i18n("Fill"), fill, setPage));
        d->refreshers << fill;

        QWidget *colourRow = new QWidget(setPage);
        QHBoxLayout *cl = new QHBoxLayout(colourRow);
        cl->setContentsMargins(0, 0, 0, 0);
        cl->setSpacing(4);
        FillSwatch *swatch = new FillSwatch(colourRow);
        cl->addWidget(swatch);
        ChoiceRow *choose = new ChoiceRow(colourRow);
        choose->momentary = true;
        choose->options = QStringList() << i18n("Choose the fill colour");
        choose->chosen = [this, fill](int) {
            d->colour->open(fillColour());
            d->pages->setCurrentIndex(4);
            if (fillMode() != FillChosenColour) {
                setFillMode(FillChosenColour);
                fill->update();
            }
        };
        cl->addWidget(choose, 1);
        l->addWidget(labelled(i18n("Colour"), colourRow, setPage));
        d->refreshers << swatch;

        TouchSlider *corners = slider(setPage, 3, 12, 1, []() -> qreal { return polygonCorners(); },
                                      [](qreal v) { setPolygonCorners(qRound(v)); },
                                      [](qreal v) { return QString::number(qRound(v)); });
        l->addWidget(labelled(i18n("Corners"), corners, setPage));
        d->refreshers << corners;
        l->addWidget(note(i18n("Size and opacity come from the brush; opacity 0 with Fill gives a shape with no outline. Corners is for Regular polygon."), setPage));
        l->addStretch(1);
    }
    d->pages->addWidget(setPage);

    // ---- Smart shape (9h)
    QWidget *smartPage = new QWidget(d->pages);
    {
        QVBoxLayout *l = new QVBoxLayout(smartPage);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        ChoiceRow *on = new ChoiceRow(smartPage);
        on->options = QStringList() << i18n("Off") << i18n("On");
        on->current = []() { return smartShape() ? 1 : 0; };
        on->chosen = [on](int i) { setSmartShape(i == 1); on->update(); };
        l->addWidget(labelled(i18n("Smart shape"), on, smartPage));
        d->refreshers << on;
        TouchSlider *hold = slider(smartPage, 0.1, 5.0, 0.1, []() { return smartHoldSeconds(); },
                                   [](qreal v) { setSmartHoldSeconds(v); },
                                   [](qreal v) -> QString { return QString::number(v, 'f', 1) + " s"; });
        l->addWidget(labelled(i18n("Hold"), hold, smartPage));
        d->refreshers << hold;
        TouchSlider *curve = slider(smartPage, 0, 100, 5, []() -> qreal { return smartCurveStrength(); },
                                    [](qreal v) { setSmartCurveStrength(qRound(v)); },
                                    [](qreal v) { return QString::number(qRound(v)); });
        l->addWidget(labelled(i18n("Curves"), curve, smartPage));
        d->refreshers << curve;
        TouchSlider *poly = slider(smartPage, 0, 100, 5, []() -> qreal { return smartPolylineStrength(); },
                                   [](qreal v) { setSmartPolylineStrength(qRound(v)); },
                                   [](qreal v) { return QString::number(qRound(v)); });
        l->addWidget(labelled(i18n("Polylines"), poly, smartPage));
        d->refreshers << poly;
        l->addWidget(note(i18n("With Smart shape on, hold still at the end of a brush stroke: it becomes a line, circle, "
                               "ellipse, rectangle, polygon, curve or polyline. Drag before lifting to turn and size it. "
                               "Curves and Polylines set how much they are smoothed."), smartPage));
        l->addStretch(1);
    }
    d->pages->addWidget(smartPage);

    // ---- Bubbles: placed as vector shapes (8b)
    QWidget *addPage = new QWidget(d->pages);
    {
        QVBoxLayout *l = new QVBoxLayout(addPage);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        d->add = new TileGrid({{"round", "bubble", i18n("Bubble")},
                               {"cloud", "cloud", i18n("Cloud")},
                               {"spiky", "spiky", i18n("Spiky")},
                               {"arrow", "arrow", i18n("Arrow")},
                               {"thick", "thickarrow", i18n("Thick arrow")}},
                              addPage);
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
        l->addWidget(d->add);
        l->addWidget(note(i18n("These go on a vector layer, so they stay editable."), addPage));
        l->addStretch(1);
    }
    d->pages->addWidget(addPage);

    // ---- the fill colour (from Settings)
    QWidget *colourPage = new QWidget(d->pages);
    {
        QVBoxLayout *l = new QVBoxLayout(colourPage);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        ChoiceRow *done = new ChoiceRow(colourPage);
        done->momentary = true;
        done->options = QStringList() << i18n("‹ Settings");
        done->chosen = [this](int) {
            d->colour->remember();
            d->pages->setCurrentIndex(1);
            for (QWidget *w : d->refreshers) w->update();
            d->tabs->update();
        };
        QWidget *row = new QWidget(colourPage);
        QHBoxLayout *rl = new QHBoxLayout(row);
        rl->setContentsMargins(8, 0, 8, 0);
        rl->addWidget(done);
        rl->addStretch(1);
        done->setFixedWidth(150);
        l->addWidget(row);
        d->colour = new KisTouchColorPanel(colourPage);
        d->colour->colorChanged = [](const QColor &c) { setFillColour(c); };
        l->addWidget(d->colour, 1);
    }
    d->pages->addWidget(colourPage);
}

KisTouchShapePanel::~KisTouchShapePanel()
{
    delete d;
}

void KisTouchShapePanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    if (d->pages->currentIndex() > 3) d->pages->setCurrentIndex(1);
    d->draw->refresh();
    for (QWidget *w : d->refreshers) w->update();
    d->tabs->update();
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
