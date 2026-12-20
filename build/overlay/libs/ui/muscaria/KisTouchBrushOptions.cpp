/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchBrushOptions.h"

#include <brushengine/kis_paintop_settings.h>

namespace {
KisTouchBrushOptions::ReadFn s_read = nullptr;
KisTouchBrushOptions::WriteFn s_write = nullptr;
}

bool KisTouchBrushOptions::available()
{
    return s_read && s_write;
}

QVariantMap KisTouchBrushOptions::read(KisPaintOpSettingsSP settings)
{
    if (!s_read || !settings) return QVariantMap();
    return s_read(settings);
}

void KisTouchBrushOptions::write(KisPaintOpSettingsSP settings, const QString &key, const QVariant &value)
{
    if (s_write && settings) s_write(settings, key, value);
}

void KisTouchBrushOptions::install(ReadFn read, WriteFn write)
{
    s_read = read;
    s_write = write;
}
