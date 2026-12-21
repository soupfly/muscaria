/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_EXTRAS_H
#define KIS_TOUCH_EXTRAS_H

#include <functional>

#include <QWidget>

class KisViewManager;
class QMenu;

/**
 * Phase 8's smaller features, each driving Krita's own machinery:
 * selection extras (8d), array rulers (8e), canvas aids (8h) and pen settings (8l).
 */
namespace MuscariaExtras {

using Trigger = std::function<void(const QString &action)>;

// ---- 8d. Selection
/// Grow, shrink, soften, border and smooth, the colour select tool and its range, and
/// painting on the selection, added to @p menu.
void addSelectionItems(QMenu *menu, KisViewManager *vm, const Trigger &trigger);
/// While the selection is being painted on (its mask is the current node).
bool isPaintingSelection(KisViewManager *vm);
/// Leave selection painting: hide the mask and go back to a layer.
void stopPaintingSelection(KisViewManager *vm, const Trigger &trigger);

// ---- 8e. Array rulers: repeat each stroke in a row, a grid, or toward a point.
enum ArrayMode { ArrayOff = 0, ArrayRow = 1, ArrayGrid = 2, ArrayPerspective = 3 };
ArrayMode arrayMode();
QString arrayModeName(ArrayMode mode);
/// Turns repeating off (and goes back to the plain brush when @p switchTool).
void stopArray(bool switchTool);
/// Is the repeating brush the current tool?
bool isArrayTool(const QString &toolId);

/// The settings of one array mode, with "Draw" that turns it on.
class ArrayPanel : public QWidget
{
public:
    ArrayPanel(KisViewManager *vm, QWidget *parent = nullptr);
    ~ArrayPanel() override;
    void open(ArrayMode mode);
    std::function<void()> closePanel;
    std::function<void(const QString &)> message;

private:
    struct Private;
    Private *const d;
};

// ---- 8h. Canvas aids
void addCanvasAidItems(QMenu *menu, KisViewManager *vm, QWidget *host);
/// Shows (or hides) the floating reference window over @p host.
void toggleReferenceWindow(KisViewManager *vm, QWidget *host);

// ---- 8l. Pen
void addPenItems(QMenu *menu, QWidget *parent);
/// The hover crosshair: watches the pen over @p host (call once).
void installPenHover(QWidget *host);
void showGestures(QWidget *parent);

} // namespace MuscariaExtras

#endif
