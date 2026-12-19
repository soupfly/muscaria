/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_MATERIALS_H
#define KIS_TOUCH_MATERIALS_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * Screen tones, patterns and paper textures, all drawn by code (nothing copied from
 * anywhere). Tapping one fills the selection, or the whole canvas, on a new layer in
 * the current colour.
 */
class KisTouchMaterialPanel : public QWidget
{
public:
    KisTouchMaterialPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchMaterialPanel() override;

    std::function<void()> closePanel;

protected:
    void showEvent(QShowEvent *e) override;

private:
    struct Private;
    Private *const d;
};

#endif
