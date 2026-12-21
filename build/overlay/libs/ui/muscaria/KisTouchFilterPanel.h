/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_FILTER_PANEL_H
#define KIS_TOUCH_FILTER_PANEL_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * A grid of filters, each tile previewing the filter on a small copy of the current layer.
 * Tapping one opens Krita's dialog for that filter.
 */
class KisTouchFilterPanel : public QWidget
{
public:
    /// With adjustmentsOnly, Krita's filters without our comic generators: for
    /// adjustment layers and filter masks (8a).
    KisTouchFilterPanel(KisViewManager *viewManager, QWidget *parent = nullptr, bool adjustmentsOnly = false);

    /// The name the panel shows for a filter.
    static QString filterLabel(const QString &filterId);
    ~KisTouchFilterPanel() override;

    std::function<void(const QString &filterId)> chosen;

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    struct Private;
    Private *const d;
};

#endif
