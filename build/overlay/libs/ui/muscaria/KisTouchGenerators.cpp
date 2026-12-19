/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchGenerators.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainterPath>
#include <QPushButton>
#include <QRandomGenerator>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>

#include <KoColor.h>
#include <KoColorSpaceConstants.h>

#include <KisViewManager.h>
#include <kis_canvas_resource_provider.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_layer.h>
#include <kis_layer_properties_icons.h>
#include <kis_node_commands_adapter.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_selection.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const char *const CANCEL_STYLE =
    "QPushButton { background: #5b5d63; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #4b4d53; }";
const char *const ADD_STYLE =
    "QPushButton { background: #4859b5; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #3a4891; }";

/// Every setting of every maker; each maker uses some of them.
struct Params {
    // focus and speed lines
    qreal count {120};
    qreal thickness {0.8};  // % of the shorter side
    qreal clear {35};       // % of the shorter side (focus) or of the length (speed)
    qreal jitter {50};      // % ragged inner edge
    qreal angle {0};        // degrees, speed lines
    QPointF centre {0.5, 0.5};
    // frames
    int layout {6};
    qreal border {0.5};     // % of the shorter side
    qreal gap {2.5};        // % of the shorter side
    qreal margin {5};       // % of the shorter side
    // line extraction
    qreal strength {50};
    qreal removeLight {35};
};

/// Comic page layouts, as rectangles of a unit page.
const QList<QList<QRectF>> &frameLayouts()
{
    static const QList<QList<QRectF>> layouts = {
        {{0, 0, 1, 1}},
        {{0, 0, 1, 0.5}, {0, 0.5, 1, 0.5}},
        {{0, 0, 1, 1 / 3.0}, {0, 1 / 3.0, 1, 1 / 3.0}, {0, 2 / 3.0, 1, 1 / 3.0}},
        {{0, 0, 1, 0.25}, {0, 0.25, 1, 0.25}, {0, 0.5, 1, 0.25}, {0, 0.75, 1, 0.25}},
        {{0, 0, 0.5, 1}, {0.5, 0, 0.5, 1}},
        {{0, 0, 0.5, 0.5}, {0.5, 0, 0.5, 0.5}, {0, 0.5, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}},
        {{0, 0, 1, 0.3}, {0, 0.3, 0.5, 0.35}, {0.5, 0.3, 0.5, 0.35}, {0, 0.65, 1, 0.35}},
        {{0, 0, 1, 0.5}, {0, 0.5, 0.5, 0.5}, {0.5, 0.5, 0.5, 0.5}},
        {{0, 0, 0.5, 0.5}, {0.5, 0, 0.5, 0.5}, {0, 0.5, 1, 0.5}},
        {{0, 0, 0.6, 0.34}, {0.6, 0, 0.4, 0.34}, {0, 0.34, 0.4, 0.33}, {0.4, 0.34, 0.6, 0.33}, {0, 0.67, 1, 0.33}},
    };
    return layouts;
}

QImage blankImage(const QSize &size)
{
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    return img;
}

/// Lines from the edges toward a clear middle. @p clearRect (pixels) overrides the
/// centre and size when there is a selection.
QImage renderFocusLines(const QSize &size, const Params &p, quint32 seed, const QColor &color, const QRectF &clearRect)
{
    QImage img = blankImage(size);
    QPainter g(&img);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    g.setBrush(color);
    const qreal w = size.width(), h = size.height(), m = qMin(w, h);
    QPointF c(p.centre.x() * w, p.centre.y() * h);
    qreal rx = p.clear / 100.0 * m / 2, ry = rx;
    if (!clearRect.isEmpty()) {
        c = clearRect.center();
        rx = clearRect.width() / 2;
        ry = clearRect.height() / 2;
    }
    const qreal reach = 2 * qSqrt(w * w + h * h);
    const qreal base = p.thickness / 100.0 * m;
    QRandomGenerator rng(seed);
    const int n = qMax(1, qRound(p.count));
    for (int i = 0; i < n; ++i) {
        const qreal a = 2 * M_PI * (i + rng.generateDouble() - 0.5) / n;
        const QPointF u(qCos(a), qSin(a)), nrm(-u.y(), u.x());
        const qreal grow = 1 + rng.generateDouble() * p.jitter / 100.0 * 1.5;
        const QPointF tip = c + QPointF(rx * u.x() * grow, ry * u.y() * grow);
        const qreal tipDist = QLineF(c, tip).length();
        // As wide as base (times a random factor) half a short side away from the tip.
        const qreal width = base * (0.4 + 1.2 * rng.generateDouble());
        const qreal half = width / 2 * (reach - tipDist) / qMax(1.0, m / 2);
        const QPointF far = c + u * reach;
        QPolygonF wedge;
        wedge << tip << far + nrm * half << far - nrm * half;
        g.drawPolygon(wedge);
    }
    return img;
}

/// Parallel streaks across the page. With a clear middle they come in from both edges.
QImage renderSpeedLines(const QSize &size, const Params &p, quint32 seed, const QColor &color)
{
    QImage img = blankImage(size);
    QPainter g(&img);
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    g.setBrush(color);
    const qreal w = size.width(), h = size.height(), m = qMin(w, h);
    const qreal L = qSqrt(w * w + h * h);
    const qreal a = qDegreesToRadians(p.angle);
    const QPointF dir(qCos(a), qSin(a)), nrm(-dir.y(), dir.x());
    const QPointF c(w / 2, h / 2);
    const qreal base = p.thickness / 100.0 * m;
    const qreal clear = p.clear / 100.0;
    QRandomGenerator rng(seed);
    const int n = qMax(1, qRound(p.count));
    auto spindle = [&](const QPointF &from, const QPointF &to, qreal width) {
        const QPointF mid = (from + to) / 2;
        QPainterPath path;
        path.moveTo(from);
        path.quadTo(mid + nrm * width, to);
        path.quadTo(mid - nrm * width, from);
        g.drawPath(path);
    };
    auto wedge = [&](const QPointF &thick, const QPointF &tip, qreal width) {
        QPolygonF poly;
        poly << thick + nrm * width / 2 << tip << thick - nrm * width / 2;
        g.drawPolygon(poly);
    };
    for (int i = 0; i < n; ++i) {
        const QPointF row = c + nrm * ((rng.generateDouble() - 0.5) * L);
        const qreal width = base * (0.4 + 1.2 * rng.generateDouble());
        if (clear < 0.02) {
            const qreal len = L * (0.3 + 0.7 * rng.generateDouble());
            const qreal mid = (rng.generateDouble() - 0.5) * 0.6 * L;
            spindle(row + dir * (mid - len / 2), row + dir * (mid + len / 2), width);
        } else {
            // Measured from the canvas edge, which is nearer than L / 2 along most rows.
            const qreal edge = qAbs(w / 2 * dir.x()) + qAbs(h / 2 * dir.y());
            for (int side : {-1, 1}) {
                const qreal len = edge * (1 - clear) * (0.4 + 0.6 * rng.generateDouble());
                wedge(row + dir * side * L / 2, row + dir * side * (edge - len), width);
            }
        }
    }
    return img;
}

/// White page with the panels cut out and a black border round each.
QImage renderFrames(const QSize &size, const Params &p)
{
    QImage img = blankImage(size);
    QPainter g(&img);
    g.setRenderHint(QPainter::Antialiasing);
    const qreal w = size.width(), h = size.height(), m = qMin(w, h);
    const qreal margin = p.margin / 100.0 * m, gap = p.gap / 100.0 * m;
    const qreal border = qMax(1.0, p.border / 100.0 * m);
    const QRectF page(margin, margin, w - 2 * margin, h - 2 * margin);
    g.fillRect(img.rect(), Qt::white);
    const QList<QRectF> &layout = frameLayouts().value(p.layout, frameLayouts().first());
    QList<QRectF> panels;
    for (const QRectF &u : layout) {
        QRectF r(page.left() + u.left() * page.width(), page.top() + u.top() * page.height(),
                 u.width() * page.width(), u.height() * page.height());
        // A gap only between panels, not along the page edge.
        const qreal l = u.left() > 0.001 ? gap / 2 : 0, t = u.top() > 0.001 ? gap / 2 : 0;
        const qreal rr = u.right() < 0.999 ? gap / 2 : 0, b = u.bottom() < 0.999 ? gap / 2 : 0;
        panels << r.adjusted(l, t, -rr, -b);
    }
    g.setCompositionMode(QPainter::CompositionMode_Clear);
    for (const QRectF &r : panels) g.fillRect(r, Qt::transparent);
    g.setCompositionMode(QPainter::CompositionMode_SourceOver);
    g.setPen(QPen(Qt::black, border, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    g.setBrush(Qt::NoBrush);
    for (const QRectF &r : panels) g.drawRect(r.adjusted(border / 2, border / 2, -border / 2, -border / 2));
    return img;
}

/// Dark parts become lines of @p color; light parts become transparent.
QImage extractLines(const QImage &source, const Params &p, const QColor &color)
{
    const QImage src = source.convertToFormat(QImage::Format_ARGB32);
    QImage out(src.size(), QImage::Format_ARGB32);
    const qreal lo = p.removeLight / 100.0 * 230;
    const qreal gain = (1 + p.strength / 25.0) * 255.0 / qMax(1.0, 255 - lo);
    const QRgb ink = color.rgb() & 0xffffff;
    for (int y = 0; y < src.height(); ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < src.width(); ++x) {
            const QRgb px = in[x];
            const int lum = (qRed(px) * 299 + qGreen(px) * 587 + qBlue(px) * 114) / 1000;
            const qreal dark = qAlpha(px) * (255 - lum) / 255.0; // as if over white
            const int alpha = qBound(0, qRound((dark - lo) * gain), 255);
            o[x] = (QRgb(alpha) << 24) | ink;
        }
    }
    return out;
}

/// The frame layout picker: a row of small pages.
class LayoutRow : public QWidget
{
public:
    int *current {nullptr};
    std::function<void()> changed;

    explicit LayoutRow(QWidget *parent) : QWidget(parent) { setFixedHeight(64); }

protected:
    QRectF cell(int i) const
    {
        const int n = frameLayouts().size();
        const qreal cw = width() / qreal(n);
        const qreal ch = height() - 8;
        const qreal pw = qMin(cw - 6, ch / 1.4);
        return QRectF(i * cw + (cw - pw) / 2, 4, pw, pw * 1.4);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < frameLayouts().size(); ++i) {
            const QRectF c = cell(i);
            if (current && *current == i) {
                p.setPen(Qt::NoPen);
                p.setBrush(ACCENT);
                p.drawRoundedRect(c.adjusted(-3, -3, 3, 3), 4, 4);
            }
            p.fillRect(c, Qt::white);
            const QRectF page = c.adjusted(3, 3, -3, -3);
            p.setPen(QPen(QColor(0x1d, 0x1e, 0x21), 1.2));
            p.setBrush(Qt::NoBrush);
            for (const QRectF &u : frameLayouts()[i]) {
                p.drawRect(QRectF(page.left() + u.left() * page.width(), page.top() + u.top() * page.height(),
                                  u.width() * page.width(), u.height() * page.height()).adjusted(1, 1, -1, -1));
            }
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        e->accept();
        if (e->button() != Qt::LeftButton) return;
        const qreal cw = width() / qreal(frameLayouts().size());
        const int i = qBound(0, int(e->pos().x() / cw), frameLayouts().size() - 1);
        if (current) *current = i;
        update();
        if (changed) changed();
    }
};

} // namespace

struct KisTouchGeneratorPanel::Private
{
    KisViewManager *vm {nullptr};
    Kind kind {Frames};
    Params params;
    quint32 seed {1};
    QImage picture;    // the whole picture, small, over white
    QImage layerThumb; // the current layer, small (line extraction)
    QImage preview;    // the effect drawn at the picture's size
    QSize imageSize;
    QRectF selection;  // in image pixels; empty when nothing is selected
    PaintedWidget *view {nullptr};
    QList<TouchSlider *> sliders;

    QColor ink() const
    {
        return vm->canvasResourceProvider()->fgColor().toQColor();
    }

    QImage render(const QSize &size, bool full)
    {
        const qreal scale = imageSize.isEmpty() ? 1.0 : size.width() / qreal(imageSize.width());
        const QRectF sel(selection.topLeft() * scale, selection.size() * scale);
        switch (kind) {
        case Frames:
            return renderFrames(size, params);
        case FocusLines:
            return renderFocusLines(size, params, seed, ink(), sel);
        case SpeedLines:
            return renderSpeedLines(size, params, seed, ink());
        case LineExtraction:
            if (!full) return layerThumb.isNull() ? QImage() : extractLines(layerThumb, params, Qt::black);
            return QImage();
        }
        return QImage();
    }

    void redraw()
    {
        if (!picture.isNull()) preview = render(picture.size(), false);
        view->update();
    }

    QRectF pictureRect() const
    {
        if (picture.isNull()) return QRectF();
        const QRectF area = QRectF(view->rect()).adjusted(4, 4, -4, -4);
        const QSizeF s = QSizeF(picture.size()).scaled(area.size(), Qt::KeepAspectRatio);
        return QRectF(area.center().x() - s.width() / 2, area.center().y() - s.height() / 2, s.width(), s.height());
    }
};

KisTouchGeneratorPanel::KisTouchGeneratorPanel(KisViewManager *viewManager, Kind kind, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    d->kind = kind;
    if (kind == SpeedLines) {
        d->params.count = 90;
        d->params.clear = 0;
    }

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    d->view = new PaintedWidget(this);
    d->view->setMinimumHeight(140);
    d->view->painter = [this](QPainter &p, const QRect &) {
        const QRectF r = d->pictureRect();
        if (r.isEmpty()) return;
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (d->kind == LineExtraction) {
            // The result replaces the layer, so show it alone on white.
            p.fillRect(r, Qt::white);
        } else {
            p.drawImage(r, d->picture);
        }
        if (!d->preview.isNull()) p.drawImage(r, d->preview);
        p.setPen(QPen(QColor(0, 0, 0, 90), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    };
    if (kind == FocusLines) {
        // Tap the preview to move the middle (when nothing is selected).
        d->view->pressedAt = [this](const QPoint &pos) {
            const QRectF r = d->pictureRect();
            if (r.isEmpty() || !d->selection.isEmpty()) return;
            d->params.centre = QPointF(qBound(0.0, (pos.x() - r.left()) / r.width(), 1.0),
                                       qBound(0.0, (pos.y() - r.top()) / r.height(), 1.0));
            d->redraw();
        };
    }
    layout->addWidget(d->view, 1);

    if (kind == Frames) {
        LayoutRow *row = new LayoutRow(this);
        row->current = &d->params.layout;
        row->changed = [this]() { d->redraw(); };
        layout->addWidget(row);
    }

    auto addSlider = [&](const QString &name, qreal *field, qreal lo, qreal hi, qreal stepBy, int decimals) {
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        QLabel *label = new QLabel(name, rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(96);
        TouchSlider *s = new TouchSlider(rowW);
        s->setFixedHeight(SLIDER_H);
        s->value = [field]() { return *field; };
        s->setValue = [this, field, lo, hi](qreal v) {
            *field = qBound(lo, v, hi);
            d->redraw();
        };
        s->toT = [lo, hi](qreal v) { return (v - lo) / (hi - lo); };
        s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
        s->step = [stepBy](qreal v, int dir) { return v + dir * stepBy; };
        s->format = [decimals](qreal v) { return QString::number(v, 'f', decimals); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
        d->sliders << s;
    };

    switch (kind) {
    case Frames:
        addSlider(i18n("Line"), &d->params.border, 0.1, 2, 0.1, 1);
        addSlider(i18n("Gap"), &d->params.gap, 0, 8, 0.5, 1);
        addSlider(i18n("Margin"), &d->params.margin, 0, 15, 0.5, 1);
        break;
    case FocusLines:
        addSlider(i18n("Lines"), &d->params.count, 10, 400, 5, 0);
        addSlider(i18n("Thickness"), &d->params.thickness, 0.1, 4, 0.1, 1);
        addSlider(i18n("Clear middle"), &d->params.clear, 5, 90, 1, 0);
        addSlider(i18n("Ragged"), &d->params.jitter, 0, 100, 5, 0);
        break;
    case SpeedLines:
        addSlider(i18n("Lines"), &d->params.count, 10, 300, 5, 0);
        addSlider(i18n("Thickness"), &d->params.thickness, 0.1, 4, 0.1, 1);
        addSlider(i18n("Angle"), &d->params.angle, 0, 180, 5, 0);
        addSlider(i18n("Clear middle"), &d->params.clear, 0, 90, 5, 0);
        break;
    case LineExtraction:
        addSlider(i18n("Strength"), &d->params.strength, 0, 100, 5, 0);
        addSlider(i18n("Remove light"), &d->params.removeLight, 0, 100, 5, 0);
        break;
    }

    QLabel *note = new QLabel(this);
    note->setWordWrap(true);
    note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    switch (kind) {
    case Frames: note->setText(i18n("Adds a frames layer on top. Draw on the layers below it.")); break;
    case FocusLines: note->setText(i18n("Uses the current colour. Tap the preview to move the middle, or select an area first.")); break;
    case SpeedLines: note->setText(i18n("Uses the current colour.")); break;
    case LineExtraction: note->setText(i18n("Puts the lines on a new layer and hides the current one.")); break;
    }
    layout->addWidget(note);

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), this);
    cancel->setStyleSheet(CANCEL_STYLE);
    cancel->setFocusPolicy(Qt::NoFocus);
    connect(cancel, &QPushButton::clicked, this, [this]() { if (closePanel) closePanel(); });
    QPushButton *add = new QPushButton(i18n("Add"), this);
    add->setStyleSheet(ADD_STYLE);
    add->setFocusPolicy(Qt::NoFocus);
    connect(add, &QPushButton::clicked, this, [this]() {
        KisImageSP image = d->vm->image();
        if (!image) return;
        image->waitForDone();
        const QSize size = image->bounds().size();
        KisLayerSP current = d->vm->activeLayer();
        QImage result;
        if (d->kind == LineExtraction) {
            if (!current || !current->projection()) return;
            result = extractLines(current->projection()->convertToQImage(nullptr, 0, 0, size.width(), size.height()),
                                  d->params, Qt::black);
        } else {
            result = d->render(size, true);
        }
        if (result.isNull()) return;

        KisPaintLayerSP layer = new KisPaintLayer(image, title(), OPACITY_OPAQUE_U8);
        layer->paintDevice()->convertFromQImage(result.convertToFormat(QImage::Format_ARGB32), nullptr, 0, 0);
        KisNodeCommandsAdapter adapter(d->vm);
        if (d->kind == Frames || !current) {
            // Frames go on top, so everything drawn below shows through the panels.
            adapter.addNode(layer, image->root(), image->root()->childCount());
            // Krita makes the new layer current once it is in; go back to the drawing layer after that.
            if (current) {
                KisViewManager *vm = d->vm;
                QTimer::singleShot(300, vm, [vm, current]() { vm->nodeManager()->slotUiActivatedNode(current); });
            }
        } else {
            adapter.addNode(layer, current->parent(), current);
            if (d->kind == LineExtraction) {
                KisLayerPropertiesIcons::setNodePropertyAutoUndo(current, KisLayerPropertiesIcons::visible, false, image);
            }
            d->vm->nodeManager()->slotUiActivatedNode(layer);
        }
        if (closePanel) closePanel();
    });
    buttons->addWidget(cancel, 1);
    buttons->addWidget(add, 1);
    layout->addLayout(buttons);
}

KisTouchGeneratorPanel::~KisTouchGeneratorPanel()
{
    delete d;
}

KisTouchGeneratorPanel::Kind KisTouchGeneratorPanel::kind() const
{
    return d->kind;
}

QString KisTouchGeneratorPanel::title(Kind kind)
{
    switch (kind) {
    case Frames: return i18n("Frames");
    case FocusLines: return i18n("Focus lines");
    case SpeedLines: return i18n("Speed lines");
    case LineExtraction: return i18n("Lines");
    }
    return QString();
}

QString KisTouchGeneratorPanel::title() const
{
    return d->kind == LineExtraction ? i18n("Line extraction") : title(d->kind);
}

QImage KisTouchGeneratorPanel::tilePreview(Kind kind, const QImage &picture)
{
    if (picture.isNull()) return QImage();
    Params p;
    if (kind == SpeedLines) {
        p.count = 90;
        p.clear = 0;
    }
    QImage out = picture.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter g(&out);
    switch (kind) {
    case Frames: g.drawImage(0, 0, renderFrames(out.size(), p)); break;
    case FocusLines: g.drawImage(0, 0, renderFocusLines(out.size(), p, 1, Qt::black, QRectF())); break;
    case SpeedLines: g.drawImage(0, 0, renderSpeedLines(out.size(), p, 1, Qt::black)); break;
    case LineExtraction:
        g.fillRect(out.rect(), Qt::white);
        g.drawImage(0, 0, extractLines(picture, p, Qt::black));
        break;
    }
    return out;
}

void KisTouchGeneratorPanel::open()
{
    d->picture = QImage();
    d->layerThumb = QImage();
    d->selection = QRectF();
    d->seed = QRandomGenerator::global()->generate();
    KisImageSP image = d->vm->image();
    if (image) {
        d->imageSize = image->bounds().size();
        if (KisSelectionSP sel = image->globalSelection()) {
            d->selection = sel->selectedExactRect();
        }
        // Thumbnails of the whole canvas (not just the painted part), so they line up.
        const QRect bounds = image->bounds();
        const QSize size = bounds.size().scaled(480, 480, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
        image->waitForDone();
        const QImage thumb = image->projection()->createThumbnailUncached(size.width(), size.height(), bounds);
        if (!thumb.isNull()) {
            d->picture = QImage(thumb.size(), QImage::Format_ARGB32_Premultiplied);
            d->picture.fill(Qt::white);
            QPainter p(&d->picture);
            p.drawImage(0, 0, thumb);
        }
        KisLayerSP layer = d->vm->activeLayer();
        if (layer && layer->projection() && !d->picture.isNull()) {
            d->layerThumb = layer->projection()->createThumbnailUncached(d->picture.width(), d->picture.height(), bounds);
        }
    }
    d->redraw();
}
