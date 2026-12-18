/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchColorPanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStringList>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>
#include <kis_config.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

struct Hsv {
    qreal h {0}; // 0..360
    qreal s {0}; // 0..1
    qreal v {0}; // 0..1

    QColor color() const { return QColor::fromHsvF(qBound(0.0, h, 359.999) / 360.0, s, v); }
    static Hsv from(const QColor &c, qreal keepHue)
    {
        Hsv r;
        r.h = c.hsvHueF() < 0 ? keepHue : c.hsvHueF() * 360.0;
        r.s = c.hsvSaturationF();
        r.v = c.valueF();
        return r;
    }
};

/// Hue ring with a saturation (right) / brightness (up) diamond inside.
class ColorWheel : public QWidget
{
public:
    std::function<Hsv()> value;
    std::function<void(const Hsv &)> setValue;

    explicit ColorWheel(QWidget *parent) : QWidget(parent)
    {
        setMinimumHeight(220);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(260, 240); }

protected:
    qreal outerR() const { return qMin(width(), height()) / 2.0 - 2; }
    qreal ringW() const { return qMax(18.0, outerR() * 0.16); }
    qreal side() const { return (outerR() - ringW() - 6) * M_SQRT2; }
    QPointF center() const { return QPointF(width() / 2.0, height() / 2.0); }

    // Diamond coordinates: the square is turned 45 degrees, white at the top, the hue on the right.
    QPointF toDiamond(qreal s, qreal v) const
    {
        const qreal a = side();
        const QPointF q((s - 0.5) * a, (0.5 - v) * a);
        const qreal c = qCos(M_PI / 4), sn = qSin(M_PI / 4);
        return center() + QPointF(q.x() * c - q.y() * sn, q.x() * sn + q.y() * c);
    }
    void fromDiamond(const QPointF &p, qreal *s, qreal *v) const
    {
        const QPointF d = p - center();
        const qreal c = qCos(-M_PI / 4), sn = qSin(-M_PI / 4);
        const QPointF q(d.x() * c - d.y() * sn, d.x() * sn + d.y() * c);
        *s = qBound(0.0, q.x() / side() + 0.5, 1.0);
        *v = qBound(0.0, 0.5 - q.y() / side(), 1.0);
    }

    void paintEvent(QPaintEvent *) override
    {
        if (!value) return;
        const Hsv hsv = value();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QPointF c = center();
        const qreal R = outerR(), w = ringW();

        QConicalGradient g(c, 90);
        for (int i = 0; i <= 12; ++i) {
            // Qt's conical gradient turns anticlockwise; hue goes clockwise like the prototype.
            g.setColorAt(i / 12.0, QColor::fromHsvF(fmod(1.0 - i / 12.0, 1.0), 1, 1));
        }
        QPainterPath ring;
        ring.addEllipse(c, R, R);
        ring.addEllipse(c, R - w, R - w);
        p.fillPath(ring, g);

        if (m_hueOfImage != hsv.h || m_image.isNull()) {
            const int n = 96;
            m_image = QImage(n, n, QImage::Format_RGB32);
            for (int y = 0; y < n; ++y) {
                for (int x = 0; x < n; ++x) {
                    m_image.setPixel(x, y, QColor::fromHsvF(qBound(0.0, hsv.h, 359.999) / 360.0, x / qreal(n - 1), 1.0 - y / qreal(n - 1)).rgb());
                }
            }
            m_hueOfImage = hsv.h;
        }
        p.save();
        p.translate(c);
        p.rotate(45);
        const qreal a = side();
        p.drawImage(QRectF(-a / 2, -a / 2, a, a), m_image);
        p.restore();

        auto knob = [&p](const QPointF &at, qreal r) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::black, 4));
            p.drawEllipse(at, r, r);
            p.setPen(QPen(Qt::white, 2.5));
            p.drawEllipse(at, r, r);
        };
        const qreal ang = qDegreesToRadians(hsv.h - 90);
        knob(c + QPointF(qCos(ang), qSin(ang)) * (R - w / 2), w / 2 - 2);
        knob(toDiamond(hsv.s, hsv.v), 8);
    }

    void handle(const QPointF &pos, bool press)
    {
        Hsv hsv = value();
        const QPointF d = pos - center();
        if (press) {
            m_onRing = qSqrt(d.x() * d.x() + d.y() * d.y()) > outerR() - ringW() - 4;
        }
        if (m_onRing) {
            qreal deg = qRadiansToDegrees(qAtan2(d.y(), d.x())) + 90;
            if (deg < 0) deg += 360;
            hsv.h = fmod(deg, 360.0);
        } else {
            fromDiamond(pos, &hsv.s, &hsv.v);
        }
        setValue(hsv);
        update();
    }

    void mousePressEvent(QMouseEvent *e) override { handle(e->pos(), true); e->accept(); }
    void mouseMoveEvent(QMouseEvent *e) override { handle(e->pos(), false); e->accept(); }

private:
    QImage m_image;
    qreal m_hueOfImage {-1};
    bool m_onRing {false};
};

/// A grid of colour swatches; the first row is the recent colours.
class SwatchGrid : public QWidget
{
public:
    QList<QColor> colors;
    int columns {10};
    std::function<void(const QColor &)> picked;

    explicit SwatchGrid(QWidget *parent) : QWidget(parent) {}

    int cell() const { return qMax(24, (width() - 2) / columns); }
    QSize sizeHint() const override { return QSize(300, heightForWidth(300)); }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override
    {
        const int c = qMax(24, (w - 2) / columns);
        return ((colors.size() + columns - 1) / columns) * c + 2;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const int c = cell();
        for (int i = 0; i < colors.size(); ++i) {
            const QRect r((i % columns) * c + 1, (i / columns) * c + 1, c - 2, c - 2);
            if (colors[i].isValid()) {
                p.fillRect(r, colors[i]);
            } else {
                p.fillRect(r, QColor(0x3a, 0x3b, 0x40));
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        const int c = cell();
        const int i = (e->pos().y() / c) * columns + e->pos().x() / c;
        if (e->pos().x() < c * columns && i >= 0 && i < colors.size() && colors[i].isValid() && picked) {
            picked(colors[i]);
        }
        e->accept();
    }
};

QList<QColor> basePalette()
{
    QList<QColor> list;
    // Greys, then rows of hues in four tones.
    for (int i = 0; i < 10; ++i) {
        list << QColor::fromHsvF(0, 0, 1.0 - i / 9.0);
    }
    const qreal tones[4][2] = {{0.25, 1.0}, {0.6, 1.0}, {0.9, 0.85}, {0.85, 0.5}};
    for (const auto &t : tones) {
        for (int i = 0; i < 10; ++i) {
            list << QColor::fromHsvF(i / 10.0, t[0], t[1]);
        }
    }
    // Skin and earth tones.
    for (const char *hex : {"#fde7d6", "#f6cfae", "#eab38a", "#d4936a", "#b0704a", "#8a5236", "#603826",
                            "#d9c89e", "#a89260", "#6e6440"}) {
        list << QColor(hex);
    }
    return list;
}

const char *const EDIT_STYLE =
    "QLineEdit { background: #2c2d31; color: #ffffff; border: 1px solid #5b5d63; border-radius: 6px;"
    " padding: 6px 8px; font-size: 16px; }";

} // namespace

struct KisTouchColorPanel::Private
{
    Hsv hsv;
    QColor previous;
    QList<QColor> recent;
    int tab {2};

    ColorWheel *wheel {nullptr};
    QLineEdit *hex {nullptr};
    PaintedWidget *swatches {nullptr};
    QWidget *slidersBox {nullptr};
    TouchSlider *sliders[3] {nullptr, nullptr, nullptr};
    SwatchGrid *grid {nullptr};
    TouchButton *tabs[3] {nullptr, nullptr, nullptr};
};

KisTouchColorPanel::KisTouchColorPanel(QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    KisConfig cfg(true);
    for (const QString &name : cfg.readEntry<QString>("MuscariaRecentColors", QString()).split(',', Qt::SkipEmptyParts)) {
        if (QColor(name).isValid()) d->recent << QColor(name);
    }

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto changed = [this]() {
        const QColor c = d->hsv.color();
        if (!d->hex->hasFocus()) d->hex->setText(c.name().mid(1).toUpper());
        d->wheel->update();
        d->swatches->update();
        for (TouchSlider *s : d->sliders) s->update();
        if (colorChanged) colorChanged(c);
    };

    // Previous and current colour; tap the previous one to go back to it.
    d->swatches = new PaintedWidget(this);
    d->swatches->setFixedHeight(34);
    d->swatches->painter = [this](QPainter &p, const QRect &r) {
        const QRectF prev(r.right() - 150, 2, 70, r.height() - 4), cur(r.right() - 76, 2, 70, r.height() - 4);
        p.setPen(QPen(QColor(0, 0, 0, 90), 1));
        p.setBrush(d->previous);
        p.drawRoundedRect(prev, 6, 6);
        p.setBrush(d->hsv.color());
        p.drawRoundedRect(cur, 6, 6);
        p.setPen(QColor(0xd3, 0xd5, 0xda));
        QFont f = p.font();
        f.setPixelSize(13);
        p.setFont(f);
        p.drawText(QRectF(0, 0, prev.left() - 10, r.height()), Qt::AlignRight | Qt::AlignVCenter, i18n("Previous / now"));
    };
    d->swatches->pressedAt = [this, changed](const QPoint &pos) {
        if (pos.x() < d->swatches->width() - 76) {
            d->hsv = Hsv::from(d->previous, d->hsv.h);
            changed();
        }
    };
    layout->addWidget(d->swatches);

    d->wheel = new ColorWheel(this);
    d->wheel->value = [this]() { return d->hsv; };
    d->wheel->setValue = [this, changed](const Hsv &v) { d->hsv = v; changed(); };
    layout->addWidget(d->wheel);

    QHBoxLayout *hexRow = new QHBoxLayout();
    QLabel *hash = new QLabel("#", this);
    hash->setStyleSheet("color: #ffffff; font-size: 16px;");
    d->hex = new QLineEdit(this);
    d->hex->setStyleSheet(EDIT_STYLE);
    d->hex->setMaxLength(6);
    d->hex->setFixedWidth(120);
    connect(d->hex, &QLineEdit::editingFinished, this, [this, changed]() {
        const QColor c("#" + d->hex->text().trimmed());
        if (c.isValid()) {
            d->hsv = Hsv::from(c, d->hsv.h);
            changed();
        }
        d->hex->clearFocus();
    });
    hexRow->addWidget(hash);
    hexRow->addWidget(d->hex);
    hexRow->addStretch(1);
    layout->addLayout(hexRow);

    // Sliders: RGB or HSB, depending on the tab.
    d->slidersBox = new QWidget(this);
    QVBoxLayout *sl = new QVBoxLayout(d->slidersBox);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(2);
    for (int i = 0; i < 3; ++i) {
        TouchSlider *s = new TouchSlider(d->slidersBox);
        s->setFixedHeight(40);
        s->toT = [this, i](qreal v) { return v / (d->tab == 2 && i == 0 ? 360.0 : d->tab == 2 ? 100.0 : 255.0); };
        s->fromT = [this, i](qreal t) { return t * (d->tab == 2 && i == 0 ? 360.0 : d->tab == 2 ? 100.0 : 255.0); };
        s->step = [](qreal v, int dir) { return v + dir; };
        s->format = [](qreal v) { return QString::number(qRound(v)); };
        s->value = [this, i]() -> qreal {
            if (d->tab == 2) {
                return i == 0 ? d->hsv.h : (i == 1 ? d->hsv.s : d->hsv.v) * 100.0;
            }
            const QColor c = d->hsv.color();
            return i == 0 ? c.red() : i == 1 ? c.green() : c.blue();
        };
        s->setValue = [this, i, changed](qreal v) {
            if (d->tab == 2) {
                if (i == 0) d->hsv.h = qBound(0.0, v, 359.999);
                else if (i == 1) d->hsv.s = qBound(0.0, v / 100.0, 1.0);
                else d->hsv.v = qBound(0.0, v / 100.0, 1.0);
            } else {
                QColor c = d->hsv.color();
                const int x = qBound(0, qRound(v), 255);
                c = QColor(i == 0 ? x : c.red(), i == 1 ? x : c.green(), i == 2 ? x : c.blue());
                d->hsv = Hsv::from(c, d->hsv.h);
            }
            changed();
        };
        s->trackPainter = [this, i](QPainter &p, const QRectF &r) {
            QLinearGradient g(r.topLeft(), r.topRight());
            const Hsv h = d->hsv;
            if (d->tab == 2) {
                if (i == 0) {
                    for (int k = 0; k <= 6; ++k) g.setColorAt(k / 6.0, QColor::fromHsvF(fmod(k / 6.0, 1.0) * 0.9999, 1, 1));
                } else if (i == 1) {
                    g.setColorAt(0, QColor::fromHsvF(h.h / 360.0 * 0.9999, 0, h.v));
                    g.setColorAt(1, QColor::fromHsvF(h.h / 360.0 * 0.9999, 1, h.v));
                } else {
                    g.setColorAt(0, Qt::black);
                    g.setColorAt(1, QColor::fromHsvF(h.h / 360.0 * 0.9999, h.s, 1));
                }
            } else {
                const QColor c = h.color();
                g.setColorAt(0, QColor(i == 0 ? 0 : c.red(), i == 1 ? 0 : c.green(), i == 2 ? 0 : c.blue()));
                g.setColorAt(1, QColor(i == 0 ? 255 : c.red(), i == 1 ? 255 : c.green(), i == 2 ? 255 : c.blue()));
            }
            p.fillRect(r, g);
        };
        d->sliders[i] = s;
        sl->addWidget(s);
    }
    layout->addWidget(d->slidersBox);

    d->grid = new SwatchGrid(this);
    d->grid->picked = [this, changed](const QColor &c) {
        d->hsv = Hsv::from(c, d->hsv.h);
        changed();
    };
    layout->addWidget(d->grid);
    layout->addStretch(1);

    // Tabs at the bottom, as in the prototype.
    PaintedWidget *tabBar = new PaintedWidget(this);
    tabBar->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 8, 8);
        p.fillPath(path, QColor(0x2c, 0x2d, 0x31));
    };
    tabBar->setFixedHeight(64);
    QHBoxLayout *tl = new QHBoxLayout(tabBar);
    tl->setContentsMargins(4, 2, 4, 2);
    const char *names[3] = {"palette", "rgb", "hsbic"};
    const QString labels[3] = {i18n("Palette"), i18n("RGB"), i18n("HSB")};
    for (int i = 0; i < 3; ++i) {
        TouchButton *b = new TouchButton(tabBar, TouchButton::Tile, names[i], labels[i]);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(b, &QAbstractButton::clicked, this, [this, i]() {
            d->tab = i;
            for (int k = 0; k < 3; ++k) d->tabs[k]->setOpen(k == i);
            d->slidersBox->setVisible(i != 0);
            d->wheel->setVisible(i != 0);
            d->grid->setVisible(i == 0);
            if (i == 0) {
                QList<QColor> colors;
                for (int k = 0; k < 10; ++k) colors << (k < d->recent.size() ? d->recent[k] : QColor());
                d->grid->colors = colors + basePalette();
                d->grid->updateGeometry();
                d->grid->update();
            }
            for (TouchSlider *s : d->sliders) s->update();
        });
        d->tabs[i] = b;
        tl->addWidget(b);
    }
    layout->addWidget(tabBar);

    KisConfig cfg2(true);
    d->tabs[qBound(0, cfg2.readEntry<int>("MuscariaColorTab", 2), 2)]->click();
    for (TouchButton *b : d->tabs) {
        connect(b, &QAbstractButton::clicked, this, [this]() {
            KisConfig cfg(false);
            cfg.writeEntry("MuscariaColorTab", d->tab);
        });
    }
}

KisTouchColorPanel::~KisTouchColorPanel()
{
    delete d;
}

void KisTouchColorPanel::open(const QColor &color)
{
    d->previous = color;
    d->hsv = Hsv::from(color, d->hsv.h);
    d->hex->setText(color.name().mid(1).toUpper());
    d->tabs[d->tab]->click();
    update();
}

void KisTouchColorPanel::remember()
{
    const QColor c = d->hsv.color();
    if (c == d->previous && !d->recent.isEmpty()) return;
    d->recent.removeAll(c);
    d->recent.prepend(c);
    while (d->recent.size() > 10) d->recent.removeLast();
    QStringList names;
    for (const QColor &r : d->recent) names << r.name();
    KisConfig cfg(false);
    cfg.writeEntry("MuscariaRecentColors", names.join(','));
}
