/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchExtras.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QTabletEvent>
#include <QTimer>
#include <QTouchEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QVBoxLayout>
#include <QtMath>

#include <kactioncollection.h>
#include <klocalizedstring.h>
#include <kacceleratormanager.h>
#include <kconfiggroup.h>
#include <ksharedconfig.h>

#include <KoColor.h>
#include <KoColorSpaceConstants.h>
#include <KoColorSpaceRegistry.h>
#include <KoFileDialog.h>
#include <KoCanvasController.h>
#include <KoToolBase.h>
#include <KoToolManager.h>

#include <KisDocument.h>
#include <KisView.h>
#include <KisViewManager.h>
#include <canvas/kis_canvas_decoration.h>
#include <canvas/kis_coordinates_converter.h>
#include <canvas/kis_grid_config.h>
#include <canvas/kis_grid_manager.h>
#include <kis_action_manager.h>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_config.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_layer.h>
#include <kis_node_commands_adapter.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_painting_assistant.h>
#include <kis_painting_assistants_decoration.h>
#include <kis_selection.h>
#include <kis_selection_mask.h>
#include <operations/kis_operation_configuration.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace MuscariaExtras {

namespace {

const char *const BUTTON_STYLE =
    "QPushButton { background: #4859b5; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #3a4891; }";
const char *const GREY_STYLE =
    "QPushButton { background: #5b5d63; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #4b4d53; }";

QAction *findAction(KisViewManager *vm, const QString &name)
{
    QAction *a = vm && vm->actionManager() ? vm->actionManager()->actionByName(name) : nullptr;
    if (!a && vm) a = vm->actionCollection()->action(name);
    return a;
}

void runSelectionOp(KisViewManager *vm, const QString &id, int px)
{
    if (!vm->selection()) return;
    KisOperationConfigurationSP config(new KisOperationConfiguration(id));
    config->setProperty("x-radius", px);
    config->setProperty("y-radius", px);
    config->setProperty("radius", px);
    config->setProperty("edgeLock", false);
    config->setProperty("antialiasing", true);
    vm->actionManager()->runOperationFromConfiguration(config);
}

void setColourRange(int value)
{
    for (const char *tool : {"KisToolSelectSimilar", "KisToolSelectContiguous"}) {
        KConfigGroup g = KSharedConfig::openConfig()->group(tool);
        g.writeEntry("threshold", value);
        g.writeEntry("fuzziness", value);
    }
    // The tools read these when their options are made; tell an open one too.
    KoToolManager *tm = KoToolManager::instance();
    const QString active = tm->activeToolId();
    if (active == "KisToolSelectSimilar" || active == "KisToolSelectContiguous") {
        if (KoCanvasController *cc = tm->activeCanvasController()) {
            if (KoToolBase *tool = tm->toolById(cc->canvas(), active)) {
                QMetaObject::invokeMethod(tool, active == "KisToolSelectSimilar" ? "slotSetThreshold" : "slotSetFuzziness", Q_ARG(int, value));
            }
        }
    }
}

int colourRange()
{
    return KSharedConfig::openConfig()->group("KisToolSelectSimilar").readEntry("threshold", 20);
}

} // namespace

// ------------------------------------------------------------------ 8d selection

bool isPaintingSelection(KisViewManager *vm)
{
    KisNodeSP node = vm ? vm->activeNode() : nullptr;
    KisSelectionMask *mask = node ? dynamic_cast<KisSelectionMask *>(node.data()) : nullptr;
    KisImageSP image = vm ? vm->image().toStrongRef() : KisImageSP();
    return mask && image && node->parent() == KisNodeSP(image->root());
}

void stopPaintingSelection(KisViewManager *vm, const Trigger &)
{
    if (QAction *show = findAction(vm, "show-global-selection-mask")) {
        if (show->isChecked()) {
            show->setChecked(false);
            Q_EMIT show->toggled(false);
            Q_EMIT show->triggered(false);
        }
    }
    KisImageSP image = vm->image().toStrongRef();
    if (!image) return;
    for (KisNodeSP n = image->root()->lastChild(); n; n = n->prevSibling()) {
        if (dynamic_cast<KisLayer *>(n.data()) && n->isEditable()) {
            vm->nodeManager()->slotNonUiActivatedNode(n);
            break;
        }
    }
}

void addSelectionItems(QMenu *menu, KisViewManager *vm, const Trigger &trigger)
{
    const bool has = vm->selection();
    auto op = [menu, vm, has](const QString &label, const QString &id, int px) {
        QAction *a = menu->addAction(label, [vm, id, px]() { runSelectionOp(vm, id, px); });
        a->setEnabled(has);
    };
    op(i18n("Grow by 5 px"), "growselection", 5);
    op(i18n("Grow by 20 px"), "growselection", 20);
    op(i18n("Shrink by 5 px"), "shrinkselection", 5);
    op(i18n("Shrink by 20 px"), "shrinkselection", 20);
    op(i18n("Soften the edge"), "featherselection", 6);
    op(i18n("Border only (10 px)"), "borderselection", 5);
    op(i18n("Smooth"), "smoothselection", 1);
    menu->addSeparator();
    menu->addAction(i18n("Colour select tool (tap a colour)"), []() {
        KoToolManager::instance()->switchToolRequested("KisToolSelectSimilar");
    });
    QMenu *range = menu->addMenu(i18n("Colour range for wand and colour select"));
    range->setStyleSheet(MENU_STYLE);
    QActionGroup *group = new QActionGroup(range);
    const int cur = colourRange();
    for (const auto &r : {qMakePair(i18n("Narrow"), 8), qMakePair(i18n("Medium"), 20), qMakePair(i18n("Wide"), 45), qMakePair(i18n("Very wide"), 80)}) {
        QAction *a = range->addAction(r.first);
        a->setCheckable(true);
        a->setChecked(cur == r.second);
        group->addAction(a);
        const int v = r.second;
        QObject::connect(a, &QAction::triggered, [v]() { setColourRange(v); });
    }
    menu->addSeparator();
    if (isPaintingSelection(vm)) {
        menu->addAction(i18n("Stop painting the selection"), [vm, trigger]() { stopPaintingSelection(vm, trigger); });
    } else {
        menu->addAction(i18n("Paint the selection (selection layer)"), [vm, trigger]() {
            KisImageSP image = vm->image().toStrongRef();
            if (!image) return;
            const bool none = !vm->selection();
            if (none) {
                // An empty selection to paint into.
                trigger("select_all");
                trigger("invert_selection");
            }
            QTimer::singleShot(none ? 400 : 0, vm, [vm, image, trigger]() mutable {
                image->waitForDone();
                trigger("edit_selection");
                KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
            });
        });
    }
}

// ------------------------------------------------------------------ 8e arrays

ArrayMode arrayMode()
{
    return ArrayMode(KisConfig(true).readEntry<int>("MuscariaArrayMode", 0));
}

QString arrayModeName(ArrayMode mode)
{
    switch (mode) {
    case ArrayRow: return i18n("Repeat in a row");
    case ArrayGrid: return i18n("Repeat in a grid");
    case ArrayPerspective: return i18n("Repeat toward a point");
    default: return QString();
    }
}

bool isArrayTool(const QString &toolId)
{
    return toolId == "KritaShape/KisToolMultiBrush";
}

void stopArray(bool switchTool)
{
    KisConfig(false).writeEntry<int>("MuscariaArrayMode", 0);
    if (switchTool && isArrayTool(KoToolManager::instance()->activeToolId())) {
        KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
    }
}

struct ArrayPanel::Private
{
    KisViewManager *vm {nullptr};
    ArrayMode mode {ArrayRow};
    qreal count {5}, spacing {150}, angle {0}, rows {3}, rowSpacing {150}, shrink {80};
    QList<QWidget *> rows_;
    QList<QLabel *> labels;
    QList<TouchSlider *> sliders;
    QLabel *note {nullptr};

    struct Field { QString name; qreal *v; qreal lo, hi, step; QString unit; };
    QList<Field> fields()
    {
        switch (mode) {
        case ArrayGrid:
            return {{i18n("Across"), &count, 2, 20, 1, QString()}, {i18n("Down"), &rows, 2, 20, 1, QString()},
                    {i18n("Spacing →"), &spacing, 5, 1500, 5, " px"}, {i18n("Spacing ↓"), &rowSpacing, 5, 1500, 5, " px"}};
        case ArrayPerspective:
            return {{i18n("Copies"), &count, 2, 30, 1, QString()}, {i18n("Each smaller"), &shrink, 50, 97, 1, " %"}};
        default:
            return {{i18n("Copies"), &count, 2, 30, 1, QString()}, {i18n("Spacing"), &spacing, 5, 1500, 5, " px"},
                    {i18n("Angle"), &angle, 0, 360, 5, "°"}};
        }
    }

    /// The perspective ruler's point, or the middle of the canvas.
    QPointF vanishingPoint(bool *fromRuler) const
    {
        *fromRuler = false;
        KisCanvas2 *canvas = vm->canvasBase();
        KisImageSP image = vm->image().toStrongRef();
        if (canvas && canvas->paintingAssistantsDecoration()) {
            for (KisPaintingAssistantSP a : canvas->paintingAssistantsDecoration()->assistants()) {
                if (a->id() == "vanishing point" && !a->handles().isEmpty()) {
                    *fromRuler = true;
                    return image ? image->documentToPixel(QPointF(*a->handles().first())) : QPointF(*a->handles().first());
                }
            }
        }
        return image ? QPointF(image->bounds().center()) : QPointF();
    }
};

ArrayPanel::ArrayPanel(KisViewManager *vm, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = vm;
    KisConfig cfg(true);
    d->count = cfg.readEntry<int>("MuscariaArrayCount", 5);
    d->rows = cfg.readEntry<int>("MuscariaArrayRows", 3);
    d->spacing = cfg.readEntry<qreal>("MuscariaArraySpacing", 150);
    d->rowSpacing = cfg.readEntry<qreal>("MuscariaArrayRowSpacing", 150);
    d->angle = cfg.readEntry<qreal>("MuscariaArrayAngle", 0);
    d->shrink = cfg.readEntry<qreal>("MuscariaArrayShrink", 0.8) * 100;

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    for (int i = 0; i < 4; ++i) {
        QWidget *rowW = new QWidget(this);
        QHBoxLayout *row = new QHBoxLayout(rowW);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        QLabel *label = new QLabel(rowW);
        label->setStyleSheet("color: #ffffff; font-size: 14px;");
        label->setFixedWidth(104);
        TouchSlider *s = new TouchSlider(rowW);
        s->setFixedHeight(SLIDER_H);
        auto field = [this, i]() -> Private::Field * {
            static Private::Field f;
            const QList<Private::Field> list = d->fields();
            if (i >= list.size()) return nullptr;
            f = list[i];
            return &f;
        };
        s->value = [field]() -> qreal { Private::Field *f = field(); return f ? *f->v : 0; };
        s->setValue = [field](qreal v) { if (Private::Field *f = field()) *f->v = qBound(f->lo, f->step >= 1 ? qreal(qRound(v / f->step) * f->step) : v, f->hi); };
        s->toT = [field](qreal v) -> qreal { Private::Field *f = field(); return f ? (v - f->lo) / (f->hi - f->lo) : 0; };
        s->fromT = [field](qreal t) -> qreal { Private::Field *f = field(); return f ? f->lo + t * (f->hi - f->lo) : 0; };
        s->step = [field](qreal v, int dir) -> qreal { Private::Field *f = field(); return v + dir * (f ? f->step : 1); };
        s->format = [field](qreal v) -> QString { Private::Field *f = field(); return QString::number(qRound(v)) + (f ? f->unit : QString()); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
        d->rows_ << rowW;
        d->labels << label;
        d->sliders << s;
    }
    d->note = new QLabel(this);
    d->note->setWordWrap(true);
    d->note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    layout->addWidget(d->note);
    layout->addStretch(1);

    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    QPushButton *stop = new QPushButton(i18n("Stop repeating"), this);
    stop->setStyleSheet(GREY_STYLE);
    stop->setFocusPolicy(Qt::NoFocus);
    connect(stop, &QPushButton::clicked, this, [this]() {
        stopArray(true);
        if (closePanel) closePanel();
    });
    QPushButton *draw = new QPushButton(i18n("Draw"), this);
    draw->setStyleSheet(BUTTON_STYLE);
    draw->setFocusPolicy(Qt::NoFocus);
    connect(draw, &QPushButton::clicked, this, [this]() {
        KisConfig cfg(false);
        const qreal a = qDegreesToRadians(d->angle);
        cfg.writeEntry<int>("MuscariaArrayCount", qRound(d->count));
        cfg.writeEntry<int>("MuscariaArrayRows", qRound(d->rows));
        cfg.writeEntry<qreal>("MuscariaArraySpacing", d->spacing);
        cfg.writeEntry<qreal>("MuscariaArrayRowSpacing", d->rowSpacing);
        cfg.writeEntry<qreal>("MuscariaArrayAngle", d->angle);
        cfg.writeEntry<qreal>("MuscariaArrayShrink", d->shrink / 100.0);
        if (d->mode == ArrayGrid) {
            cfg.writeEntry<qreal>("MuscariaArrayDX", d->spacing);
            cfg.writeEntry<qreal>("MuscariaArrayDY", 0.0);
            cfg.writeEntry<qreal>("MuscariaArrayRowDX", 0.0);
            cfg.writeEntry<qreal>("MuscariaArrayRowDY", d->rowSpacing);
        } else {
            cfg.writeEntry<qreal>("MuscariaArrayDX", d->spacing * qCos(a));
            cfg.writeEntry<qreal>("MuscariaArrayDY", d->spacing * qSin(a));
        }
        bool fromRuler = false;
        const QPointF vp = d->vanishingPoint(&fromRuler);
        cfg.writeEntry<qreal>("MuscariaArrayVPX", vp.x());
        cfg.writeEntry<qreal>("MuscariaArrayVPY", vp.y());
        cfg.writeEntry<int>("MuscariaArrayMode", int(d->mode));
        KoToolManager::instance()->switchToolRequested("KritaShape/KisToolMultiBrush");
        if (closePanel) closePanel();
        if (message) message(i18n("%1: each stroke is repeated. Rulers › Stop repeating ends it.", arrayModeName(d->mode)));
    });
    buttons->addWidget(stop, 1);
    buttons->addWidget(draw, 1);
    layout->addLayout(buttons);
}

ArrayPanel::~ArrayPanel()
{
    delete d;
}

void ArrayPanel::open(ArrayMode mode)
{
    d->mode = mode == ArrayOff ? ArrayRow : mode;
    const QList<Private::Field> list = d->fields();
    for (int i = 0; i < d->rows_.size(); ++i) {
        d->rows_[i]->setVisible(i < list.size());
        if (i < list.size()) d->labels[i]->setText(list[i].name);
        d->sliders[i]->update();
    }
    bool fromRuler = false;
    d->vanishingPoint(&fromRuler);
    switch (d->mode) {
    case ArrayGrid: d->note->setText(i18n("Each stroke is copied across and down, as tiles or windows.")); break;
    case ArrayPerspective:
        d->note->setText(fromRuler ? i18n("Copies shrink toward the perspective ruler's point.")
                                   : i18n("Copies shrink toward the middle of the canvas. Add a perspective ruler first to choose the point."));
        break;
    default: d->note->setText(i18n("Each stroke is copied along a line, as fence posts or a pattern.")); break;
    }
}

// ------------------------------------------------------------------ 8h canvas aids

namespace {

const char *const GUIDES_ID = "muscaria_print_guides";

/// Bleed, trim and inner frame for a comic page: the canvas is taken as a B5 page
/// (182 × 257 mm) with 3 mm of bleed round it, and the inner frame as 150 × 220 mm.
class PrintGuides : public KisCanvasDecoration
{
public:
    explicit PrintGuides(QPointer<KisView> view) : KisCanvasDecoration(GUIDES_ID, view) {}

protected:
    void drawDecoration(QPainter &gc, const QRectF &, const KisCoordinatesConverter *converter, KisCanvas2 *canvas) override
    {
        KisImageSP image = canvas->image();
        if (!image) return;
        const QRectF b = image->bounds();
        const qreal mm = qMin(b.width(), b.height()) / 188.0;
        const bool portrait = b.height() >= b.width();
        const qreal bleed = 3 * mm;
        const qreal innerX = bleed + (portrait ? 16 : 18.5) * mm;
        const qreal innerY = bleed + (portrait ? 18.5 : 16) * mm;
        const QTransform t = converter->imageToWidgetTransform();
        gc.save();
        gc.setRenderHint(QPainter::Antialiasing, false);
        QPen trim(QColor(0xe0, 0x30, 0x60), 0);
        trim.setCosmetic(true);
        gc.setPen(trim);
        gc.setBrush(Qt::NoBrush);
        gc.drawPolygon(t.map(QPolygonF(b.adjusted(bleed, bleed, -bleed, -bleed))));
        QPen inner(QColor(0x30, 0x80, 0xe0), 0, Qt::DashLine);
        inner.setCosmetic(true);
        gc.setPen(inner);
        gc.drawPolygon(t.map(QPolygonF(b.adjusted(innerX, innerY, -innerX, -innerY))));
        // Corner trim marks outside the trim line.
        QPen mark(QColor(0x30, 0x30, 0x30), 0);
        mark.setCosmetic(true);
        gc.setPen(mark);
        const QRectF tr = b.adjusted(bleed, bleed, -bleed, -bleed);
        for (const QPointF &c : {tr.topLeft(), tr.topRight(), tr.bottomLeft(), tr.bottomRight()}) {
            const qreal sx = c.x() < b.center().x() ? -1 : 1, sy = c.y() < b.center().y() ? -1 : 1;
            gc.drawLine(t.map(QLineF(c.x(), c.y() + sy * bleed * 0.2, c.x(), c.y() + sy * bleed)));
            gc.drawLine(t.map(QLineF(c.x() + sx * bleed * 0.2, c.y(), c.x() + sx * bleed, c.y())));
        }
        gc.restore();
    }
};

KisCanvasDecorationSP guides(KisViewManager *vm, bool create)
{
    KisCanvas2 *canvas = vm->canvasBase();
    if (!canvas) return KisCanvasDecorationSP();
    KisCanvasDecorationSP deco = canvas->decoration(GUIDES_ID);
    if (!deco && create && canvas->imageView()) {
        deco = KisCanvasDecorationSP(new PrintGuides(canvas->imageView()));
        deco->setVisible(false);
        canvas->addDecoration(deco);
    }
    return deco;
}

// ---- papers
quint32 hash2(int x, int y, quint32 seed)
{
    quint32 h = quint32(x) * 374761393u + quint32(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

qreal valueNoise(qreal x, qreal y, quint32 seed)
{
    const int x0 = qFloor(x), y0 = qFloor(y);
    const qreal fx = x - x0, fy = y - y0;
    auto v = [seed](int a, int b) { return (hash2(a, b, seed) & 0xffff) / 65535.0; };
    const qreal sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const qreal top = v(x0, y0) + (v(x0 + 1, y0) - v(x0, y0)) * sx;
    const qreal bot = v(x0, y0 + 1) + (v(x0 + 1, y0 + 1) - v(x0, y0 + 1)) * sx;
    return top + (bot - top) * sy; // 0..1
}

struct Paper { QString name; QColor base; };
QList<Paper> papers()
{
    return {{i18n("Drawing paper"), QColor(250, 249, 245)}, {i18n("Watercolour paper"), QColor(248, 246, 239)},
            {i18n("Canvas"), QColor(238, 232, 219)},        {i18n("Kraft paper"), QColor(196, 160, 118)},
            {i18n("Cream sketchbook"), QColor(250, 243, 224)}, {i18n("Recycled paper"), QColor(231, 228, 220)}};
}

QImage makePaper(int kind, const QSize &size)
{
    QImage img(size, QImage::Format_ARGB32);
    const QColor base = papers().value(kind).base;
    const quint32 seed = 7 + kind;
    const qreal s = qMax(1.0, qMin(size.width(), size.height()) / 1500.0); // texture grows with the canvas a little
    QRandomGenerator rng(seed);
    for (int y = 0; y < size.height(); ++y) {
        QRgb *o = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < size.width(); ++x) {
            qreal d = 0;
            const qreal fx = x / s, fy = y / s;
            switch (kind) {
            case 0: d = (valueNoise(fx / 1.5, fy / 1.5, seed) - 0.5) * 10 + (valueNoise(fx / 6, fy / 6, seed + 1) - 0.5) * 6; break;
            case 1: {
                const qreal n = valueNoise(fx / 40, fy / 40, seed) * 0.5 + valueNoise(fx / 14, fy / 14, seed + 1) * 0.3 + valueNoise(fx / 5, fy / 5, seed + 2) * 0.2;
                d = (n - 0.5) * 34;
                break;
            }
            case 2: {
                const qreal p = 5.0;
                const qreal wx = qSin(fx * 2 * M_PI / p), wy = qSin(fy * 2 * M_PI / p);
                d = (wx * wy) * 9 + (valueNoise(fx / 2, fy / 2, seed) - 0.5) * 10 + (valueNoise(fx / 30, fy / 30, seed + 1) - 0.5) * 8;
                break;
            }
            case 3: d = (valueNoise(fx / 60, fy / 2.5, seed) - 0.5) * 22 + (valueNoise(fx / 2, fy / 2, seed + 1) - 0.5) * 14; break;
            case 4: d = (valueNoise(fx / 1.5, fy / 1.5, seed) - 0.5) * 7 + (valueNoise(fx / 20, fy / 20, seed + 1) - 0.5) * 5; break;
            default: d = (valueNoise(fx / 1.5, fy / 1.5, seed) - 0.5) * 14 + (valueNoise(fx / 12, fy / 12, seed + 1) - 0.5) * 8; break;
            }
            o[x] = qRgb(qBound(0, qRound(base.red() + d), 255), qBound(0, qRound(base.green() + d), 255), qBound(0, qRound(base.blue() + d * 0.9), 255));
        }
    }
    if (kind == 5 || kind == 3) {
        // Specks and fibres.
        QPainter g(&img);
        g.setRenderHint(QPainter::Antialiasing);
        const int n = size.width() * size.height() / (kind == 5 ? 900 : 2500);
        for (int i = 0; i < n; ++i) {
            const QPointF at(rng.generateDouble() * size.width(), rng.generateDouble() * size.height());
            const int shade = kind == 5 ? 90 + rng.bounded(80) : 120 + rng.bounded(60);
            QColor c(shade, shade - 8, shade - 18, 60 + rng.bounded(90));
            if (kind == 5 && rng.bounded(6) == 0) c = QColor(80 + rng.bounded(100), 90 + rng.bounded(60), 150 + rng.bounded(80), 70);
            g.setPen(QPen(c, s * (0.6 + rng.generateDouble())));
            const qreal a = rng.generateDouble() * M_PI;
            const qreal l = s * (kind == 5 ? rng.generateDouble() * 6 : 4 + rng.generateDouble() * 16);
            g.drawLine(at, at + QPointF(qCos(a), qSin(a)) * l);
        }
    }
    return img;
}

void addPaper(KisViewManager *vm, int kind)
{
    KisImageSP image = vm->image().toStrongRef();
    if (!image) return;
    image->waitForDone();
    KisNodeSP previous = vm->activeNode();
    const QRect b = image->bounds();
    KisPaintLayerSP layer = new KisPaintLayer(image, i18n("Paper"), OPACITY_OPAQUE_U8);
    layer->paintDevice()->convertFromQImage(makePaper(kind, b.size()), nullptr, b.x(), b.y());
    layer->setUserLocked(true);
    KisNodeCommandsAdapter adapter(vm);
    // Over a plain background layer (which would hide it), else at the very bottom.
    KisNodeSP bottom = image->root()->firstChild();
    KisPaintLayer *bottomPaint = bottom ? dynamic_cast<KisPaintLayer *>(bottom.data()) : nullptr;
    if (bottomPaint && bottomPaint->exactBounds().contains(b) && bottom->name() != i18n("Paper")) {
        adapter.addNode(layer, image->root(), bottom);
    } else {
        adapter.addNode(layer, image->root(), quint32(0));
    }
    if (previous) {
        QTimer::singleShot(300, vm, [vm, previous]() { vm->nodeManager()->slotNonUiActivatedNode(previous); });
    }
}

void removePapers(KisViewManager *vm)
{
    KisImageSP image = vm->image().toStrongRef();
    if (!image) return;
    KisNodeCommandsAdapter adapter(vm);
    QList<KisNodeSP> found;
    for (KisNodeSP n = image->root()->firstChild(); n; n = n->nextSibling()) {
        if (n->name() == i18n("Paper")) found << n;
    }
    for (KisNodeSP n : found) adapter.removeNode(n);
}

// ---- the reference window
class ReferenceWindow : public QWidget
{
public:
    KisViewManager *vm {nullptr};
    QImage picture;
    qreal zoom {1};
    QPointF offset; // picture point at the view's middle
    bool picking {false};
    QPushButton *pickBtn {nullptr};

    ReferenceWindow(KisViewManager *v, QWidget *host) : QWidget(host), vm(v)
    {
        setAttribute(Qt::WA_AcceptTouchEvents);
        setAttribute(Qt::WA_NoMousePropagation);
        QHBoxLayout *bar = new QHBoxLayout();
        bar->setContentsMargins(4, 4, 4, 0);
        bar->setSpacing(4);
        auto button = [this, bar](const QString &text, std::function<void()> f) {
            QPushButton *b = new QPushButton(text, this);
            b->setStyleSheet("QPushButton { background: #5b5d63; color: white; font-size: 13px; border: none; border-radius: 5px; padding: 6px 8px; }"
                             "QPushButton:checked { background: #4859b5; }");
            b->setFocusPolicy(Qt::NoFocus);
            connect(b, &QPushButton::clicked, this, f);
            bar->addWidget(b);
            return b;
        };
        button(i18n("Picture"), [this]() { openPicture(); });
        button(i18n("Canvas"), [this]() { takeCanvas(); });
        pickBtn = button(i18n("Pick colour"), [this]() { picking = pickBtn->isChecked(); });
        pickBtn->setCheckable(true);
        bar->addStretch(1);
        button(i18n("Close"), [this]() { hide(); });
        QVBoxLayout *l = new QVBoxLayout(this);
        l->setContentsMargins(0, 0, 0, 0);
        l->addLayout(bar);
        l->addStretch(1);
        resize(qMin(host->width() - 20, 360), 300);
        move(host->width() - width() - 10, 110);
        takeCanvas();
    }

    QRectF viewRect() const { return QRectF(4, 40, width() - 8, height() - 44); }
    QRectF resizeHandle() const { return QRectF(width() - 40, height() - 40, 40, 40); }

    void fit()
    {
        if (picture.isNull()) return;
        const QRectF v = viewRect();
        zoom = qMin(v.width() / picture.width(), v.height() / picture.height());
        offset = QPointF(picture.width() / 2.0, picture.height() / 2.0);
        update();
    }

    QPointF toPicture(const QPointF &w) const
    {
        const QRectF v = viewRect();
        return offset + (w - v.center()) / zoom;
    }

    void openPicture()
    {
        KoFileDialog dialog(this, KoFileDialog::ImportFile, "MuscariaReference");
        dialog.setCaption(i18n("Pick a reference picture"));
        dialog.setImageFilters();
        const QString file = dialog.filename();
        if (file.isEmpty()) return;
        QFile f(file);
        QImage img;
        if (f.open(QIODevice::ReadOnly)) img.loadFromData(f.readAll());
        if (img.isNull()) return;
        // Big photos are kept at a phone-friendly size.
        if (img.width() > 2400 || img.height() > 2400) img = img.scaled(2400, 2400, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        picture = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        fit();
    }

    void takeCanvas()
    {
        KisImageSP image = vm->image().toStrongRef();
        if (!image) return;
        image->waitForDone();
        const QRect b = image->bounds();
        const QSize s = b.size().scaled(1200, 1200, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
        const QImage thumb = image->projection()->createThumbnailUncached(s.width(), s.height(), b);
        picture = QImage(thumb.size(), QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::white);
        QPainter p(&picture);
        p.drawImage(0, 0, thumb);
        fit();
    }

    void pickAt(const QPointF &w)
    {
        const QPoint pt = toPicture(w).toPoint();
        if (picture.isNull() || !picture.rect().contains(pt)) return;
        const QColor c = QColor::fromRgb(qUnpremultiply(picture.pixel(pt)));
        vm->canvasResourceProvider()->setFGColor(KoColor(c, KoColorSpaceRegistry::instance()->rgb8()));
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
        p.fillPath(frame, QColor(0x34, 0x36, 0x3b, 240));
        const QRectF v = viewRect();
        p.save();
        p.setClipRect(v);
        p.fillRect(v, QColor(0x22, 0x23, 0x26));
        if (!picture.isNull()) {
            p.setRenderHint(QPainter::SmoothPixmapTransform, zoom < 2);
            const QRectF target(v.center() - offset * zoom, QSizeF(picture.size()) * zoom);
            p.drawImage(target, picture);
        }
        p.restore();
        // The resize corner.
        p.setPen(QPen(QColor(255, 255, 255, 160), 2));
        const QRectF h = resizeHandle();
        for (int i = 1; i <= 3; ++i) p.drawLine(QPointF(h.right() - 6 - i * 7, h.bottom() - 6), QPointF(h.right() - 6, h.bottom() - 6 - i * 7));
        if (picking) {
            p.setPen(QPen(QColor(0x7d, 0x8c, 0xff), 3));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 10, 10);
        }
    }

    bool event(QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            QTouchEvent *t = static_cast<QTouchEvent *>(e);
            const QList<QTouchEvent::TouchPoint> pts = t->touchPoints();
            if (e->type() == QEvent::TouchBegin) {
                m_moved = false;
                if (!pts.isEmpty()) {
                    m_start = pts.first().pos();
                    m_mode = m_start.y() < 40 ? Move : resizeHandle().contains(m_start) ? Resize : Pan;
                    m_startGeom = geometry();
                    m_startOffset = offset;
                    m_startZoom = zoom;
                }
            }
            if (pts.size() >= 2) {
                // Pinch: zoom round the middle of the two fingers.
                const QPointF a = pts[0].pos(), b = pts[1].pos();
                const qreal dist = QLineF(a, b).length();
                if (!m_pinching) {
                    m_pinching = true;
                    m_pinchDist = qMax(1.0, dist);
                    m_pinchZoom = zoom;
                    m_pinchCentre = (a + b) / 2;
                    m_pinchPicture = toPicture(m_pinchCentre);
                }
                zoom = qBound(0.05, m_pinchZoom * dist / m_pinchDist, 32.0);
                const QPointF mid = (a + b) / 2;
                offset = m_pinchPicture - (mid - viewRect().center()) / zoom;
                m_moved = true;
                update();
            } else if (!pts.isEmpty() && !m_pinching) {
                const QPointF pos = pts.first().pos();
                if ((pos - m_start).manhattanLength() > 8) m_moved = true;
                if (m_mode == Move && m_moved) {
                    const QPoint d = (pts.first().screenPos() - pts.first().startScreenPos()).toPoint();
                    QRect g = m_startGeom.translated(d);
                    QWidget *host = parentWidget();
                    g.moveLeft(qBound(-g.width() + 60, g.left(), host->width() - 60));
                    g.moveTop(qBound(0, g.top(), host->height() - 50));
                    setGeometry(g);
                } else if (m_mode == Resize && m_moved) {
                    const QPoint d = (pts.first().screenPos() - pts.first().startScreenPos()).toPoint();
                    resize(qMax(200, m_startGeom.width() + d.x()), qMax(160, m_startGeom.height() + d.y()));
                } else if (m_mode == Pan && m_moved && !picking) {
                    offset = m_startOffset - (pos - m_start) / zoom;
                    update();
                }
            }
            if (e->type() == QEvent::TouchEnd) {
                // A tap on a bar button: the window takes the touch, so press the button here.
                if (!m_moved && !m_pinching && m_mode == Move && !pts.isEmpty()) {
                    if (QPushButton *b = qobject_cast<QPushButton *>(childAt(pts.first().pos().toPoint()))) {
                        QTimer::singleShot(0, b, [b]() { b->click(); });
                    }
                }
                if (!m_moved && !m_pinching && m_mode == Pan && picking && !pts.isEmpty()) pickAt(pts.first().pos());
                if (!m_moved && !m_pinching && m_mode == Pan && !picking && !pts.isEmpty() && m_lastTap.isValid() && m_lastTap.elapsed() < 350) fit();
                if (!m_moved && !m_pinching) m_lastTap.restart();
                m_pinching = false;
            }
            if (pts.size() < 2 && e->type() != QEvent::TouchBegin) {
                // A finger lifted mid-pinch: start over from where it is.
                if (m_pinching && pts.size() == 1) {
                    m_pinching = false;
                    m_start = pts.first().pos();
                    m_startOffset = offset;
                    m_mode = Pan;
                }
            }
            e->accept();
            return true;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseMove:
        case QEvent::MouseButtonRelease: {
            // A mouse (on the desktop): drag the bar to move, the body to pan, click to pick.
            QMouseEvent *m = static_cast<QMouseEvent *>(e);
            if (e->type() == QEvent::MouseButtonPress) {
                m_start = m->pos();
                m_mode = m_start.y() < 40 ? Move : resizeHandle().contains(m_start) ? Resize : Pan;
                m_startGeom = geometry();
                m_startOffset = offset;
                m_moved = false;
                m_globalStart = m->globalPos();
            } else if (e->type() == QEvent::MouseMove && (m->buttons() & Qt::LeftButton)) {
                const QPoint d = m->globalPos() - m_globalStart;
                if (d.manhattanLength() > 6) m_moved = true;
                if (m_mode == Move) move(m_startGeom.topLeft() + d);
                else if (m_mode == Resize) resize(qMax(200, m_startGeom.width() + d.x()), qMax(160, m_startGeom.height() + d.y()));
                else if (!picking) { offset = m_startOffset - QPointF(d) / zoom; update(); }
            } else if (e->type() == QEvent::MouseButtonRelease && !m_moved && picking) {
                pickAt(m->pos());
            }
            e->accept();
            return true;
        }
        case QEvent::Wheel: {
            QWheelEvent *w = static_cast<QWheelEvent *>(e);
            zoom = qBound(0.05, zoom * (w->angleDelta().y() > 0 ? 1.2 : 1 / 1.2), 32.0);
            update();
            e->accept();
            return true;
        }
        default:
            break;
        }
        return QWidget::event(e);
    }

private:
    enum Mode { Pan, Move, Resize };
    Mode m_mode {Pan};
    QPointF m_start;
    QPoint m_globalStart;
    QRect m_startGeom;
    QPointF m_startOffset;
    qreal m_startZoom {1};
    bool m_moved {false};
    bool m_pinching {false};
    qreal m_pinchDist {1};
    qreal m_pinchZoom {1};
    QPointF m_pinchCentre;
    QPointF m_pinchPicture;
    QElapsedTimer m_lastTap;
};

QPointer<ReferenceWindow> s_reference;

} // namespace

void toggleReferenceWindow(KisViewManager *vm, QWidget *host)
{
    if (s_reference && s_reference->vm != vm) {
        delete s_reference;
    }
    if (!s_reference) {
        s_reference = new ReferenceWindow(vm, host);
        s_reference->show();
    } else {
        s_reference->setVisible(!s_reference->isVisible());
    }
    if (s_reference->isVisible()) s_reference->raise();
}

void addCanvasAidItems(QMenu *menu, KisViewManager *vm, QWidget *host)
{
    if (!vm || !vm->document()) return;
    KisGridConfig grid = vm->document()->gridConfig();
    QAction *g = menu->addAction(i18n("Grid"));
    g->setCheckable(true);
    g->setChecked(grid.showGrid());
    QObject::connect(g, &QAction::triggered, [vm](bool on) {
        KisGridConfig cfg = vm->document()->gridConfig();
        if (on && cfg.spacing().x() <= 16) {
            // Krita's 16 px grid is too fine to see on a phone canvas.
            cfg.setSpacing(QPoint(100, 100));
            cfg.setSubdivision(2);
        }
        cfg.setShowGrid(on);
        vm->gridManager()->setGridConfig(cfg);
    });
    QMenu *size = menu->addMenu(i18n("Grid size"));
    size->setStyleSheet(MENU_STYLE);
    QActionGroup *sizes = new QActionGroup(size);
    for (int s : {25, 50, 100, 200, 400}) {
        QAction *a = size->addAction(i18n("%1 px", s));
        a->setCheckable(true);
        a->setChecked(grid.spacing().x() == s);
        sizes->addAction(a);
        QObject::connect(a, &QAction::triggered, [vm, s]() {
            KisGridConfig cfg = vm->document()->gridConfig();
            cfg.setSpacing(QPoint(s, s));
            cfg.setSubdivision(s >= 100 ? 2 : 1);
            cfg.setShowGrid(true);
            vm->gridManager()->setGridConfig(cfg);
        });
    }
    KisCanvasDecorationSP deco = guides(vm, false);
    QAction *pg = menu->addAction(i18n("Comic print guides"));
    pg->setCheckable(true);
    pg->setChecked(deco && deco->visible());
    QObject::connect(pg, &QAction::triggered, [vm](bool on) {
        KisCanvasDecorationSP d = guides(vm, true);
        if (d) d->setVisible(on);
        if (vm->canvasBase()) vm->canvasBase()->updateCanvas();
    });
    QMenu *paper = menu->addMenu(i18n("Canvas paper"));
    paper->setStyleSheet(MENU_STYLE);
    const QList<Paper> list = papers();
    for (int i = 0; i < list.size(); ++i) {
        paper->addAction(list[i].name, [vm, i]() {
            removePapers(vm);
            addPaper(vm, i);
        });
    }
    paper->addSeparator();
    paper->addAction(i18n("No paper"), [vm]() { removePapers(vm); });
    QAction *ref = menu->addAction(i18n("Reference window"));
    ref->setCheckable(true);
    ref->setChecked(s_reference && s_reference->isVisible());
    QObject::connect(ref, &QAction::triggered, [vm, host]() { toggleReferenceWindow(vm, host); });
}

// ------------------------------------------------------------------ 8l pen

namespace {

/// A small crosshair where the pen hovers, drawn over everything.
class PenHover : public QWidget
{
public:
    explicit PenHover(QWidget *host) : QWidget(host)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_TranslucentBackground);
        resize(41, 41);
        hide();
        m_timer.setSingleShot(true);
        m_timer.setInterval(1500);
        QObject::connect(&m_timer, &QTimer::timeout, this, &QWidget::hide);
    }
    void showAt(const QPoint &globalPos)
    {
        const QPoint p = parentWidget()->mapFromGlobal(globalPos);
        move(p - QPoint(20, 20));
        show();
        raise();
        m_timer.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        for (const auto &pen : {QPen(QColor(255, 255, 255, 220), 3), QPen(QColor(20, 20, 24, 230), 1.2)}) {
            p.setPen(pen);
            p.drawLine(QPointF(20.5, 4), QPointF(20.5, 15));
            p.drawLine(QPointF(20.5, 26), QPointF(20.5, 37));
            p.drawLine(QPointF(4, 20.5), QPointF(15, 20.5));
            p.drawLine(QPointF(26, 20.5), QPointF(37, 20.5));
        }
    }

private:
    QTimer m_timer;
};

class PenWatcher : public QObject
{
public:
    PenHover *hover {nullptr};

protected:
    bool eventFilter(QObject *obj, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::TabletMove: {
            QTabletEvent *t = static_cast<QTabletEvent *>(e);
            if (t->buttons() == Qt::NoButton && t->pressure() <= 0.0 && KisConfig(true).readEntry<bool>("MuscariaPenCrosshair", true)) {
                hover->showAt(t->globalPos());
            } else {
                hover->hide();
            }
            break;
        }
        case QEvent::TabletPress:
        case QEvent::TabletLeaveProximity:
            hover->hide();
            break;
        default:
            break;
        }
        return QObject::eventFilter(obj, e);
    }
};

} // namespace

void installPenHover(QWidget *host)
{
    static PenWatcher *watcher = nullptr;
    if (watcher) return;
    watcher = new PenWatcher();
    watcher->setParent(host);
    watcher->hover = new PenHover(host);
    qApp->installEventFilter(watcher);
}

void addPenItems(QMenu *menu, QWidget *parent)
{
    QMenu *pen = menu->addMenu(i18n("Pen and touch"));
    pen->setStyleSheet(MENU_STYLE);
    KAcceleratorManager::setNoAccel(pen);
    const KisConfig::TouchPainting cur = KisConfig(true).touchPainting();
    QActionGroup *group = new QActionGroup(pen);
    const QList<QPair<QString, KisConfig::TouchPainting>> modes = {
        {i18n("Fingers and pen both draw"), KisConfig::TOUCH_PAINTING_ENABLED},
        {i18n("Only the pen draws (fingers move the canvas)"), KisConfig::TOUCH_PAINTING_DISABLED},
        {i18n("Automatic: only the pen, once one is used"), KisConfig::TOUCH_PAINTING_AUTO},
    };
    for (const auto &m : modes) {
        QAction *a = pen->addAction(m.first);
        a->setCheckable(true);
        a->setChecked(cur == m.second);
        group->addAction(a);
        const KisConfig::TouchPainting v = m.second;
        QObject::connect(a, &QAction::triggered, [v]() { KisConfig(false).setTouchPainting(v); });
    }
    pen->addSeparator();
    QAction *cross = pen->addAction(i18n("Crosshair where the pen hovers"));
    cross->setCheckable(true);
    cross->setChecked(KisConfig(true).readEntry<bool>("MuscariaPenCrosshair", true));
    QObject::connect(cross, &QAction::triggered, [](bool on) { KisConfig(false).writeEntry<bool>("MuscariaPenCrosshair", on); });
    menu->addAction(i18n("Gestures and shortcuts…"), [parent]() { showGestures(parent); });
}

void showGestures(QWidget *parent)
{
    const QString text = i18n(
        "<p><b>Fingers</b></p>"
        "<p>Two-finger tap: undo<br>"
        "Three-finger tap: redo<br>"
        "Four-finger tap: hide or show the bars<br>"
        "Two fingers: move, pinch to zoom, twist to turn<br>"
        "A second finger while drawing: cancels the stroke<br>"
        "With “only the pen draws”, one finger moves the canvas</p>"
        "<p><b>Holding</b></p>"
        "<p>Hold an artwork in My Gallery: its options<br>"
        "Hold a frame in the animation strip: frame options<br>"
        "Hold play: the speed and the sound</p>"
        "<p><b>Back</b></p>"
        "<p>Closes what is open, then shows the back menu</p>"
        "<p><b>With a keyboard</b></p>"
        "<p>Ctrl+Z undo, Ctrl+Shift+Z redo, Ctrl+S save<br>"
        "B brush, E eraser, [ and ] brush size<br>"
        "Ctrl+A select all, Ctrl+Shift+A deselect<br>"
        "+ and − zoom, 4 and 6 turn, 5 straighten, M mirror the view<br>"
        "Space and drag: move the canvas</p>");
    QMessageBox box(parent);
    box.setWindowTitle(i18n("Gestures and shortcuts"));
    box.setTextFormat(Qt::RichText);
    box.setText(text);
    box.setStandardButtons(QMessageBox::Ok);
    box.exec();
}

} // namespace MuscariaExtras
