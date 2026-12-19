/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchMaterials.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>

#include <KoColor.h>
#include <KoColorSpaceConstants.h>
#include <KoColorSpaceRegistry.h>

#include <KisViewManager.h>
#include <kis_canvas_resource_provider.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_layer.h>
#include <kis_node_commands_adapter.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_painter.h>
#include <kis_selection.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

enum Material {
    Dots10, Dots20, Dots30, Dots50, Dots70, DotFade, Lines, Hatch, Sand,
    Checks, Stripes, Polka, Grid, Bricks, Waves, Stars, Hearts, Scales,
    Grain, Weave, Clouds,
};

struct MaterialInfo {
    Material id;
    QString label;
    QString heading; // on the first of a group
};

const QList<MaterialInfo> &materials()
{
    static const QList<MaterialInfo> list = {
        {Dots10, i18n("Dots 10%"), i18n("Screen tones")},
        {Dots20, i18n("Dots 20%"), QString()},
        {Dots30, i18n("Dots 30%"), QString()},
        {Dots50, i18n("Dots 50%"), QString()},
        {Dots70, i18n("Dots 70%"), QString()},
        {DotFade, i18n("Dot fade"), QString()},
        {Lines, i18n("Lines"), QString()},
        {Hatch, i18n("Cross-hatch"), QString()},
        {Sand, i18n("Sand"), QString()},
        {Checks, i18n("Checks"), i18n("Patterns")},
        {Stripes, i18n("Stripes"), QString()},
        {Polka, i18n("Polka dots"), QString()},
        {Grid, i18n("Grid"), QString()},
        {Bricks, i18n("Bricks"), QString()},
        {Waves, i18n("Waves"), QString()},
        {Stars, i18n("Stars"), QString()},
        {Hearts, i18n("Hearts"), QString()},
        {Scales, i18n("Scales"), QString()},
        {Grain, i18n("Paper grain"), i18n("Paper")},
        {Weave, i18n("Canvas weave"), QString()},
        {Clouds, i18n("Clouds"), QString()},
    };
    return list;
}

QPainterPath starPath(qreal r)
{
    QPainterPath path;
    for (int i = 0; i < 10; ++i) {
        const qreal a = -M_PI / 2 + i * M_PI / 5;
        const qreal rr = i % 2 ? r * 0.42 : r;
        const QPointF p(rr * qCos(a), rr * qSin(a));
        if (i == 0) path.moveTo(p); else path.lineTo(p);
    }
    path.closeSubpath();
    return path;
}

QPainterPath heartPath(qreal r)
{
    QPainterPath path;
    path.moveTo(0, r * 0.9);
    path.cubicTo(-r * 1.3, 0, -r * 0.7, -r * 1.1, 0, -r * 0.4);
    path.cubicTo(r * 0.7, -r * 1.1, r * 1.3, 0, 0, r * 0.9);
    return path;
}

/// Random values on a coarse grid, smoothly enlarged: soft blotches.
QImage cloudsAlpha(const QSize &size, qreal cell, quint32 seed, int maxAlpha)
{
    const int gw = qMax(2, int(size.width() / (cell * 6)) + 2), gh = qMax(2, int(size.height() / (cell * 6)) + 2);
    QImage small(gw, gh, QImage::Format_ARGB32);
    QRandomGenerator rng(seed);
    for (int y = 0; y < gh; ++y) {
        for (int x = 0; x < gw; ++x) small.setPixel(x, y, qRgba(0, 0, 0, rng.bounded(maxAlpha + 1)));
    }
    return small.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

/// Draws a material at @p size. @p cell is the repeat size in pixels.
QImage renderMaterial(Material m, const QSize &size, qreal cell, qreal angle, const QColor &ink, quint32 seed)
{
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const qreal w = size.width(), h = size.height();
    cell = qMax(2.0, cell);

    // Per-pixel materials.
    if (m == Sand || m == Grain) {
        QRandomGenerator rng(seed);
        const QRgb rgb = ink.rgb() & 0xffffff;
        for (int y = 0; y < size.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < size.width(); ++x) {
                const int a = m == Sand ? (rng.bounded(100) < 28 ? 255 : 0) : rng.bounded(70);
                line[x] = qPremultiply((QRgb(a) << 24) | rgb);
            }
        }
        return img;
    }
    if (m == Clouds) {
        const QImage alpha = cloudsAlpha(size, cell, seed, 150);
        QPainter g(&img);
        g.fillRect(img.rect(), ink);
        g.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        g.drawImage(0, 0, alpha);
        g.end();
        return img;
    }

    QPainter g(&img);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    g.setBrush(ink);
    // Rotated materials are drawn over a square that covers the canvas at any angle.
    const qreal reach = qSqrt(w * w + h * h) / 2 + cell * 2;
    const bool rotates = m <= Hatch || m == Stripes || m == Waves || m == Weave;
    g.translate(w / 2, h / 2);
    if (rotates) g.rotate(angle);
    const int n = int(reach / cell) + 1;

    auto dotsAt = [&](std::function<qreal(qreal x, qreal y)> cover) {
        for (int j = -n; j <= n; ++j) {
            for (int i = -n; i <= n; ++i) {
                const QPointF c(i * cell, j * cell);
                // The fade follows the canvas from top to bottom, whatever the angle.
                const QPointF onCanvas = g.transform().map(c);
                const qreal r = cell * qSqrt(qBound(0.0, cover(onCanvas.x(), onCanvas.y()), 0.9) / M_PI);
                if (r > 0.2) g.drawEllipse(c, r, r);
            }
        }
    };
    auto lines = [&](qreal thickness, bool both) {
        for (int j = -n; j <= n; ++j) {
            g.drawRect(QRectF(-reach, j * cell - thickness / 2, 2 * reach, thickness));
            if (both) g.drawRect(QRectF(j * cell - thickness / 2, -reach, thickness, 2 * reach));
        }
    };
    auto shapes = [&](const QPainterPath &shape, qreal step) {
        const int k = int(reach / step) + 1;
        for (int j = -k; j <= k; ++j) {
            for (int i = -k; i <= k; ++i) {
                g.save();
                g.translate(i * step + (j % 2 ? step / 2 : 0), j * step * 0.87);
                g.drawPath(shape);
                g.restore();
            }
        }
    };

    switch (m) {
    case Dots10: dotsAt([](qreal, qreal) { return 0.10; }); break;
    case Dots20: dotsAt([](qreal, qreal) { return 0.20; }); break;
    case Dots30: dotsAt([](qreal, qreal) { return 0.30; }); break;
    case Dots50: dotsAt([](qreal, qreal) { return 0.50; }); break;
    case Dots70: dotsAt([](qreal, qreal) { return 0.70; }); break;
    case DotFade: dotsAt([h](qreal, qreal y) { return 0.75 * y / qMax(1.0, h); }); break;
    case Lines: lines(cell * 0.3, false); break;
    case Hatch: lines(cell * 0.18, true); break;
    case Checks: {
        const int k = int(reach / (cell * 2)) + 1;
        for (int j = -k; j <= k; ++j) {
            for (int i = -k; i <= k; ++i) {
                if ((i + j) % 2 == 0) g.drawRect(QRectF(i * cell * 2, j * cell * 2, cell * 2, cell * 2));
            }
        }
        break;
    }
    case Stripes: {
        const int k = int(reach / (cell * 3)) + 1;
        for (int j = -k; j <= k; ++j) g.drawRect(QRectF(-reach, j * cell * 3, 2 * reach, cell * 1.5));
        break;
    }
    case Polka: {
        QPainterPath dot;
        dot.addEllipse(QPointF(0, 0), cell * 0.9, cell * 0.9);
        shapes(dot, cell * 3.5);
        break;
    }
    case Grid:
        lines(qMax(1.0, cell * 0.1), true);
        break;
    case Bricks: {
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(ink, qMax(1.0, cell * 0.2)));
        const qreal bw = cell * 4, bh = cell * 2;
        const int k = int(reach / bh) + 1;
        for (int j = -k; j <= k; ++j) {
            for (int i = -k; i <= k; ++i) {
                g.drawRect(QRectF(i * bw + (j % 2 ? bw / 2 : 0), j * bh, bw, bh));
            }
        }
        break;
    }
    case Waves: {
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(ink, qMax(1.0, cell * 0.25), Qt::SolidLine, Qt::RoundCap));
        const qreal step = cell * 2;
        const int k = int(reach / step) + 1;
        for (int j = -k; j <= k; ++j) {
            QPainterPath wave;
            wave.moveTo(-reach, j * step);
            for (qreal x = -reach; x <= reach; x += cell * 0.25) {
                wave.lineTo(x, j * step + qSin(x / cell * M_PI / 2) * cell * 0.5);
            }
            g.drawPath(wave);
        }
        break;
    }
    case Stars: shapes(starPath(cell * 1.1), cell * 3.5); break;
    case Hearts: shapes(heartPath(cell), cell * 3.5); break;
    case Scales: {
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(ink, qMax(1.0, cell * 0.18)));
        const qreal r = cell * 1.5;
        const int k = int(reach / r) + 2;
        for (int j = -k; j <= k; ++j) {
            for (int i = -k; i <= k; ++i) {
                const QPointF c(i * 2 * r + (j % 2 ? r : 0), j * r);
                g.drawArc(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), 180 * 16, 180 * 16);
            }
        }
        break;
    }
    case Weave: {
        QColor soft = ink;
        soft.setAlpha(70);
        g.setBrush(soft);
        lines(cell * 0.35, true);
        g.resetTransform();
        g.setCompositionMode(QPainter::CompositionMode_SourceOver);
        QImage grain = renderMaterial(Grain, size, cell, 0, ink, seed);
        g.drawImage(0, 0, grain);
        break;
    }
    default:
        break;
    }
    g.end();
    return img;
}

const int COLUMNS = 4;
const int TILE_H = 104;
const int HEAD_H = 30;

/// Material tiles under headings; scrolls by dragging.
class MaterialGrid : public QWidget
{
public:
    QList<QImage> previews;
    std::function<void(int)> chosen;

    explicit MaterialGrid(QWidget *parent) : QWidget(parent) {}

    void layoutItems()
    {
        m_rects.clear();
        m_heads.clear();
        const qreal w = width() / qreal(COLUMNS);
        qreal y = 0;
        int col = 0;
        for (const MaterialInfo &it : materials()) {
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
        if (m_rects.size() != materials().size()) layoutItems();
        clamp();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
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
        for (int i = 0; i < m_rects.size(); ++i) {
            const QRectF r = m_rects[i];
            if (r.bottom() < m_scroll || r.top() > m_scroll + height()) continue;
            const QRectF pic = r.adjusted(5, 4, -5, -26);
            QPainterPath clip;
            clip.addRoundedRect(pic, 6, 6);
            p.fillPath(clip, Qt::white);
            if (i < previews.size() && !previews[i].isNull()) {
                p.save();
                p.setClipPath(clip);
                p.drawImage(pic.topLeft(), previews[i]);
                p.restore();
            }
            p.setPen(Qt::white);
            p.drawText(QRectF(r.left() + 2, pic.bottom() + 2, r.width() - 4, 22), Qt::AlignCenter,
                       p.fontMetrics().elidedText(materials()[i].label, Qt::ElideRight, int(r.width() - 4)));
        }
    }

    void resizeEvent(QResizeEvent *) override { layoutItems(); }

    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        if (e->button() != Qt::LeftButton) return;
        m_press = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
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
        e->accept();
        if (e->button() != Qt::LeftButton || m_moved) return;
        const QPointF pos(e->pos().x(), e->pos().y() + m_scroll);
        for (int i = 0; i < m_rects.size(); ++i) {
            if (m_rects[i].contains(pos) && chosen) {
                chosen(i);
                break;
            }
        }
    }

public:
    QSize tileSize() const
    {
        return QSize(qMax(10, int(width() / qreal(COLUMNS)) - 10), TILE_H - 30);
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

struct KisTouchMaterialPanel::Private
{
    KisViewManager *vm {nullptr};
    MaterialGrid *grid {nullptr};
    qreal size {10};   // repeat size, in canvas pixels
    qreal angle {45};
    QTimer *redraw {nullptr};

    void makePreviews()
    {
        const QSize tile = grid->tileSize();
        const qreal dpr = grid->devicePixelRatioF();
        grid->previews.clear();
        for (const MaterialInfo &m : materials()) {
            // The tile shows the material at about the size it gets on a phone-sized canvas.
            QImage img = renderMaterial(m.id, tile * dpr, size * 0.5 * dpr, angle, QColor(0x1d, 0x1e, 0x21), 7);
            img.setDevicePixelRatio(dpr);
            grid->previews << img;
        }
        grid->update();
    }

    void apply(int index)
    {
        KisImageSP image = vm->image().toStrongRef();
        if (!image || index < 0 || index >= materials().size()) return;
        image->waitForDone();
        const QRect bounds = image->bounds();
        const MaterialInfo &m = materials()[index];
        const QImage art = renderMaterial(m.id, bounds.size(), size, angle,
                                          vm->canvasResourceProvider()->fgColor().toQColor(),
                                          QRandomGenerator::global()->generate());

        KisPaintDeviceSP source = new KisPaintDevice(KoColorSpaceRegistry::instance()->rgb8());
        source->convertFromQImage(art.convertToFormat(QImage::Format_ARGB32), nullptr, 0, 0);
        KisPaintLayerSP layer = new KisPaintLayer(image, m.label, OPACITY_OPAQUE_U8);
        {
            // Only inside the selection, when there is one.
            KisPainter painter(layer->paintDevice(), image->globalSelection());
            painter.bitBlt(bounds.topLeft(), source, bounds);
        }
        KisNodeCommandsAdapter adapter(vm);
        KisLayerSP current = vm->activeLayer();
        if (current && current->parent()) {
            adapter.addNode(layer, current->parent(), current);
        } else {
            adapter.addNode(layer, image->root(), image->root()->childCount());
        }
    }
};

KisTouchMaterialPanel::KisTouchMaterialPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    d->grid = new MaterialGrid(this);
    d->grid->chosen = [this](int i) {
        d->apply(i);
        if (closePanel) closePanel();
    };
    layout->addWidget(d->grid, 1);

    d->redraw = new QTimer(this);
    d->redraw->setSingleShot(true);
    d->redraw->setInterval(120);
    connect(d->redraw, &QTimer::timeout, this, [this]() { d->makePreviews(); });

    auto addSlider = [&](const QString &name, qreal *field, qreal lo, qreal hi, qreal stepBy) {
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        QLabel *label = new QLabel(name, rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(70);
        TouchSlider *s = new TouchSlider(rowW);
        s->setFixedHeight(SLIDER_H);
        s->value = [field]() { return *field; };
        s->setValue = [this, field, lo, hi](qreal v) {
            *field = qBound(lo, v, hi);
            d->redraw->start();
        };
        s->toT = [lo, hi](qreal v) { return (v - lo) / (hi - lo); };
        s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
        s->step = [stepBy](qreal v, int dir) { return v + dir * stepBy; };
        s->format = [](qreal v) { return QString::number(qRound(v)); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
    };
    addSlider(i18n("Size"), &d->size, 4, 60, 1);
    addSlider(i18n("Angle"), &d->angle, 0, 90, 5);

    QLabel *note = new QLabel(i18n("Tap one to fill the selection, or the whole canvas, on a new layer in the current colour."), this);
    note->setWordWrap(true);
    note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    layout->addWidget(note);
}

KisTouchMaterialPanel::~KisTouchMaterialPanel()
{
    delete d;
}

void KisTouchMaterialPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    d->redraw->start();
}
