/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchGallery.h"

#include <algorithm>
#include <functional>

#include <QDateTime>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QInputDialog>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QFrame>
#include <QPainterPath>
#include <QTimer>
#include <QVBoxLayout>

#include <KAcceleratorManager>
#include <klocalizedstring.h>

#include <KisResourceLocator.h>
#include <KoStore.h>
#include <kis_config.h>
#ifdef Q_OS_ANDROID
#include <KisAndroidScaling.h>
#endif

#include "KisTouchExtras.h"
#include "KisTouchFiles.h"
#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const QColor PAPER(0xf2, 0xf1, 0xec);
const QColor LINK(0x4d, 0xa3, 0xff);

struct Artwork {
    QString path;
    QString name;
    QDateTime modified;
    bool isFolder {false};
    int count {0};           // artworks in a folder
    QStringList inside;      // the first few of them, for the folder's picture
    QDateTime deleted;       // in the trash
};

QString s_currentSub; // the folder open in the gallery, "" for the top

const int TRASH_DAYS = 30;

QString trashDir()
{
    return KisTouchGallery::folder() + "/.trash";
}

/// The trash's list: file name, when it was deleted, which folder it came from.
struct TrashEntry { QString file; QDateTime deleted; QString from; };

QList<TrashEntry> readTrash()
{
    QList<TrashEntry> list;
    QFile f(trashDir() + "/index.txt");
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return list;
    QTextStream in(&f);
    in.setCodec("UTF-8");
    while (!in.atEnd()) {
        const QStringList parts = in.readLine().split('\t');
        if (parts.size() < 2) continue;
        list << TrashEntry{parts[0], QDateTime::fromString(parts[1], Qt::ISODate), parts.value(2)};
    }
    return list;
}

void writeTrash(const QList<TrashEntry> &list)
{
    QDir().mkpath(trashDir());
    QFile f(trashDir() + "/index.txt");
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) return;
    QTextStream out(&f);
    out.setCodec("UTF-8");
    for (const TrashEntry &e : list) out << e.file << '\t' << e.deleted.toString(Qt::ISODate) << '\t' << e.from << '\n';
}

QString uniquePath(const QString &dir, const QString &base, const QString &ext)
{
    QString path = dir + "/" + base + ext;
    for (int n = 2; QFile::exists(path) && n < 10000; ++n) path = dir + "/" + base + QString(" (%1)").arg(n) + ext;
    return path;
}

void moveToTrash(const QString &path)
{
    QDir().mkpath(trashDir());
    const QFileInfo fi(path);
    const QString target = uniquePath(trashDir(), fi.completeBaseName(), ".kra");
    if (!QFile::rename(path, target)) return;
    QList<TrashEntry> list = readTrash();
    const QString from = QDir(KisTouchGallery::folder()).relativeFilePath(fi.absolutePath());
    list << TrashEntry{QFileInfo(target).fileName(), QDateTime::currentDateTime(), from == "." ? QString() : from};
    writeTrash(list);
}

void restoreFromTrash(const QString &file)
{
    QList<TrashEntry> list = readTrash();
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].file != file) continue;
        QString dir = KisTouchGallery::folder();
        if (!list[i].from.isEmpty() && QFileInfo(dir + "/" + list[i].from).isDir()) dir += "/" + list[i].from;
        const QFileInfo fi(trashDir() + "/" + file);
        if (QFile::rename(fi.absoluteFilePath(), uniquePath(dir, fi.completeBaseName(), ".kra"))) list.removeAt(i);
        break;
    }
    writeTrash(list);
}

void deleteFromTrash(const QString &file)
{
    QList<TrashEntry> list = readTrash();
    QFile::remove(trashDir() + "/" + file);
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].file == file) { list.removeAt(i); break; }
    }
    writeTrash(list);
}

/// Artworks deleted more than 30 days ago go for good.
void purgeTrash()
{
    QList<TrashEntry> list = readTrash();
    const QDateTime limit = QDateTime::currentDateTime().addDays(-TRASH_DAYS);
    bool changed = false;
    for (int i = list.size() - 1; i >= 0; --i) {
        if (!QFile::exists(trashDir() + "/" + list[i].file)) { list.removeAt(i); changed = true; continue; }
        if (list[i].deleted.isValid() && list[i].deleted < limit) {
            QFile::remove(trashDir() + "/" + list[i].file);
            list.removeAt(i);
            changed = true;
        }
    }
    if (changed) writeTrash(list);
}

QStringList readOrder(const QString &dir)
{
    QFile f(dir + "/.order");
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return QStringList();
    return QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
}

void writeOrder(const QString &dir, const QStringList &names)
{
    QFile f(dir + "/.order");
    if (f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) f.write(names.join('\n').toUtf8());
}

QImage readPreview(const QString &path)
{
    QScopedPointer<KoStore> store(KoStore::createStore(path, KoStore::Read));
    if (!store || store->bad()) return QImage();
    QByteArray data;
    if (!store->extractFile("preview.png", data)) return QImage();
    QImage img;
    img.loadFromData(data, "PNG");
    return img;
}

/// The artworks grid: three columns, scrolls by dragging, tap to open, hold for options.
class ArtworkGrid : public QWidget
{
public:
    QList<Artwork> items;
    QHash<QString, QPair<QDateTime, QImage>> previews;
    std::function<void(int)> tapped;
    std::function<void(int)> held;
    std::function<void(int from, int to)> moved; // reorder mode: an artwork dragged to a new place
    bool reorder {false};
    QString emptyText;

    explicit ArtworkGrid(QWidget *parent) : QWidget(parent)
    {
        m_hold.setSingleShot(true);
        m_hold.setInterval(HOLD_MS);
        // With a mouse, or where the press arrives at once, the hold timer opens the
        // options with the button still down. The sheet sits away from the pointer and
        // its rows need a full tap, so the lift picks nothing.
        QObject::connect(&m_hold, &QTimer::timeout, this, [this]() {
            if (m_moved || m_pressItem < 0) return;
            openOptions(m_pressItem);
        });
    }

    int columns() const { return width() > 700 ? 5 : 3; }
    QRectF tileRect(int i) const
    {
        const qreal w = (width() - 16) / qreal(columns());
        const qreal h = w * 1.45 + 26;
        return QRectF(8 + (i % columns()) * w, 10 + (i / columns()) * h, w, h);
    }
    int totalHeight() const { return items.isEmpty() ? 0 : int(tileRect(items.size() - 1).bottom() + 10); }

    QImage preview(const Artwork &a)
    {
        auto it = previews.find(a.path);
        if (it == previews.end() || it->first != a.modified) {
            previews.insert(a.path, qMakePair(a.modified, readPreview(a.path)));
            it = previews.find(a.path);
        }
        return it->second;
    }

protected:
    void clamp() { m_scroll = qBound(0, m_scroll, qMax(0, totalHeight() - height())); }

    void paintEvent(QPaintEvent *) override
    {
        clamp();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(), PAPER);
        QFont f = font();
        if (items.isEmpty()) {
            f.setPixelSize(16);
            p.setFont(f);
            p.setPen(QColor(0x6a, 0x6c, 0x73));
            p.drawText(rect().adjusted(30, 0, -30, 0), Qt::AlignCenter | Qt::TextWordWrap,
                       emptyText.isEmpty() ? i18n("No artworks yet.\nTap + below to start a new canvas.") : emptyText);
            return;
        }
        p.translate(0, -m_scroll);
        f.setPixelSize(12);
        p.setFont(f);
        int target = -1;
        if (m_dragging) target = dropIndex(m_dragPos);
        for (int i = 0; i < items.size(); ++i) {
            if (m_dragging && i == m_pressItem) continue;
            // While dragging, the others make room where the artwork would land.
            int slot = i;
            if (m_dragging) {
                if (i > m_pressItem) --slot;
                if (slot >= target) ++slot;
            }
            const QRectF r = tileRect(slot);
            if (r.bottom() < m_scroll || r.top() > m_scroll + height()) continue;
            paintTile(p, i, r, i == m_pressItem && !m_moved);
        }
        if (m_dragging && m_pressItem >= 0 && m_pressItem < items.size()) {
            const QRectF r0 = tileRect(m_pressItem);
            QRectF r(QPointF(0, 0), r0.size());
            r.moveCenter(QPointF(m_dragPos.x(), m_dragPos.y() + m_scroll));
            p.setOpacity(0.85);
            paintTile(p, m_pressItem, r.translated(0, -8), true);
            p.setOpacity(1);
        }
    }

    void paintTile(QPainter &p, int i, const QRectF &r, bool pressed)
    {
        const QRectF box = r.adjusted(6, 0, -6, -26);
        const Artwork &a = items[i];
        if (a.isFolder) {
            // A folder: a tab and a card, with up to three of its pictures fanned on it.
            const QRectF card = box.adjusted(0, box.height() * 0.22, 0, 0);
            QPainterPath tab;
            tab.addRoundedRect(QRectF(card.left(), card.top() - 14, card.width() * 0.45, 24), 5, 5);
            p.fillPath(tab, QColor(0xc9, 0xa2, 0x4d));
            // The back of the folder, behind the pictures.
            QPainterPath back;
            back.addRoundedRect(card, 6, 6);
            p.fillPath(back, QColor(0xc9, 0xa2, 0x4d));
            for (int k = qMin(2, a.inside.size() - 1); k >= 0; --k) {
                const QImage img = previewOf(a.inside[k]);
                QRectF pic = card.adjusted(10 + k * 6, -6 - k * 8, -10 + k * 6, -card.height() * 0.25 - k * 8);
                if (!img.isNull()) {
                    const QSizeF sz = QSizeF(img.size()).scaled(pic.size(), Qt::KeepAspectRatio);
                    pic = QRectF(pic.center().x() - sz.width() / 2, pic.bottom() - sz.height(), sz.width(), sz.height());
                }
                p.fillRect(pic, Qt::white);
                if (!img.isNull()) p.drawImage(pic, img);
                p.setPen(QColor(0, 0, 0, 50));
                p.drawRect(pic);
            }
            QPainterPath front;
            front.addRoundedRect(card.adjusted(0, card.height() * 0.38, 0, 0), 6, 6);
            p.fillPath(front, QColor(0xe2, 0xb9, 0x5c));
            if (pressed) p.fillPath(front, QColor(77, 163, 255, 70));
            QFont bf = p.font();
            bf.setPixelSize(14);
            bf.setBold(true);
            p.setFont(bf);
            p.setPen(QColor(0x5a, 0x42, 0x10));
            p.drawText(card.adjusted(0, card.height() * 0.38, 0, 0), Qt::AlignCenter, QString::number(a.count));
            bf.setPixelSize(12);
            bf.setBold(false);
            p.setFont(bf);
        } else {
            const QImage img = preview(a);
            QRectF pic = box;
            if (!img.isNull()) {
                const QSizeF sz = QSizeF(img.size()).scaled(box.size(), Qt::KeepAspectRatio);
                pic = QRectF(box.center().x() - sz.width() / 2, box.bottom() - sz.height(), sz.width(), sz.height());
            }
            p.fillRect(pic.translated(2, 2), QColor(0, 0, 0, 40));
            p.fillRect(pic, Qt::white);
            if (!img.isNull()) p.drawImage(pic, img);
            if (pressed) p.fillRect(pic, QColor(77, 163, 255, 60));
            if (reorder) {
                p.setPen(QPen(QColor(0x48, 0x59, 0xb5), 2, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawRect(pic.adjusted(1, 1, -1, -1));
            }
        }
        p.setPen(QColor(0x2a, 0x2b, 0x30));
        QString caption = a.name;
        if (a.deleted.isValid()) {
            const int left = qMax(0, TRASH_DAYS - int(a.deleted.daysTo(QDateTime::currentDateTime())));
            caption = i18np("%2 · 1 day", "%2 · %1 days", left, a.name);
        }
        p.drawText(QRectF(r.left(), box.bottom() + 4, r.width(), 20), Qt::AlignCenter,
                   p.fontMetrics().elidedText(caption, Qt::ElideRight, int(r.width() - 6)));
    }

    QImage previewOf(const QString &path)
    {
        const QFileInfo fi(path);
        return preview(Artwork{path, fi.completeBaseName(), fi.lastModified()});
    }

    /// Where a dragged artwork would land: not among the folders, which stay first.
    int dropIndex(const QPoint &pos) const
    {
        int first = 0;
        while (first < items.size() && items[first].isFolder) ++first;
        const QPointF q(pos.x(), pos.y() + m_scroll);
        int best = m_pressItem;
        qreal bestD = 1e18;
        for (int i = first; i < items.size(); ++i) {
            const qreal dd = QLineF(tileRect(i).center(), q).length();
            if (dd < bestD) { bestD = dd; best = i; }
        }
        return qBound(first, best, int(items.size()) - 1);
    }

    int itemAt(const QPoint &pos) const
    {
        const QPointF q(pos.x(), pos.y() + m_scroll);
        for (int i = 0; i < items.size(); ++i) {
            if (tileRect(i).contains(q)) return i;
        }
        return -1;
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        // On Android, Qt holds the press back until the finger moves or lifts, and a
        // long press arrives as a right-button click (then a lone left release when the
        // finger lifts), so the right button is the hold.
        if (e->button() == Qt::RightButton) {
            m_hold.stop();
            if (reorder) return;
            const int item = itemAt(e->pos());
            if (item >= 0) openOptions(item);
            return;
        }
        if (e->button() != Qt::LeftButton) return;
        m_press = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
        m_swallow = false;
        m_dragging = false;
        m_pressItem = itemAt(e->pos());
        if (m_pressItem >= 0 && !reorder) m_hold.start();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_swallow) {
            e->accept();
            return;
        }
        if (reorder && m_pressItem >= 0 && !items[m_pressItem].isFolder) {
            // Reorder mode: the artwork follows the finger.
            if (m_dragging || (e->pos() - m_press).manhattanLength() > 10) {
                m_dragging = true;
                m_moved = true;
                m_dragPos = e->pos();
                // Near the top or bottom edge, scroll.
                if (e->pos().y() < 40) m_scroll -= 12;
                if (e->pos().y() > height() - 40) m_scroll += 12;
                clamp();
                update();
            }
            e->accept();
            return;
        }
        if (m_moved || qAbs(e->pos().y() - m_press.y()) > 12) {
            m_moved = true;
            m_hold.stop();
            m_scroll = m_pressScroll - (e->pos().y() - m_press.y());
            clamp();
            update();
        }
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        e->accept();
        m_hold.stop();
        const int item = m_pressItem;
        if (m_dragging) {
            const int to = dropIndex(e->pos());
            m_dragging = false;
            m_pressItem = -1;
            if (to != item && moved) moved(item, to);
            update();
            return;
        }
        m_pressItem = -1;
        update();
        if (m_swallow || e->button() != Qt::LeftButton || m_moved || item < 0) return;
        if (item == itemAt(e->pos()) && tapped) tapped(item);
    }

private:
    void openOptions(int item)
    {
        m_hold.stop();
        m_pressItem = -1;
        m_swallow = true; // until the next left press: the lift must not open the artwork
        update();
        if (held) held(item);
    }

    static constexpr int HOLD_MS = 500;
    QTimer m_hold;
    QPoint m_press;
    int m_pressScroll {0};
    int m_scroll {0};
    int m_pressItem {-1};
    bool m_moved {false};
    bool m_swallow {false};
    bool m_dragging {false};
    QPoint m_dragPos;
};

const char *const ROW_STYLE =
    "QPushButton { background: #ececf0; color: #1d1e21; font-size: 16px; text-align: left;"
    " border: none; border-bottom: 1px solid #c8c9ce; padding: 14px 16px; }"
    "QPushButton:pressed { background: #cfdcfb; }";
const char *const EDIT_STYLE =
    "QLineEdit { background: #ffffff; color: #1d1e21; border: 1px solid #9a9ca3; border-radius: 6px;"
    " padding: 6px; font-size: 16px; }";
const char *const CREATE_STYLE =
    "QPushButton { background: #4859b5; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 8px 16px; }"
    "QPushButton:pressed { background: #3a4891; }";

} // namespace

struct KisTouchGallery::Private
{
    PaintedWidget *header {nullptr};
    ArtworkGrid *grid {nullptr};
    PaintedWidget *bar {nullptr};
    PaintedWidget *scrim {nullptr};
    QFrame *sheet {nullptr};
    QFrame *options {nullptr};
    QLabel *optionsTitle {nullptr};
    QVBoxLayout *optionsLayout {nullptr};
    QList<QWidget *> optionRows;
    int optionsItem {-1};
    bool trash {false};
    TouchButton *back {nullptr};
    TouchButton *gear {nullptr};
    QPushButton *done {nullptr};
    std::function<QPushButton *(QFrame *, QVBoxLayout *, const QString &, const QString &, std::function<void()>)> addRowTo;
    QWidget *customRow {nullptr};
    QLineEdit *customW {nullptr};
    QLineEdit *customH {nullptr};
    QPixmap logo;
};

QString KisTouchGallery::folder()
{
    return KisResourceLocator::instance()->resourceLocationBase() + "/artworks";
}

KisTouchGallery::KisTouchGallery(QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->logo = QPixmap(":/splash/hd.jpg");
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    d->header = new PaintedWidget(this);
    d->header->setFixedHeight(56);
    d->header->painter = [this](QPainter &p, const QRect &r) {
        p.fillRect(r, BAR_BG);
        QFont f = p.font();
        f.setPixelSize(18);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        int artworks = 0;
        for (const Artwork &a : d->grid->items) if (!a.isFolder) ++artworks;
        QString title = d->trash ? i18n("Trash (%1)", artworks)
                      : d->grid->reorder ? i18n("Drag to reorder")
                      : s_currentSub.isEmpty() ? i18n("My Gallery (%1)", artworks)
                                               : QString("%1 (%2)").arg(s_currentSub).arg(artworks);
        p.drawText(r.adjusted(60, 0, -60, 0), Qt::AlignCenter, p.fontMetrics().elidedText(title, Qt::ElideRight, r.width() - 120));
    };
    QHBoxLayout *hl = new QHBoxLayout(d->header);
    hl->setContentsMargins(4, 0, 4, 0);
    d->back = new TouchButton(d->header, TouchButton::Bar, "back", i18n("Back"));
    d->back->setFixedSize(52, 52);
    connect(d->back, &QAbstractButton::clicked, this, [this]() { goBack(); });
    hl->addWidget(d->back);
    hl->addStretch(1);
    d->done = new QPushButton(i18n("Done"), d->header);
    d->done->setStyleSheet(CREATE_STYLE);
    d->done->setFocusPolicy(Qt::NoFocus);
    d->done->hide();
    connect(d->done, &QPushButton::clicked, this, [this]() {
        d->grid->reorder = false;
        reload();
    });
    hl->addWidget(d->done);
    TouchButton *gear = new TouchButton(d->header, TouchButton::Bar, "gear", i18n("Settings"));
    d->gear = gear;
    gear->setFixedSize(52, 52);
    connect(gear, &QAbstractButton::clicked, this, [this, gear]() {
        QMenu menu(this);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        if (d->trash) {
            menu.addAction(i18n("Empty the trash…"), [this]() {
                if (QMessageBox::question(this, i18n("Empty the trash"), i18n("Delete everything in the trash for good?"),
                                          QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
                for (const TrashEntry &e : readTrash()) QFile::remove(trashDir() + "/" + e.file);
                writeTrash({});
                reload();
            });
            menu.exec(gear->mapToGlobal(QPoint(gear->width() - menu.sizeHint().width(), gear->height())));
            return;
        }
        if (s_currentSub.isEmpty()) {
            menu.addAction(i18n("New folder…"), [this]() {
                bool ok = false;
                const QString name = QInputDialog::getText(this, i18n("New folder"), i18n("Name:"), QLineEdit::Normal, QString(), &ok).trimmed();
                if (!ok || name.isEmpty() || name.contains('/') || name.startsWith('.')) return;
                QDir(folder()).mkpath(name);
                reload();
            });
        }
        menu.addAction(i18n("Reorder artworks"), [this]() {
            d->grid->reorder = true;
            d->grid->update();
            updateHeader();
        });
        menu.addAction(i18n("Trash (%1)", readTrash().size()), [this]() {
            d->trash = true;
            reload();
        });
        menu.addSeparator();
        menu.addAction(i18n("Back up all artworks (zip)…"), [this]() { MuscariaFiles::backUpArtworks(folder(), this); });
        menu.addAction(i18n("Add artworks from a backup…"), [this]() {
            MuscariaFiles::restoreArtworks(folder(), this, [this]() { reload(); });
        });
        menu.addSeparator();
        MuscariaExtras::addPenItems(&menu, this);
#ifdef Q_OS_ANDROID
        if (KisAndroidScaling *scaling = KisAndroidScaling::instance()) {
            if (scaling->isSupported()) {
                menu.addAction(i18n("Interface size…"), [scaling]() { scaling->showDialog(); });
            }
        }
#endif
        menu.addAction(i18n("Settings"), [this]() { if (settings) settings(); });
        menu.addAction(i18n("Advanced mode (Krita's desktop window)"), [this]() { if (advancedMode) advancedMode(); });
        menu.exec(gear->mapToGlobal(QPoint(gear->width() - menu.sizeHint().width(), gear->height())));
    });
    hl->addWidget(gear);
    layout->addWidget(d->header);

    d->grid = new ArtworkGrid(this);
    d->grid->tapped = [this](int i) {
        const Artwork a = d->grid->items[i];
        if (d->trash) {
            showOptions(i);
        } else if (a.isFolder) {
            s_currentSub = a.name;
            reload();
        } else if (openFile) {
            openFile(a.path);
        }
    };
    d->grid->held = [this](int i) { showOptions(i); };
    d->grid->moved = [this](int from, int to) {
        QList<Artwork> &items = d->grid->items;
        items.move(from, to);
        QStringList names;
        for (const Artwork &a : items) if (!a.isFolder) names << QFileInfo(a.path).fileName();
        writeOrder(currentFolder(), names);
        d->grid->update();
    };
    layout->addWidget(d->grid, 1);

    d->bar = new PaintedWidget(this);
    d->bar->setFixedHeight(BAR_H);
    d->bar->painter = [](QPainter &p, const QRect &r) { p.fillRect(r, BAR_BG); };
    QHBoxLayout *bl = new QHBoxLayout(d->bar);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(0);
    auto addBar = [&](const QString &icon, const QString &label, std::function<void()> onClick) {
        TouchButton *b = new TouchButton(d->bar, TouchButton::Bar, icon, label);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(b, &QAbstractButton::clicked, this, onClick);
        bl->addWidget(b);
    };
    addBar("plus", i18n("New canvas"), [this]() {
        d->options->hide();
        d->customRow->hide();
        d->scrim->show();
        d->sheet->show();
        d->scrim->raise();
        d->sheet->raise();
    });
    addBar("folder", i18n("Open a file"), [this]() { if (openOther) openOther(); });
    layout->addWidget(d->bar);

    // ---- the New sheet: sizes, as in the prototype
    d->scrim = new PaintedWidget(this);
    d->scrim->painter = [](QPainter &p, const QRect &r) { p.fillRect(r, QColor(0, 0, 0, 90)); };
    d->scrim->pressed = [this]() { hideSheets(); };
    d->scrim->hide();
    d->sheet = new QFrame(this);
    d->sheet->setAutoFillBackground(true);
    QPalette pal = d->sheet->palette();
    pal.setColor(QPalette::Window, PANEL_BG);
    d->sheet->setPalette(pal);
    d->sheet->hide();
    QVBoxLayout *sl = new QVBoxLayout(d->sheet);
    sl->setContentsMargins(12, 10, 12, 12);
    sl->setSpacing(0);
    QLabel *title = new QLabel(i18n("New"), d->sheet);
    title->setStyleSheet("color: #ffffff; font-size: 17px; font-weight: bold; padding: 2px 2px 10px 2px;");
    sl->addWidget(title);

    d->addRowTo = [this](QFrame *sheet, QVBoxLayout *sl, const QString &text, const QString &size, std::function<void()> onClick) -> QPushButton * {
        QPushButton *b = new QPushButton(sheet);
        b->setStyleSheet(ROW_STYLE);
        b->setFocusPolicy(Qt::NoFocus);
        QHBoxLayout *rl = new QHBoxLayout(b);
        rl->setContentsMargins(16, 0, 16, 0);
        QLabel *l = new QLabel(text, b);
        QLabel *r = new QLabel(size, b);
        l->setStyleSheet("background: transparent; color: #1d1e21; font-size: 16px;");
        r->setStyleSheet("background: transparent; color: #3a3b40; font-size: 15px;");
        l->setAttribute(Qt::WA_TransparentForMouseEvents);
        r->setAttribute(Qt::WA_TransparentForMouseEvents);
        rl->addWidget(l);
        rl->addStretch(1);
        rl->addWidget(r);
        b->setMinimumHeight(48);
        connect(b, &QPushButton::clicked, this, onClick);
        sl->addWidget(b);
        return b;
    };
    auto addRow = [&](const QString &text, const QString &size, std::function<void()> onClick) {
        d->addRowTo(d->sheet, sl, text, size, onClick);
    };
    auto create = [this](int w, int h) {
        d->scrim->hide();
        d->sheet->hide();
        if (newCanvas) newCanvas(w, h);
    };

    addRow(i18n("Import a picture"), QString(), [this]() {
        d->scrim->hide();
        d->sheet->hide();
        if (openOther) openOther();
    });

    KisConfig cfg(true);
    const int cw = cfg.readEntry<int>("MuscariaCustomWidth", 2000), ch = cfg.readEntry<int>("MuscariaCustomHeight", 2000);
    addRow(i18n("Custom"), QString("%1 × %2").arg(cw).arg(ch), [this]() { d->customRow->setVisible(!d->customRow->isVisible()); });
    d->customRow = new QWidget(d->sheet);
    d->customRow->setAutoFillBackground(true);
    QPalette cp = d->customRow->palette();
    cp.setColor(QPalette::Window, QColor(0xec, 0xec, 0xf0));
    d->customRow->setPalette(cp);
    QHBoxLayout *cl = new QHBoxLayout(d->customRow);
    cl->setContentsMargins(16, 8, 16, 8);
    d->customW = new QLineEdit(QString::number(cw), d->customRow);
    d->customH = new QLineEdit(QString::number(ch), d->customRow);
    for (QLineEdit *e : {d->customW, d->customH}) {
        e->setValidator(new QIntValidator(16, 8000, e));
        e->setStyleSheet(EDIT_STYLE);
        e->setFixedWidth(90);
        e->setInputMethodHints(Qt::ImhDigitsOnly);
    }
    QLabel *times = new QLabel("×", d->customRow);
    times->setStyleSheet("color: #1d1e21; font-size: 16px;");
    QPushButton *make = new QPushButton(i18n("Create"), d->customRow);
    make->setStyleSheet(CREATE_STYLE);
    connect(make, &QPushButton::clicked, this, [this, create]() {
        const int w = qBound(16, d->customW->text().toInt(), 8000), h = qBound(16, d->customH->text().toInt(), 8000);
        KisConfig cfg(false);
        cfg.writeEntry("MuscariaCustomWidth", w);
        cfg.writeEntry("MuscariaCustomHeight", h);
        QGuiApplication::inputMethod()->hide();
        create(w, h);
    });
    cl->addWidget(d->customW);
    cl->addWidget(times);
    cl->addWidget(d->customH);
    cl->addStretch(1);
    cl->addWidget(make);
    d->customRow->hide();
    sl->addWidget(d->customRow);

    QScreen *screen = QGuiApplication::primaryScreen();
    const QSize px = screen ? screen->size() * screen->devicePixelRatio() : QSize(1080, 1920);
    const int sw = qMin(px.width(), px.height()), sh = qMax(px.width(), px.height());
    const struct { QString name; int w, h; } sizes[] = {
        {i18n("This screen"), sw, sh},
        {i18n("Square"), 2048, 2048},
        {i18n("3 : 4"), 1536, 2048},
        {i18n("9 : 16"), 1080, 1920},
        {i18n("Wide 16 : 9"), 1920, 1080},
        {i18n("Comic page"), 1500, 2100},
        {i18n("A4 at 150 dpi"), 1240, 1754},
    };
    for (const auto &s : sizes) {
        const int w = s.w, h = s.h;
        addRow(s.name, QString("%1 × %2").arg(w).arg(h), [create, w, h]() { create(w, h); });
    }
    QLabel *note = new QLabel(i18n("Bigger canvases leave room for fewer layers on a phone."), d->sheet);
    note->setStyleSheet("color: #d3d5da; font-size: 13px; padding-top: 8px;");
    note->setWordWrap(true);
    sl->addWidget(note);

    // ---- the options sheet for one artwork (hold a tile). A sheet, not a QMenu: a menu
    // opened under the finger on Android picks the item the finger lifts on.
    auto makeSheet = [this](QLabel *&title) {
        QFrame *sheet = new QFrame(this);
        sheet->setAutoFillBackground(true);
        QPalette pal = sheet->palette();
        pal.setColor(QPalette::Window, PANEL_BG);
        sheet->setPalette(pal);
        sheet->hide();
        QVBoxLayout *l = new QVBoxLayout(sheet);
        l->setContentsMargins(12, 10, 12, 12);
        l->setSpacing(0);
        title = new QLabel(sheet);
        title->setStyleSheet("color: #ffffff; font-size: 17px; font-weight: bold; padding: 2px 2px 10px 2px;");
        l->addWidget(title);
        return qMakePair(sheet, l);
    };
    const auto options = makeSheet(d->optionsTitle);
    d->options = options.first;
    d->optionsLayout = options.second;
}

void KisTouchGallery::setOptionRows(const QList<QPair<QString, std::function<void()>>> &rows)
{
    for (QWidget *w : d->optionRows) {
        w->hide();
        d->optionsLayout->removeWidget(w);
        w->deleteLater();
    }
    d->optionRows.clear();
    for (const auto &row : rows) {
        const std::function<void()> job = row.second;
        d->optionRows << d->addRowTo(d->options, d->optionsLayout, row.first, QString(), [this, job]() {
            hideSheets();
            job();
        });
    }
}

QString KisTouchGallery::currentFolder()
{
    return s_currentSub.isEmpty() ? folder() : folder() + "/" + s_currentSub;
}

void KisTouchGallery::goBack()
{
    if (d->grid->reorder) {
        d->grid->reorder = false;
    } else if (d->trash) {
        d->trash = false;
    } else {
        s_currentSub.clear();
    }
    reload();
}

bool KisTouchGallery::canGoBack() const
{
    return d->grid->reorder || d->trash || !s_currentSub.isEmpty();
}

void KisTouchGallery::updateHeader()
{
    d->back->setVisible(canGoBack());
    d->done->setVisible(d->grid->reorder);
    d->gear->setVisible(!d->grid->reorder);
    d->header->update();
}

void KisTouchGallery::moveArtwork(const QString &path)
{
    QList<QPair<QString, std::function<void()>>> rows;
    auto moveTo = [this, path](const QString &dir) {
        const QFileInfo fi(path);
        if (QFileInfo(dir) == QFileInfo(fi.absolutePath())) return;
        QFile::rename(path, uniquePath(dir, fi.completeBaseName(), ".kra"));
        reload();
    };
    if (!s_currentSub.isEmpty()) rows << qMakePair(i18n("My Gallery (no folder)"), std::function<void()>([moveTo]() { moveTo(folder()); }));
    for (const QFileInfo &fi : QDir(folder()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (fi.fileName() == s_currentSub) continue;
        const QString dir = fi.absoluteFilePath();
        rows << qMakePair(fi.fileName(), std::function<void()>([moveTo, dir]() { moveTo(dir); }));
    }
    rows << qMakePair(i18n("New folder…"), std::function<void()>([this, moveTo]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, i18n("New folder"), i18n("Name:"), QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty() || name.contains('/') || name.startsWith('.')) return;
        QDir(folder()).mkpath(name);
        moveTo(folder() + "/" + name);
    }));
    QTimer::singleShot(0, this, [this, rows]() {
        d->optionsTitle->setText(i18n("Move to"));
        setOptionRows(rows);
        placeSheets();
        d->scrim->show();
        d->options->show();
        d->scrim->raise();
        d->options->raise();
    });
}

void KisTouchGallery::showOptions(int item)
{
    d->optionsItem = item;
    const Artwork a = d->grid->items[item];
    d->optionsTitle->setText(QFontMetrics(d->optionsTitle->font()).elidedText(a.name, Qt::ElideRight, width() - 60));
    QList<QPair<QString, std::function<void()>>> rows;
    using Job = std::function<void()>;
    const QString path = a.path, name = a.name;
    if (d->trash) {
        const QString file = QFileInfo(path).fileName();
        rows << qMakePair(i18n("Restore"), Job([this, file]() { restoreFromTrash(file); reload(); }));
        rows << qMakePair(i18n("Delete for good…"), Job([this, file, name]() {
            if (QMessageBox::question(this, i18n("Delete"), i18n("Delete \"%1\" for good? This can't be undone.", name),
                                      QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
            deleteFromTrash(file);
            reload();
        }));
    } else if (a.isFolder) {
        rows << qMakePair(i18n("Open"), Job([this, name]() { s_currentSub = name; reload(); }));
        rows << qMakePair(i18n("Rename"), Job([this, path, name]() {
            bool ok = false;
            const QString newName = QInputDialog::getText(this, i18n("Rename"), i18n("Name:"), QLineEdit::Normal, name, &ok).trimmed();
            if (!ok || newName.isEmpty() || newName == name || newName.contains('/') || newName.startsWith('.')) return;
            if (QFileInfo::exists(folder() + "/" + newName)) {
                QMessageBox::warning(this, i18n("Rename"), i18n("There is already a folder called %1.", newName));
                return;
            }
            QDir(folder()).rename(name, newName);
            reload();
        }));
        rows << qMakePair(i18n("Delete the folder (keeps its artworks)"), Job([this, path]() {
            QDir dir(path);
            for (const QFileInfo &fi : dir.entryInfoList({"*.kra"}, QDir::Files)) {
                if (fi.fileName().endsWith("-autosave.kra")) { QFile::remove(fi.absoluteFilePath()); continue; }
                QFile::rename(fi.absoluteFilePath(), uniquePath(folder(), fi.completeBaseName(), ".kra"));
            }
            QFile::remove(path + "/.order");
            QDir(folder()).rmdir(QFileInfo(path).fileName());
            reload();
        }));
    } else {
        rows << qMakePair(i18n("Open"), Job([this, path]() { if (openFile) openFile(path); }));
        rows << qMakePair(i18n("Duplicate"), Job([this, path, name]() {
            QFile::copy(path, uniquePath(QFileInfo(path).absolutePath(), name, ".kra"));
            reload();
        }));
        rows << qMakePair(i18n("Rename"), Job([this, path, name]() {
            bool ok = false;
            const QString newName = QInputDialog::getText(this, i18n("Rename"), i18n("Name:"), QLineEdit::Normal, name, &ok).trimmed();
            if (!ok || newName.isEmpty() || newName == name || newName.contains('/')) return;
            const QString target = QFileInfo(path).absolutePath() + "/" + newName + ".kra";
            if (QFile::exists(target)) {
                QMessageBox::warning(this, i18n("Rename"), i18n("There is already an artwork called %1.", newName));
                return;
            }
            QFile::rename(path, target);
            reload();
        }));
        rows << qMakePair(i18n("Move to a folder…"), Job([this, path]() { moveArtwork(path); }));
        rows << qMakePair(i18n("Export as PSD…"), Job([this, path]() { MuscariaFiles::sharePsdOfArtwork(path, this); }));
        rows << qMakePair(i18n("Delete"), Job([this, path, name]() {
            if (QMessageBox::question(this, i18n("Delete"), i18n("Move \"%1\" to the trash? It stays there for 30 days.", name),
                                      QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes) {
                moveToTrash(path);
                reload();
            }
        }));
    }
    setOptionRows(rows);
    placeSheets();
    d->scrim->show();
    d->options->show();
    d->scrim->raise();
    d->options->raise();
}

void KisTouchGallery::hideSheets()
{
    d->scrim->hide();
    d->sheet->hide();
    d->options->hide();
}

void KisTouchGallery::placeSheets()
{
    if (!d->options) return;
    d->scrim->setGeometry(0, 0, width(), height() - BAR_H);
    for (QFrame *sheet : {d->sheet, d->options}) {
        const int h = qMin(sheet->sizeHint().height() + (sheet == d->sheet ? 60 : 10), height() - BAR_H - 40);
        // On a tablet the sheet keeps a phone-like width, in the middle.
        const int w = qMin(width() - 16, 640);
        sheet->setGeometry((width() - w) / 2, height() - BAR_H - h - 6, w, h);
    }
}

KisTouchGallery::~KisTouchGallery()
{
    delete d;
}

void KisTouchGallery::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    placeSheets();
}

void KisTouchGallery::reload()
{
    purgeTrash();
    QList<Artwork> items;
    if (d->trash) {
        QList<TrashEntry> list = readTrash();
        std::sort(list.begin(), list.end(), [](const TrashEntry &a, const TrashEntry &b) { return a.deleted > b.deleted; });
        for (const TrashEntry &e : list) {
            const QFileInfo fi(trashDir() + "/" + e.file);
            if (!fi.exists()) continue;
            Artwork a{fi.absoluteFilePath(), fi.completeBaseName(), fi.lastModified()};
            a.deleted = e.deleted;
            items << a;
        }
        d->grid->emptyText = i18n("The trash is empty.\nDeleted artworks stay here for 30 days.");
    } else {
        if (!s_currentSub.isEmpty() && !QFileInfo(currentFolder()).isDir()) s_currentSub.clear();
        const QString dirPath = currentFolder();
        QDir dir(dirPath);
        if (s_currentSub.isEmpty()) {
            for (const QFileInfo &fi : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
                Artwork f{fi.absoluteFilePath(), fi.fileName(), fi.lastModified()};
                f.isFolder = true;
                QFileInfoList inside = QDir(fi.absoluteFilePath()).entryInfoList({"*.kra"}, QDir::Files, QDir::Time);
                // Krita's autosaves (name.kra-autosave.kra on Android) are not artworks.
                inside.erase(std::remove_if(inside.begin(), inside.end(), [](const QFileInfo &x) { return x.fileName().endsWith("-autosave.kra"); }), inside.end());
                f.count = inside.size();
                for (int k = 0; k < qMin(3, int(inside.size())); ++k) f.inside << inside[k].absoluteFilePath();
                items << f;
            }
        }
        const QStringList order = readOrder(dirPath);
        QList<Artwork> unordered, ordered;
        QHash<QString, Artwork> byName;
        for (const QFileInfo &fi : dir.entryInfoList({"*.kra"}, QDir::Files, QDir::Time)) {
            if (fi.fileName().endsWith("-autosave.kra")) continue;
            const Artwork a{fi.absoluteFilePath(), fi.completeBaseName(), fi.lastModified()};
            if (order.contains(fi.fileName())) byName.insert(fi.fileName(), a);
            else unordered << a; // new ones first, newest at the top
        }
        for (const QString &n : order) if (byName.contains(n)) ordered << byName.value(n);
        items << unordered << ordered;
        d->grid->emptyText = s_currentSub.isEmpty() ? QString() : i18n("This folder is empty.\nHold an artwork and choose Move to a folder.");
    }
    d->grid->items = items;
    d->grid->update();
    updateHeader();
    hideSheets();
}
