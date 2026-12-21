/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_SHAPE_TOOL_H
#define KIS_TOUCH_SHAPE_TOOL_H

#include <functional>

#include <QColor>
#include <QPainterPath>
#include <QPointF>
#include <QString>
#include <QVector>

class KisViewManager;

/**
 * Live shapes (roadmap phase 9), after ibis Paint X's Shape tool: a shape is drawn by
 * dragging (or by tapping its points), then stays live. Edit shape gives handles to change
 * it; the colour and brush can still be changed; Done (or picking another tool) puts it
 * down, painted with the brush on a paint layer or as a vector shape on a vector layer.
 *
 * The tool itself is a Krita tool (id MuscariaShapes::TOOL_ID), registered at start-up by
 * registerTool(), so Krita's two-finger pan and zoom keep working while it is active.
 */
namespace MuscariaShapes {

extern const char TOOL_ID[];

enum Kind {
    Line, Rectangle, Rounded, Circle, Ellipse, RegularPolygon, Curve, Polyline, Polygon, Arrow, Bubble,
    KindCount
};

/// The kind's key in the settings and icon name in the Shapes panel.
QString kindKey(Kind kind);
QString kindIcon(Kind kind);
QString kindName(Kind kind);
/// Shapes with an inside, which Fill can fill.
bool isClosed(Kind kind);
/// Shapes made by tapping their points, then Done.
bool byPoints(Kind kind);

/// The shape the tool draws next (saved in the settings).
Kind currentKind();
void setCurrentKind(Kind kind);

// ---- settings (9f, 9h)
bool lineByBrush();
void setLineByBrush(bool on);
enum FillMode { FillOff, FillBrushColour, FillChosenColour };
FillMode fillMode();
void setFillMode(FillMode mode);
QColor fillColour();
void setFillColour(const QColor &c);
int polygonCorners();
void setPolygonCorners(int n);
bool smartShape();
void setSmartShape(bool on);
qreal smartHoldSeconds();
void setSmartHoldSeconds(qreal s);
int smartCurveStrength();   // 0..100
void setSmartCurveStrength(int v);
int smartPolylineStrength(); // 0..100
void setSmartPolylineStrength(int v);

/// One shape, in image pixels.
struct Geometry {
    Kind kind {Line};
    QVector<QPointF> points; // Line, Arrow: 2 ends; Curve, Polyline, Polygon: the points
    QPointF centre;          // the box kinds: Rectangle ... Bubble
    qreal halfW {0}, halfH {0};
    qreal angle {0};         // radians, clockwise on screen
    QPointF tail {-0.8, 1.39}; // Bubble: the tail's tip, in halves of the box
    int corners {5};

    bool isBox() const;
    QPainterPath path() const;
};

/// Called with the tool's register (once, while Krita loads its plugins).
void registerTool();

// ---- for the shell's bar
enum State { Idle, Collecting, Live };
State liveState();
bool editing();
void setEditing(bool on);
void finishLive();  // Done
void cancelLive();  // Cancel
/// Smart shape's other guesses for the live shape; choosing one swaps it.
QVector<Kind> alternatives();
void chooseAlternative(Kind kind);

/// The shell's hooks: refresh its bar; show a short message.
extern std::function<void()> stateChanged;
extern std::function<void(const QString &)> message;

/**
 * Smart shape (9h): a brush stroke that holds still at its end becomes the nearest shape.
 * The shell feeds the canvas's pointer events here while the brush is active.
 */
/// Widget coordinates of the canvas; these never eat the event.
void smartPress(KisViewManager *vm, const QPointF &widgetPos);
void smartMove(KisViewManager *vm, const QPointF &widgetPos);
void smartRelease(KisViewManager *vm, const QPointF &widgetPos);
void smartAbort(KisViewManager *vm);
/// The undo trigger the shell gives (Krita's edit_undo).
extern std::function<void()> undoLastStroke;

/// Fits the stroke (image pixels) to a shape; the best first. Empty if none fits.
QVector<Geometry> fitShapes(const QVector<QPointF> &stroke);

} // namespace MuscariaShapes

#endif
