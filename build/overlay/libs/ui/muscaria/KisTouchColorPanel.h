/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_COLOR_PANEL_H
#define KIS_TOUCH_COLOR_PANEL_H

#include <functional>

#include <QColor>
#include <QWidget>

/**
 * The touch shell's colour panel: a hue ring with a saturation/brightness diamond,
 * a hex field, and three tabs: palette (with recent colours), RGB sliders and HSB sliders.
 */
class KisTouchColorPanel : public QWidget
{
public:
    explicit KisTouchColorPanel(QWidget *parent = nullptr);
    ~KisTouchColorPanel() override;

    /// Called on every change, while dragging too.
    std::function<void(const QColor &)> colorChanged;

    /// Show this colour (when the panel opens); it also becomes the "previous" colour.
    void open(const QColor &color);
    /// Put the current colour at the front of the recent colours (when the panel closes).
    void remember();

private:
    struct Private;
    Private *const d;
};

#endif
