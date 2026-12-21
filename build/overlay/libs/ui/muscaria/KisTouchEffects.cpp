/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchEffects.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputMethod>
#include <QUuid>
#include <QLabel>
#include <QLineEdit>
#include <QPainterPath>
#include <QPushButton>
#include <QRandomGenerator>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>

#include <KisGlobalResourcesInterface.h>
#include <KoColor.h>
#include <KoColorSpaceConstants.h>
#include <KoColorSpaceRegistry.h>
#include <KoCanvasResourcesInterface.h>
#include <kis_psd_layer_style.h>
#include <psd.h>

#include <KisViewManager.h>
#include <commands_new/kis_set_layer_style_command.h>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_command_utils.h>
#include <kis_image.h>
#include <kis_layer.h>
#include <kis_node_commands_adapter.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_processing_applicator.h>
#include <kis_selection.h>
#include <kis_transaction.h>
#include <KoCanvasResourceProvider.h>
#include <kis_types.h>

#include "KisTouchQr.h"
#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const char *const CANCEL_STYLE =
    "QPushButton { background: #5b5d63; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #4b4d53; }";
const char *const ADD_STYLE =
    "QPushButton { background: #4859b5; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #3a4891; }";
const char *const EDIT_STYLE =
    "QLineEdit { background: #ffffff; color: #1d1e21; border: 1px solid #9a9ca3; border-radius: 6px;"
    " padding: 6px; font-size: 15px; }";

struct SliderDef {
    QString name;
    qreal lo, hi, def, step;
    int decimals;
};

struct EffectDef {
    QString id;
    QString label;
    QString group;
    bool newLayer {false};
    bool movable {false}; // tap the preview to move the middle
    QList<SliderDef> sliders;
};

const QList<EffectDef> &defs()
{
    static const QList<EffectDef> list = {
        {"muscaria:fx:fisheye", i18n("Fisheye"), i18n("Distort"), false, true,
         {{i18n("Strength"), -100, 100, 50, 5, 0}}},
        {"muscaria:fx:twirl", i18n("Twirl"), i18n("Distort"), false, true,
         {{i18n("Angle"), -720, 720, 180, 15, 0}, {i18n("Radius"), 10, 100, 60, 5, 0}}},
        {"muscaria:fx:polar", i18n("Polar"), i18n("Distort"), false, false,
         {{i18n("Turn back"), 0, 1, 0, 1, 0}}},
        {"muscaria:fx:ripple", i18n("Ripple"), i18n("Distort"), false, true,
         {{i18n("Height"), 0, 10, 1.5, 0.5, 1}, {i18n("Wavelength"), 1, 30, 6, 1, 0}}},
        {"muscaria:fx:godrays", i18n("God rays"), i18n("Light"), false, true,
         {{i18n("Strength"), 0, 300, 120, 10, 0}, {i18n("Length"), 5, 100, 50, 5, 0}, {i18n("Threshold"), 0, 95, 60, 5, 0}}},
        {"muscaria:fx:bloom", i18n("Bloom"), i18n("Light"), false, false,
         {{i18n("Radius"), 0.5, 15, 4, 0.5, 1}, {i18n("Strength"), 0, 300, 100, 10, 0}, {i18n("Threshold"), 0, 95, 65, 5, 0}}},
        {"muscaria:fx:cross", i18n("Cross filter"), i18n("Light"), false, false,
         {{i18n("Length"), 1, 40, 12, 1, 0}, {i18n("Threshold"), 50, 99, 85, 1, 0}, {i18n("Rays"), 2, 4, 2, 1, 0}}},
        {"muscaria:fx:glitch", i18n("Glitch"), i18n("Effects"), false, false,
         {{i18n("Amount"), 0, 100, 50, 5, 0}, {i18n("Colour split"), 0, 5, 1, 0.5, 1}}},
        {"muscaria:fx:retro", i18n("Retro game"), i18n("Effects"), false, false,
         {{i18n("Pixel size"), 0.2, 5, 1, 0.1, 1}, {i18n("Colours"), 2, 8, 4, 1, 0}, {i18n("Dither"), 0, 1, 1, 1, 0}}},
        {"muscaria:fx:chrome", i18n("Chrome"), i18n("Effects"), false, false,
         {{i18n("Bands"), 1, 6, 2, 0.5, 1}, {i18n("Smooth"), 0, 3, 0.5, 0.1, 1}}},
        {"muscaria:fx:stainedglass", i18n("Stained glass"), i18n("Effects"), false, false,
         {{i18n("Cell size"), 1, 20, 5, 0.5, 1}, {i18n("Lead"), 0, 2, 0.4, 0.1, 1}}},
        {"muscaria:fx:extrude", i18n("Extrude"), i18n("Effects"), false, false,
         {{i18n("Depth"), 0, 20, 4, 0.5, 1}, {i18n("Angle"), 0, 360, 45, 15, 0}, {i18n("Shade"), 0, 100, 50, 5, 0}}},
        {"muscaria:fx:anime", i18n("Anime background"), i18n("Effects"), false, false,
         {{i18n("Colours"), 3, 12, 6, 1, 0}, {i18n("Lines"), 0, 100, 50, 5, 0}, {i18n("Vivid"), 0, 100, 40, 5, 0}}},
        {"muscaria:fx:manga", i18n("Manga background"), i18n("Effects"), false, false,
         {{i18n("Dots"), 0.3, 3, 0.8, 0.1, 1}, {i18n("Lines"), 0, 100, 50, 5, 0}, {i18n("Contrast"), 0, 100, 50, 5, 0}}},
        {"muscaria:fx:rain", i18n("Rain"), i18n("Effects"), true, false,
         {{i18n("Amount"), 0, 100, 40, 5, 0}, {i18n("Length"), 1, 30, 8, 1, 0}, {i18n("Angle"), -45, 45, 15, 5, 0}}},
        {"muscaria:fx:qr", i18n("QR code"), i18n("Effects"), true, true,
         {{i18n("Size"), 10, 100, 40, 5, 0}}},
    };
    return list;
}

const EffectDef *findDef(const QString &id)
{
    for (const EffectDef &d : defs()) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

struct Params {
    qreal v[4] {0, 0, 0, 0};
    QPointF centre {0.5, 0.5};
    quint32 seed {1};
    QColor ink {Qt::black};
    QString text;
};

Params defaultParams(const EffectDef &d)
{
    Params p;
    for (int i = 0; i < d.sliders.size() && i < 4; ++i) p.v[i] = d.sliders[i].def;
    p.text = "https://";
    return p;
}

inline int lumOf(QRgb c)
{
    return (qRed(c) * 299 + qGreen(c) * 587 + qBlue(c) * 114) / 1000;
}

QImage premul(const QImage &img)
{
    return img.format() == QImage::Format_ARGB32_Premultiplied ? img : img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage blank(const QSize &size)
{
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    return img;
}

/// Bilinear sample of a premultiplied image; transparent outside.
QRgb sample(const QImage &img, qreal x, qreal y)
{
    x -= 0.5;
    y -= 0.5;
    const int x0 = qFloor(x), y0 = qFloor(y);
    const qreal fx = x - x0, fy = y - y0;
    const int w = img.width(), h = img.height();
    const qreal wt[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
    const int xs[4] = {x0, x0 + 1, x0, x0 + 1}, ys[4] = {y0, y0, y0 + 1, y0 + 1};
    qreal a = 0, r = 0, g = 0, b = 0;
    for (int k = 0; k < 4; ++k) {
        if (xs[k] < 0 || ys[k] < 0 || xs[k] >= w || ys[k] >= h) continue;
        const QRgb c = reinterpret_cast<const QRgb *>(img.constScanLine(ys[k]))[xs[k]];
        a += qAlpha(c) * wt[k];
        r += qRed(c) * wt[k];
        g += qGreen(c) * wt[k];
        b += qBlue(c) * wt[k];
    }
    return qRgba(qBound(0, qRound(r), 255), qBound(0, qRound(g), 255), qBound(0, qRound(b), 255), qBound(0, qRound(a), 255));
}

/// For each output pixel, where to read from (or false for transparent).
QImage remap(const QImage &src, const std::function<bool(qreal, qreal, qreal &, qreal &)> &map)
{
    QImage out = blank(src.size());
    for (int y = 0; y < out.height(); ++y) {
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            qreal sx, sy;
            if (map(x + 0.5, y + 0.5, sx, sy)) o[x] = sample(src, sx, sy);
        }
    }
    return out;
}

void boxBlurPass(QImage &img, int r, bool horizontal)
{
    const int w = img.width(), h = img.height();
    const int n = horizontal ? w : h, lines = horizontal ? h : w;
    QVector<QRgb> line(n), outLine(n);
    for (int l = 0; l < lines; ++l) {
        for (int i = 0; i < n; ++i) {
            line[i] = horizontal ? reinterpret_cast<const QRgb *>(img.constScanLine(l))[i]
                                 : reinterpret_cast<const QRgb *>(img.constScanLine(i))[l];
        }
        int sa = 0, sr = 0, sg = 0, sb = 0;
        const int win = 2 * r + 1;
        for (int i = -r; i <= r; ++i) {
            const QRgb c = line[qBound(0, i, n - 1)];
            sa += qAlpha(c); sr += qRed(c); sg += qGreen(c); sb += qBlue(c);
        }
        for (int i = 0; i < n; ++i) {
            outLine[i] = qRgba(sr / win, sg / win, sb / win, sa / win);
            const QRgb add = line[qMin(n - 1, i + r + 1)], sub = line[qMax(0, i - r)];
            sa += qAlpha(add) - qAlpha(sub);
            sr += qRed(add) - qRed(sub);
            sg += qGreen(add) - qGreen(sub);
            sb += qBlue(add) - qBlue(sub);
        }
        for (int i = 0; i < n; ++i) {
            if (horizontal) reinterpret_cast<QRgb *>(img.scanLine(l))[i] = outLine[i];
            else reinterpret_cast<QRgb *>(img.scanLine(i))[l] = outLine[i];
        }
    }
}

/// A soft blur of about @p radius pixels; big radii are blurred small and scaled back.
QImage blurred(const QImage &src, qreal radius)
{
    if (radius < 0.5) return src;
    QImage img = premul(src);
    qreal f = 1;
    if (radius > 4) {
        f = qMin(radius / 4, 16.0);
        img = img.scaled(qMax(1, qRound(img.width() / f)), qMax(1, qRound(img.height() / f)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    const int r = qMax(1, qRound(radius / f / 1.7));
    for (int pass = 0; pass < 3; ++pass) {
        boxBlurPass(img, r, true);
        boxBlurPass(img, r, false);
    }
    if (f > 1) img = img.scaled(src.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return img;
}

/// The bright parts only (above @p threshold, 0..1), keeping their colour.
QImage brightPass(const QImage &src, qreal threshold)
{
    QImage out = premul(src).copy();
    const int t = qBound(0, qRound(threshold * 255), 254);
    for (int y = 0; y < out.height(); ++y) {
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb c = o[x];
            const int a = qAlpha(c);
            if (!a) continue;
            const int l = lumOf(qUnpremultiply(c));
            const qreal k = qMax(0, l - t) / qreal(255 - t) * a / 255.0;
            o[x] = qRgba(qRound(qRed(c) * k), qRound(qGreen(c) * k), qRound(qBlue(c) * k), qRound(a * k));
        }
    }
    return out;
}

void addLight(QImage &dst, const QImage &light, qreal strength)
{
    QPainter g(&dst);
    g.setCompositionMode(QPainter::CompositionMode_Plus);
    for (qreal s = strength; s > 0.001; s -= 1) {
        g.setOpacity(qMin(1.0, s));
        g.drawImage(0, 0, light);
    }
}

QImage sobel(const QImage &src)
{
    const QImage img = premul(src);
    const int w = img.width(), h = img.height();
    QImage out(w, h, QImage::Format_Grayscale8);
    out.fill(0);
    QVector<int> l(w * h);
    for (int y = 0; y < h; ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            // As if over white, so lines on a transparent layer count.
            const QRgb c = in[x];
            const int a = qAlpha(c);
            l[y * w + x] = (lumOf(c) * 255 + (255 - a) * 255) / 255;
        }
    }
    for (int y = 1; y < h - 1; ++y) {
        uchar *o = out.scanLine(y);
        for (int x = 1; x < w - 1; ++x) {
            auto L = [&](int dx, int dy) { return l[(y + dy) * w + x + dx]; };
            const int gx = -L(-1, -1) - 2 * L(-1, 0) - L(-1, 1) + L(1, -1) + 2 * L(1, 0) + L(1, 1);
            const int gy = -L(-1, -1) - 2 * L(0, -1) - L(1, -1) + L(-1, 1) + 2 * L(0, 1) + L(1, 1);
            o[x] = uchar(qMin(255, int(qSqrt(gx * gx + gy * gy) / 4)));
        }
    }
    return out;
}

const int BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

/// Runs the effect. @p src is the layer (any format); the result is premultiplied and
/// the same size: the new picture of the layer, or for new-layer effects the new layer.
QImage process(const QString &id, const QImage &srcIn, const Params &p)
{
    const QImage src = premul(srcIn);
    const int w = src.width(), h = src.height();
    if (w < 2 || h < 2) return src;
    const qreal shortSide = qMin(w, h);
    const QPointF c(p.centre.x() * w, p.centre.y() * h);
    QRandomGenerator rng(p.seed);

    if (id == "muscaria:fx:fisheye") {
        const qreal R = shortSide / 2;
        const qreal k = p.v[0] / 100.0;
        return remap(src, [=](qreal x, qreal y, qreal &sx, qreal &sy) {
            const qreal dx = x - c.x(), dy = y - c.y();
            const qreal r = qSqrt(dx * dx + dy * dy) / R;
            if (r >= 1 || r < 1e-6) { sx = x; sy = y; return true; }
            const qreal rr = k >= 0 ? qPow(r, 1 + k) : qPow(r, 1 / (1 - k));
            sx = c.x() + dx * rr / r;
            sy = c.y() + dy * rr / r;
            return true;
        });
    }
    if (id == "muscaria:fx:twirl") {
        const qreal R = p.v[1] / 100.0 * shortSide / 2 * 1.4;
        const qreal a = qDegreesToRadians(p.v[0]);
        return remap(src, [=](qreal x, qreal y, qreal &sx, qreal &sy) {
            const qreal dx = x - c.x(), dy = y - c.y();
            const qreal r = qSqrt(dx * dx + dy * dy);
            if (r >= R) { sx = x; sy = y; return true; }
            const qreal t = 1 - r / R;
            const qreal th = qAtan2(dy, dx) - a * t * t;
            sx = c.x() + r * qCos(th);
            sy = c.y() + r * qSin(th);
            return true;
        });
    }
    if (id == "muscaria:fx:polar") {
        const QPointF m(w / 2.0, h / 2.0);
        const qreal rmax = qSqrt(m.x() * m.x() + m.y() * m.y());
        const bool back = p.v[0] > 0.5;
        return remap(src, [=](qreal x, qreal y, qreal &sx, qreal &sy) {
            if (!back) {
                // The picture's rows become rings: the top in the middle.
                const qreal dx = x - m.x(), dy = y - m.y();
                qreal th = qAtan2(dx, -dy);
                if (th < 0) th += 2 * M_PI;
                sx = th / (2 * M_PI) * w;
                sy = qSqrt(dx * dx + dy * dy) / rmax * h;
            } else {
                const qreal th = x / w * 2 * M_PI;
                const qreal r = y / h * rmax;
                sx = m.x() + r * qSin(th);
                sy = m.y() - r * qCos(th);
            }
            return true;
        });
    }
    if (id == "muscaria:fx:ripple") {
        const qreal amp = p.v[0] / 100.0 * shortSide;
        const qreal len = qMax(2.0, p.v[1] / 100.0 * shortSide);
        return remap(src, [=](qreal x, qreal y, qreal &sx, qreal &sy) {
            const qreal dx = x - c.x(), dy = y - c.y();
            const qreal r = qSqrt(dx * dx + dy * dy);
            if (r < 1e-6) { sx = x; sy = y; return true; }
            const qreal rr = r + amp * qSin(2 * M_PI * r / len);
            sx = c.x() + dx * rr / r;
            sy = c.y() + dy * rr / r;
            return true;
        });
    }
    if (id == "muscaria:fx:godrays") {
        const qreal f = qMax(1.0, qMax(w, h) / 360.0);
        QImage small = brightPass(src, p.v[2] / 100.0).scaled(qMax(1, qRound(w / f)), qMax(1, qRound(h / f)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const QPointF sc(c.x() / f, c.y() / f);
        const qreal len = p.v[1] / 100.0;
        const int N = 48;
        QImage rays = blank(small.size());
        for (int y = 0; y < small.height(); ++y) {
            QRgb *o = reinterpret_cast<QRgb *>(rays.scanLine(y));
            for (int x = 0; x < small.width(); ++x) {
                qreal a = 0, r = 0, g = 0, b = 0, wsum = 0, wt = 1;
                for (int k = 0; k < N; ++k) {
                    const qreal t = 1 - len * k / N;
                    const QRgb s = sample(small, sc.x() + (x + 0.5 - sc.x()) * t, sc.y() + (y + 0.5 - sc.y()) * t);
                    a += qAlpha(s) * wt; r += qRed(s) * wt; g += qGreen(s) * wt; b += qBlue(s) * wt;
                    wsum += wt;
                    wt *= 0.97;
                }
                o[x] = qRgba(qRound(r / wsum), qRound(g / wsum), qRound(b / wsum), qRound(a / wsum));
            }
        }
        QImage out = src.copy();
        addLight(out, rays.scaled(src.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation), p.v[0] / 100.0);
        return out;
    }
    if (id == "muscaria:fx:bloom") {
        QImage glow = blurred(brightPass(src, p.v[2] / 100.0), p.v[0] / 100.0 * shortSide);
        QImage out = src.copy();
        addLight(out, glow, p.v[1] / 100.0);
        return out;
    }
    if (id == "muscaria:fx:cross") {
        const qreal f = qMax(1.0, qMax(w, h) / 300.0);
        const QImage small = brightPass(src, p.v[1] / 100.0).scaled(qMax(1, qRound(w / f)), qMax(1, qRound(h / f)), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        struct Spot { QPoint pos; int v; QRgb colour; };
        QList<Spot> spots;
        for (int y = 1; y < small.height() - 1; ++y) {
            for (int x = 1; x < small.width() - 1; ++x) {
                const QRgb s = small.pixel(x, y);
                const int v = qAlpha(s);
                if (v < 24) continue;
                bool peak = true;
                for (int dy = -1; dy <= 1 && peak; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if ((dx || dy) && qAlpha(small.pixel(x + dx, y + dy)) > v) { peak = false; break; }
                    }
                }
                if (peak) spots << Spot{QPoint(x, y), v, qUnpremultiply(s)};
            }
        }
        std::sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.v > b.v; });
        QList<QPoint> kept;
        QImage out = src.copy();
        QPainter g(&out);
        g.setRenderHint(QPainter::Antialiasing);
        g.setCompositionMode(QPainter::CompositionMode_Plus);
        const int rays = qRound(p.v[2]) * 2;
        const qreal len = p.v[0] / 100.0 * shortSide;
        const qreal width = qMax(1.2, shortSide * 0.003);
        for (const Spot &s : spots) {
            bool near = false;
            for (const QPoint &k : kept) {
                if ((k - s.pos).manhattanLength() < 6) { near = true; break; }
            }
            if (near) continue;
            kept << s.pos;
            if (kept.size() > 120) break;
            const QPointF at((s.pos.x() + 0.5) * f, (s.pos.y() + 0.5) * f);
            const qreal l = len * (0.4 + 0.6 * s.v / 255.0);
            QColor col = QColor(s.colour).lighter(130);
            for (int i = 0; i < rays; ++i) {
                const qreal a = M_PI / 4 + i * 2 * M_PI / rays;
                const QPointF end = at + QPointF(qCos(a), qSin(a)) * l;
                QLinearGradient grad(at, end);
                col.setAlpha(qMin(255, s.v + 60));
                grad.setColorAt(0, col);
                col.setAlpha(0);
                grad.setColorAt(1, col);
                g.setPen(QPen(QBrush(grad), width, Qt::SolidLine, Qt::RoundCap));
                g.drawLine(at, end);
            }
        }
        return out;
    }
    if (id == "muscaria:fx:glitch") {
        QImage out = src.copy();
        const int slices = 2 + qRound(p.v[0] / 6);
        for (int i = 0; i < slices; ++i) {
            const int y0 = rng.bounded(h);
            const int sh = qMax(1, int(h * (0.005 + rng.generateDouble() * 0.06)));
            const int shift = int((rng.generateDouble() - 0.5) * 2 * p.v[0] / 100.0 * 0.12 * w);
            for (int y = y0; y < qMin(h, y0 + sh); ++y) {
                const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
                QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                for (int x = 0; x < w; ++x) o[x] = in[((x - shift) % w + w) % w];
            }
        }
        const int split = qRound(p.v[1] / 100.0 * w);
        if (split) {
            const QImage base = out.copy();
            for (int y = 0; y < h; ++y) {
                const QRgb *in = reinterpret_cast<const QRgb *>(base.constScanLine(y));
                QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    const QRgb l = in[qBound(0, x - split, w - 1)], m = in[x], r = in[qBound(0, x + split, w - 1)];
                    const int a = qMax(qAlpha(m), qMax(qAlpha(l), qAlpha(r)));
                    o[x] = qRgba(qMin(a, qRed(l)), qMin(a, qGreen(m)), qMin(a, qBlue(r)), a);
                }
            }
        }
        return out;
    }
    if (id == "muscaria:fx:retro") {
        const QImage un = src.convertToFormat(QImage::Format_ARGB32);
        const int b = qMax(1, qRound(p.v[0] / 100.0 * shortSide));
        const int levels = qMax(2, qRound(p.v[1]));
        const bool dither = p.v[2] > 0.5;
        QImage out(w, h, QImage::Format_ARGB32);
        for (int by = 0; by < h; by += b) {
            for (int bx = 0; bx < w; bx += b) {
                qint64 sa = 0, sr = 0, sg = 0, sb = 0;
                int n = 0;
                for (int y = by; y < qMin(h, by + b); ++y) {
                    const QRgb *in = reinterpret_cast<const QRgb *>(un.constScanLine(y));
                    for (int x = bx; x < qMin(w, bx + b); ++x) {
                        const int a = qAlpha(in[x]);
                        sa += a; sr += qRed(in[x]) * a; sg += qGreen(in[x]) * a; sb += qBlue(in[x]) * a;
                        ++n;
                    }
                }
                const int a = int(sa / qMax(1, n));
                QRgb px = 0;
                if (a >= 128 && sa > 0) {
                    const qreal t = dither ? (BAYER[(by / b) % 4][(bx / b) % 4] + 0.5) / 16.0 - 0.5 : 0;
                    auto q = [&](qint64 sum) {
                        const qreal v = sum / qreal(sa) / 255.0 * (levels - 1) + t;
                        return qBound(0, qRound(qRound(v) * 255.0 / (levels - 1)), 255);
                    };
                    px = qRgba(q(sr), q(sg), q(sb), 255);
                }
                for (int y = by; y < qMin(h, by + b); ++y) {
                    QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                    for (int x = bx; x < qMin(w, bx + b); ++x) o[x] = px;
                }
            }
        }
        return premul(out);
    }
    if (id == "muscaria:fx:chrome") {
        const QImage soft = blurred(src, p.v[1] / 100.0 * shortSide).convertToFormat(QImage::Format_ARGB32);
        QImage out(w, h, QImage::Format_ARGB32);
        for (int y = 0; y < h; ++y) {
            const QRgb *in = reinterpret_cast<const QRgb *>(soft.constScanLine(y));
            QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const qreal l = lumOf(in[x]) / 255.0;
                const qreal v = 0.5 - 0.5 * qCos(l * p.v[0] * 2 * M_PI);
                o[x] = qRgba(qRound(38 + 210 * v), qRound(42 + 210 * v), qRound(52 + 200 * v), qAlpha(in[x]));
            }
        }
        return premul(out);
    }
    if (id == "muscaria:fx:stainedglass") {
        const qreal cs = qMax(3.0, p.v[0] / 100.0 * shortSide);
        const qreal lead = p.v[1] / 100.0 * shortSide;
        const int gw = int(w / cs) + 2, gh = int(h / cs) + 2;
        QVector<QPointF> seeds(gw * gh);
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                seeds[gy * gw + gx] = QPointF((gx + rng.generateDouble()) * cs, (gy + rng.generateDouble()) * cs);
            }
        }
        QVector<int> label(w * h), second(w * h);
        QVector<qint64> sums(gw * gh * 4, 0);
        QVector<int> counts(gw * gh, 0);
        for (int y = 0; y < h; ++y) {
            const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
            const int cy = int(y / cs);
            for (int x = 0; x < w; ++x) {
                const int cx = int(x / cs);
                qreal d1 = 1e18, d2 = 1e18;
                int s1 = 0, s2 = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int gx = cx + dx, gy = cy + dy;
                        if (gx < 0 || gy < 0 || gx >= gw || gy >= gh) continue;
                        const int s = gy * gw + gx;
                        const QPointF d = seeds[s] - QPointF(x + 0.5, y + 0.5);
                        const qreal dd = d.x() * d.x() + d.y() * d.y();
                        if (dd < d1) { d2 = d1; s2 = s1; d1 = dd; s1 = s; }
                        else if (dd < d2) { d2 = dd; s2 = s; }
                    }
                }
                label[y * w + x] = s1;
                second[y * w + x] = s2;
                const QRgb c = in[x];
                sums[s1 * 4] += qAlpha(c); sums[s1 * 4 + 1] += qRed(c); sums[s1 * 4 + 2] += qGreen(c); sums[s1 * 4 + 3] += qBlue(c);
                counts[s1]++;
            }
        }
        QImage out = blank(src.size());
        for (int y = 0; y < h; ++y) {
            QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const int s = label[y * w + x], s2 = second[y * w + x];
                const int n = qMax(1, counts[s]);
                const int a = int(sums[s * 4] / n);
                if (!a) continue;
                QRgb px = qRgba(int(sums[s * 4 + 1] / n), int(sums[s * 4 + 2] / n), int(sums[s * 4 + 3] / n), a);
                if (lead > 0.3) {
                    const QPointF pt(x + 0.5, y + 0.5);
                    const QPointF a1 = seeds[s], a2 = seeds[s2];
                    const qreal sep = QLineF(a1, a2).length();
                    const QPointF d1 = pt - a1, d2 = pt - a2;
                    const qreal border = ((d2.x() * d2.x() + d2.y() * d2.y()) - (d1.x() * d1.x() + d1.y() * d1.y())) / (2 * qMax(1e-6, sep));
                    if (border < lead / 2) {
                        const qreal k = qBound(0.0, lead / 2 - border, 1.0);
                        const int lv = 28;
                        px = qRgba(qRound(qRed(px) * (1 - k) + lv * a / 255.0 * k), qRound(qGreen(px) * (1 - k) + lv * a / 255.0 * k),
                                   qRound(qBlue(px) * (1 - k) + (lv + 4) * a / 255.0 * k), a);
                    }
                }
                o[x] = px;
            }
        }
        return out;
    }
    if (id == "muscaria:fx:extrude") {
        const qreal depth = p.v[0] / 100.0 * shortSide;
        const qreal a = qDegreesToRadians(p.v[1]);
        QImage dark = src.copy();
        const qreal k = 1 - p.v[2] / 100.0 * 0.85;
        for (int y = 0; y < h; ++y) {
            QRgb *o = reinterpret_cast<QRgb *>(dark.scanLine(y));
            for (int x = 0; x < w; ++x) o[x] = qRgba(qRound(qRed(o[x]) * k), qRound(qGreen(o[x]) * k), qRound(qBlue(o[x]) * k), qAlpha(o[x]));
        }
        QImage out = blank(src.size());
        QPainter g(&out);
        const int steps = qBound(1, qRound(depth), 160);
        for (int i = steps; i >= 1; --i) {
            const qreal d = depth * i / steps;
            g.drawImage(QPointF(d * qCos(a), d * qSin(a)), dark);
        }
        g.drawImage(0, 0, src);
        return out;
    }
    if (id == "muscaria:fx:anime" || id == "muscaria:fx:manga") {
        const QImage soft = blurred(src, shortSide * 0.003).convertToFormat(QImage::Format_ARGB32);
        const QImage edges = sobel(soft);
        const qreal lines = p.v[1] / 100.0;
        const int edgeT = qRound(90 - 70 * lines);
        QImage out(w, h, QImage::Format_ARGB32);
        if (id == "muscaria:fx:anime") {
            const int levels = qMax(2, qRound(p.v[0]));
            const qreal vivid = p.v[2] / 100.0;
            for (int y = 0; y < h; ++y) {
                const QRgb *in = reinterpret_cast<const QRgb *>(soft.constScanLine(y));
                const uchar *e = edges.constScanLine(y);
                QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    QColor col = QColor::fromRgb(in[x]).toHsv();
                    qreal hh = col.hsvHueF(), s = col.hsvSaturationF(), v = col.valueF();
                    s = qMin(1.0, s * (1 + vivid * 1.2));
                    v = qMin(1.0, (qFloor(v * levels) + 0.5) / levels * (1 + vivid * 0.15));
                    if (e[x] > edgeT && lines > 0) v *= 1 - qMin(1.0, (e[x] - edgeT) / 60.0) * lines;
                    QColor outc = QColor::fromHsvF(hh < 0 ? 0 : hh, s, v);
                    o[x] = qRgba(outc.red(), outc.green(), outc.blue(), qAlpha(in[x]));
                }
            }
        } else {
            const qreal dot = qMax(2.0, p.v[0] / 100.0 * shortSide);
            const qreal contrast = 1 + p.v[2] / 50.0;
            for (int y = 0; y < h; ++y) {
                const QRgb *in = reinterpret_cast<const QRgb *>(soft.constScanLine(y));
                const uchar *e = edges.constScanLine(y);
                QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    const int a = qAlpha(in[x]);
                    const int l0 = (lumOf(in[x]) * a + 255 * (255 - a)) / 255;
                    const int l = qBound(0, qRound((l0 - 128) * contrast + 128), 255);
                    int v;
                    if (l > 225) v = 255;
                    else if (l < 30) v = 0;
                    else {
                        const qreal u = (x + y) / M_SQRT2 / dot, t = (x - y) / M_SQRT2 / dot;
                        const qreal fu = u - qFloor(u) - 0.5, ft = t - qFloor(t) - 0.5;
                        const qreal d = qSqrt(fu * fu + ft * ft);
                        const qreal r = qSqrt(1 - l / 255.0) * 0.62;
                        v = d < r ? 0 : 255;
                    }
                    if (e[x] > edgeT && lines > 0 && qMin(1.0, (e[x] - edgeT) / 60.0) * lines > 0.4) v = 0;
                    o[x] = qRgba(v, v, v, a);
                }
            }
        }
        return premul(out);
    }
    if (id == "muscaria:fx:rain") {
        QImage out = blank(src.size());
        QPainter g(&out);
        g.setRenderHint(QPainter::Antialiasing);
        const int n = qRound(p.v[0] / 100.0 * 700 * (w * h) / (shortSide * shortSide));
        const qreal len = p.v[1] / 100.0 * shortSide;
        const qreal a = qDegreesToRadians(90.0 - p.v[2]);
        const QPointF dir(qCos(a), qSin(a));
        const qreal width = qMax(1.0, shortSide * 0.0016);
        for (int i = 0; i < n; ++i) {
            const QPointF at(rng.generateDouble() * w * 1.2 - w * 0.1, rng.generateDouble() * h * 1.2 - h * 0.1);
            const qreal l = len * (0.5 + rng.generateDouble());
            g.setPen(QPen(QColor(255, 255, 255, 80 + rng.bounded(110)), width * (0.6 + rng.generateDouble() * 0.8), Qt::SolidLine, Qt::RoundCap));
            g.drawLine(at, at + dir * l);
        }
        return out;
    }
    if (id == "muscaria:fx:qr") {
        QImage out = blank(src.size());
        const MuscariaQr::Matrix m = MuscariaQr::encode(p.text.toUtf8().toStdString());
        if (m.empty()) return out;
        const int n = int(m.size());
        const qreal side = p.v[0] / 100.0 * shortSide;
        const qreal mod = side / (n + 4);
        const QPointF topLeft(c.x() - side / 2, c.y() - side / 2);
        QPainter g(&out);
        g.fillRect(QRectF(topLeft, QSizeF(side, side)), Qt::white);
        g.setPen(Qt::NoPen);
        g.setBrush(p.ink);
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                if (m[y][x]) g.drawRect(QRectF(topLeft.x() + (x + 2) * mod, topLeft.y() + (y + 2) * mod, mod + 0.02, mod + 0.02));
            }
        }
        return out;
    }
    return src;
}

QImage overWhite(const QImage &img)
{
    QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::white);
    QPainter g(&out);
    g.drawImage(0, 0, img);
    return out;
}

void say(QWidget *parent, const QString &text)
{
    QWidget *top = parent ? parent->window() : nullptr;
    QLabel *l = new QLabel(text, top);
    l->setStyleSheet("background: rgba(30,31,34,230); color: white; font-size: 15px; padding: 10px 14px; border-radius: 8px;");
    l->setWordWrap(true);
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
    if (top) {
        l->setFixedWidth(qMin(top->width() - 40, 420));
        l->adjustSize();
        l->move((top->width() - l->width()) / 2, top->height() / 3);
    }
    l->show();
    l->raise();
    QTimer::singleShot(2600, l, &QObject::deleteLater);
}

} // namespace

// ---------------------------------------------------------------- effect panel

const QList<KisTouchEffectPanel::Info> &KisTouchEffectPanel::effects()
{
    static QList<Info> list;
    if (list.isEmpty()) {
        for (const EffectDef &d : defs()) list << Info{d.id, d.label, d.group};
    }
    return list;
}

bool KisTouchEffectPanel::isEffect(const QString &id)
{
    return findDef(id) != nullptr;
}

QString KisTouchEffectPanel::label(const QString &id)
{
    const EffectDef *d = findDef(id);
    return d ? d->label : id;
}

QImage KisTouchEffectPanel::tilePreview(const QString &id, const QImage &picture)
{
    const EffectDef *def = findDef(id);
    if (!def || picture.isNull()) return picture;
    Params p = defaultParams(*def);
    p.text = "Muscaria";
    const QImage fx = process(id, picture, p);
    if (!def->newLayer) return overWhite(fx);
    QImage out = overWhite(picture);
    QPainter g(&out);
    if (id == "muscaria:fx:rain") g.fillRect(out.rect(), QColor(0x30, 0x38, 0x48, 150));
    g.drawImage(0, 0, fx);
    return out;
}

struct KisTouchEffectPanel::Private
{
    KisViewManager *vm {nullptr};
    const EffectDef *def {nullptr};
    Params params;
    QImage picture;   // the whole picture, small, over white (new-layer effects)
    QImage layer;     // the current layer, small
    QImage preview;
    PaintedWidget *view {nullptr};
    QTimer *redrawTimer {nullptr};
    QLineEdit *text {nullptr};

    QRectF pictureRect() const
    {
        const QImage &img = layer.isNull() ? picture : layer;
        if (img.isNull()) return QRectF();
        const QRectF area = QRectF(view->rect()).adjusted(4, 4, -4, -4);
        const QSizeF s = QSizeF(img.size()).scaled(area.size(), Qt::KeepAspectRatio);
        return QRectF(area.center().x() - s.width() / 2, area.center().y() - s.height() / 2, s.width(), s.height());
    }

    void redraw()
    {
        if (!layer.isNull()) {
            params.ink = vm->canvasResourceProvider()->fgColor().toQColor();
            const QImage fx = process(def->id, layer, params);
            if (def->newLayer) {
                preview = picture.isNull() ? overWhite(layer) : picture;
                QPainter g(&preview);
                if (def->id == "muscaria:fx:rain") g.fillRect(preview.rect(), QColor(0x30, 0x38, 0x48, 120));
                g.drawImage(0, 0, fx);
            } else {
                preview = overWhite(fx);
            }
        }
        view->update();
    }
};

KisTouchEffectPanel::KisTouchEffectPanel(KisViewManager *viewManager, const QString &id, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    d->def = findDef(id);
    if (!d->def) d->def = &defs().first();
    d->params = defaultParams(*d->def);
    d->redrawTimer = new QTimer(this);
    d->redrawTimer->setSingleShot(true);
    d->redrawTimer->setInterval(0);
    connect(d->redrawTimer, &QTimer::timeout, this, [this]() { d->redraw(); });

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    d->view = new PaintedWidget(this);
    d->view->setMinimumHeight(150);
    d->view->painter = [this](QPainter &p, const QRect &) {
        const QRectF r = d->pictureRect();
        if (r.isEmpty()) return;
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (!d->preview.isNull()) p.drawImage(r, d->preview);
        p.setPen(QPen(QColor(0, 0, 0, 90), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
        if (d->def->movable) {
            const QPointF c(r.left() + d->params.centre.x() * r.width(), r.top() + d->params.centre.y() * r.height());
            p.setPen(QPen(QColor(0x48, 0x59, 0xb5), 2));
            p.drawEllipse(c, 7, 7);
        }
    };
    if (d->def->movable) {
        d->view->pressedAt = [this](const QPoint &pos) {
            const QRectF r = d->pictureRect();
            if (r.isEmpty()) return;
            d->params.centre = QPointF(qBound(0.0, (pos.x() - r.left()) / r.width(), 1.0), qBound(0.0, (pos.y() - r.top()) / r.height(), 1.0));
            d->redrawTimer->start();
        };
    }
    layout->addWidget(d->view, 1);

    for (int i = 0; i < d->def->sliders.size() && i < 4; ++i) {
        const SliderDef sd = d->def->sliders[i];
        qreal *field = &d->params.v[i];
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        QLabel *label = new QLabel(sd.name, rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(96);
        TouchSlider *s = new TouchSlider(rowW);
        s->setFixedHeight(SLIDER_H);
        s->value = [field]() { return *field; };
        s->setValue = [this, field, sd](qreal v) {
            *field = qBound(sd.lo, sd.step >= 1 && sd.decimals == 0 ? qreal(qRound(v)) : v, sd.hi);
            d->redrawTimer->start();
        };
        s->toT = [sd](qreal v) { return (v - sd.lo) / (sd.hi - sd.lo); };
        s->fromT = [sd](qreal t) { return sd.lo + t * (sd.hi - sd.lo); };
        s->step = [sd](qreal v, int dir) { return v + dir * sd.step; };
        const bool onOff = sd.lo == 0 && sd.hi == 1 && sd.step == 1;
        s->format = [sd, onOff](qreal v) { return onOff ? (v > 0.5 ? i18n("On") : i18n("Off")) : QString::number(v, 'f', sd.decimals); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
    }

    if (d->def->id == "muscaria:fx:qr") {
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        QLabel *label = new QLabel(i18n("Text"), rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(96);
        d->text = new QLineEdit(d->params.text, rowW);
        d->text->setStyleSheet(EDIT_STYLE);
        d->text->setInputMethodHints(Qt::ImhNoAutoUppercase | Qt::ImhUrlCharactersOnly | Qt::ImhNoPredictiveText);
        connect(d->text, &QLineEdit::textChanged, this, [this](const QString &t) {
            d->params.text = t;
            d->redrawTimer->start();
        });
        row->addWidget(label);
        row->addWidget(d->text, 1);
        layout->addWidget(rowW);
    }

    QLabel *note = new QLabel(this);
    note->setWordWrap(true);
    note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    if (d->def->id == "muscaria:fx:qr") note->setText(i18n("Up to 213 letters. Uses the current colour; tap the preview to move it. Adds a new layer."));
    else if (d->def->newLayer) note->setText(i18n("Adds a new layer."));
    else if (d->def->movable) note->setText(i18n("Tap the preview to move the middle. Changes the current layer, inside the selection if there is one."));
    else note->setText(i18n("Changes the current layer, inside the selection if there is one."));
    layout->addWidget(note);

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), this);
    cancel->setStyleSheet(CANCEL_STYLE);
    cancel->setFocusPolicy(Qt::NoFocus);
    connect(cancel, &QPushButton::clicked, this, [this]() { if (closePanel) closePanel(); });
    QPushButton *apply = new QPushButton(d->def->newLayer ? i18n("Add") : i18n("Apply"), this);
    apply->setStyleSheet(ADD_STYLE);
    apply->setFocusPolicy(Qt::NoFocus);
    connect(apply, &QPushButton::clicked, this, [this]() {
        KisImageSP image = d->vm->image();
        KisLayerSP current = d->vm->activeLayer();
        if (!image) return;
        if (d->text) QGuiApplication::inputMethod()->hide();
        image->waitForDone();
        const QRect bounds = image->bounds();
        d->params.ink = d->vm->canvasResourceProvider()->fgColor().toQColor();
        const KUndo2MagicString name = kundo2_noi18n(d->def->label);

        if (d->def->newLayer) {
            QImage layerPic(bounds.size(), QImage::Format_ARGB32_Premultiplied);
            layerPic.fill(Qt::transparent);
            const QImage result = process(d->def->id, layerPic, d->params);
            KisPaintLayerSP layer = new KisPaintLayer(image, d->def->label, OPACITY_OPAQUE_U8);
            layer->paintDevice()->convertFromQImage(result.convertToFormat(QImage::Format_ARGB32), nullptr, bounds.x(), bounds.y());
            KisNodeCommandsAdapter adapter(d->vm);
            if (current) adapter.addNode(layer, current->parent(), current);
            else adapter.addNode(layer, image->root(), image->root()->childCount());
            d->vm->nodeManager()->slotUiActivatedNode(layer);
            if (closePanel) closePanel();
            return;
        }

        KisPaintDeviceSP dev = current ? current->paintDevice() : nullptr;
        if (!current || !dev || !dynamic_cast<KisPaintLayer *>(current.data())) {
            say(this, i18n("Pick a paint layer first."));
            return;
        }
        QImage src = premul(dev->convertToQImage(nullptr, bounds.x(), bounds.y(), bounds.width(), bounds.height()));
        QImage out = process(d->def->id, src, d->params);
        if (KisSelectionSP sel = image->globalSelection()) {
            QVector<quint8> mask(bounds.width() * bounds.height());
            sel->projection()->readBytes(mask.data(), bounds);
            for (int y = 0; y < out.height(); ++y) {
                const QRgb *s = reinterpret_cast<const QRgb *>(src.constScanLine(y));
                QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
                const quint8 *m = mask.constData() + y * bounds.width();
                for (int x = 0; x < out.width(); ++x) {
                    const int k = m[x];
                    if (k == 255) continue;
                    if (k == 0) { o[x] = s[x]; continue; }
                    auto mix = [k](int a, int b) { return (a * (255 - k) + b * k) / 255; };
                    o[x] = qRgba(mix(qRed(s[x]), qRed(o[x])), mix(qGreen(s[x]), qGreen(o[x])), mix(qBlue(s[x]), qBlue(o[x])), mix(qAlpha(s[x]), qAlpha(o[x])));
                }
            }
        }
        const QImage finalImg = out.convertToFormat(QImage::Format_ARGB32);
        KisNodeSP node = current;
        KUndo2Command *cmd = new KisCommandUtils::LambdaCommand(name, [dev, node, finalImg, bounds, name]() mutable -> KUndo2Command * {
            std::unique_ptr<KUndo2Command> result(new KUndo2Command());
            KisTransaction transaction(name, dev, result.get());
            dev->convertFromQImage(finalImg, nullptr, bounds.x(), bounds.y());
            (void)transaction.endAndTake();
            node->setDirty(bounds);
            return result.release();
        });
        KisProcessingApplicator::runSingleCommandStroke(image, cmd, KisStrokeJobData::BARRIER, KisStrokeJobData::EXCLUSIVE);
        if (closePanel) closePanel();
    });
    buttons->addWidget(cancel, 1);
    buttons->addWidget(apply, 1);
    layout->addLayout(buttons);
}

KisTouchEffectPanel::~KisTouchEffectPanel()
{
    delete d;
}

QString KisTouchEffectPanel::id() const
{
    return d->def->id;
}

void KisTouchEffectPanel::open()
{
    d->picture = QImage();
    d->layer = QImage();
    d->params.seed = QRandomGenerator::global()->generate();
    KisImageSP image = d->vm->image();
    if (image) {
        image->waitForDone();
        const QRect bounds = image->bounds();
        const QSize size = bounds.size().scaled(360, 360, Qt::KeepAspectRatio).expandedTo(QSize(2, 2));
        const QImage thumb = image->projection()->createThumbnailUncached(size.width(), size.height(), bounds);
        if (!thumb.isNull()) d->picture = overWhite(thumb);
        KisLayerSP layer = d->vm->activeLayer();
        if (d->def->newLayer) {
            d->layer = blank(size);
        } else if (layer && layer->projection()) {
            d->layer = premul(layer->projection()->createThumbnailUncached(size.width(), size.height(), bounds));
        }
        if (d->layer.isNull()) d->layer = blank(size);
    }
    d->redraw();
}

// ---------------------------------------------------------------- layer styles

namespace {
struct StyleSlider {
    QString name;
    int lo, hi, step;
    std::function<int(KisPSDLayerStyleSP)> get;
    std::function<void(KisPSDLayerStyleSP, int)> set;
};
} // namespace

QString KisTouchLayerStylePanel::effectId(Effect e)
{
    static const char *names[] = {"stroke", "dropshadow", "outerglow", "innerglow", "bevel", "satin"};
    return QString("muscaria:style:") + names[e];
}

bool KisTouchLayerStylePanel::isStyle(const QString &id)
{
    return id.startsWith("muscaria:style:");
}

QString KisTouchLayerStylePanel::label(Effect e)
{
    switch (e) {
    case Stroke: return i18n("Stroke");
    case DropShadow: return i18n("Drop shadow");
    case OuterGlow: return i18n("Outer glow");
    case InnerGlow: return i18n("Inner glow");
    case Bevel: return i18n("Bevel");
    case Satin: return i18n("Satin");
    }
    return QString();
}

struct KisTouchLayerStylePanel::Private
{
    KisViewManager *vm {nullptr};
    KisLayerSP layer;
    KisPSDLayerStyleSP oldStyle;
    KisPSDLayerStyleSP style;
    bool editing {false};
    int effect {0};
    ChoiceRow *tabs1 {nullptr};
    ChoiceRow *tabs2 {nullptr};
    ChoiceRow *onOff {nullptr};
    QList<QWidget *> rows;
    QList<TouchSlider *> sliders;
    QList<QLabel *> labels;
    QPushButton *colour {nullptr};
    QTimer *update {nullptr};

    bool enabled(int e) const
    {
        if (!style) return false;
        switch (e) {
        case Stroke: return style->stroke()->effectEnabled();
        case DropShadow: return style->dropShadow()->effectEnabled();
        case OuterGlow: return style->outerGlow()->effectEnabled();
        case InnerGlow: return style->innerGlow()->effectEnabled();
        case Bevel: return style->bevelAndEmboss()->effectEnabled();
        case Satin: return style->satin()->effectEnabled();
        }
        return false;
    }

    psd_layer_effects_shadow_base *base(int e) const
    {
        switch (e) {
        case Stroke: return style->stroke();
        case DropShadow: return style->dropShadow();
        case OuterGlow: return style->outerGlow();
        case InnerGlow: return style->innerGlow();
        case Bevel: return style->bevelAndEmboss();
        case Satin: return style->satin();
        }
        return nullptr;
    }

    QList<StyleSlider> slidersFor(int e) const
    {
        const int eff = e;
        auto b = [eff](KisPSDLayerStyleSP s) -> psd_layer_effects_shadow_base * {
            switch (eff) {
            case Stroke: return s->stroke();
            case DropShadow: return s->dropShadow();
            case OuterGlow: return s->outerGlow();
            case InnerGlow: return s->innerGlow();
            case Bevel: return s->bevelAndEmboss();
            default: return s->satin();
            }
        };
        QList<StyleSlider> list;
        list << StyleSlider{i18n("Size"), 0, 250, 1, [b](KisPSDLayerStyleSP s) { return b(s)->size(); },
                            [b](KisPSDLayerStyleSP s, int v) { b(s)->setSize(v); }};
        if (e == Bevel) {
            list << StyleSlider{i18n("Depth"), 1, 1000, 10, [](KisPSDLayerStyleSP s) { return s->bevelAndEmboss()->depth(); },
                                [](KisPSDLayerStyleSP s, int v) { s->bevelAndEmboss()->setDepth(v); }};
            list << StyleSlider{i18n("Soften"), 0, 16, 1, [](KisPSDLayerStyleSP s) { return s->bevelAndEmboss()->soften(); },
                                [](KisPSDLayerStyleSP s, int v) { s->bevelAndEmboss()->setSoften(v); }};
        } else {
            list << StyleSlider{i18n("Opacity"), 0, 100, 5, [b](KisPSDLayerStyleSP s) { return b(s)->opacity(); },
                                [b](KisPSDLayerStyleSP s, int v) { b(s)->setOpacity(v); }};
        }
        if (e == DropShadow || e == Satin) {
            list << StyleSlider{i18n("Distance"), 0, 250, 1, [b](KisPSDLayerStyleSP s) { return b(s)->distance(); },
                                [b](KisPSDLayerStyleSP s, int v) { b(s)->setDistance(v); }};
        }
        if (e == OuterGlow || e == InnerGlow) {
            list << StyleSlider{i18n("Spread"), 0, 100, 5, [b](KisPSDLayerStyleSP s) { return b(s)->spread(); },
                                [b](KisPSDLayerStyleSP s, int v) { b(s)->setSpread(v); }};
        }
        if (e == DropShadow || e == Satin || e == Bevel) {
            list << StyleSlider{i18n("Angle"), -180, 180, 15, [b](KisPSDLayerStyleSP s) { return b(s)->angle(); },
                                [b](KisPSDLayerStyleSP s, int v) { b(s)->setUseGlobalLight(false); b(s)->setAngle(v); }};
        }
        return list;
    }

    void push()
    {
        if (!layer || !style) return;
        KoCanvasResourcesInterfaceSP res = vm->canvasBase() ? vm->canvasBase()->resourceManager()->canvasResourcesInterface() : KoCanvasResourcesInterfaceSP();
        KisSetLayerStyleCommand::updateLayerStyle(layer, style->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance(), res));
    }

    void turnOn(int e, bool on)
    {
        psd_layer_effects_shadow_base *s = base(e);
        if (!s) return;
        s->setEffectEnabled(on);
        if (on && !s->size()) {
            const KoColor ink = vm->canvasResourceProvider()->fgColor();
            switch (e) {
            case Stroke:
                style->stroke()->setFillType(psd_fill_solid_color);
                style->stroke()->setPosition(psd_stroke_outside);
                style->stroke()->setSize(6);
                style->stroke()->setOpacity(100);
                style->stroke()->setColor(ink);
                break;
            case DropShadow:
                style->dropShadow()->setSize(8);
                style->dropShadow()->setDistance(10);
                style->dropShadow()->setOpacity(60);
                break;
            case OuterGlow:
                style->outerGlow()->setSize(16);
                style->outerGlow()->setOpacity(80);
                break;
            case InnerGlow:
                style->innerGlow()->setSize(10);
                style->innerGlow()->setOpacity(80);
                break;
            case Bevel:
                style->bevelAndEmboss()->setSize(8);
                break;
            case Satin:
                style->satin()->setSize(14);
                style->satin()->setDistance(11);
                style->satin()->setOpacity(50);
                break;
            }
        }
        style->setEnabled(true);
    }
};

KisTouchLayerStylePanel::KisTouchLayerStylePanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    d->update = new QTimer(this);
    d->update->setSingleShot(true);
    d->update->setInterval(60);
    connect(d->update, &QTimer::timeout, this, [this]() { d->push(); });

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto rebuild = [this]() {
        const QList<StyleSlider> list = d->style ? d->slidersFor(d->effect) : QList<StyleSlider>();
        for (int i = 0; i < d->rows.size(); ++i) {
            d->rows[i]->setVisible(i < list.size());
            if (i < list.size()) d->labels[i]->setText(list[i].name);
            d->sliders[i]->update();
        }
        d->colour->setVisible(d->effect != Bevel);
        d->tabs1->update();
        d->tabs2->update();
        d->onOff->update();
    };

    d->tabs1 = new ChoiceRow(this);
    d->tabs1->options = QStringList{KisTouchLayerStylePanel::label(Stroke), KisTouchLayerStylePanel::label(DropShadow), KisTouchLayerStylePanel::label(OuterGlow)};
    d->tabs1->current = [this]() { return d->effect < 3 ? d->effect : -1; };
    d->tabs1->chosen = [this, rebuild](int i) { d->effect = i; rebuild(); };
    layout->addWidget(d->tabs1);
    d->tabs2 = new ChoiceRow(this);
    d->tabs2->options = QStringList{KisTouchLayerStylePanel::label(InnerGlow), KisTouchLayerStylePanel::label(Bevel), KisTouchLayerStylePanel::label(Satin)};
    d->tabs2->current = [this]() { return d->effect >= 3 ? d->effect - 3 : -1; };
    d->tabs2->chosen = [this, rebuild](int i) { d->effect = i + 3; rebuild(); };
    layout->addWidget(d->tabs2);

    d->onOff = new ChoiceRow(this);
    d->onOff->options = QStringList{i18n("Off"), i18n("On")};
    d->onOff->current = [this]() { return d->enabled(d->effect) ? 1 : 0; };
    d->onOff->chosen = [this, rebuild](int i) {
        if (!d->style) return;
        d->turnOn(d->effect, i == 1);
        d->update->start();
        rebuild();
    };
    layout->addWidget(d->onOff);

    for (int i = 0; i < 4; ++i) {
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        QLabel *label = new QLabel(rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(96);
        TouchSlider *s = new TouchSlider(rowW);
        s->setFixedHeight(SLIDER_H);
        s->value = [this, i]() -> qreal {
            if (!d->style) return 0;
            const QList<StyleSlider> list = d->slidersFor(d->effect);
            return i < list.size() ? list[i].get(d->style) : 0;
        };
        s->setValue = [this, i, rebuild](qreal v) {
            if (!d->style) return;
            const QList<StyleSlider> list = d->slidersFor(d->effect);
            if (i >= list.size()) return;
            list[i].set(d->style, qBound(list[i].lo, qRound(v), list[i].hi));
            if (!d->enabled(d->effect)) {
                d->turnOn(d->effect, true);
                list[i].set(d->style, qBound(list[i].lo, qRound(v), list[i].hi));
                rebuild();
            }
            d->update->start();
        };
        s->toT = [this, i](qreal v) -> qreal {
            const QList<StyleSlider> list = d->style ? d->slidersFor(d->effect) : QList<StyleSlider>();
            if (i >= list.size()) return 0;
            return (v - list[i].lo) / qreal(list[i].hi - list[i].lo);
        };
        s->fromT = [this, i](qreal t) -> qreal {
            const QList<StyleSlider> list = d->style ? d->slidersFor(d->effect) : QList<StyleSlider>();
            if (i >= list.size()) return 0;
            return list[i].lo + t * (list[i].hi - list[i].lo);
        };
        s->step = [this, i](qreal v, int dir) -> qreal {
            const QList<StyleSlider> list = d->style ? d->slidersFor(d->effect) : QList<StyleSlider>();
            return v + dir * (i < list.size() ? list[i].step : 1);
        };
        s->format = [](qreal v) { return QString::number(qRound(v)); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
        d->rows << rowW;
        d->sliders << s;
        d->labels << label;
    }

    d->colour = new QPushButton(i18n("Use the current colour"), this);
    d->colour->setStyleSheet(CANCEL_STYLE);
    d->colour->setFocusPolicy(Qt::NoFocus);
    connect(d->colour, &QPushButton::clicked, this, [this, rebuild]() {
        if (!d->style) return;
        psd_layer_effects_shadow_base *s = d->base(d->effect);
        if (!s) return;
        if (!d->enabled(d->effect)) d->turnOn(d->effect, true);
        s->setColor(d->vm->canvasResourceProvider()->fgColor());
        d->update->start();
        rebuild();
    });
    layout->addWidget(d->colour);
    layout->addStretch(1);

    QLabel *note = new QLabel(i18n("Styles stay editable: open this again to change them. They are kept in PSD files."), this);
    note->setWordWrap(true);
    note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    layout->addWidget(note);

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), this);
    cancel->setStyleSheet(CANCEL_STYLE);
    cancel->setFocusPolicy(Qt::NoFocus);
    connect(cancel, &QPushButton::clicked, this, [this]() {
        finish(false);
        if (closePanel) closePanel();
    });
    QPushButton *done = new QPushButton(i18n("Done"), this);
    done->setStyleSheet(ADD_STYLE);
    done->setFocusPolicy(Qt::NoFocus);
    connect(done, &QPushButton::clicked, this, [this]() {
        finish(true);
        if (closePanel) closePanel();
    });
    buttons->addWidget(cancel, 1);
    buttons->addWidget(done, 1);
    layout->addLayout(buttons);

    rebuild();
}

KisTouchLayerStylePanel::~KisTouchLayerStylePanel()
{
    delete d;
}

void KisTouchLayerStylePanel::open(const QString &turnOn)
{
    if (d->editing) finish(true);
    d->layer = d->vm->activeLayer();
    d->style.clear();
    d->oldStyle.clear();
    if (!d->layer) return;
    KoCanvasResourcesInterfaceSP res = d->vm->canvasBase() ? d->vm->canvasBase()->resourceManager()->canvasResourcesInterface() : KoCanvasResourcesInterfaceSP();
    if (d->layer->layerStyle()) {
        d->oldStyle = d->layer->layerStyle()->clone().dynamicCast<KisPSDLayerStyle>();
    }
    KisPSDLayerStyleSP start = d->oldStyle ? d->oldStyle
                                           : toQShared(new KisPSDLayerStyle("", KisGlobalResourcesInterface::instance()))
                                                 ->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance(), res);
    d->style = start->clone().dynamicCast<KisPSDLayerStyle>();
    d->style->setUuid(QUuid::createUuid());
    d->editing = true;
    for (int e = Stroke; e <= Satin; ++e) {
        if (effectId(Effect(e)) == turnOn) {
            d->effect = e;
            d->turnOn(e, true);
            d->push();
        }
    }
    d->tabs1->update();
    d->tabs2->update();
    d->onOff->update();
    for (int i = 0; i < d->rows.size(); ++i) {
        const QList<StyleSlider> list = d->slidersFor(d->effect);
        d->rows[i]->setVisible(i < list.size());
        if (i < list.size()) d->labels[i]->setText(list[i].name);
        d->sliders[i]->update();
    }
    d->colour->setVisible(d->effect != Bevel);
}

void KisTouchLayerStylePanel::finish(bool keep)
{
    if (!d->editing || !d->layer) {
        d->editing = false;
        return;
    }
    d->editing = false;
    d->update->stop();
    KisImageSP image = d->vm->image();
    if (!image) return;
    if (keep) {
        KoCanvasResourcesInterfaceSP res = d->vm->canvasBase() ? d->vm->canvasBase()->resourceManager()->canvasResourcesInterface() : KoCanvasResourcesInterfaceSP();
        KisPSDLayerStyleSP newStyle = d->style->cloneWithResourcesSnapshot(KisGlobalResourcesInterface::instance(), res);
        KUndo2CommandSP command = toQShared(new KisSetLayerStyleCommand(d->layer, d->oldStyle, newStyle));
        image->postExecutionUndoAdapter()->addCommand(command);
        KisSetLayerStyleCommand::updateLayerStyle(d->layer, newStyle);
    } else {
        KisSetLayerStyleCommand::updateLayerStyle(d->layer, d->oldStyle);
    }
    d->layer.clear();
}
