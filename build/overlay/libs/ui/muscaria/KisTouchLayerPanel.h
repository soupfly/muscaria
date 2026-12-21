/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_LAYER_PANEL_H
#define KIS_TOUCH_LAYER_PANEL_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * The touch shell's layer panel, laid out like the prototype: a canvas preview and
 * add/duplicate/flip/import buttons on the left, the layer list in the middle (tap to pick,
 * eye to hide, drag the handle to reorder), layer actions on the right, and clipping,
 * alpha lock, blend mode and opacity at the bottom.
 */
class KisTouchLayerPanel : public QWidget
{
public:
    KisTouchLayerPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchLayerPanel() override;

    std::function<void(const QString &)> trigger; ///< runs a Krita action by name
    std::function<void()> showFilters;          ///< the FX button
    std::function<void()> showLayerStyle;       ///< More › Layer style (8f)
    /// The + menu's "Adjustment layer" (false) and "Filter mask" (true): pick a filter,
    /// then call addAdjustment.
    std::function<void(bool mask)> showAdjustments;

    /// Adds an adjustment layer above the current layer, or a filter mask on it, with
    /// the filter's default settings, then opens its settings (8a).
    void addAdjustment(const QString &filterId, const QString &label, bool mask);
    std::function<void()> closePanel;           ///< for actions that need the canvas (move)
    std::function<void(const QString &)> setTitle;

    /// Call when the panel is shown, and when the image changes.
    void refresh();

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    struct Private;
    Private *const d;
};

#endif
