/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchFilterPanel.h"

#include <QTimer>
#include <QVBoxLayout>

#include <klocalizedstring.h>

#include <KisGlobalResourcesInterface.h>
#include <KoColorSpaceRegistry.h>

#include <KisViewManager.h>
#include <filter/kis_filter.h>
#include <filter/kis_filter_configuration.h>
#include <filter/kis_filter_registry.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_node.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>

#include "KisTouchGenerators.h"
#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

struct FilterInfo {
    QString id;
    QString label;
};

const QList<QPair<QString, QList<FilterInfo>>> &filterGroups()
{
    static const QList<QPair<QString, QList<FilterInfo>>> groups = {
        // Ours, drawn on a new layer by KisTouchGeneratorPanel.
        {i18n("Comics"), {
            {"muscaria:lines", i18n("Line extraction")},
            {"muscaria:focus", i18n("Focus lines")},
            {"muscaria:speed", i18n("Speed lines")},
        }},
        {i18n("Adjust"), {
            {"hsvadjustment", i18n("Hue / Saturation")},
            {"brightnesscontrast", i18n("Brightness")},
            {"perchannel", i18n("Curves")},
            {"levels", i18n("Levels")},
            {"colorbalance", i18n("Colour balance")},
            {"gradientmap", i18n("Gradient map")},
            {"desaturate", i18n("Greyscale")},
            {"invert", i18n("Invert")},
            {"posterize", i18n("Posterize")},
            {"threshold", i18n("Threshold")},
            {"colortoalpha", i18n("Colour to alpha")},
        }},
        {i18n("Blur and sharpen"), {
            {"gaussian blur", i18n("Gaussian blur")},
            {"motion blur", i18n("Motion blur")},
            {"lens blur", i18n("Lens blur")},
            {"unsharp", i18n("Sharpen")},
        }},
        {i18n("Effects"), {
            {"pixelize", i18n("Mosaic")},
            {"noise", i18n("Noise")},
            {"oilpaint", i18n("Oil paint")},
            {"halftone", i18n("Halftone")},
            {"edge detection", i18n("Edges")},
            {"emboss all directions", i18n("Emboss")},
            {"wave", i18n("Wave")},
            {"raindrops", i18n("Raindrops")},
        }},
    };
    return groups;
}

const int COLUMNS = 4;
const int TILE_H = 112;
const int HEAD_H = 30;

/// Tiles with previews; scrolls by dragging.
class FilterGrid : public QWidget
{
public:
    struct Item {
        QString id;
        QString label;
        QString heading; // set on the first item of a group
        QImage preview;
        bool done {false};
    };
    QList<Item> items;
    QImage source;
    std::function<void(const QString &)> chosen;

    explicit FilterGrid(QWidget *parent) : QWidget(parent) {}

    void layoutItems()
    {
        m_rects.clear();
        m_heads.clear();
        const qreal w = width() / qreal(COLUMNS);
        qreal y = 0;
        int col = 0;
        for (const Item &it : items) {
            if (!it.heading.isEmpty()) {
                if (col) { y += TILE_H; col = 0; }
                m_heads << qMakePair(QRectF(4, y, width() - 8, HEAD_H), it.heading);
                y += HEAD_H;
            }
            m_rects << QRectF(col * w, y, w, TILE_H);
            if (++col == COLUMNS) { col = 0; y += TILE_H; }
        }
        m_total = int(y + (col ? TILE_H : 0));
    }

protected:
    void clamp() { m_scroll = qBound(0, m_scroll, qMax(0, m_total - height())); }

    void paintEvent(QPaintEvent *) override
    {
        if (m_rects.size() != items.size()) layoutItems();
        clamp();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(0, -m_scroll);
        QFont f = font();
        f.setPixelSize(14);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0xd3, 0xd5, 0xda));
        for (const auto &h : m_heads) p.drawText(h.first, Qt::AlignLeft | Qt::AlignVCenter, h.second);
        f.setBold(false);
        f.setPixelSize(12);
        p.setFont(f);
        for (int i = 0; i < items.size(); ++i) {
            const QRectF r = m_rects[i];
            if (r.bottom() < m_scroll || r.top() > m_scroll + height()) continue;
            const QRectF pic = r.adjusted(5, 4, -5, -26);
            QPainterPath clip;
            clip.addRoundedRect(pic, 6, 6);
            p.fillPath(clip, QColor(0xf4, 0xf4, 0xf6));
            const QImage &img = items[i].done ? items[i].preview : source;
            if (!img.isNull()) {
                p.save();
                p.setClipPath(clip);
                const QSizeF s = QSizeF(img.size()).scaled(pic.size(), Qt::KeepAspectRatioByExpanding);
                p.drawImage(QRectF(pic.center().x() - s.width() / 2, pic.center().y() - s.height() / 2, s.width(), s.height()), img);
                if (!items[i].done) p.fillRect(pic, QColor(0x46, 0x48, 0x4d, 140));
                p.restore();
            }
            p.setPen(Qt::white);
            p.drawText(QRectF(r.left() + 2, pic.bottom() + 2, r.width() - 4, 22), Qt::AlignCenter,
                       p.fontMetrics().elidedText(items[i].label, Qt::ElideRight, int(r.width() - 4)));
        }
    }

    void resizeEvent(QResizeEvent *) override { layoutItems(); }

    void mousePressEvent(QMouseEvent *e) override
    {
        m_press = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
        e->accept();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_moved || qAbs(e->pos().y() - m_press.y()) > 10) {
            m_moved = true;
            m_scroll = m_pressScroll - (e->pos().y() - m_press.y());
            clamp();
            update();
        }
        e->accept();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (!m_moved) {
            const QPointF pos(e->pos().x(), e->pos().y() + m_scroll);
            for (int i = 0; i < m_rects.size(); ++i) {
                if (m_rects[i].contains(pos) && chosen) {
                    chosen(items[i].id);
                    break;
                }
            }
        }
        e->accept();
    }

private:
    QList<QRectF> m_rects;
    QList<QPair<QRectF, QString>> m_heads;
    int m_total {0};
    int m_scroll {0};
    QPoint m_press;
    int m_pressScroll {0};
    bool m_moved {false};
};

} // namespace

struct KisTouchFilterPanel::Private
{
    KisViewManager *vm {nullptr};
    FilterGrid *grid {nullptr};
    QTimer *worker {nullptr};
};

QString KisTouchFilterPanel::filterLabel(const QString &filterId)
{
    for (const auto &group : filterGroups()) {
        for (const FilterInfo &f : group.second) {
            if (f.id == filterId) return f.label;
        }
    }
    return filterId;
}

KisTouchFilterPanel::KisTouchFilterPanel(KisViewManager *viewManager, QWidget *parent, bool adjustmentsOnly)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    d->grid = new FilterGrid(this);
    d->grid->chosen = [this](const QString &id) { if (chosen) chosen(id); };

    for (const auto &group : filterGroups()) {
        bool first = true;
        for (const FilterInfo &f : group.second) {
            if (f.id.startsWith("muscaria:") ? adjustmentsOnly : !KisFilterRegistry::instance()->contains(f.id)) continue;
            FilterGrid::Item it;
            it.id = f.id;
            it.label = f.label;
            if (first) it.heading = group.first;
            first = false;
            d->grid->items << it;
        }
    }

    // One preview at a time, so the screen stays responsive.
    d->worker = new QTimer(this);
    d->worker->setInterval(0);
    connect(d->worker, &QTimer::timeout, this, [this]() {
        for (FilterGrid::Item &it : d->grid->items) {
            if (it.done) continue;
            it.done = true;
            if (it.id.startsWith("muscaria:")) {
                const KisTouchGeneratorPanel::Kind kind = it.id == "muscaria:lines" ? KisTouchGeneratorPanel::LineExtraction
                    : it.id == "muscaria:focus" ? KisTouchGeneratorPanel::FocusLines : KisTouchGeneratorPanel::SpeedLines;
                it.preview = KisTouchGeneratorPanel::tilePreview(kind, d->grid->source);
                d->grid->update();
                return;
            }
            KisFilterSP filter = KisFilterRegistry::instance()->value(it.id);
            const QImage src = d->grid->source;
            if (filter && !src.isNull()) {
                const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
                KisPaintDeviceSP dev = new KisPaintDevice(cs);
                dev->convertFromQImage(src, nullptr);
                KisFilterConfigurationSP config = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
                if (config) {
                    filter->process(dev, QRect(QPoint(0, 0), src.size()), config);
                    it.preview = dev->convertToQImage(nullptr, 0, 0, src.width(), src.height());
                }
            }
            d->grid->update();
            return;
        }
        d->worker->stop();
    });

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(d->grid);
}

KisTouchFilterPanel::~KisTouchFilterPanel()
{
    delete d;
}

void KisTouchFilterPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    // Over white, so transparent parts show the way they look on the canvas.
    QImage src;
    // The whole picture: the current layer alone is often empty or hard to read.
    KisImageWSP image = d->vm->image();
    if (image && image->rootLayer()) {
        const QImage thumb = image->rootLayer()->createThumbnail(120, 120, Qt::KeepAspectRatio, KisThumbnailBoundsMode::Precise);
        if (!thumb.isNull()) {
            src = QImage(thumb.size(), QImage::Format_ARGB32);
            src.fill(Qt::white);
            QPainter p(&src);
            p.drawImage(0, 0, thumb);
        }
    }
    d->grid->source = src;
    for (FilterGrid::Item &it : d->grid->items) {
        it.done = false;
        it.preview = QImage();
    }
    d->grid->update();
    d->worker->start();
}

void KisTouchFilterPanel::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    d->worker->stop();
}
