/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_GALLERY_H
#define KIS_TOUCH_GALLERY_H

#include <functional>

#include <QList>
#include <QPair>
#include <QWidget>

/**
 * Muscaria's home screen: the artworks in the app's own folder as a grid of thumbnails,
 * with a bar for a new canvas (a list of sizes), opening other files, and settings.
 */
class KisTouchGallery : public QWidget
{
public:
    explicit KisTouchGallery(QWidget *parent = nullptr);
    ~KisTouchGallery() override;

    std::function<void(const QString &path)> openFile;
    std::function<void(int width, int height)> newCanvas;
    std::function<void()> openOther;
    std::function<void()> settings;
    std::function<void()> advancedMode;

    /// Where artworks are saved.
    static QString folder();
    /// The folder open in the gallery (new canvases are saved there).
    static QString currentFolder();

    /// Android's Back: out of a folder, the trash or reorder mode. False when at the top.
    bool canGoBack() const;
    void goBack();

    /// Read the folder again (when the gallery is shown).
    void reload();

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void showOptions(int item);
    void setOptionRows(const QList<QPair<QString, std::function<void()>>> &rows);
    void moveArtwork(const QString &path);
    void updateHeader();
    void hideSheets();
    void placeSheets();

    struct Private;
    Private *const d;
};

#endif
