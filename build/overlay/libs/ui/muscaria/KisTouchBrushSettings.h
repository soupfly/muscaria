/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_BRUSH_SETTINGS_H
#define KIS_TOUCH_BRUSH_SETTINGS_H

#include <functional>

#include <QWidget>

class KisViewManager;

/**
 * Simple settings for the current brush (roadmap 7b), behind the › on a brush row:
 * tabs Basic (taper, pressure, speed), Shape (tip, edge, hardness, roundness, angle,
 * spacing, follow the stroke), Jitter (scatter, size, opacity, angle) and Texture
 * (pattern, scale, strength), then Reset, Save, Save as new and More settings
 * (Krita's full editor). Changes apply at once; the panel's big preview redraws when
 * a slider is let go. Brush engines other than pixel and colour smudge get Basic's
 * notice and More settings only.
 */
class KisTouchBrushSettings : public QWidget
{
public:
    KisTouchBrushSettings(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchBrushSettings() override;

    std::function<void()> back;          // ‹ Brushes
    std::function<void()> changed;       // a setting was let go: redraw the preview
    std::function<void()> moreSettings;  // Krita's full brush editor
    std::function<void()> brushChanged;  // Reset or Save as new picked another brush state

    /// Reads the current brush again (after picking another brush).
    void reload();

private:
    struct Private;
    Private *const d;
};

#endif
