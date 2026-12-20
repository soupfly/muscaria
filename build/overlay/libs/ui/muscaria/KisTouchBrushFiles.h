/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_BRUSH_FILES_H
#define KIS_TOUCH_BRUSH_FILES_H

#include <QString>

#include "kritaui_export.h"

class QWidget;

/**
 * Brush files in and out (phase 7g), and the list of the user's own brushes that the
 * brush panel shows under Custom.
 *
 * A brush file is known by what is in it, not by its name, because a file from the share
 * sheet or a file picker often comes as a content:// link with no extension: a .kpp
 * preset is a PNG picture with the settings in a "preset" text chunk, and a .bundle is a
 * zip whose "mimetype" entry says application/x-krita-resourcebundle.
 */
namespace KisTouchBrushFiles
{
/// True when the file at url (a path or a content:// link) is a .kpp or a .bundle.
KRITAUI_EXPORT bool isBrushFile(const QString &url);

/// Adds the brushes in the file to Muscaria and lists them under Custom, then says how
/// it went. Returns false when the file isn't a brush file (it is then left alone).
KRITAUI_EXPORT bool importFile(QWidget *parent, const QString &url);

/// Asks for a brush file in the system's file picker and imports it.
KRITAUI_EXPORT void importFromPicker(QWidget *parent);

/// Saves every brush listed under Custom, with its brush tips, as one .bundle file
/// where the user picks.
KRITAUI_EXPORT void exportCustom(QWidget *parent);

/// Puts a brush at the top of the Custom list.
KRITAUI_EXPORT void rememberCustom(const QString &name);

/// True when the brush is listed under Custom.
KRITAUI_EXPORT bool isCustom(const QString &name);

/// Takes a brush off the Custom list.
KRITAUI_EXPORT void forgetCustom(const QString &name);

/// Gives a renamed brush its new name in the Custom, Favourites and Recent lists, which go
/// by name. keepOld leaves the old name too, for another brush that still has it.
KRITAUI_EXPORT void renameInLists(const QString &oldName, const QString &newName, bool keepOld);

/// A question with Cancel and a button for yes, sized for a finger.
KRITAUI_EXPORT bool confirm(QWidget *parent, const QString &text, const QString &yes);

/// A short message with an OK button, sized for a finger.
KRITAUI_EXPORT void tell(QWidget *parent, const QString &text);
}

#endif
