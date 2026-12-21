/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchFiles.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QScopedPointer>
#include <QStandardPaths>
#ifdef Q_OS_ANDROID
#include <QAndroidJniObject>
#endif

#include <klocalizedstring.h>

#include <KisDocument.h>
#include <KisPart.h>
#include <KoFileDialog.h>
#include <KoStore.h>
#include <kis_image.h>

namespace MuscariaFiles {

namespace {

const char *const PSD_MIME = "image/vnd.adobe.photoshop";
const char *const MANIFEST = "muscaria-artworks.txt";

QString tempDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/muscaria-out";
    QDir().mkpath(dir);
    return dir;
}

void tell(QWidget *parent, const QString &text)
{
    QMessageBox::information(parent, i18n("Muscaria"), text);
}

QString safeName(QString name)
{
    name.replace('/', '-');
    return name.isEmpty() ? QString("Muscaria") : name;
}

bool exportPsd(KisDocument *doc, const QString &target)
{
    if (!doc || !doc->image()) return false;
    doc->image()->waitForDone();
    const bool batch = doc->fileBatchMode();
    doc->setFileBatchMode(true); // no options dialog: Krita's defaults
    QFile::remove(target);
    const bool ok = doc->exportDocumentSync(target, PSD_MIME);
    doc->setFileBatchMode(batch);
    return ok && QFileInfo(target).size() > 0;
}

} // namespace

void shareFile(const QString &path, const QString &name, const QString &title)
{
#ifdef Q_OS_ANDROID
    QAndroidJniObject::callStaticMethod<void>("org/soupfly/muscaria/ShareProvider", "share",
                                              "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
                                              QAndroidJniObject::fromString(path).object<jstring>(),
                                              QAndroidJniObject::fromString(name).object<jstring>(),
                                              QAndroidJniObject::fromString(title).object<jstring>());
#else
    KoFileDialog dialog(nullptr, KoFileDialog::SaveFile, "MuscariaShareFile");
    dialog.setCaption(title);
    dialog.setDefaultDir(name);
    const QString target = dialog.filename();
    if (target.isEmpty()) return;
    QFile::remove(target);
    QFile::copy(path, target);
#endif
}

void sharePsd(KisDocument *doc, QWidget *parent)
{
    if (!doc) return;
    const QString base = doc->path().isEmpty() ? QString("Muscaria") : QFileInfo(doc->path()).completeBaseName();
    const QString name = safeName(base) + ".psd";
    const QString path = tempDir() + "/" + name;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = exportPsd(doc, path);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        tell(parent, i18n("The picture couldn't be saved as a PSD."));
        return;
    }
    shareFile(path, name, i18n("Export as PSD"));
}

void sharePsdOfArtwork(const QString &kraPath, QWidget *parent)
{
    KisDocument *doc = KisPart::instance()->createDocument();
    doc->setFileBatchMode(true);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool opened = doc->openPath(kraPath);
    const QString name = safeName(QFileInfo(kraPath).completeBaseName()) + ".psd";
    const QString path = tempDir() + "/" + name;
    const bool ok = opened && exportPsd(doc, path);
    QApplication::restoreOverrideCursor();
    delete doc;
    if (!ok) {
        tell(parent, i18n("The artwork couldn't be saved as a PSD."));
        return;
    }
    shareFile(path, name, i18n("Export as PSD"));
}

void backUpArtworks(const QString &folder, QWidget *parent)
{
    const QDir root(folder);
    QStringList files;
    QDirIterator it(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString rel = root.relativeFilePath(path);
        if (rel.startsWith(".trash/") || rel.endsWith("~") || rel.endsWith("-autosave.kra")) continue;
        files << rel;
    }
    if (files.isEmpty()) {
        tell(parent, i18n("There are no artworks to back up yet."));
        return;
    }
    const QString name = QString("Muscaria artworks %1.zip").arg(QDate::currentDate().toString("yyyy-MM-dd"));
    const QString path = tempDir() + "/" + name;
    QFile::remove(path);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    bool ok = false;
    {
        QScopedPointer<KoStore> store(KoStore::createStore(path, KoStore::Write, "application/x-muscaria-artworks", KoStore::Zip));
        if (store && !store->bad()) {
            ok = true;
            for (const QString &rel : files) {
                QFile f(root.filePath(rel));
                if (!f.open(QIODevice::ReadOnly) || !store->open("artworks/" + rel)) { ok = false; break; }
                while (!f.atEnd()) {
                    const QByteArray chunk = f.read(1 << 20);
                    if (store->write(chunk) != chunk.size()) { ok = false; break; }
                }
                store->close();
                if (!ok) break;
            }
            if (ok && store->open(MANIFEST)) {
                store->write(files.join('\n').toUtf8());
                store->close();
            } else {
                ok = false;
            }
            ok = store->finalize() && ok;
        }
    }
    QApplication::restoreOverrideCursor();
    if (!ok) {
        tell(parent, i18n("The backup couldn't be made. Is the phone's storage full?"));
        return;
    }
    shareFile(path, name, i18n("Back up all artworks"));
}

void restoreArtworks(const QString &folder, QWidget *parent, const std::function<void()> &done)
{
    KoFileDialog dialog(parent, KoFileDialog::OpenFile, "MuscariaRestoreArtworks");
    dialog.setCaption(i18n("Pick a Muscaria backup (.zip)"));
    const QString picked = dialog.filename();
    if (picked.isEmpty()) return;

    // A local copy first: the zip reader needs to jump about in the file.
    const QString local = tempDir() + "/restore.zip";
    QFile::remove(local);
    {
        QFile in(picked), out(local);
        if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly)) {
            tell(parent, i18n("That file couldn't be read."));
            return;
        }
        while (!in.atEnd()) out.write(in.read(1 << 20));
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    int added = 0;
    bool valid = false;
    {
        QScopedPointer<KoStore> store(KoStore::createStore(local, KoStore::Read, QByteArray(), KoStore::Zip));
        QByteArray manifest;
        if (store && !store->bad() && store->extractFile(MANIFEST, manifest)) {
            valid = true;
            const QStringList files = QString::fromUtf8(manifest).split('\n', Qt::SkipEmptyParts);
            for (const QString &rel : files) {
                if (rel.contains("..") || rel.startsWith('/')) continue;
                QByteArray data;
                if (!store->extractFile("artworks/" + rel, data)) continue;
                QFileInfo target(QDir(folder).filePath(rel));
                QDir().mkpath(target.absolutePath());
                QString path = target.absoluteFilePath();
                if (rel.endsWith(".kra")) {
                    for (int n = 2; QFile::exists(path) && n < 1000; ++n) {
                        path = target.absolutePath() + "/" + target.completeBaseName() + QString(" (%1).kra").arg(n);
                    }
                } else if (QFile::exists(path)) {
                    continue; // keep this phone's folder order
                }
                QFile out(path);
                if (out.open(QIODevice::WriteOnly) && out.write(data) == data.size()) {
                    if (rel.endsWith(".kra")) ++added;
                }
            }
        }
    }
    QFile::remove(local);
    QApplication::restoreOverrideCursor();
    if (!valid) {
        tell(parent, i18n("That isn't a Muscaria backup. Pick a zip made with “Back up all artworks”."));
        return;
    }
    tell(parent, i18np("Added 1 artwork.", "Added %1 artworks.", added));
    if (done) done();
}

} // namespace MuscariaFiles
