/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_FILL_PANEL_H
#define KIS_TOUCH_FILL_PANEL_H

#include <functional>

#include <QString>
#include <QWidget>

class KisViewManager;

/**
 * Settings for the fill tools (roadmap 8c), opened from their tiles in the Tools panel:
 * - Fill (Krita's fill tool): fill with colour, a pattern, or erase (the eraser bucket);
 *   strength, expansion, close gaps, which layers it looks at, swipe to fill more,
 *   anti-aliasing, opacity, blend mode and Reset.
 * - Lasso fill and Lasso eraser (Krita's Enclose and Fill tool): draw round the areas to
 *   fill or erase; the shape, what inside gets filled, and the same fill settings.
 * The settings are Krita's own: the panel writes them to the tool's config group and
 * asks the tool to read them again (patch 0014), so Advanced mode shows the same.
 */
class KisTouchFillPanel : public QWidget
{
public:
    enum Tool { Fill, LassoFill, LassoEraser };

    KisTouchFillPanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchFillPanel() override;

    std::function<void()> back; // ‹ Tools

    /// Shows the settings of this tool, switching the lasso tool to fill or erase.
    void setTool(Tool tool);

    /// Krita's tool id for one of the tools.
    static QString toolId(Tool tool);

    /// True for the Krita tools this panel sets up.
    static bool isFillTool(const QString &toolId);

    /// For the Lasso tiles: whether the lasso tool is set to erase.
    static bool lassoErases();

    /// On the first start: defaults that suit line art (look at the whole canvas, grow
    /// a little so soft line edges leave no white rim, close small gaps).
    static void applyDefaultsOnce();

    /// The colour label that marks a line-art layer, which "Line art" fills look at.
    static int lineArtLabel();

private:
    struct Private;
    Private *const d;
};

#endif
