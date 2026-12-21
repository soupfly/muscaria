/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_SHAPES_H
#define KIS_TOUCH_SHAPES_H

#include <functional>

#include <QString>
#include <QWidget>

class KisViewManager;

/**
 * The Shapes panel (roadmap 8b), from the Shapes tile in the Tools panel.
 * - Draw: Krita's shape tools (rectangle, rounded rectangle, ellipse, line, polyline,
 *   polygon, Bézier curve), with an outline / filled / both choice. On a paint layer they
 *   paint; on a vector layer they make shapes.
 * - Add: speech bubbles (round, cloud, spiky) and arrows (thin, thick), made as vector
 *   shapes on a vector layer in the middle of the view. The move tool then moves and
 *   sizes them, and the point tool drags the bubble's tail.
 */
class KisTouchShapePanel : public QWidget
{
public:
    KisTouchShapePanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchShapePanel() override;

    std::function<void()> back;       // ‹ Tools
    std::function<void()> closePanel; // after a choice, so the canvas can be used
    std::function<void(const QString &)> message;

    /// Krita tool ids the panel's Draw tiles use.
    static bool isShapeTool(const QString &toolId);

protected:
    void showEvent(QShowEvent *e) override;

private:
    struct Private;
    Private *const d;
};

/**
 * The Vector panel (roadmap 8a), from the Vector tile: draw lines as vector paths,
 * select and move shapes, or drag their points; the line width and colour and the fill
 * of the chosen shapes; delete them. Offers to add a vector layer when the current
 * layer isn't one.
 */
class KisTouchVectorPanel : public QWidget
{
public:
    KisTouchVectorPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchVectorPanel() override;

    std::function<void()> back;
    std::function<void()> closePanel;
    std::function<void(const QString &)> trigger; // a Krita action by name

    /// Krita tool ids the Vector panel switches between.
    static bool isVectorTool(const QString &toolId);

protected:
    void showEvent(QShowEvent *e) override;

private:
    struct Private;
    Private *const d;
};

namespace MuscariaShapes {

/// On the first start: larger shape handles and grab distance, for fingers.
void applyDefaultsOnce();

/// Puts the handle size from the settings on this view's canvas.
void applyHandleSize(KisViewManager *vm);

/// Removes the selected vector shapes. False if there were none.
bool deleteSelectedShapes(KisViewManager *vm);

/// True when the current layer is a vector layer.
bool onVectorLayer(KisViewManager *vm);

} // namespace MuscariaShapes

#endif
