/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_TEXT_H
#define KIS_TOUCH_TEXT_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * Adds text by touch: type it, pick one of the bundled fonts, a size, an outline and
 * across or down. It becomes a Krita text shape on a vector layer, so Krita's text tool
 * can still edit it afterwards.
 */
class KisTouchTextPanel : public QWidget
{
public:
    KisTouchTextPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchTextPanel() override;

    std::function<void()> closePanel;

protected:
    void showEvent(QShowEvent *e) override;

private:
    struct Private;
    Private *const d;
};

#endif
