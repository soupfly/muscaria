/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
// Small widgets in the prototype's style, shared by the touch shell's screens and panels.
#ifndef KIS_TOUCH_WIDGETS_H
#define KIS_TOUCH_WIDGETS_H

#include <functional>

#include <QAbstractButton>
#include <QHash>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QSvgRenderer>
#include <QWidget>

namespace MuscariaTouch {

// Sizes in logical pixels, as in the prototype.
const int BAR_H = 56;
const int TOP_BTN = 46;
const int SLIDER_H = 40;

const QColor BAR_BG(0x34, 0x36, 0x3b);
const QColor PANEL_BG(0x46, 0x48, 0x4d);
const QColor OPEN_BG(0x4b, 0x4d, 0x53);
const QColor ROUND_BG(120, 122, 128, 158);
const QColor ACCENT(0x48, 0x59, 0xb5);

// The prototype's icons: stroked paths on a 24x24 grid.
inline const QHash<QString, QString> &iconPaths()
{
    static const QHash<QString, QString> paths = {
        {"plus", "M12 5v14M5 12h14"},
        {"minus", "M5 12h14"},
        {"larrow", "M21 12H4M10 5l-7 7 7 7"},
        {"down", "M12 4v15M6 13l6 6 6-6"},
        {"up", "M12 20V5M6 11l6-6 6 6"},
        {"brush", "M14.5 4.5l5 5L11 18l-5-5zM6 13c-2 0-3 1.5-3 3.5S2 20 2 20s4 .5 5.5-1 1.5-3 1.5-3"},
        {"eraser", "M4 15l8-8 7 7-6 6H8zM9 21h11M8 11l7 7"},
        {"fill", "M5 11l6-6 7 7-6 6a2 2 0 01-2.8 0L5 13.8a2 2 0 010-2.8zM5 12h13M19.5 15s1.8 2.2 1.8 3.4a1.8 1.8 0 01-3.6 0c0-1.2 1.8-3.4 1.8-3.4z"},
        {"drop", "M14 4.5a2.1 2.1 0 013 0l2.5 2.5a2.1 2.1 0 010 3L17 12.5 11.5 7zM12.5 8l-7.5 7.5-1 4.5 4.5-1 7.5-7.5"},
        {"move", "M12 3v18M3 12h18M12 3l-3 3M12 3l3 3M12 21l-3-3M12 21l3-3M3 12l3-3M3 12l3 3M21 12l-3-3M21 12l-3 3"},
        {"undo", "M8 6L4 10l4 4M4 10h10a5 5 0 010 10h-3"},
        {"redo", "M16 6l4 4-4 4M20 10H10a5 5 0 000 10h3"},
        {"stack", "M8 8h12v12H8zM5 5h12M5 5v12"},
        {"fit", "M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5M9 9h6v6H9z"},
        {"pen", "M4 20h4L19 9l-4-4L4 16zM13.5 6.5l4 4"},
        {"wand", "M4 20L14 10M16 3v3M21 8h-3M19.5 4.5l-2 2M11 5l1 1M19 13l-1-1"},
        {"lassofill", "M11 4c4.4 0 7 2.2 7 4.8s-2.6 4.8-7 4.8-7-2.2-7-4.8S6.6 4 11 4zM5.5 12c-1.3 1.3-.9 3 .9 3.5s1.7 2.2 0 3M18.5 15s2 2.4 2 3.7a2 2 0 01-4 0c0-1.3 2-3.7 2-3.7z"},
        {"lassoerase", "M11 4c4.4 0 7 2.2 7 4.8s-2.6 4.8-7 4.8-7-2.2-7-4.8S6.6 4 11 4zM5.5 12c-1.3 1.3-.9 3 .9 3.5s1.7 2.2 0 3M14.5 17.5l3-3 3.5 3.5-3 3h-3l-.5-.5a2 2 0 010-2.8zM16 21h5"},
        {"rect", "M4 6h16v12H4z"},
        {"roundrect", "M8.5 6h7A4.5 4.5 0 0120 10.5v3a4.5 4.5 0 01-4.5 4.5h-7A4.5 4.5 0 014 13.5v-3A4.5 4.5 0 018.5 6z"},
        {"ellipse", "M12 5c4.4 0 8 3.1 8 7s-3.6 7-8 7-8-3.1-8-7 3.6-7 8-7z"},
        {"line", "M5 19L19 5"},
        {"polyline", "M3 18l5-9 6 6 7-10"},
        {"polygon", "M12 3l9 7-3.5 10h-11L3 10z"},
        {"circle", "M12 4a8 8 0 100 16 8 8 0 000-16z"},
        {"regpolygon", "M12 3l7.8 4.5v9L12 21l-7.8-4.5v-9z"},
        {"bezier", "M5 18C7 6 17 18 19 6M3 16h4v4H3zM17 4h4v4h-4z"},
        {"bubble", "M12 4c4.4 0 8 2.7 8 6s-3.6 6-8 6c-1 0-1.9-.1-2.8-.4L5 19l1.2-4.4C4.8 13.5 4 11.8 4 10c0-3.3 3.6-6 8-6z"},
        {"cloud", "M8 15a3 3 0 01-.8-5.9 3.6 3.6 0 016.9-1.8A3 3 0 0118.6 10 2.6 2.6 0 0117 15zM8.2 17.6a1.1 1.1 0 102.2 0 1.1 1.1 0 00-2.2 0M5.4 20a.8.8 0 101.6 0 .8.8 0 00-1.6 0"},
        {"spiky", "M12 3l1.8 3.4 3.7-1.3-.6 3.9 4 1.5-3.2 2.4 1.7 3.6-4-.5L14 20l-2.2-3-3.8 4.6.8-5.2-4 .5 1.7-3.6L3 10.5l4.1-1.5-.6-3.9 3.7 1.3z"},
        {"arrow", "M4 20L19 5M11 5h8v8"},
        {"thickarrow", "M3 9.5h10V5l8 7-8 7v-4.5H3z"},
        {"points", "M5 18C8 8 16 16 19 6M3 16h4v4H3zM10 10h4v4h-4zM17 4h4v4h-4z"},
        {"check", "M5 12.5l4.5 4.5L19 7"},
        {"adjust", "M12 4a8 8 0 100 16 8 8 0 000-16zM12 4v16M12 8h5M12 12h7.5M12 16h5"},
        {"lineart", "M4 19c3.5-.5 5.5-2.5 7.5-5.5M12.5 12.5L19 6l-2-2-6.5 6.5zM11.5 13.5l-1 2.5 2.5-1"},
        {"lasso", "M12 4c5 0 8 2.5 8 5.5S16.4 15 12 15s-8-2.5-8-5.5S7 4 12 4zM6 13.5c-1.5 1.5-1 3.5 1 4s2 2.5 0 3.5"},
        {"vector", "M5 19C9 5 15 19 19 5M3 17h4v4H3zM17 3h4v4h-4z"},
        {"text", "M5 6V4h14v2M12 4v16M9 20h6"},
        {"view", "M10 4a6 6 0 100 12 6 6 0 000-12zM15 15l5 5"},
        {"select", "M4 4h3M10 4h4M17 4h3v3M20 10v4M20 17v3h-3M14 20h-4M7 20H4v-3M4 14v-4M4 7V4"},
        {"shape", "M4 4h8v8H4zM17 13a4 4 0 100 8 4 4 0 000-8z"},
        {"hsbic", "M12 3a9 9 0 100 18 9 9 0 000-18zM12 7a5 5 0 100 10 5 5 0 000-10z"},
        {"copy", "M9 9h11v11H9zM5 15H4V4h11v1"},
        {"copyplus", "M9 9h11v11H9zM5 15H4V4h11v1M14.5 12v5M12 14.5h5"},
        {"merge", "M12 4v11M7 10l5 5 5-5M5 20h14"},
        {"trash", "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13"},
        {"eye", "M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12zM12 9a3 3 0 100 6 3 3 0 000-6z"},
        {"eyeoff", "M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12zM4 4l16 16"},
        {"lock", "M6 11h12v9H6zM8.5 11V8a3.5 3.5 0 017 0v3"},
        {"clip", "M18 4v10H7M11 10l-4 4 4 4"},
        {"share", "M12 3v12M7 8l5-5 5 5M5 13v7h14v-7"},
        {"fliph", "M12 3v18M9 7L4 12l5 5zM15 7l5 5-5 5z"},
        {"flipv", "M3 12h18M7 9l5-5 5 5zM7 15l5 5 5-5z"},
        {"clear", "M4 4h16v16H4zM4 12h16M12 4v16M4 4l8 8M12 12l8 8"},
        {"camera", "M4 8h4l2-3h4l2 3h4v11H4zM12 10a3.5 3.5 0 100 7 3.5 3.5 0 000-7z"},
        {"gear", "M12 9a3 3 0 100 6 3 3 0 000-6zM12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9L7 7M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1"},
        {"invert", "M12 4a8 8 0 100 16 8 8 0 000-16zM12 4v16M12 8h4M12 12h6M12 16h4"},
        {"dots", "M12 5h.01M12 12h.01M12 19h.01"},
        {"help", "M12 3a9 9 0 100 18 9 9 0 000-18zM9.5 9.5a2.5 2.5 0 015 0c0 1.5-2.5 2-2.5 3.5M12 16.5v.01"},
        {"info", "M12 3a9 9 0 100 18 9 9 0 000-18zM12 11v6M12 7.5v.01"},
        {"back", "M15 5l-7 7 7 7"},
        {"next", "M9 5l7 7-7 7"},
        {"pencil", "M5 19l2-6 9-9 4 4-9 9zM7 13l4 4M14 6l4 4"},
        {"filter", "M4 5h16l-6 7v6l-4 2v-8z"},
        {"blur", "M12 3s6 6.5 6 11a6 6 0 01-12 0c0-4.5 6-11 6-11z"},
        {"star", "M12 3l2.7 5.6 6.1.8-4.4 4.3 1 6.1L12 17l-5.4 2.8 1-6.1L3.2 9.4l6.1-.8z"},
        {"handle", "M5 9h14M5 15h14"},
        {"folder", "M3 6h6l2 2h10v11H3z"},
        {"paste", "M8 4h8v3H8zM6 5H4v16h16V5h-2"},
        {"cut", "M6 6a2.5 2.5 0 100 5 2.5 2.5 0 000-5zM6 14a2.5 2.5 0 100 5 2.5 2.5 0 000-5zM8 10l12 8M8 15L20 6"},
        {"close", "M6 6l12 12M18 6L6 18"},
        {"palette", "M4 4h7v7H4zM13 4h7v7h-7zM4 13h7v7H4zM13 13h7v7h-7z"},
        {"frame", "M4 3h16v18H4zM4 10h16M12 10v11"},
        {"focus", "M12 9a3 3 0 100 6 3 3 0 000-6zM12 2v4M12 18v4M2 12h4M18 12h4M5 5l3 3M16 16l3 3M5 19l3-3M16 8l3-3"},
        {"speed", "M3 7h12M7 12h14M3 17h10"},
        {"lines", "M4 18c3-8 5-12 8-12s3 6 6 6 2-3 2-3M4 21h16"},
        {"film", "M4 4h16v16H4zM8 4v16M16 4v16M4 8h4M4 12h4M4 16h4M16 8h4M16 12h4M16 16h4"},
        {"play", "M8 5v14l11-7z"},
        {"stop", "M7 7h10v10H7z"},
        {"onion", "M9 7a5 5 0 1 0 0 10M13 7a5 5 0 1 1 0 10M11 7a5 5 0 0 1 0 10"},
        {"plus", "M12 5v14M5 12h14"},
        {"material", "M4 4h16v16H4zM4 12l8-8M4 20L20 4M12 20l8-8"},
        {"ruler", "M3 17L17 3l4 4L7 21zM7 13l2 2M10 10l2 2M13 7l2 2"},
        {"colorselect", "M4 4h3M10 4h4M17 4h3v3M20 10v1M4 14v-4M4 7V4M7 20H4v-3M10 20h2M17.5 13s3 3.4 3 5.3a3 3 0 01-6 0c0-1.9 3-5.3 3-5.3z"},
        {"rgb", "M9 4a5 5 0 100 10 5 5 0 000-10zM15 4a5 5 0 100 10 5 5 0 000-10zM12 10a5 5 0 100 10 5 5 0 000-10z"},
    };
    return paths;
}

inline QPixmap iconPixmap(const QString &name, int size, qreal dpr, const QColor &color = Qt::white)
{
    static QHash<QString, QPixmap> cache;
    const QString key = QString("%1/%2/%3/%4").arg(name).arg(size).arg(dpr).arg(color.rgba());
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) {
        return *it;
    }
    const QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>"
                                "<path d='%1' fill='none' stroke='%2' stroke-width='1.8' "
                                "stroke-linecap='round' stroke-linejoin='round'/></svg>")
                            .arg(iconPaths().value(name), color.name());
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pm(QSize(size, size) * dpr);
    pm.fill(Qt::transparent);
    {
        QPainter p(&pm);
        renderer.render(&p);
    }
    pm.setDevicePixelRatio(dpr);
    cache.insert(key, pm);
    return pm;
}

inline void drawIcon(QPainter &p, const QRectF &r, const QString &name, qreal fraction, qreal dpr)
{
    const int s = qRound(qMin(r.width(), r.height()) * fraction);
    p.drawPixmap(QPointF(r.center().x() - s / 2.0, r.center().y() - s / 2.0), iconPixmap(name, s, dpr));
}

/// A button drawn in the prototype's style.
class TouchButton : public QAbstractButton
{
public:
    enum Style { Bar, Round, Tile };

    TouchButton(QWidget *parent, Style style, const QString &icon, const QString &label = QString())
        : QAbstractButton(parent), m_style(style), m_icon(icon), m_label(label)
    {
        setFocusPolicy(Qt::NoFocus);
        setAccessibleName(label);
    }

    std::function<void(QPainter &, const QRectF &)> painter;

    void setIconName(const QString &icon) { if (icon != m_icon) { m_icon = icon; update(); } }
    void setOpen(bool open) { if (open != m_open) { m_open = open; update(); } }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        if (m_style == Round) {
            p.setPen(Qt::NoPen);
            p.setBrush(isDown() ? ROUND_BG.lighter(140) : ROUND_BG);
            p.drawEllipse(r.adjusted(1, 1, -1, -1));
        } else if (isDown() || m_open) {
            p.fillRect(r, m_style == Tile ? QColor(0x5b, 0x5d, 0x63) : OPEN_BG);
        }
        if (m_style != Round && isCheckable() && isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(ACCENT);
            p.drawRoundedRect(r.adjusted(4, 4, -4, -4), 6, 6);
        }
        p.setOpacity(isEnabled() ? 1.0 : 0.35);
        const qreal dpr = devicePixelRatioF();
        if (painter) {
            painter(p, r);
        } else if (m_style == Tile) {
            const QRectF iconRect(r.left(), r.top() + 6, r.width(), r.height() * 0.55);
            drawIcon(p, iconRect, m_icon, 0.75, dpr);
            p.setPen(Qt::white);
            QFont f = font();
            f.setPixelSize(13);
            p.setFont(f);
            p.drawText(QRectF(r.left(), iconRect.bottom(), r.width(), r.bottom() - iconRect.bottom()),
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_label);
        } else if (!m_icon.isEmpty()) {
            drawIcon(p, r, m_icon, m_style == Round ? 0.58 : 0.5, dpr);
        }
    }

private:
    Style m_style;
    QString m_icon;
    QString m_label;
    bool m_open {false};
};

/// A row of equal, rounded choices: tabs, on/off, round/square.
class ChoiceRow : public QWidget
{
public:
    QStringList options;
    std::function<int()> current;
    std::function<void(int)> chosen;
    bool momentary {false}; // buttons: only show the press

    explicit ChoiceRow(QWidget *parent, int rowHeight = 44) : QWidget(parent) { setFixedHeight(rowHeight); }

protected:
    QRectF cell(int i) const
    {
        const qreal w = (width() - 4.0 * (options.size() - 1)) / qMax(1, int(options.size()));
        return QRectF(i * (w + 4), 4, w, height() - 8);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f = font();
        f.setPixelSize(15);
        p.setFont(f);
        const int cur = current ? current() : -1;
        for (int i = 0; i < options.size(); ++i) {
            const QRectF r = cell(i);
            QPainterPath path;
            path.addRoundedRect(r, 8, 8);
            const bool on = (!momentary && i == cur) || i == m_pressed;
            p.fillPath(path, on ? ACCENT : QColor(0x5b, 0x5d, 0x63));
            p.setPen(Qt::white);
            p.drawText(r, Qt::AlignCenter, options[i]);
        }
    }
    int at(const QPoint &pos) const
    {
        for (int i = 0; i < options.size(); ++i) {
            if (cell(i).contains(pos)) return i;
        }
        return -1;
    }
    void mousePressEvent(QMouseEvent *e) override { m_pressed = at(e->pos()); update(); e->accept(); }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        const int i = m_pressed;
        m_pressed = -1;
        update();
        e->accept();
        if (i >= 0 && i == at(e->pos()) && chosen) chosen(i);
    }

private:
    int m_pressed {-1};
};

/// The prototype's slider: value, minus, track with a knob, plus.
class TouchSlider : public QWidget
{
public:
    std::function<qreal()> value;
    std::function<void(qreal)> setValue;
    std::function<qreal(qreal)> toT;     // value -> 0..1
    std::function<qreal(qreal)> fromT;   // 0..1 -> value
    std::function<qreal(qreal, int)> step;
    std::function<QString(qreal)> format;
    std::function<void(QPainter &, const QRectF &)> trackPainter; // replaces the blue fill
    std::function<void()> released;                               // after a drag or a +/- tap
    bool checker {false};

    explicit TouchSlider(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_NoSystemBackground);
    }

protected:
    QRectF minusRect() const { return QRectF(44, (height() - 30) / 2.0, 30, 30); }
    QRectF plusRect() const { return QRectF(width() - 34, (height() - 30) / 2.0, 30, 30); }
    QRectF trackRect() const { return QRectF(minusRect().right() + 10, height() / 2.0 - 6, plusRect().left() - minusRect().right() - 20, 12); }

    qreal tFromX(qreal x) const
    {
        const QRectF t = trackRect();
        return qBound(0.0, (x - t.left() - 15) / qMax(1.0, t.width() - 30), 1.0);
    }

    void paintEvent(QPaintEvent *) override
    {
        if (!value) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal v = value();
        const qreal t = qBound(0.0, toT(v), 1.0);

        QFont f = font();
        f.setPixelSize(14);
        p.setFont(f);
        p.setPen(Qt::black);
        p.drawText(QRectF(0, 0, 41, height()).translated(1, 1), Qt::AlignCenter, format(v));
        p.setPen(Qt::white);
        p.drawText(QRectF(0, 0, 41, height()), Qt::AlignCenter, format(v));

        const qreal dpr = devicePixelRatioF();
        for (const QRectF &b : {minusRect(), plusRect()}) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1d, 0x1e, 0x21));
            p.drawEllipse(b);
        }
        drawIcon(p, minusRect(), "minus", 0.62, dpr);
        drawIcon(p, plusRect(), "plus", 0.62, dpr);

        const QRectF tr = trackRect();
        const qreal knobX = tr.left() + 15 + t * (tr.width() - 30);
        QPainterPath track;
        track.addRoundedRect(tr, 6, 6);
        if (trackPainter) {
            p.save();
            p.setClipPath(track);
            trackPainter(p, tr);
            p.restore();
        } else if (checker) {
            p.save();
            p.setClipPath(track);
            const int c = 6;
            for (int x = 0; x * c < tr.width(); ++x) {
                for (int y = 0; y * c < tr.height(); ++y) {
                    p.fillRect(QRectF(tr.left() + x * c, tr.top() + y * c, c, c),
                               (x + y) % 2 ? QColor(0xcf, 0xd0, 0xd4) : QColor(0xf4, 0xf4, 0xf6));
                }
            }
            QLinearGradient g(tr.topLeft(), tr.topRight());
            g.setColorAt(0, QColor(0, 0, 0, 0));
            g.setColorAt(1, QColor(0, 0, 0, 255));
            p.fillRect(tr, g);
            p.restore();
        } else {
            p.fillPath(track, QColor(0x9a, 0x9c, 0xa3));
            QPainterPath fill;
            fill.addRoundedRect(QRectF(tr.left(), tr.top(), knobX - tr.left(), tr.height()), 6, 6);
            p.fillPath(fill, ACCENT);
        }
        p.setPen(QPen(QColor(0, 0, 0, 60), 1));
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(knobX, height() / 2.0), 15, 15);
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (!value) return;
        if (minusRect().adjusted(-6, -6, 6, 6).contains(e->pos())) {
            setValue(step(value(), -1));
        } else if (plusRect().adjusted(-6, -6, 6, 6).contains(e->pos())) {
            setValue(step(value(), 1));
        } else if (e->pos().x() > minusRect().right() && e->pos().x() < plusRect().left()) {
            m_dragging = true;
            setValue(fromT(tFromX(e->pos().x())));
        }
        if (!m_dragging && released) released();
        update();
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_dragging) {
            setValue(fromT(tFromX(e->pos().x())));
            update();
        }
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_dragging && released) released();
        m_dragging = false;
        e->accept();
    }

private:
    bool m_dragging {false};
};

/// A plain painted area: the bottom bar's background, the scrim behind panels, the start screen.
class PaintedWidget : public QWidget
{
public:
    explicit PaintedWidget(QWidget *parent) : QWidget(parent) {}
    std::function<void(QPainter &, const QRect &)> painter;
    std::function<void()> pressed;
    std::function<void(const QPoint &)> pressedAt;

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (painter) {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            painter(p, rect());
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        // Qt on Android turns a long press into a right-button press: not a tap.
        if (e->button() != Qt::LeftButton) return;
        if (pressed) pressed();
        if (pressedAt) pressedAt(e->pos());
    }
};

const char *const MENU_STYLE =
    "QMenu { background: #46484d; color: #ffffff; font-size: 16px; padding: 6px; border: 1px solid #5b5d63; }"
    "QMenu::item { padding: 12px 32px 12px 20px; }"
    "QMenu::item:selected { background: #5b5d63; }"
    "QMenu::item:disabled { color: #a4a6ad; }"
    "QMenu::separator { height: 1px; background: #5b5d63; margin: 4px 8px; }";

const char *const START_BUTTON_STYLE =
    "QPushButton { background: rgba(255,255,255,30); color: #ffffff; font-size: 18px;"
    " border: 1px solid rgba(255,255,255,90); border-radius: 26px; padding: 14px; min-height: 24px; }"
    "QPushButton:pressed { background: rgba(255,255,255,70); }";

/// A list that scrolls by dragging and reports taps, in the gallery's way.
class DragList : public QWidget
{
public:
    std::function<int()> count;
    std::function<int()> rowHeight;
    std::function<void(QPainter &, int, const QRectF &, bool pressed)> paintRow;
    std::function<void(int, const QPointF &)> tapped; // row, position inside the row
    std::function<void(QPainter &, const QRect &)> paintEmpty;
    QColor background;

    explicit DragList(QWidget *parent) : QWidget(parent) {}

    void scrollToRow(int row)
    {
        const int top = row * rowHeight();
        if (top < m_scroll) m_scroll = top;
        else if (top + rowHeight() > m_scroll + height()) m_scroll = top + rowHeight() - height();
        clamp();
        update();
    }
    void resetScroll() { m_scroll = 0; update(); }
    QPair<int, int> visibleRows() const
    {
        const int h = rowHeight();
        return qMakePair(m_scroll / h, qMin(count() - 1, (m_scroll + height()) / h));
    }

protected:
    int total() const { return count() * rowHeight(); }
    void clamp() { m_scroll = qBound(0, m_scroll, qMax(0, total() - height())); }

    void paintEvent(QPaintEvent *) override
    {
        clamp();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(), background);
        if (count() == 0) {
            if (paintEmpty) paintEmpty(p, rect());
            return;
        }
        const int h = rowHeight();
        const QPair<int, int> rows = visibleRows();
        for (int i = rows.first; i <= rows.second; ++i) {
            const QRectF r(0, i * h - m_scroll, width(), h);
            paintRow(p, i, r, i == m_pressRow && !m_moved);
        }
    }

    int rowAt(const QPoint &pos) const
    {
        const int row = (pos.y() + m_scroll) / rowHeight();
        return row >= 0 && row < count() ? row : -1;
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        if (e->button() != Qt::LeftButton) return;
        m_press = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
        m_pressRow = rowAt(e->pos());
        update();
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        e->accept();
        if (m_moved || qAbs(e->pos().y() - m_press.y()) > 12) {
            m_moved = true;
            m_scroll = m_pressScroll - (e->pos().y() - m_press.y());
            clamp();
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        e->accept();
        const int row = m_pressRow;
        m_pressRow = -1;
        update();
        if (e->button() != Qt::LeftButton || m_moved || row < 0 || row != rowAt(e->pos())) return;
        if (tapped) tapped(row, QPointF(e->pos().x(), e->pos().y() + m_scroll - row * rowHeight()));
    }

private:
    QPoint m_press;
    int m_pressScroll {0};
    int m_scroll {0};
    int m_pressRow {-1};
    bool m_moved {false};
};

} // namespace MuscariaTouch

#endif
