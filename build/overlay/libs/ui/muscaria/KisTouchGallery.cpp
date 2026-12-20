/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchGallery.h"

#include <functional>

#include <QDateTime>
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

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const QColor PAPER(0xf2, 0xf1, 0xec);
const QColor LINK(0x4d, 0xa3, 0xff);

struct Artwork {
    QString path;
    QString name;
    QDateTime modified;
};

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
                       i18n("No artworks yet.\nTap + below to start a new canvas."));
            return;
        }
        p.translate(0, -m_scroll);
        f.setPixelSize(12);
        p.setFont(f);
        for (int i = 0; i < items.size(); ++i) {
            const QRectF r = tileRect(i);
            if (r.bottom() < m_scroll || r.top() > m_scroll + height()) continue;
            const QRectF box = r.adjusted(6, 0, -6, -26);
            const QImage img = preview(items[i]);
            QRectF pic = box;
            if (!img.isNull()) {
                const QSizeF s = QSizeF(img.size()).scaled(box.size(), Qt::KeepAspectRatio);
                pic = QRectF(box.center().x() - s.width() / 2, box.bottom() - s.height(), s.width(), s.height());
            }
            p.fillRect(pic.translated(2, 2), QColor(0, 0, 0, 40));
            p.fillRect(pic, Qt::white);
            if (!img.isNull()) p.drawImage(pic, img);
            if (i == m_pressItem && !m_moved) p.fillRect(pic, QColor(77, 163, 255, 60));
            p.setPen(QColor(0x2a, 0x2b, 0x30));
            p.drawText(QRectF(r.left(), box.bottom() + 4, r.width(), 20), Qt::AlignCenter,
                       p.fontMetrics().elidedText(items[i].name, Qt::ElideRight, int(r.width() - 6)));
        }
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
            const int item = itemAt(e->pos());
            if (item >= 0) openOptions(item);
            return;
        }
        if (e->button() != Qt::LeftButton) return;
        m_press = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
        m_swallow = false;
        m_pressItem = itemAt(e->pos());
        if (m_pressItem >= 0) m_hold.start();
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_swallow) {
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
    int optionsItem {-1};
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
        p.drawText(r, Qt::AlignCenter, i18n("My Gallery (%1)", d->grid->items.size()));
    };
    QHBoxLayout *hl = new QHBoxLayout(d->header);
    hl->setContentsMargins(4, 0, 4, 0);
    hl->addStretch(1);
    TouchButton *gear = new TouchButton(d->header, TouchButton::Bar, "gear", i18n("Settings"));
    gear->setFixedSize(52, 52);
    connect(gear, &QAbstractButton::clicked, this, [this, gear]() {
        QMenu menu(this);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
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
    d->grid->tapped = [this](int i) { if (openFile) openFile(d->grid->items[i].path); };
    d->grid->held = [this](int i) { showOptions(i); };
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

    auto addRowTo = [this](QFrame *sheet, QVBoxLayout *sl, const QString &text, const QString &size, std::function<void()> onClick) {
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
        return l;
    };
    auto addRow = [&](const QString &text, const QString &size, std::function<void()> onClick) {
        addRowTo(d->sheet, sl, text, size, onClick);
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
    auto addOption = [this, addRowTo, options](const QString &text, std::function<void(const QString &path, const QString &name)> job) {
        addRowTo(options.first, options.second, text, QString(), [this, job]() {
            hideSheets();
            if (d->optionsItem < 0 || d->optionsItem >= d->grid->items.size()) return;
            const Artwork a = d->grid->items[d->optionsItem];
            job(a.path, a.name);
        });
    };
    addOption(i18n("Open"), [this](const QString &path, const QString &) { if (openFile) openFile(path); });
    addOption(i18n("Duplicate"), [this](const QString &path, const QString &name) {
        QString target;
        for (int n = 2; n < 1000; ++n) {
            target = QFileInfo(path).absolutePath() + "/" + name + QString(" (%1).kra").arg(n);
            if (!QFile::exists(target)) break;
        }
        QFile::copy(path, target);
        reload();
    });
    addOption(i18n("Rename"), [this](const QString &path, const QString &name) {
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
    });
    addOption(i18n("Delete"), [this](const QString &path, const QString &name) {
        if (QMessageBox::question(this, i18n("Delete"), i18n("Delete \"%1\"? This can't be undone.", name),
                                  QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Yes) {
            QFile::remove(path);
            reload();
        }
    });
}

void KisTouchGallery::showOptions(int item)
{
    d->optionsItem = item;
    d->optionsTitle->setText(QFontMetrics(d->optionsTitle->font()).elidedText(d->grid->items[item].name, Qt::ElideRight, width() - 60));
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
    QDir dir(folder());
    QList<Artwork> items;
    for (const QFileInfo &fi : dir.entryInfoList({"*.kra"}, QDir::Files, QDir::Time)) {
        items << Artwork{fi.absoluteFilePath(), fi.completeBaseName(), fi.lastModified()};
    }
    d->grid->items = items;
    d->grid->update();
    d->header->update();
    hideSheets();
}
