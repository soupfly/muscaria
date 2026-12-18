/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_GENERATORS_H
#define KIS_TOUCH_GENERATORS_H

#include <functional>

#include <QImage>
#include <QWidget>

class KisViewManager;

/**
 * Makers that draw a new layer: comic frames, focus lines, speed lines, and line
 * extraction (a photo or sketch turned into clean dark lines). Each has a preview at
 * the top that follows the sliders; "Add" puts the result on a new layer (one undo).
 */
class KisTouchGeneratorPanel : public QWidget
{
public:
    enum Kind { Frames, FocusLines, SpeedLines, LineExtraction };

    KisTouchGeneratorPanel(KisViewManager *viewManager, Kind kind, QWidget *parent = nullptr);
    ~KisTouchGeneratorPanel() override;

    Kind kind() const;
    QString title() const;
    static QString title(Kind kind);

    /// The filter list's tile picture: the effect with default settings on @p picture.
    static QImage tilePreview(Kind kind, const QImage &picture);

    /// Read the picture again and redraw the preview (call before showing).
    void open();

    std::function<void()> closePanel;

private:
    struct Private;
    Private *const d;
};

#endif
