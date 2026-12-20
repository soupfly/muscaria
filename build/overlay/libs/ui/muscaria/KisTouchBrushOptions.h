/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KISTOUCHBRUSHOPTIONS_H
#define KISTOUCHBRUSHOPTIONS_H

#include <QString>
#include <QVariant>

#include <kis_types.h>

#include "kritaui_export.h"

/**
 * The simple brush settings (7b) read and write a brush's options through Krita's own
 * option classes (KisSizeOptionData and friends). Those live in kritalibpaintop, which
 * links to kritaui, so kritaui can't call them directly: kritalibpaintop installs these
 * two functions when it loads (muscaria/KisTouchBrushOptionsImpl.cpp, patch 0012).
 *
 * Keys, all numbers 0..1 unless said:
 *  engine (string), full (bool: the pixel or colour smudge engine, which has every option)
 *  taper (start taper length in canvas pixels, 0 = off), sizePressure, opacityPressure,
 *  speedSize (thinner when fast), speedOpacity (fainter when fast)
 *  tip (0 round, 1 square, 2 picture), soft (0 hard edge, 1 soft, 2 gaussian),
 *  hardness, roundness, angle (degrees), spacing (fraction of the size, 0.01..2),
 *  followStroke (bool)
 *  scatter (0..1 = 0..5 sizes), sizeJitter, opacityJitter, angleJitter
 *  texture (bool), textureScale (0.1..4), textureStrength, textureMd5, textureName
 */
class KRITAUI_EXPORT KisTouchBrushOptions
{
public:
    using ReadFn = QVariantMap (*)(KisPaintOpSettingsSP settings);
    using WriteFn = void (*)(KisPaintOpSettingsSP settings, const QString &key, const QVariant &value);

    static bool available();
    static QVariantMap read(KisPaintOpSettingsSP settings);
    static void write(KisPaintOpSettingsSP settings, const QString &key, const QVariant &value);

    static void install(ReadFn read, WriteFn write);
};

#endif
