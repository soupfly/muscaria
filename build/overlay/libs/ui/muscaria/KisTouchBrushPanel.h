/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_BRUSH_PANEL_H
#define KIS_TOUCH_BRUSH_PANEL_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * The brush picker: a rail of categories (All, Favourites, Recent, then the brush tags),
 * a row per brush with a stroke drawn by the brush itself, the current brush as a big
 * stroke at the top, search, and size and opacity sliders. Stroke previews are drawn in
 * the background, one at a time, and kept on disk so the panel opens fast next time.
 */
class KisTouchBrushPanel : public QWidget
{
public:
    KisTouchBrushPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchBrushPanel() override;

    /// More settings on the › page: Krita's full brush editor.
    std::function<void()> openSettings;

    /// Back: from the settings page to the list. False when already at the list.
    bool back();

    /// Re-reads the brush list and the current brush.
    void refresh();

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    struct Private;
    Private *const d;
};

#endif
