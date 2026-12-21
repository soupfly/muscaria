/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_FILES_H
#define KIS_TOUCH_FILES_H

#include <functional>

#include <QString>

class KisDocument;
class QWidget;

/**
 * Files in and out (8j): PSD export of the open picture or of a gallery artwork, and
 * moving all artworks to a new phone as one zip (artworks, folders and their order).
 */
namespace MuscariaFiles {

/// Hands a file to Android's share sheet (Save to Files, Drive, another app...).
void shareFile(const QString &path, const QString &name, const QString &title);

/// Saves @p doc as a PSD and shares it.
void sharePsd(KisDocument *doc, QWidget *parent);
/// Opens the artwork at @p kraPath out of sight, saves it as a PSD and shares it.
void sharePsdOfArtwork(const QString &kraPath, QWidget *parent);

/// Every artwork (with folders, the trash left out) in one zip, then shared.
void backUpArtworks(const QString &folder, QWidget *parent);
/// Adds the artworks from a backup zip picked in Files; names already used get a number.
/// Calls @p done afterwards.
void restoreArtworks(const QString &folder, QWidget *parent, const std::function<void()> &done);

} // namespace MuscariaFiles

#endif
