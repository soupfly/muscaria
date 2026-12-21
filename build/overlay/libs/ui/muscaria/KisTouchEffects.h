/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_EFFECTS_H
#define KIS_TOUCH_EFFECTS_H

#include <functional>

#include <QImage>
#include <QStringList>
#include <QWidget>

class KisViewManager;

/**
 * Muscaria's own effect filters (8f, 8g): distortions (fisheye, twirl, polar
 * coordinates, ripple) and effects (god rays, glitch, retro game, chrome, bloom, cross
 * filter, stained glass, extrude, anime and manga backgrounds, rain, QR code). Each has
 * a preview that follows its sliders; Apply changes the current layer (inside the
 * selection, if there is one) as one undo step, or adds a new layer for rain and QR codes.
 */
class KisTouchEffectPanel : public QWidget
{
public:
    struct Info {
        QString id;    // "muscaria:fx:<name>"
        QString label;
        QString group; // "Distort" or "Effects"
    };
    static const QList<Info> &effects();
    static bool isEffect(const QString &id);
    static QString label(const QString &id);

    /// The filter list's tile picture: the effect with its default settings.
    static QImage tilePreview(const QString &id, const QImage &picture);

    KisTouchEffectPanel(KisViewManager *viewManager, const QString &id, QWidget *parent = nullptr);
    ~KisTouchEffectPanel() override;

    QString id() const;

    /// Read the layer again and redraw the preview (call before showing).
    void open();

    std::function<void()> closePanel;

private:
    struct Private;
    Private *const d;
};

/**
 * Layer styles with touch controls (8f): stroke, drop shadow, outer and inner glow,
 * bevel and satin, each with an on switch and its main sliders, using Krita's layer
 * styles (so they stay editable and go into PSD files). Changes show at once; Done
 * keeps them as one undo step, Cancel puts the old style back.
 */
class KisTouchLayerStylePanel : public QWidget
{
public:
    enum Effect { Stroke, DropShadow, OuterGlow, InnerGlow, Bevel, Satin };
    static QString effectId(Effect e);  // "muscaria:style:<name>"
    static bool isStyle(const QString &id);
    static QString label(Effect e);

    explicit KisTouchLayerStylePanel(KisViewManager *viewManager, QWidget *parent = nullptr);
    ~KisTouchLayerStylePanel() override;

    /// Start editing the current layer's style; @p turnOn (a muscaria:style: id, or
    /// empty) is switched on at once.
    void open(const QString &turnOn = QString());

    /// Done (keep) or Cancel (put back); also called when the panel is closed.
    void finish(bool keep);

    std::function<void()> closePanel;

private:
    struct Private;
    Private *const d;
};

#endif
