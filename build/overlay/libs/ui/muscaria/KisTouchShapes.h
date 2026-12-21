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
 * The Shapes panel (8b, phase 9), from the Shapes button in the top row or the Shapes
 * tile in the Tools panel. Tabs:
 * - Draw: Off and the live shapes (KisTouchShapeTool.h), as in ibis Paint X's Shape window.
 * - Settings: line by brush or plain, fill, fill colour, polygon corners.
 * - Smart: smart shape, its hold time and smoothing.
 * - Bubbles: speech bubbles and arrows made as vector shapes on a vector layer.
 */
class KisTouchShapePanel : public QWidget
{
public:
    KisTouchShapePanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchShapePanel() override;

    std::function<void()> back;       // ‹ Tools
    std::function<void()> closePanel; // after a choice, so the canvas can be used
    std::function<void(const QString &)> message;
    std::function<void()> shapeChosen; // a Draw tile was picked

    /// Krita tool ids the panel's Draw tiles use (ours, and Krita's own shape tools).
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
