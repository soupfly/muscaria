/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchBrushFiles.h"

#include <QBuffer>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QFile>
#include <QLabel>
#include <QMap>
#include <QPushButton>
#include <QRegularExpression>
#include <QImage>
#include <QImageReader>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include <klocalizedstring.h>

#ifdef Q_OS_ANDROID
#include <QAndroidJniObject>
#endif

#include <KoFileDialog.h>
#include <KoResource.h>
#include <KoResourceBundle.h>
#include <KoResourcePaths.h>
#include <KoResourceLoadResult.h>
#include <KisGlobalResourcesInterface.h>
#include <KisResourceModel.h>
#include <KisResourceStorage.h>
#include <KisResourceTypes.h>
#include <KisStorageModel.h>
#include <kis_config.h>

namespace
{
const QByteArray PNG_MAGIC("\x89PNG\r\n\x1a\n", 8);
const QByteArray BUNDLE_MIME("application/x-krita-resourcebundle");

enum Kind { NotBrushes, Preset, Bundle };

Kind kindOf(const QByteArray &head)
{
    // A preset: a PNG with a "preset" tEXt or zTXt chunk (Krita writes it near the start).
    if (head.startsWith(PNG_MAGIC) && (head.contains("tEXtpreset") || head.contains("zTXtpreset") || head.contains("iTXtpreset"))) return Preset;
    // A bundle: a zip that starts with its stored "mimetype" entry, as ODF files do.
    if (head.startsWith("PK") && head.contains(BUNDLE_MIME)) return Bundle;
    return NotBrushes;
}

/// A link to our own share folder (ShareProvider) is read from the folder itself: Qt won't
/// open the app's own content:// links ("No permission to access the Uri").
QString readablePath(const QString &url)
{
    static const QRegularExpression ours("^content://[^/]+\\.share/([^/]+)$");
    const QRegularExpressionMatch m = ours.match(url);
    if (m.hasMatch()) {
        const QString name = QUrl::fromPercentEncoding(m.captured(1).toUtf8());
        // The share folder is in Android's cache folder, which Qt calls TempLocation or
        // CacheLocation depending on the version.
        for (QStandardPaths::StandardLocation where : {QStandardPaths::TempLocation, QStandardPaths::CacheLocation}) {
            const QString local = QStandardPaths::writableLocation(where) + "/share/" + name;
            if (!name.contains('/') && QFileInfo(local).isFile()) return local;
        }
    }
    return url;
}

QByteArray readHead(const QString &url, qint64 size = 64 * 1024)
{
    QFile f(readablePath(url));
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    return f.read(size);
}

/// A file name for something from url: its last part if it has one, else a made-up name.
QString nameFor(const QString &url, const QString &extension)
{
    QString name = QUrl::fromPercentEncoding(url.toUtf8()).section('/', -1).section(':', -1);
    name.remove(QRegularExpression("\\.(kpp|bundle)$", QRegularExpression::CaseInsensitiveOption));
    name.replace(QRegularExpression("[^A-Za-z0-9 _()-]+"), "_");
    if (name.trimmed().isEmpty() || name.contains(QRegularExpression("^\\d+$"))) {
        name = QString("Imported %1").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh.mm.ss"));
    }
    return name.trimmed() + extension;
}

/// The brush's own name, from the preset inside a .kpp file.
QString presetName(const QByteArray &data)
{
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "PNG");
    const QRegularExpressionMatch m =
            QRegularExpression("<Preset\\b[^>]*\\bname=\"([^\"]+)\"").match(reader.text("preset"));
    return m.hasMatch() ? m.captured(1) : QString();
}

/// name + extension, or "name (2)" and so on when a file of that name is already in dir.
/// (Krita's own renaming puts the number inside the extension: "x._1bundle".)
QString unusedName(const QString &dir, QString name, const QString &extension)
{
    name.replace(QRegularExpression("[\\\\/:*?\"<>|]+"), "_");
    QString candidate = name + extension;
    for (int i = 2; QFileInfo::exists(dir + "/" + candidate); ++i) {
        candidate = QString("%1 (%2)%3").arg(name).arg(i).arg(extension);
    }
    return candidate;
}

/// Every brush by its resource id. Ids tell new brushes apart from old ones of the same name.
QMap<int, QString> presetsById()
{
    KisResourceModel model(ResourceType::PaintOpPresets);
    QMap<int, QString> presets;
    for (int i = 0; i < model.rowCount(); ++i) {
        const QModelIndex idx = model.index(i, 0);
        presets.insert(idx.data(Qt::UserRole + KisAbstractResourceModel::Id).toInt(),
                       idx.data(Qt::UserRole + KisAbstractResourceModel::Name).toString());
    }
    return presets;
}
} // namespace

namespace KisTouchBrushFiles
{

bool isBrushFile(const QString &url)
{
    return kindOf(readHead(url)) != NotBrushes;
}

bool importFile(QWidget *parent, const QString &url)
{
    QFile f(readablePath(url));
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "Muscaria: can't read" << url << f.errorString();
        return false;
    }
    const QByteArray data = f.readAll();
    const Kind kind = kindOf(data.left(64 * 1024));
    if (kind == NotBrushes) {
        qWarning() << "Muscaria: not a brush file:" << url << data.size() << "bytes";
        return false;
    }

    if (kind == Preset) {
        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        KisResourceModel model(ResourceType::PaintOpPresets);
        QString name = presetName(data);
        if (name.isEmpty()) name = nameFor(url, QString());
        const QString fileName = unusedName(KoResourcePaths::getAppDataLocation() + "/paintoppresets", name, ".kpp");
        KoResourceSP preset = model.importResource(fileName, &buffer, false);
        if (!preset) {
            tell(parent, i18n("That brush couldn't be added."));
            return true;
        }
        rememberCustom(preset->name());
        tell(parent, i18n("Added the brush \"%1\". It's under Custom.", preset->name()));
        return true;
    }

    const QMap<int, QString> before = presetsById();
    const QString fileName = unusedName(KoResourcePaths::getAppDataLocation(), nameFor(url, QString()), ".bundle");
    const bool ok = KisStorageModel::instance()->importStorageData(fileName, KisStorageModel::Rename, data);
    if (!ok) {
        tell(parent, i18n("Those brushes couldn't be added."));
        return true;
    }
    int added = 0;
    const QMap<int, QString> after = presetsById();
    for (auto it = after.constBegin(); it != after.constEnd(); ++it) {
        if (!before.contains(it.key())) {
            rememberCustom(it.value());
            ++added;
        }
    }
    tell(parent, added ? i18np("Added 1 brush. It's under Custom.", "Added %1 brushes. They're under Custom.", added)
                       : i18n("The file was added, but it holds no new brushes."));
    return true;
}

void importFromPicker(QWidget *parent)
{
    KoFileDialog dialog(parent, KoFileDialog::OpenFile, "MuscariaImportBrushes");
    dialog.setCaption(i18n("Pick a brush file (.kpp or .bundle)"));
    // Brush files often have no MIME type the phone knows, so show every file and tell
    // them apart by what is in them.
    const QString file = dialog.filename();
    if (file.isEmpty()) return;
    if (!importFile(parent, file)) {
        tell(parent, i18n("That isn't a brush file. Pick a .kpp brush or a .bundle of brushes."));
    }
}

void exportCustom(QWidget *parent)
{
    const QString list = KisConfig(true).readEntry<QString>("MuscariaCustomBrushes", QString());
    const QStringList names = list.isEmpty() ? QStringList() : list.split('\n');
    KisResourceModel presets(ResourceType::PaintOpPresets);
    QList<KoResourceSP> found;
    for (const QString &name : names) {
        const QVector<KoResourceSP> matches = presets.resourcesForName(name);
        if (!matches.isEmpty() && matches.first()) found << matches.first();
    }
    if (found.isEmpty()) {
        tell(parent, i18n("There are no brushes under Custom to export yet."));
        return;
    }

    // The bundle is written in the cache, then handed to Android's share sheet (our
    // ShareProvider), where it can be saved to Files or Drive or sent to someone.
    const QString fileName = i18n("My brushes") + ".bundle";
    const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/" + fileName;
    QDir().mkpath(QFileInfo(temp).absolutePath());
    QFile::remove(temp);
    KoResourceBundle bundle(temp);
    bundle.setMetaData(KisResourceStorage::s_meta_title, i18n("My brushes"));
    bundle.setMetaData(KisResourceStorage::s_meta_generator, "Muscaria");
    bundle.setMetaData(KisResourceStorage::s_meta_description, i18n("Brushes made in Muscaria"));
    bundle.setMetaData(KisResourceStorage::s_meta_version, "1");
    QSet<QString> added;
    auto add = [&](KoResourceSP res) {
        if (!res) return;
        const QString type = res->resourceType().first;
        const QString key = type + "/" + res->filename();
        if (added.contains(key)) return;
        added.insert(key);
        // Krita puts each file in its type's folder itself: give it the bare file name.
        bundle.addResource(type, res->filename(), {}, res->md5Sum(), res->resourceId(), res->filename());
    };
    for (KoResourceSP preset : found) {
        add(preset);
        for (const KoResourceLoadResult &linked : preset->linkedResources(KisGlobalResourcesInterface::instance())) {
            add(linked.resource());
        }
    }
    QImage thumb = found.first()->image();
    if (!thumb.isNull()) bundle.setThumbnail(thumb);
    if (!bundle.save()) {
        tell(parent, i18n("The brushes couldn't be saved."));
        return;
    }
#ifdef Q_OS_ANDROID
    QAndroidJniObject::callStaticMethod<void>("org/soupfly/muscaria/ShareProvider", "share",
                                              "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
                                              QAndroidJniObject::fromString(temp).object<jstring>(),
                                              QAndroidJniObject::fromString(fileName).object<jstring>(),
                                              QAndroidJniObject::fromString(i18np("Export 1 brush", "Export %1 brushes", found.size())).object<jstring>());
#else
    KoFileDialog dialog(parent, KoFileDialog::SaveFile, "MuscariaExportBrushes");
    dialog.setCaption(i18n("Save your brushes"));
    dialog.setDefaultDir(fileName);
    const QString target = dialog.filename();
    if (target.isEmpty()) return;
    QFile::remove(target);
    tell(parent, QFile::copy(temp, target) ? i18np("Saved 1 brush.", "Saved %1 brushes.", found.size())
                                          : i18n("The brushes couldn't be saved there."));
    QFile::remove(temp);
#endif
}

void rememberCustom(const QString &name)
{
    const QString s = KisConfig(true).readEntry<QString>("MuscariaCustomBrushes", QString());
    QStringList list = s.isEmpty() ? QStringList() : s.split('\n');
    list.removeAll(name);
    list.prepend(name);
    KisConfig(false).writeEntry<QString>("MuscariaCustomBrushes", list.join('\n'));
}

namespace
{
QStringList customList()
{
    const QString s = KisConfig(true).readEntry<QString>("MuscariaCustomBrushes", QString());
    return s.isEmpty() ? QStringList() : s.split('\n');
}
void writeCustomList(const QStringList &list)
{
    KisConfig(false).writeEntry<QString>("MuscariaCustomBrushes", list.join('\n'));
}
} // namespace

bool isCustom(const QString &name)
{
    return customList().contains(name);
}

void forgetCustom(const QString &name)
{
    QStringList list = customList();
    list.removeAll(name);
    writeCustomList(list);
}

void renameInLists(const QString &oldName, const QString &newName, bool keepOld)
{
    for (const char *key : {"MuscariaCustomBrushes", "MuscariaFavouriteBrushes", "MuscariaRecentBrushes"}) {
        const QString s = KisConfig(true).readEntry<QString>(key, QString());
        QStringList list = s.isEmpty() ? QStringList() : s.split('\n');
        const int i = list.indexOf(oldName);
        if (i < 0) continue;
        if (keepOld) list.insert(i, newName);
        else list[i] = newName;
        list.removeDuplicates();
        KisConfig(false).writeEntry<QString>(key, list.join('\n'));
    }
}

bool confirm(QWidget *parent, const QString &text, const QString &yes)
{
    QDialog dlg(parent);
    dlg.setStyleSheet("QDialog { background: #46484d; } QLabel { color: white; font-size: 18px; }"
                      "QPushButton { background: #5b5d63; color: white; border: none; border-radius: 8px;"
                      " font-size: 17px; min-height: 44px; min-width: 110px; }"
                      "QPushButton#yes { background: #b5484d; }");
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(14);
    QLabel *label = new QLabel(text, &dlg);
    label->setWordWrap(true);
    l->addWidget(label);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), &dlg);
    QPushButton *ok = new QPushButton(yes, &dlg);
    ok->setObjectName("yes");
    cancel->setAutoDefault(false);
    ok->setAutoDefault(false);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    l->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.setMinimumWidth(qMin(460, parent ? parent->width() - 32 : 460));
    return dlg.exec() == QDialog::Accepted;
}

void tell(QWidget *parent, const QString &text)
{
    QDialog dlg(parent);
    dlg.setStyleSheet("QDialog { background: #46484d; } QLabel { color: white; font-size: 18px; }"
                      "QPushButton { background: #4859b5; color: white; border: none; border-radius: 8px;"
                      " font-size: 17px; min-height: 44px; min-width: 110px; }");
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(14);
    QLabel *label = new QLabel(text, &dlg);
    label->setWordWrap(true);
    l->addWidget(label);
    QPushButton *ok = new QPushButton(i18n("OK"), &dlg);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    l->addWidget(ok, 0, Qt::AlignRight);
    dlg.setMinimumWidth(qMin(460, parent ? parent->width() - 32 : 460));
    dlg.exec();
}

} // namespace KisTouchBrushFiles
