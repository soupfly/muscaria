/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchShapeTool.h"

#include <QPainter>
#include <QPainterPathStroker>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QtMath>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoCanvasBase.h>
#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoColorBackground.h>
#include <KoPathShape.h>
#include <KoPointerEvent.h>
#include <KoShapeController.h>
#include <KoShapeStroke.h>
#include <KoToolManager.h>
#include <KoToolRegistry.h>
#include <KisToolPaintFactoryBase.h>
#include <KisViewManager.h>
#include <canvas/kis_canvas2.h>
#include <canvas/kis_coordinates_converter.h>
#include <kis_cursor.h>
#include <kis_figure_painting_tool_helper.h>
#include <kis_image.h>
#include <kis_node.h>
#include <kis_paint_device.h>
#include <kis_tool_shape.h>

namespace MuscariaShapes {

const char TOOL_ID[] = "MuscariaShapeTool";
std::function<void()> stateChanged;
std::function<void(const QString &)> message;
std::function<void()> undoLastStroke;

namespace {

KConfigGroup settings() { return KSharedConfig::openConfig()->group("MuscariaShapes"); }

const char *const KEYS[KindCount] = {"line", "rect", "rounded", "circle", "ellipse", "regpolygon",
                                     "curve", "polyline", "polygon", "arrow", "bubble"};

QTransform boxTransform(const Geometry &g)
{
    QTransform t;
    t.translate(g.centre.x(), g.centre.y());
    t.rotateRadians(g.angle);
    return t;
}

/// A smooth curve through the points (Catmull-Rom as cubic Béziers).
void smoothThrough(QPainterPath &path, const QVector<QPointF> &p)
{
    path.moveTo(p[0]);
    for (int i = 0; i + 1 < p.size(); ++i) {
        const QPointF p0 = p[qMax(0, i - 1)], p1 = p[i], p2 = p[i + 1], p3 = p[qMin(int(p.size()) - 1, i + 2)];
        path.cubicTo(p1 + (p2 - p0) / 6.0, p2 - (p3 - p1) / 6.0, p2);
    }
}

qreal dist(const QPointF &a, const QPointF &b) { return QLineF(a, b).length(); }

qreal distToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const qreal len2 = QPointF::dotProduct(ab, ab);
    if (len2 <= 1e-9) return dist(p, a);
    const qreal t = qBound(0.0, QPointF::dotProduct(p - a, ab) / len2, 1.0);
    return dist(p, a + t * ab);
}

} // namespace

QString kindKey(Kind kind) { return QString::fromLatin1(KEYS[kind]); }

QString kindIcon(Kind kind)
{
    switch (kind) {
    case Line: return "line";
    case Rectangle: return "rect";
    case Rounded: return "roundrect";
    case Circle: return "circle";
    case Ellipse: return "ellipse";
    case RegularPolygon: return "regpolygon";
    case Curve: return "bezier";
    case Polyline: return "polyline";
    case Polygon: return "polygon";
    case Arrow: return "arrow";
    case Bubble: return "bubble";
    default: return "shape";
    }
}

QString kindName(Kind kind)
{
    switch (kind) {
    case Line: return i18n("Line");
    case Rectangle: return i18n("Rectangle");
    case Rounded: return i18n("Rounded");
    case Circle: return i18n("Circle");
    case Ellipse: return i18n("Ellipse");
    case RegularPolygon: return i18n("Regular polygon");
    case Curve: return i18n("Curve");
    case Polyline: return i18n("Polyline");
    case Polygon: return i18n("Polygon");
    case Arrow: return i18n("Arrow");
    case Bubble: return i18n("Speech bubble");
    default: return QString();
    }
}

bool isClosed(Kind k) { return k == Rectangle || k == Rounded || k == Circle || k == Ellipse || k == RegularPolygon || k == Polygon || k == Bubble; }
bool byPoints(Kind k) { return k == Curve || k == Polyline || k == Polygon; }

Kind currentKind()
{
    const QString key = settings().readEntry("kind", "line");
    for (int i = 0; i < KindCount; ++i) {
        if (key == KEYS[i]) return Kind(i);
    }
    return Line;
}
void setCurrentKind(Kind kind) { settings().writeEntry("kind", kindKey(kind)); }

bool lineByBrush() { return settings().readEntry("lineByBrush", true); }
void setLineByBrush(bool on) { settings().writeEntry("lineByBrush", on); }
FillMode fillMode() { return FillMode(qBound(0, settings().readEntry("fill", 0), 2)); }
void setFillMode(FillMode mode) { settings().writeEntry("fill", int(mode)); }
QColor fillColour() { return settings().readEntry("fillColour", QColor(Qt::white)); }
void setFillColour(const QColor &c) { settings().writeEntry("fillColour", c); }
int polygonCorners() { return qBound(3, settings().readEntry("corners", 5), 12); }
void setPolygonCorners(int n) { settings().writeEntry("corners", qBound(3, n, 12)); }
bool smartShape() { return settings().readEntry("smart", false); }
void setSmartShape(bool on) { settings().writeEntry("smart", on); }
qreal smartHoldSeconds() { return qBound(0.1, settings().readEntry("smartHold", 0.6), 5.0); }
void setSmartHoldSeconds(qreal s) { settings().writeEntry("smartHold", qBound(0.1, s, 5.0)); }
int smartCurveStrength() { return qBound(0, settings().readEntry("smartCurve", 50), 100); }
void setSmartCurveStrength(int v) { settings().writeEntry("smartCurve", qBound(0, v, 100)); }
int smartPolylineStrength() { return qBound(0, settings().readEntry("smartPolyline", 50), 100); }
void setSmartPolylineStrength(int v) { settings().writeEntry("smartPolyline", qBound(0, v, 100)); }

bool Geometry::isBox() const { return !(kind == Line || kind == Arrow || byPoints(kind)); }

QPainterPath Geometry::path() const
{
    QPainterPath path;
    if (kind == Line || kind == Arrow) {
        if (points.size() < 2) return path;
        const QPointF a = points[0], b = points[1];
        path.moveTo(a);
        path.lineTo(b);
        if (kind == Arrow) {
            const qreal len = dist(a, b);
            const qreal head = qMin(len * 0.35, qMax(len * 0.18, 16.0));
            const QLineF back(b, a);
            path.moveTo(QLineF::fromPolar(head, back.angle() + 28).translated(b).p2());
            path.lineTo(b);
            path.lineTo(QLineF::fromPolar(head, back.angle() - 28).translated(b).p2());
        }
        return path;
    }
    if (byPoints(kind)) {
        if (points.isEmpty()) return path;
        if (kind == Curve && points.size() > 2) {
            smoothThrough(path, points);
        } else {
            path.moveTo(points[0]);
            for (int i = 1; i < points.size(); ++i) path.lineTo(points[i]);
            if (kind == Polygon && points.size() > 2) path.closeSubpath();
        }
        return path;
    }
    const qreal a = qMax(0.5, halfW), b = qMax(0.5, halfH);
    const QRectF r(-a, -b, 2 * a, 2 * b);
    QPainterPath local;
    switch (kind) {
    case Rectangle: local.addRect(r); break;
    case Rounded: {
        const qreal radius = qMin(a, b) * 0.35;
        local.addRoundedRect(r, radius, radius);
        break;
    }
    case Circle:
    case Ellipse: local.addEllipse(r); break;
    case RegularPolygon: {
        const int n = qBound(3, corners, 12);
        for (int i = 0; i < n; ++i) {
            const qreal t = -M_PI / 2 + 2 * M_PI * i / n;
            const QPointF p(a * qCos(t), b * qSin(t));
            if (i == 0) local.moveTo(p); else local.lineTo(p);
        }
        local.closeSubpath();
        break;
    }
    case Bubble: {
        const QPointF tip(tail.x() * a, tail.y() * b);
        const qreal deg = qRadiansToDegrees(qAtan2(-tip.y() / b, tip.x() / a));
        const qreal half = 10;
        local.arcMoveTo(r, deg + half);
        local.arcTo(r, deg + half, 360 - 2 * half);
        local.lineTo(tip);
        local.closeSubpath();
        break;
    }
    default: break;
    }
    return boxTransform(*this).map(local);
}

// ================= the tool

namespace {

struct Pending {
    bool set {false};
    Geometry geometry;
    QVector<Geometry> alternatives;
    QString returnTool;
};
Pending s_pending;

const qreal HANDLE_R = 12;   // drawn, in view pixels
const qreal GRAB_R = 34;     // touch distance
const qreal KNOB_GAP = 46;

enum HandleType { NoHandle, PointHandle, CornerHandle, SideHandle, RotateHandle, TailHandle, MoveBody };

struct Handle {
    HandleType type {NoHandle};
    int index {0};
    int sx {0}, sy {0};
    QPointF view;
};

/// Puts the shape down: painted with the brush on a paint layer, a vector shape on a vector layer.
void paintGeometry(KisCanvas2 *canvas, KisNodeSP node, const Geometry &geo)
{
    if (!canvas || !node) return;
    KisImageSP img = canvas->image().toStrongRef();
    if (!img) return;
    const QPainterPath path = geo.path();
    if (path.isEmpty()) return;
    KoCanvasResourceProvider *res = canvas->resourceManager();
    const bool fill = isClosed(geo.kind) && fillMode() != FillOff;
    const KoColor fg = res->foregroundColor();

    if (node->inherits("KisShapeLayer")) {
        QTransform toPt;
        toPt.scale(1.0 / img->xRes(), 1.0 / img->yRes());
        KoPathShape *shape = KoPathShape::createShapeFromPainterPath(toPt.map(path));
        if (!shape) return;
        shape->normalize();
        const qreal opacity = res->resource(KoCanvasResource::Opacity).toReal();
        if (opacity > 0.01) {
            QColor ink = fg.toQColor();
            ink.setAlphaF(qBound(0.0, opacity, 1.0));
            const qreal widthPt = qMax(1.0, res->resource(KoCanvasResource::Size).toReal()) / img->xRes();
            KoShapeStrokeSP stroke(new KoShapeStroke(widthPt, ink));
            stroke->setCapStyle(Qt::RoundCap);
            stroke->setJoinStyle(Qt::RoundJoin);
            shape->setStroke(stroke);
        } else {
            shape->setStroke(KoShapeStrokeModelSP());
        }
        if (fill) {
            const QColor c = fillMode() == FillBrushColour ? fg.toQColor() : fillColour();
            shape->setBackground(QSharedPointer<KoColorBackground>(new KoColorBackground(c)));
        }
        shape->setName(kindName(geo.kind));
        KUndo2Command *cmd = canvas->shapeController()->addShape(shape, nullptr);
        canvas->addCommand(cmd);
        return;
    }
    if (!node->hasEditablePaintDevice()) return;

    using namespace KisToolShapeUtils;
    const bool byBrush = lineByBrush();
    KisFigurePaintingToolHelper helper(kundo2_i18n("Draw a shape"), img, node, res,
                                       byBrush ? StrokeStyleForeground : StrokeStyleNone,
                                       fill ? FillStyleBackgroundColor : FillStyleNone);
    if (fill) {
        // The fill colour goes in as the painter's background colour: this job sets it
        // (on an empty path) without touching the user's own background colour.
        const QColor c = fillMode() == FillBrushColour ? fg.toQColor() : fillColour();
        const KoColor kc(c, node->paintDevice()->colorSpace());
        helper.paintPainterPathQPenFill(QPainterPath(), QPen(Qt::NoPen), kc);
    }
    helper.paintPainterPath(path);
    if (!byBrush) {
        const qreal size = qMax(1.0, res->resource(KoCanvasResource::Size).toReal());
        helper.paintPainterPathQPen(path, QPen(Qt::black, size, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin), fg);
    }
}

class ShapeTool;
QPointer<ShapeTool> s_tool;

class ShapeTool : public KisToolShape
{
public:
    explicit ShapeTool(KoCanvasBase *canvas) : KisToolShape(canvas, KisCursor::crossCursor()) {}

    ~ShapeTool() override
    {
        if (s_tool == this) s_tool = nullptr;
    }

    State state() const { return m_state; }
    bool isEditing() const { return m_editing; }
    QVector<Kind> alternativeKinds() const
    {
        QVector<Kind> kinds;
        if (m_state == Live) {
            for (const Geometry &g : m_alternatives) kinds << g.kind;
        }
        return kinds;
    }

    void setEditingOn(bool on)
    {
        if (m_state != Live) on = false;
        if (on == m_editing) return;
        m_editing = on;
        if (on && message) message(i18n("Drag the handles to change it, inside to move it; ✓ puts it down."));
        repaintShape();
        notify();
    }

    void activate(const QSet<KoShape *> &shapes) override
    {
        KisToolShape::activate(shapes);
        s_tool = this;
        connect(canvas()->resourceManager(), &KoCanvasResourceProvider::canvasResourceChanged, this,
                [this](int, const QVariant &) { if (m_state != Idle) repaintShape(); });
        if (s_pending.set) {
            m_geo = s_pending.geometry;
            m_alternatives = s_pending.alternatives;
            m_returnTool = s_pending.returnTool;
            s_pending = Pending();
            m_state = Live;
            m_editing = false;
            m_node = currentNode();
            repaintShape();
            if (message) message(i18n("Tap Edit shape to change it, or ✓ to put it down."));
        }
        notify();
    }

    void deactivate() override
    {
        // As in ibis Paint X: picking another tool puts the shape down. It is painted just
        // after the switch: while switching, Krita takes away the tool's resources.
        commit(false, true);
        disconnect(canvas()->resourceManager(), &KoCanvasResourceProvider::canvasResourceChanged, this, nullptr);
        if (s_tool == this) s_tool = nullptr;
        KisToolShape::deactivate();
        notify();
    }

    void beginPrimaryAction(KoPointerEvent *event) override
    {
        const QPointF p = convertToPixelCoord(event);
        const QPointF v = pixelToView(p);
        m_grab = Handle();
        m_last = p;

        if (m_state == Collecting) {
            const Handle h = handleAt(v);
            if (h.type == PointHandle) {
                m_grab = h;
            } else {
                m_geo.points << p;
                m_grab.type = PointHandle;
                m_grab.index = m_geo.points.size() - 1;
            }
            setMode(KisTool::PAINT_MODE);
            repaintShape();
            return;
        }
        if (m_state == Live) {
            const Handle h = m_editing ? handleAt(v) : Handle();
            if (h.type != NoHandle) {
                m_grab = h;
                if (h.type == RotateHandle) m_angleOffset = m_geo.angle - (angleFromCentre(p) + M_PI / 2);
                setMode(KisTool::PAINT_MODE);
                return;
            }
            // Outside: put this one down and start the next.
            commit(false);
        }

        if (nodePaintAbility() == UNPAINTABLE || !nodeEditable()) {
            event->ignore();
            return;
        }
        m_node = currentNode();
        m_alternatives.clear();
        m_returnTool.clear();
        m_geo = Geometry();
        m_geo.kind = currentKind();
        m_geo.corners = polygonCorners();
        if (byPoints(m_geo.kind)) {
            m_state = Collecting;
            m_geo.points << p;
            m_grab.type = PointHandle;
            m_grab.index = 0;
            if (message) message(i18n("Tap the points, then Done."));
        } else {
            m_state = Idle;
            m_creating = true;
            m_start = p;
            updateDrag(p);
        }
        setMode(KisTool::PAINT_MODE);
        repaintShape();
        notify();
    }

    void continuePrimaryAction(KoPointerEvent *event) override
    {
        const QPointF p = convertToPixelCoord(event);
        if (m_creating) {
            updateDrag(p);
        } else if (m_grab.type != NoHandle) {
            dragHandle(p);
        }
        m_last = p;
        repaintShape();
    }

    void endPrimaryAction(KoPointerEvent *event) override
    {
        Q_UNUSED(event);
        setMode(KisTool::HOVER_MODE);
        if (m_creating) {
            m_creating = false;
            const QRectF view = pixelToView(m_geo.path().boundingRect());
            if (qMax(view.width(), view.height()) < 8) {
                m_state = Idle; // a tap: nothing
            } else {
                m_state = Live;
                m_editing = false;
                if (message) message(i18n("Tap Edit shape to change it, or ✓ to put it down."));
            }
            repaintShape();
            notify();
        }
        m_grab = Handle();
    }

    void beginPrimaryDoubleClickAction(KoPointerEvent *event) override { beginPrimaryAction(event); }

    /**
     * Krita asks the active tool to end its stroke whenever any stroke starts, the image is
     * locked or saved (autosave too), so neither request may put a live shape down or throw
     * it away: only Done and Cancel in the shell's bar do (finishLive, cancelLive).
     */
    void requestStrokeEnd() override {}
    void requestStrokeCancellation() override {}

    void finishPoints()
    {
        if (m_state == Collecting) {
            if (m_geo.points.size() >= 2) {
                m_state = Live;
                m_editing = false;
                if (message) message(i18n("Tap Edit shape to change it, or ✓ to put it down."));
            } else {
                m_state = Idle;
            }
            repaintShape();
            notify();
        } else if (m_state == Live) {
            commit(true);
        }
    }

    void commit(bool returnToTool, bool deferred = false)
    {
        if (m_state == Collecting) m_state = m_geo.points.size() >= 2 ? Live : Idle;
        if (m_state != Live) {
            cancel(returnToTool);
            return;
        }
        // Idle first: starting the paint stroke makes Krita ask the active tool to end its
        // stroke (requestStrokeEnd), which must not commit the same shape again.
        if (m_committing) return;
        m_committing = true;
        m_state = Idle;
        m_editing = false;
        m_alternatives.clear();
        KisCanvas2 *kc = dynamic_cast<KisCanvas2 *>(canvas());
        KisNodeSP node = m_node ? m_node : currentNode();
        if (deferred) {
            QPointer<KisCanvas2> guard(kc);
            const Geometry g = m_geo;
            QTimer::singleShot(0, [guard, node, g]() { if (guard) paintGeometry(guard, node, g); });
        } else {
            paintGeometry(kc, node, m_geo);
        }
        m_committing = false;
        repaintShape();
        finishedReturn(returnToTool);
        notify();
    }

    void cancel(bool returnToTool)
    {
        m_state = Idle;
        m_editing = false;
        m_creating = false;
        m_alternatives.clear();
        repaintShape();
        finishedReturn(returnToTool);
        notify();
    }

    void swapTo(Kind kind)
    {
        for (int i = 0; i < m_alternatives.size(); ++i) {
            if (m_alternatives[i].kind != kind) continue;
            Geometry old = m_geo;
            m_geo = m_alternatives[i];
            m_alternatives[i] = old;
            repaintShape();
            notify();
            return;
        }
    }

    void paint(QPainter &gc, const KoViewConverter &converter) override
    {
        Q_UNUSED(converter);
        if (m_state == Idle && !m_creating) return;
        gc.save();
        gc.setRenderHint(QPainter::Antialiasing);
        const QPainterPath path = pixelToView(m_geo.path());
        const qreal scale = viewScale();
        KoCanvasResourceProvider *res = canvas()->resourceManager();
        const qreal opacity = qBound(0.0, res->resource(KoCanvasResource::Opacity).toReal(), 1.0);
        if (isClosed(m_geo.kind) && fillMode() != FillOff) {
            QColor fill = fillMode() == FillBrushColour ? res->foregroundColor().toQColor() : fillColour();
            fill.setAlphaF(fill.alphaF() * opacity);
            gc.fillPath(path, fill);
        }
        QColor ink = res->foregroundColor().toQColor();
        ink.setAlphaF(opacity);
        const qreal size = res->resource(KoCanvasResource::Size).toReal();
        gc.strokePath(path, QPen(ink, qMax(1.0, size * scale), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (opacity < 0.05) {
            // An invisible outline still shows where the shape is.
            gc.strokePath(path, QPen(QColor(120, 120, 120, 160), 1, Qt::DashLine));
        }
        if (m_state == Collecting || m_editing) {
            const QList<Handle> hs = handles();
            if (m_geo.isBox()) {
                QPolygonF box;
                for (const QPointF &c : {QPointF(-1, -1), QPointF(1, -1), QPointF(1, 1), QPointF(-1, 1)}) {
                    box << pixelToView(boxTransform(m_geo).map(QPointF(c.x() * m_geo.halfW, c.y() * m_geo.halfH)));
                }
                box << box.first();
                gc.setPen(QPen(QColor(45, 127, 249), 1.5, Qt::DashLine));
                gc.drawPolyline(box);
            }
            for (const Handle &h : hs) {
                if (h.type == RotateHandle) {
                    const QPointF top = pixelToView(boxTransform(m_geo).map(QPointF(0, -m_geo.halfH)));
                    gc.setPen(QPen(QColor(45, 127, 249), 1.5));
                    gc.drawLine(top, h.view);
                }
                gc.setPen(QPen(QColor(45, 127, 249), 2.5));
                gc.setBrush(h.type == RotateHandle ? QColor(45, 127, 249) : (h.type == TailHandle ? QColor(255, 210, 90) : Qt::white));
                gc.drawEllipse(h.view, HANDLE_R, HANDLE_R);
                if (h.type == RotateHandle) {
                    gc.setPen(QPen(Qt::white, 2, Qt::SolidLine, Qt::RoundCap));
                    gc.setBrush(Qt::NoBrush);
                    gc.drawArc(QRectF(h.view - QPointF(6, 6), QSizeF(12, 12)), 30 * 16, 270 * 16);
                }
            }
        }
        gc.restore();
    }

private:
    void notify() { if (stateChanged) stateChanged(); }

    void finishedReturn(bool returnToTool)
    {
        const QString back = m_returnTool;
        m_returnTool.clear();
        if (returnToTool && !back.isEmpty()) {
            QTimer::singleShot(0, [back]() { KoToolManager::instance()->switchToolRequested(back); });
        }
    }

    qreal viewScale() const
    {
        return QLineF(pixelToView(QPointF(0, 0)), pixelToView(QPointF(100, 0))).length() / 100.0;
    }

    qreal angleFromCentre(const QPointF &p) const { return qAtan2(p.y() - m_geo.centre.y(), p.x() - m_geo.centre.x()); }

    void updateDrag(const QPointF &p)
    {
        const Kind k = m_geo.kind;
        if (k == Line || k == Arrow) {
            m_geo.points = {m_start, p};
            return;
        }
        QPointF d = p - m_start;
        if (k == Circle || k == RegularPolygon) {
            const qreal s = qMax(qAbs(d.x()), qAbs(d.y()));
            d = QPointF(d.x() < 0 ? -s : s, d.y() < 0 ? -s : s);
        }
        m_geo.centre = m_start + d / 2;
        m_geo.halfW = qAbs(d.x()) / 2;
        m_geo.halfH = qAbs(d.y()) / 2;
        m_geo.angle = 0;
    }

    QList<Handle> handles() const
    {
        QList<Handle> hs;
        if (!m_geo.isBox()) {
            for (int i = 0; i < m_geo.points.size(); ++i) {
                Handle h;
                h.type = PointHandle;
                h.index = i;
                h.view = pixelToView(m_geo.points[i]);
                hs << h;
            }
            return hs;
        }
        const QTransform t = boxTransform(m_geo);
        const qreal a = m_geo.halfW, b = m_geo.halfH;
        for (int sy = -1; sy <= 1; ++sy) {
            for (int sx = -1; sx <= 1; ++sx) {
                if (sx == 0 && sy == 0) continue;
                const bool corner = sx != 0 && sy != 0;
                if (!corner && m_geo.kind == Circle) continue; // a circle stays round
                if (!corner && m_geo.kind == RegularPolygon) continue;
                Handle h;
                h.type = corner ? CornerHandle : SideHandle;
                h.sx = sx;
                h.sy = sy;
                h.view = pixelToView(t.map(QPointF(sx * a, sy * b)));
                hs << h;
            }
        }
        const QPointF topV = pixelToView(t.map(QPointF(0, -b)));
        const QPointF centreV = pixelToView(m_geo.centre);
        QPointF up = topV - centreV;
        const qreal len = qSqrt(QPointF::dotProduct(up, up));
        up = len > 1e-6 ? up / len : QPointF(0, -1);
        Handle rot;
        rot.type = RotateHandle;
        rot.view = topV + up * KNOB_GAP;
        hs << rot;
        if (m_geo.kind == Bubble) {
            Handle tail;
            tail.type = TailHandle;
            tail.view = pixelToView(t.map(QPointF(m_geo.tail.x() * a, m_geo.tail.y() * b)));
            hs << tail;
        }
        return hs;
    }

    Handle handleAt(const QPointF &view) const
    {
        Handle best;
        qreal bestD = GRAB_R;
        for (const Handle &h : handles()) {
            const qreal d = dist(h.view, view);
            if (d < bestD) {
                bestD = d;
                best = h;
            }
        }
        if (best.type != NoHandle || m_state != Live) return best;
        // Inside the shape, or near its line: move it.
        const QPainterPath viewPath = pixelToView(m_geo.path());
        QPainterPathStroker stroker;
        stroker.setWidth(2 * GRAB_R);
        if ((isClosed(m_geo.kind) && viewPath.contains(view)) || stroker.createStroke(viewPath).contains(view)) {
            best.type = MoveBody;
        }
        return best;
    }

    void dragHandle(const QPointF &p)
    {
        Geometry &g = m_geo;
        switch (m_grab.type) {
        case PointHandle:
            if (m_grab.index < g.points.size()) g.points[m_grab.index] = p;
            break;
        case MoveBody: {
            const QPointF d = p - m_last;
            g.centre += d;
            for (QPointF &q : g.points) q += d;
            break;
        }
        case RotateHandle:
            g.angle = angleFromCentre(p) + M_PI / 2 + m_angleOffset;
            break;
        case TailHandle: {
            const QPointF l = boxTransform(g).inverted().map(p);
            g.tail = QPointF(l.x() / qMax(1.0, g.halfW), l.y() / qMax(1.0, g.halfH));
            break;
        }
        case CornerHandle:
        case SideHandle: {
            const QTransform t = boxTransform(g);
            const QPointF l = t.inverted().map(p);
            qreal left = -g.halfW, right = g.halfW, top = -g.halfH, bottom = g.halfH;
            if (m_grab.sx < 0) left = qMin(l.x(), right - 2);
            if (m_grab.sx > 0) right = qMax(l.x(), left + 2);
            if (m_grab.sy < 0) top = qMin(l.y(), bottom - 2);
            if (m_grab.sy > 0) bottom = qMax(l.y(), top + 2);
            if (g.kind == Circle || g.kind == RegularPolygon) {
                // Keep it even: the side that moved most sets both.
                const qreal s = qMax(right - left, bottom - top);
                if (m_grab.sx < 0) left = right - s; else right = left + s;
                if (m_grab.sy < 0) top = bottom - s; else bottom = top + s;
            }
            const QPointF mid((left + right) / 2, (top + bottom) / 2);
            g.centre = t.map(mid);
            g.halfW = (right - left) / 2;
            g.halfH = (bottom - top) / 2;
            break;
        }
        default: break;
        }
    }

    void repaintShape()
    {
        QRectF now;
        if (m_state != Idle || m_creating) {
            now = pixelToView(m_geo.path().boundingRect()).adjusted(-1, -1, 1, 1);
            for (const Handle &h : handles()) now |= QRectF(h.view - QPointF(1, 1), QSizeF(2, 2));
            const qreal size = canvas()->resourceManager()->resource(KoCanvasResource::Size).toReal() * viewScale();
            const qreal m = qMax(size, 2 * HANDLE_R) + 8;
            now.adjust(-m, -m, m, m);
        }
        const QRectF area = now | m_lastViewRect;
        if (!area.isEmpty()) updateCanvasViewRect(area);
        m_lastViewRect = now;
    }

    State m_state {Idle};
    bool m_editing {false};
    bool m_creating {false};
    bool m_committing {false};
    Geometry m_geo;
    QVector<Geometry> m_alternatives;
    QString m_returnTool;
    KisNodeSP m_node;
    QPointF m_start, m_last;
    Handle m_grab;
    qreal m_angleOffset {0};
    QRectF m_lastViewRect;
};

class ShapeToolFactory : public KisToolPaintFactoryBase
{
public:
    ShapeToolFactory() : KisToolPaintFactoryBase(TOOL_ID)
    {
        setToolTip(i18n("Shapes"));
        setSection(ToolBoxSection::Shape);
        setActivationShapeId(KRITA_TOOL_ACTIVATION_ID);
        setPriority(40);
        setIconName(QStringLiteral("krita_tool_line"));
    }
    KoToolBase *createTool(KoCanvasBase *canvas) override { return new ShapeTool(canvas); }
};

} // namespace

void registerTool()
{
    static bool done = false;
    if (done) return;
    done = true;
    KoToolRegistry::instance()->add(new ShapeToolFactory());
}

State liveState() { return s_tool ? s_tool->state() : Idle; }
bool editing() { return s_tool && s_tool->isEditing(); }
void setEditing(bool on) { if (s_tool) s_tool->setEditingOn(on); }
void finishLive() { if (s_tool) s_tool->finishPoints(); }
void cancelLive() { if (s_tool) s_tool->cancel(true); }
QVector<Kind> alternatives() { return s_tool ? s_tool->alternativeKinds() : QVector<Kind>(); }
void chooseAlternative(Kind kind) { if (s_tool) s_tool->swapTo(kind); }

// ================= smart shape (9h)

namespace {

/// Ramer-Douglas-Peucker.
void simplify(const QVector<QPointF> &p, int a, int b, qreal eps, QVector<int> &keep)
{
    qreal far = -1;
    int at = -1;
    for (int i = a + 1; i < b; ++i) {
        const qreal d = distToSegment(p[i], p[a], p[b]);
        if (d > far) { far = d; at = i; }
    }
    if (at >= 0 && far > eps) {
        simplify(p, a, at, eps, keep);
        keep << at;
        simplify(p, at, b, eps, keep);
    }
}

QVector<QPointF> simplified(const QVector<QPointF> &p, qreal eps)
{
    QVector<int> keep;
    keep << 0;
    simplify(p, 0, p.size() - 1, eps, keep);
    keep << p.size() - 1;
    QVector<QPointF> out;
    for (int i : keep) out << p[i];
    return out;
}

qreal cornerDegrees(const QPointF &prev, const QPointF &at, const QPointF &next)
{
    const QLineF a(at, prev), b(at, next);
    qreal d = qAbs(a.angleTo(b));
    if (d > 180) d = 360 - d;
    return d;
}

} // namespace

QVector<Geometry> fitShapes(const QVector<QPointF> &stroke)
{
    QVector<Geometry> out;
    if (stroke.size() < 4) return out;
    qreal minX = stroke[0].x(), maxX = minX, minY = stroke[0].y(), maxY = minY;
    qreal len = 0;
    for (int i = 1; i < stroke.size(); ++i) {
        minX = qMin(minX, stroke[i].x());
        maxX = qMax(maxX, stroke[i].x());
        minY = qMin(minY, stroke[i].y());
        maxY = qMax(maxY, stroke[i].y());
        len += dist(stroke[i - 1], stroke[i]);
    }
    const qreal diag = qSqrt((maxX - minX) * (maxX - minX) + (maxY - minY) * (maxY - minY));
    if (diag < 8) return out;
    const qreal polyEps = diag * (0.025 + 0.06 * smartPolylineStrength() / 100.0);
    const qreal curveEps = diag * (0.01 + 0.05 * smartCurveStrength() / 100.0);
    const bool closed = dist(stroke.first(), stroke.last()) < 0.22 * diag && len > 1.6 * diag;

    if (!closed) {
        const QPointF a = stroke.first(), b = stroke.last();
        qreal lineErr = 0;
        for (const QPointF &p : stroke) lineErr = qMax(lineErr, distToSegment(p, a, b));
        lineErr /= qMax(1.0, dist(a, b));
        Geometry line;
        line.kind = Line;
        line.points = {a, b};
        Geometry poly;
        poly.kind = Polyline;
        poly.points = simplified(stroke, polyEps);
        Geometry curve;
        curve.kind = Curve;
        qreal eps = curveEps;
        QVector<QPointF> c = simplified(stroke, eps);
        while (c.size() > 10) c = simplified(c, eps *= 1.5);
        curve.points = c;
        bool sharp = poly.points.size() >= 3 && poly.points.size() <= 7;
        for (int i = 1; sharp && i + 1 < poly.points.size(); ++i) {
            sharp = cornerDegrees(poly.points[i - 1], poly.points[i], poly.points[i + 1]) < 140;
        }
        if (lineErr < 0.06) out << line << poly << curve;
        else if (sharp) out << poly << curve << line;
        else out << curve << poly << line;
        // A polyline of two points is the line again.
        for (int i = out.size() - 1; i > 0; --i) {
            if (out[i].kind == Polyline && out[i].points.size() < 3) out.remove(i);
        }
        return out.mid(0, 3);
    }

    // Closed: an ellipse from the spread of the points, and the corners.
    QPointF c(0, 0);
    for (const QPointF &p : stroke) c += p;
    c /= stroke.size();
    qreal sxx = 0, syy = 0, sxy = 0;
    for (const QPointF &p : stroke) {
        const QPointF d = p - c;
        sxx += d.x() * d.x();
        syy += d.y() * d.y();
        sxy += d.x() * d.y();
    }
    const qreal theta = 0.5 * qAtan2(2 * sxy, sxx - syy);
    QTransform toLocal;
    toLocal.rotateRadians(-theta);
    toLocal.translate(-c.x(), -c.y());
    qreal rx = 0, ry = 0;
    for (const QPointF &p : stroke) {
        const QPointF l = toLocal.map(p);
        rx += l.x() * l.x();
        ry += l.y() * l.y();
    }
    const qreal a = qSqrt(2 * rx / stroke.size()), b = qSqrt(2 * ry / stroke.size());
    qreal ellErr = 0;
    for (const QPointF &p : stroke) {
        const QPointF l = toLocal.map(p);
        ellErr += qAbs(qSqrt((l.x() / qMax(1.0, a)) * (l.x() / qMax(1.0, a)) + (l.y() / qMax(1.0, b)) * (l.y() / qMax(1.0, b))) - 1);
    }
    ellErr /= stroke.size();

    Geometry round;
    round.centre = c;
    if (qMin(a, b) / qMax(a, b) > 0.82) {
        round.kind = Circle;
        round.halfW = round.halfH = (a + b) / 2;
    } else {
        round.kind = Ellipse;
        round.halfW = a;
        round.halfH = b;
        round.angle = theta;
    }
    Geometry otherRound = round;
    otherRound.kind = round.kind == Circle ? Ellipse : Circle;
    if (otherRound.kind == Circle) {
        otherRound.halfW = otherRound.halfH = (a + b) / 2;
        otherRound.angle = 0;
    } else {
        otherRound.halfW = a;
        otherRound.halfH = b;
        otherRound.angle = theta;
    }

    // Corners: the closed stroke, split at the point farthest from its start.
    int farI = 0;
    for (int i = 0; i < stroke.size(); ++i) {
        if (dist(stroke[i], stroke[0]) > dist(stroke[farI], stroke[0])) farI = i;
    }
    QVector<QPointF> corners = simplified(stroke.mid(0, farI + 1), polyEps);
    QVector<QPointF> second = simplified(stroke.mid(farI), polyEps);
    for (int i = 1; i < second.size(); ++i) corners << second[i];
    if (corners.size() > 1 && dist(corners.first(), corners.last()) < 0.22 * diag) corners.removeLast();
    // Drop corners that are hardly corners.
    for (int i = 0; i < corners.size() && corners.size() > 3;) {
        const int n = corners.size();
        if (cornerDegrees(corners[(i + n - 1) % n], corners[i], corners[(i + 1) % n]) > 160) corners.remove(i);
        else ++i;
    }
    const int k = corners.size();
    bool rightAngles = k == 4;
    for (int i = 0; rightAngles && i < 4; ++i) {
        rightAngles = qAbs(cornerDegrees(corners[(i + 3) % 4], corners[i], corners[(i + 1) % 4]) - 90) < 22;
    }
    Geometry rect;
    if (k == 4) {
        // The longest side sets the angle.
        int longest = 0;
        for (int i = 0; i < 4; ++i) {
            if (dist(corners[i], corners[(i + 1) % 4]) > dist(corners[longest], corners[(longest + 1) % 4])) longest = i;
        }
        const QLineF side(corners[longest], corners[(longest + 1) % 4]);
        qreal ang = qDegreesToRadians(-side.angle());
        // Keep the angle small, so a nearly level box stays level.
        while (ang > M_PI / 4) ang -= M_PI / 2;
        while (ang < -M_PI / 4) ang += M_PI / 2;
        QTransform un;
        un.rotateRadians(-ang);
        qreal l0 = 1e18, r0 = -1e18, t0 = 1e18, b0 = -1e18;
        for (int i = 0; i < 4; ++i) {
            const QPointF l = un.map(corners[i]);
            l0 = qMin(l0, l.x());
            r0 = qMax(r0, l.x());
            t0 = qMin(t0, l.y());
            b0 = qMax(b0, l.y());
        }
        const QRectF lb(QPointF(l0, t0), QPointF(r0, b0));
        rect.kind = Rectangle;
        QTransform back;
        back.rotateRadians(ang);
        rect.centre = back.map(lb.center());
        rect.halfW = lb.width() / 2;
        rect.halfH = lb.height() / 2;
        rect.angle = ang;
    }
    Geometry regular;
    if (k >= 3 && k <= 8) {
        regular.kind = RegularPolygon;
        regular.corners = k;
        QPointF pc(0, 0);
        for (const QPointF &p : corners) pc += p;
        pc /= k;
        qreal r = 0;
        for (const QPointF &p : corners) r += dist(p, pc);
        r /= k;
        regular.centre = pc;
        regular.halfW = regular.halfH = r;
        regular.angle = qAtan2(corners[0].y() - pc.y(), corners[0].x() - pc.x()) + M_PI / 2;
    }

    if (rightAngles && ellErr > 0.035) out << rect << round << otherRound;
    else if (regular.kind == RegularPolygon && ellErr > 0.05) {
        out << regular;
        if (k == 4) out << rect;
        out << round;
    } else {
        out << round;
        if (k == 4) out << rect;
        else if (regular.kind == RegularPolygon) out << regular;
        out << otherRound;
    }
    return out.mid(0, 3);
}

namespace {

/// Draws the guessed shape, dashed, over the canvas while the finger holds still.
class SmartOverlay : public QWidget
{
public:
    explicit SmartOverlay(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
        setFocusPolicy(Qt::NoFocus);
    }
    QPainterPath path;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::white, 4));
        p.drawPath(path);
        p.setPen(QPen(QColor(45, 127, 249), 2.5, Qt::DashLine));
        p.drawPath(path);
    }
};

struct Smart {
    bool down {false};
    bool holding {false};
    QVector<QPointF> stroke; // image pixels
    QPointF anchor;          // widget
    QPointF holdImage;
    QPointF lastImage;
    QVector<Geometry> base, now;
    QTimer *timer {nullptr};
    QPointer<SmartOverlay> overlay;
    QPointer<KisViewManager> vm;
};
Smart s_smart;

const KisCoordinatesConverter *converterOf(KisViewManager *vm)
{
    KisCanvas2 *canvas = vm ? vm->canvasBase() : nullptr;
    return canvas ? canvas->coordinatesConverter() : nullptr;
}

QPointF shapeCentre(const Geometry &g)
{
    if (g.isBox()) return g.centre;
    return g.path().boundingRect().center();
}

Geometry transformed(Geometry g, const QPointF &c, qreal s, qreal rot)
{
    QTransform t;
    t.translate(c.x(), c.y());
    t.rotateRadians(rot);
    t.scale(s, s);
    t.translate(-c.x(), -c.y());
    for (QPointF &p : g.points) p = t.map(p);
    g.centre = t.map(g.centre);
    g.halfW *= s;
    g.halfH *= s;
    g.angle += rot;
    return g;
}

void showOverlay()
{
    KisCanvas2 *canvas = s_smart.vm ? s_smart.vm->canvasBase() : nullptr;
    if (!canvas || s_smart.now.isEmpty()) return;
    QWidget *w = canvas->canvasWidget();
    if (!s_smart.overlay || s_smart.overlay->parentWidget() != w) {
        delete s_smart.overlay;
        s_smart.overlay = new SmartOverlay(w);
    }
    s_smart.overlay->setGeometry(w->rect());
    s_smart.overlay->path = canvas->coordinatesConverter()->imageToWidgetTransform().map(s_smart.now.first().path());
    s_smart.overlay->show();
    s_smart.overlay->raise();
    s_smart.overlay->update();
}

void hideOverlay()
{
    if (s_smart.overlay) s_smart.overlay->hide();
}

void reset()
{
    s_smart.down = false;
    s_smart.holding = false;
    s_smart.stroke.clear();
    s_smart.base.clear();
    s_smart.now.clear();
    if (s_smart.timer) s_smart.timer->stop();
    hideOverlay();
}

void onHold()
{
    if (!s_smart.down || s_smart.holding) return;
    const QVector<Geometry> fits = fitShapes(s_smart.stroke);
    if (fits.isEmpty()) return;
    s_smart.holding = true;
    s_smart.base = fits;
    s_smart.now = fits;
    s_smart.holdImage = s_smart.lastImage;
    showOverlay();
}

} // namespace

void smartPress(KisViewManager *vm, const QPointF &widgetPos)
{
    reset();
    if (!smartShape()) return;
    const KisCoordinatesConverter *conv = converterOf(vm);
    if (!conv) return;
    s_smart.vm = vm;
    s_smart.down = true;
    s_smart.anchor = widgetPos;
    s_smart.lastImage = conv->widgetToImage(widgetPos);
    s_smart.stroke << s_smart.lastImage;
    if (!s_smart.timer) {
        s_smart.timer = new QTimer();
        s_smart.timer->setSingleShot(true);
        QObject::connect(s_smart.timer, &QTimer::timeout, []() { onHold(); });
    }
    s_smart.timer->start(qRound(smartHoldSeconds() * 1000));
}

void smartMove(KisViewManager *vm, const QPointF &widgetPos)
{
    if (!s_smart.down || vm != s_smart.vm) return;
    const KisCoordinatesConverter *conv = converterOf(vm);
    if (!conv) return;
    const QPointF p = conv->widgetToImage(widgetPos);
    s_smart.lastImage = p;
    if (s_smart.holding) {
        // Dragging after the hold turns and sizes the guess about its middle.
        for (int i = 0; i < s_smart.base.size(); ++i) {
            const QPointF c = shapeCentre(s_smart.base[i]);
            const qreal d0 = dist(s_smart.holdImage, c);
            if (d0 < 4) continue;
            const qreal s = qBound(0.1, dist(p, c) / d0, 10.0);
            const qreal rot = qAtan2(p.y() - c.y(), p.x() - c.x()) - qAtan2(s_smart.holdImage.y() - c.y(), s_smart.holdImage.x() - c.x());
            s_smart.now[i] = transformed(s_smart.base[i], c, s, rot);
        }
        showOverlay();
        return;
    }
    s_smart.stroke << p;
    if (dist(widgetPos, s_smart.anchor) > 5) {
        s_smart.anchor = widgetPos;
        s_smart.timer->start(qRound(smartHoldSeconds() * 1000));
    }
}

void smartRelease(KisViewManager *vm, const QPointF &widgetPos)
{
    Q_UNUSED(widgetPos);
    if (!s_smart.down || vm != s_smart.vm) return;
    const bool use = s_smart.holding && !s_smart.now.isEmpty();
    const QVector<Geometry> shapes = s_smart.now;
    reset();
    if (!use) return;
    QPointer<KisViewManager> guard(vm);
    const QString back = KoToolManager::instance()->activeToolId();
    QTimer::singleShot(0, [guard, shapes, back]() {
        if (!guard) return;
        if (KisImageSP img = guard->image().toStrongRef()) img->waitForDone();
        // The freehand stroke becomes the shape: take it back first.
        if (undoLastStroke) undoLastStroke();
        s_pending.set = true;
        s_pending.geometry = shapes.first();
        s_pending.alternatives = shapes.mid(1);
        s_pending.returnTool = back;
        KoToolManager::instance()->switchToolRequested(TOOL_ID);
    });
}

void smartAbort(KisViewManager *vm)
{
    if (vm == s_smart.vm) reset();
}

} // namespace MuscariaShapes
