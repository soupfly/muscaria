/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_ANIMATION_H
#define KIS_TOUCH_ANIMATION_H

#include <QWidget>

class KisViewManager;

/**
 * A simple flip-book strip for the current layer: a cell per frame with its picture,
 * play and stop, onion skin and a button that adds a new blank frame. Tap a cell to
 * go to it; hold a cell for duplicate, clear and delete; hold play for the speed.
 */
class KisTouchAnimationStrip : public QWidget
{
public:
    KisTouchAnimationStrip(KisViewManager *viewManager, QWidget *parent);
    ~KisTouchAnimationStrip() override;

    static const int HEIGHT = 84;

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    void watchDisplay();

    struct Private;
    Private *const d;
};

#endif
