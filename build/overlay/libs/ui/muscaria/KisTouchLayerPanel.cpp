/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchFillPanel.h"
#include "KisTouchLayerPanel.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QMenu>
#include <QPointer>
#include <QTimer>
#include <QVBoxLayout>

#include <KAcceleratorManager>
#include <klocalizedstring.h>

#include <KoColorSpace.h>
#include <KoCompositeOp.h>
#include <KoCompositeOpRegistry.h>
#include <KoToolManager.h>

#include <KisViewManager.h>
#include <kis_group_layer.h>
#include <kis_image.h>
#include <kis_layer.h>
#include <kis_layer_properties_icons.h>
#include <kis_node_manager.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_adjustment_layer.h>
#include <kis_filter_mask.h>
#include <kis_selection.h>
#include <kis_node_commands_adapter.h>
#include <KisGlobalResourcesInterface.h>
#include <filter/kis_filter.h>
#include <filter/kis_filter_configuration.h>
#include <filter/kis_filter_registry.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int ROW_H = 64;
const int HANDLE_W = 40;

struct Row {
    KisNodeSP node;
    int depth {0};
};

/// Adjustment layers and filter masks: shown with an FX tile, and edited by tapping them.
bool isAdjustment(KisNodeSP node)
{
    return node && (qobject_cast<KisAdjustmentLayer *>(node.data()) || qobject_cast<KisFilterMask *>(node.data()));
}


void drawChecker(QPainter &p, const QRectF &r, int cell = 5)
{
    p.save();
    p.setClipRect(r);
    p.fillRect(r, QColor(0xf4, 0xf4, 0xf6));
    for (int y = 0; y * cell < r.height(); ++y) {
        for (int x = 0; x * cell < r.width(); ++x) {
            if ((x + y) % 2) p.fillRect(QRectF(r.left() + x * cell, r.top() + y * cell, cell, cell), QColor(0xd4, 0xd5, 0xd9));
        }
    }
    p.restore();
}

QRectF fitInto(const QSizeF &size, const QRectF &box)
{
    if (size.isEmpty()) return box;
    const QSizeF s = size.scaled(box.size(), Qt::KeepAspectRatio);
    return QRectF(box.center().x() - s.width() / 2, box.center().y() - s.height() / 2, s.width(), s.height());
}

const QList<QPair<QString, QString>> &blendModes()
{
    static const QList<QPair<QString, QString>> list = {
        {COMPOSITE_OVER, i18n("Normal")},
        {COMPOSITE_MULT, i18n("Multiply")},
        {COMPOSITE_SCREEN, i18n("Screen")},
        {COMPOSITE_OVERLAY, i18n("Overlay")},
        {COMPOSITE_ADD, i18n("Add (glow)")},
        {COMPOSITE_DARKEN, i18n("Darken")},
        {COMPOSITE_LIGHTEN, i18n("Lighten")},
        {COMPOSITE_BURN, i18n("Colour burn")},
        {COMPOSITE_DODGE, i18n("Colour dodge")},
        {COMPOSITE_SOFT_LIGHT_PHOTOSHOP, i18n("Soft light")},
        {COMPOSITE_HARD_LIGHT, i18n("Hard light")},
        {COMPOSITE_DIFF, i18n("Difference")},
        {COMPOSITE_HUE, i18n("Hue")},
        {COMPOSITE_SATURATION, i18n("Saturation")},
        {COMPOSITE_COLOR, i18n("Colour")},
        {COMPOSITE_LUMINIZE, i18n("Luminosity")},
    };
    return list;
}

QString blendName(const QString &id)
{
    for (const auto &m : blendModes()) {
        if (m.first == id) return m.second;
    }
    return KoCompositeOpRegistry::instance().getKoID(id).name();
}

/// The list of layers, top first; it scrolls by dragging and reorders by the handle.
class LayerList : public QWidget
{
public:
    QList<Row> rows;
    KisNodeSP active;
    QHash<KisNode *, QImage> thumbs;
    std::function<void(KisNodeSP)> activate;
    std::function<void(KisNodeSP)> toggleVisible;
    std::function<void(KisNodeSP, int)> moveTo; // to the place of row index

    explicit LayerList(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_OpaquePaintEvent);
    }

    void ensureActiveVisible()
    {
        for (int i = 0; i < rows.size(); ++i) {
            if (rows[i].node == active) {
                if (i * ROW_H < m_scroll) m_scroll = i * ROW_H;
                if ((i + 1) * ROW_H > m_scroll + height()) m_scroll = (i + 1) * ROW_H - height();
            }
        }
        clampScroll();
    }

protected:
    void clampScroll() { m_scroll = qBound(0, m_scroll, qMax(0, int(rows.size()) * ROW_H - height())); }

    QRectF eyeRect(const QRectF &row, int depth) const { return QRectF(row.left() + 58 + depth * 12, row.top() + 26, 34, 34); }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor(0xec, 0xec, 0xf0));
        clampScroll();
        const qreal dpr = devicePixelRatioF();
        QFont f = font();
        for (int i = 0; i < rows.size(); ++i) {
            const Row &row = rows[i];
            QRectF r(0, i * ROW_H - m_scroll, width(), ROW_H);
            if (m_dragRow == i) continue;
            if (m_dragRow >= 0) {
                // Leave a gap where the dragged layer would land.
                const int target = dropIndex();
                if (i >= target && i < m_dragRow) r.translate(0, ROW_H);
                if (i <= target && i > m_dragRow) r.translate(0, -ROW_H);
            }
            if (r.bottom() < 0 || r.top() > height()) continue;
            paintRow(p, r, row, f, dpr);
        }
        if (m_dragRow >= 0 && m_dragRow < rows.size()) {
            QRectF r(0, m_dragY - ROW_H / 2.0, width(), ROW_H);
            p.setOpacity(0.92);
            paintRow(p, r, rows[m_dragRow], f, dpr);
            p.setOpacity(1);
            p.setPen(QPen(ACCENT, 2));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r.adjusted(1, 1, -1, -1));
        }
    }

    void paintRow(QPainter &p, const QRectF &r, const Row &row, QFont f, qreal dpr)
    {
        KisNodeSP node = row.node;
        const bool isActive = node == active;
        p.fillRect(r, isActive ? QColor(0xcf, 0xdc, 0xfb) : QColor(0xec, 0xec, 0xf0));
        p.setPen(QColor(0xc8, 0xc9, 0xce));
        p.drawLine(r.bottomLeft(), r.bottomRight());

        const int indent = row.depth * 12;
        const QRectF thumbBox(r.left() + 6 + indent, r.top() + 5, 44, ROW_H - 10);
        if (isAdjustment(node)) {
            const QRectF t = thumbBox.adjusted(0, 6, 0, -6);
            QPainterPath tile;
            tile.addRoundedRect(t, 6, 6);
            p.fillPath(tile, QColor(0x5b, 0x5d, 0x63));
            p.drawPixmap(QPointF(t.center().x() - 14, t.center().y() - 14), iconPixmap("adjust", 28, dpr, Qt::white));
        } else {
            const QImage img = thumbs.value(node.data());
            const QRectF t = fitInto(img.size(), thumbBox);
            drawChecker(p, t, 4);
            if (!img.isNull()) p.drawImage(t, img);
            p.setPen(QColor(0x9a, 0x9c, 0xa3));
            p.setBrush(Qt::NoBrush);
            p.drawRect(t);
        }

        KisLayer *layer = qobject_cast<KisLayer *>(node.data());
        const bool group = qobject_cast<KisGroupLayer *>(node.data());
        f.setPixelSize(14);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0x1d, 0x1e, 0x21));
        const QRectF nameRect(r.left() + 58 + indent, r.top() + 4, r.width() - 58 - indent - HANDLE_W - 70, 22);
        QString name = node->name();
        if (group) name = i18n("%1 (group)", name);
        p.drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(name, Qt::ElideRight, int(nameRect.width())));

        // Eye: drawn dark on the light list.
        const QRectF eye = eyeRect(r, row.depth);
        p.drawPixmap(eye.adjusted(4, 4, -4, -4).topLeft(), iconPixmap(node->visible() ? "eye" : "eyeoff", int(eye.width() - 8), dpr, QColor(0x2a, 0x2b, 0x30)));
        if (layer && layer->alphaChannelDisabled()) {
            p.drawPixmap(QPointF(eye.right() + 6, eye.top() + 6), iconPixmap("clip", 22, dpr, QColor(0x2a, 0x2b, 0x30)));
        }
        KisPaintLayer *paint = qobject_cast<KisPaintLayer *>(node.data());
        if (paint && paint->alphaLocked()) {
            p.drawPixmap(QPointF(eye.right() + 32, eye.top() + 6), iconPixmap("lock", 22, dpr, QColor(0x2a, 0x2b, 0x30)));
        }
        if (node->colorLabelIndex() == KisTouchFillPanel::lineArtLabel()) {
            p.drawPixmap(QPointF(eye.right() + 58, eye.top() + 6), iconPixmap("lineart", 22, dpr, QColor(0x2a, 0x2b, 0x30)));
        }
        if (node->inherits("KisShapeLayer")) {
            p.drawPixmap(QPointF(eye.right() + 84, eye.top() + 6), iconPixmap("vector", 22, dpr, QColor(0x2a, 0x2b, 0x30)));
        }

        f.setBold(false);
        f.setPixelSize(13);
        p.setFont(f);
        p.setPen(QColor(0x3a, 0x3b, 0x40));
        const QRectF info(r.right() - HANDLE_W - 110, r.top() + 4, 104, ROW_H - 8);
        if (qobject_cast<KisLayer *>(node.data())) { // masks have no opacity or blend of their own
            p.drawText(info, Qt::AlignRight | Qt::AlignVCenter,
                       QString("%1%\n%2").arg(qRound(node->opacity() * 100.0 / 255.0)).arg(blendName(node->compositeOpId())));
        }
        p.drawPixmap(QPointF(r.right() - HANDLE_W + 6, r.center().y() - 14), iconPixmap("handle", 28, dpr, QColor(0x6a, 0x6c, 0x73)));
    }

    int rowAt(int y) const { return (y + m_scroll) / ROW_H; }
    int dropIndex() const { return qBound(0, (m_dragY + m_scroll) / ROW_H, int(rows.size()) - 1); }

    void mousePressEvent(QMouseEvent *e) override
    {
        m_pressPos = e->pos();
        m_pressScroll = m_scroll;
        m_moved = false;
        m_pressRow = rowAt(e->pos().y());
        m_dragRow = -1;
        if (m_pressRow >= 0 && m_pressRow < rows.size() && e->pos().x() > width() - HANDLE_W) {
            m_dragRow = m_pressRow;
            m_dragY = e->pos().y();
            update();
        }
        e->accept();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_dragRow >= 0) {
            m_dragY = e->pos().y();
            // Scroll when dragging near the edges.
            if (m_dragY < 20) m_scroll -= 8;
            if (m_dragY > height() - 20) m_scroll += 8;
            clampScroll();
            update();
        } else if (m_moved || qAbs(e->pos().y() - m_pressPos.y()) > 10) {
            m_moved = true;
            m_scroll = m_pressScroll - (e->pos().y() - m_pressPos.y());
            clampScroll();
            update();
        }
        e->accept();
    }

    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (m_dragRow >= 0) {
            const int from = m_dragRow, to = dropIndex();
            m_dragRow = -1;
            update();
            if (from != to && moveTo) moveTo(rows[from].node, to);
        } else if (!m_moved && m_pressRow >= 0 && m_pressRow < rows.size()) {
            const QRectF r(0, m_pressRow * ROW_H - m_scroll, width(), ROW_H);
            KisNodeSP node = rows[m_pressRow].node;
            if (eyeRect(r, rows[m_pressRow].depth).adjusted(-6, -6, 6, 6).contains(e->pos())) {
                if (toggleVisible) toggleVisible(node);
            } else if (activate) {
                activate(node);
            }
        }
        e->accept();
    }

    void resizeEvent(QResizeEvent *) override { clampScroll(); }

private:
    int m_scroll {0};
    QPoint m_pressPos;
    int m_pressScroll {0};
    int m_pressRow {-1};
    bool m_moved {false};
    int m_dragRow {-1};
    int m_dragY {0};
};

/// A square dark button with a white icon, for the panel's side columns.
TouchButton *sideButton(QWidget *parent, const QString &icon, const QString &label)
{
    TouchButton *b = new TouchButton(parent, TouchButton::Bar, icon, label);
    b->setFixedSize(44, 44);
    return b;
}

/// A thumbnail of the whole canvas area, so a small stroke keeps the canvas's shape
/// (Krita's own layer thumbnails cover only the painted part).
QImage canvasThumbnail(KisNodeSP node, const QRect &bounds, const QSize &maxSize)
{
    const QSize size = bounds.size().scaled(maxSize, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
    if (node->projection()) {
        return node->projection()->createThumbnailUncached(size.width(), size.height(), bounds);
    }
    return node->createThumbnail(size.width(), size.height(), Qt::KeepAspectRatio, KisThumbnailBoundsMode::Precise);
}

} // namespace

struct KisTouchLayerPanel::Private
{
    KisViewManager *vm {nullptr};
    KisImageWSP image;
    QList<QMetaObject::Connection> imageConnections;

    PaintedWidget *preview {nullptr};
    QImage previewImage;
    LayerList *list {nullptr};
    TouchButton *clipBtn {nullptr};
    TouchButton *lockBtn {nullptr};
    TouchButton *lineArtBtn {nullptr};
    TouchButton *blendBtn {nullptr};
    TouchSlider *opacity {nullptr};

    QTimer *refreshTimer {nullptr};
    QTimer *thumbTimer {nullptr};

    // Opacity drag: the value before it started, so the whole drag is one undo step.
    bool opacityDragging {false};
    quint8 opacityBefore {255};

    KisNodeSP activeNode() const { return vm->nodeManager()->activeNode(); }
};

KisTouchLayerPanel::KisTouchLayerPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;

    d->refreshTimer = new QTimer(this);
    d->refreshTimer->setSingleShot(true);
    d->refreshTimer->setInterval(80);
    connect(d->refreshTimer, &QTimer::timeout, this, [this]() { refresh(); });

    // Thumbnails are slower; redo them a little after the image stops changing.
    d->thumbTimer = new QTimer(this);
    d->thumbTimer->setSingleShot(true);
    d->thumbTimer->setInterval(500);
    connect(d->thumbTimer, &QTimer::timeout, this, [this]() {
        d->list->thumbs.clear();
        d->previewImage = QImage();
        refresh();
    });

    auto run = [this](const QString &name) {
        if (trigger) trigger(name);
        d->refreshTimer->start();
    };

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(8);

    QHBoxLayout *main = new QHBoxLayout();
    main->setSpacing(6);
    outer->addLayout(main, 1);

    // ---- left: canvas preview and buttons
    QVBoxLayout *left = new QVBoxLayout();
    left->setSpacing(6);
    d->preview = new PaintedWidget(this);
    d->preview->setFixedSize(92, 92);
    d->preview->painter = [this](QPainter &p, const QRect &r) {
        const QRectF t = fitInto(d->previewImage.size(), QRectF(r).adjusted(2, 2, -2, -2));
        drawChecker(p, t, 5);
        if (!d->previewImage.isNull()) p.drawImage(t, d->previewImage);
    };
    left->addWidget(d->preview);
    PaintedWidget *leftBox = new PaintedWidget(this);
    leftBox->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 8, 8);
        p.fillPath(path, QColor(0x2c, 0x2d, 0x31));
    };
    QGridLayout *lg = new QGridLayout(leftBox);
    lg->setContentsMargins(2, 4, 2, 4);
    lg->setSpacing(2);
    struct B { const char *icon; QString label; const char *action; };
    const QList<B> leftButtons = {
        {"plus", i18n("Add layer"), "add_new_paint_layer"},
        {"fliph", i18n("Flip canvas horizontally"), "mirrorImageHorizontal"},
        {"copyplus", i18n("Duplicate layer"), "duplicatelayer"},
        {"flipv", i18n("Flip canvas vertically"), "mirrorImageVertical"},
        {"camera", i18n("Import picture as a layer"), "import_layer_from_file"},
        {"folder", i18n("Group the layer"), "create_quick_group"},
    };
    for (int i = 0; i < leftButtons.size(); ++i) {
        const B b = leftButtons[i];
        TouchButton *btn = sideButton(leftBox, b.icon, b.label);
        if (QString(b.icon) == "plus") {
            // Which kind of layer (8a).
            connect(btn, &QAbstractButton::clicked, this, [this, btn, run]() {
                QMenu menu(this);
                menu.setStyleSheet(MENU_STYLE);
                KAcceleratorManager::setNoAccel(&menu);
                menu.addAction(i18n("Paint layer"), [run]() { run("add_new_paint_layer"); });
                menu.addAction(i18n("Vector layer"), [run]() { run("add_new_shape_layer"); });
                menu.addAction(i18n("Adjustment layer…"), [this]() { if (showAdjustments) showAdjustments(false); });
                menu.addAction(i18n("Filter mask on this layer…"), [this]() { if (showAdjustments) showAdjustments(true); });
                menu.exec(btn->mapToGlobal(QPoint(btn->width(), 0)));
            });
        } else {
            connect(btn, &QAbstractButton::clicked, this, [run, b]() { run(b.action); });
        }
        lg->addWidget(btn, i / 2, i % 2);
    }
    left->addWidget(leftBox);
    left->addStretch(1);
    main->addLayout(left);

    // ---- middle: the list
    d->list = new LayerList(this);
    d->list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    d->list->activate = [this](KisNodeSP node) {
        if (node == d->activeNode() && isAdjustment(node)) {
            d->vm->nodeManager()->nodeProperties(node);
            d->refreshTimer->start();
            return;
        }
        d->vm->nodeManager()->slotUiActivatedNode(node);
        d->refreshTimer->start();
    };
    d->list->toggleVisible = [this](KisNodeSP node) {
        KisLayerPropertiesIcons::setNodePropertyAutoUndo(node, KisLayerPropertiesIcons::visible, !node->visible(), d->image.toStrongRef());
        d->refreshTimer->start();
    };
    d->list->moveTo = [this](KisNodeSP node, int rowIndex) {
        if (rowIndex < 0 || rowIndex >= d->list->rows.size()) return;
        KisNodeSP target = d->list->rows[rowIndex].node;
        KisNodeSP parent = target->parent();
        // Masks stay on their layer.
        if (!parent || !qobject_cast<KisLayer *>(node.data()) || !qobject_cast<KisLayer *>(target.data())) return;
        // The dragged layer takes the target's place among the target's siblings.
        const int index = parent->index(target);
        d->vm->nodeManager()->moveNodeAt(node, parent, index);
        d->refreshTimer->start();
    };
    main->addWidget(d->list, 1);

    // ---- right: layer actions
    PaintedWidget *rightBox = new PaintedWidget(this);
    rightBox->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 8, 8);
        p.fillPath(path, QColor(0x2c, 0x2d, 0x31));
    };
    QVBoxLayout *rl = new QVBoxLayout(rightBox);
    rl->setContentsMargins(2, 4, 2, 4);
    rl->setSpacing(2);
    const QList<B> rightButtons = {
        {"clear", i18n("Clear layer"), "clear"},
        {"invert", i18n("Invert colours"), "krita_filter_invert"},
        {"move", i18n("Move layer"), nullptr},
        {"fliph", i18n("Flip layer horizontally"), "mirrorNodeX"},
        {"flipv", i18n("Flip layer vertically"), "mirrorNodeY"},
        {"merge", i18n("Merge down"), "merge_layer"},
        {"trash", i18n("Delete layer"), "remove_layer"},
    };
    for (const B &b : rightButtons) {
        TouchButton *btn = sideButton(rightBox, b.icon, b.label);
        if (b.action) {
            connect(btn, &QAbstractButton::clicked, this, [run, b]() { run(b.action); });
        } else {
            connect(btn, &QAbstractButton::clicked, this, [this]() {
                KoToolManager::instance()->switchToolRequested("KritaTransform/KisToolMove");
                if (closePanel) closePanel();
            });
        }
        rl->addWidget(btn);
    }
    TouchButton *fx = sideButton(rightBox, QString(), i18n("Filters"));
    fx->painter = [](QPainter &p, const QRectF &r) {
        QFont f = p.font();
        f.setPixelSize(15);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(r, Qt::AlignCenter, "FX");
    };
    connect(fx, &QAbstractButton::clicked, this, [this]() { if (showFilters) showFilters(); });
    rl->addWidget(fx);
    TouchButton *more = sideButton(rightBox, "dots", i18n("More"));
    connect(more, &QAbstractButton::clicked, this, [this, more, run]() {
        QMenu menu(this);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        if (isAdjustment(d->activeNode())) {
            menu.addAction(i18n("Edit the adjustment…"), [this]() { d->vm->nodeManager()->nodeProperties(d->activeNode()); });
        }
        menu.addAction(i18n("Layer style (stroke, shadow, glow)…"), [this]() { if (showLayerStyle) showLayerStyle(); });
        menu.addAction(i18n("Rename layer"), [run]() { run("RenameCurrentLayer"); });
        menu.addAction(i18n("Layer properties…"), [run]() { run("layer_properties"); });
        menu.addSeparator();
        menu.addAction(i18n("Select the layer's pixels"), [run]() { run("selectopaque"); });
        menu.addAction(i18n("Copy selection to a new layer"), [run]() { run("copy_selection_to_new_layer"); });
        menu.addAction(i18n("Cut selection to a new layer"), [run]() { run("cut_selection_to_new_layer"); });
        menu.addSeparator();
        menu.addAction(i18n("Flatten the image"), [run]() { run("flatten_image"); });
        menu.exec(more->mapToGlobal(QPoint(-menu.sizeHint().width(), 0)));
    });
    rl->addWidget(more);
    rl->addStretch(1);
    main->addWidget(rightBox);

    // ---- bottom: clipping, alpha lock, blend mode, opacity
    PaintedWidget *bottom = new PaintedWidget(this);
    bottom->painter = [](QPainter &p, const QRect &r) {
        QPainterPath path;
        path.addRoundedRect(r, 8, 8);
        p.fillPath(path, QColor(0x2c, 0x2d, 0x31));
    };
    QVBoxLayout *bl = new QVBoxLayout(bottom);
    bl->setContentsMargins(6, 4, 6, 4);
    bl->setSpacing(2);
    QHBoxLayout *flags = new QHBoxLayout();
    d->clipBtn = sideButton(bottom, "clip", i18n("Clipping"));
    d->clipBtn->setCheckable(true);
    connect(d->clipBtn, &QAbstractButton::clicked, this, [this]() {
        KisLayer *layer = qobject_cast<KisLayer *>(d->activeNode().data());
        if (layer) {
            KisLayerPropertiesIcons::setNodePropertyAutoUndo(layer, KisLayerPropertiesIcons::inheritAlpha, !layer->alphaChannelDisabled(), d->image.toStrongRef());
        }
        d->refreshTimer->start();
    });
    d->lockBtn = sideButton(bottom, "lock", i18n("Alpha lock"));
    d->lockBtn->setCheckable(true);
    connect(d->lockBtn, &QAbstractButton::clicked, this, [this]() {
        KisPaintLayer *layer = qobject_cast<KisPaintLayer *>(d->activeNode().data());
        if (layer) {
            KisLayerPropertiesIcons::setNodePropertyAutoUndo(layer, KisLayerPropertiesIcons::alphaLocked, !layer->alphaLocked(), d->image.toStrongRef());
        }
        d->refreshTimer->start();
    });
    // Marks the layer as line art, for fills that look at line art only (8c). It's
    // Krita's grey colour label, which the fill tools' reference reads.
    d->lineArtBtn = sideButton(bottom, "lineart", i18n("Line art"));
    d->lineArtBtn->setCheckable(true);
    connect(d->lineArtBtn, &QAbstractButton::clicked, this, [this]() {
        KisNodeSP node = d->activeNode();
        if (!node) return;
        const int label = KisTouchFillPanel::lineArtLabel();
        node->setColorLabelIndex(node->colorLabelIndex() == label ? 0 : label);
        if (KisImageSP image = d->image.toStrongRef()) image->setModifiedWithoutUndo();
        d->refreshTimer->start();
    });
    d->blendBtn = new TouchButton(bottom, TouchButton::Bar, QString(), i18n("Blend mode"));
    d->blendBtn->setFixedHeight(44);
    d->blendBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    d->blendBtn->painter = [this](QPainter &p, const QRectF &r) {
        const QRectF box = r.adjusted(4, 5, -4, -5);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawRoundedRect(box, 6, 6);
        QFont f = p.font();
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(QColor(0x1d, 0x1e, 0x21));
        KisNodeSP node = d->activeNode();
        p.drawText(box.adjusted(12, 0, -28, 0), Qt::AlignLeft | Qt::AlignVCenter, node ? blendName(node->compositeOpId()) : QString());
        QPainterPath arrow;
        const QPointF a(box.right() - 18, box.center().y() - 3);
        arrow.moveTo(a);
        arrow.lineTo(a + QPointF(10, 0));
        arrow.lineTo(a + QPointF(5, 6));
        arrow.closeSubpath();
        p.fillPath(arrow, QColor(0x1d, 0x1e, 0x21));
    };
    connect(d->blendBtn, &QAbstractButton::clicked, this, [this]() {
        KisNodeSP node = d->activeNode();
        if (!node) return;
        QMenu menu(this);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        for (const auto &m : blendModes()) {
            QAction *a = menu.addAction(m.second);
            a->setCheckable(true);
            a->setChecked(node->compositeOpId() == m.first);
            const QString id = m.first;
            connect(a, &QAction::triggered, this, [this, node, id]() {
                const KoCompositeOp *op = node->colorSpace()->compositeOp(id);
                if (op) d->vm->nodeManager()->setNodeCompositeOp(node, op);
                d->refreshTimer->start();
            });
        }
        menu.exec(d->blendBtn->mapToGlobal(QPoint(0, -menu.sizeHint().height())));
    });
    flags->addWidget(d->clipBtn);
    flags->addWidget(d->lockBtn);
    flags->addWidget(d->lineArtBtn);
    flags->addWidget(d->blendBtn, 1);
    bl->addLayout(flags);

    d->opacity = new TouchSlider(bottom);
    d->opacity->setFixedHeight(40);
    d->opacity->value = [this]() -> qreal {
        KisNodeSP node = d->activeNode();
        return node ? node->opacity() * 100.0 / 255.0 : 100.0;
    };
    d->opacity->setValue = [this](qreal v) {
        KisNodeSP node = d->activeNode();
        if (!node) return;
        if (!d->opacityDragging) {
            d->opacityDragging = true;
            d->opacityBefore = node->opacity();
        }
        node->setOpacity(quint8(qBound(0, qRound(v * 255.0 / 100.0), 255)));
        node->setDirty();
    };
    d->opacity->released = [this]() {
        KisNodeSP node = d->activeNode();
        if (!node || !d->opacityDragging) return;
        d->opacityDragging = false;
        const quint8 now = node->opacity();
        node->setOpacity(d->opacityBefore);
        d->vm->nodeManager()->setNodeOpacity(node, now);
        d->refreshTimer->start();
    };
    d->opacity->step = [](qreal v, int dir) { return v + dir; };
    d->opacity->toT = [](qreal v) { return v / 100.0; };
    d->opacity->fromT = [](qreal t) { return t * 100.0; };
    d->opacity->format = [](qreal v) { return QString("%1%").arg(qRound(v)); };
    bl->addWidget(d->opacity);
    outer->addWidget(bottom);

    connect(d->vm->nodeManager(), &KisNodeManager::sigNodeActivated, this, [this]() {
        if (isVisible()) d->refreshTimer->start();
    });
}

KisTouchLayerPanel::~KisTouchLayerPanel()
{
    delete d;
}

void KisTouchLayerPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    d->list->thumbs.clear();
    refresh();
    d->list->ensureActiveVisible();
}

void KisTouchLayerPanel::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    d->list->thumbs.clear();
    d->previewImage = QImage();
}

void KisTouchLayerPanel::refresh()
{
    KisImageWSP image = d->vm->image();
    if (image != d->image) {
        for (const auto &c : d->imageConnections) disconnect(c);
        d->imageConnections.clear();
        d->image = image;
        d->list->thumbs.clear();
        if (image) {
            KisImage *img = image.data();
            d->imageConnections << connect(img, &KisImage::sigLayersChangedAsync, this, [this]() { if (isVisible()) d->refreshTimer->start(); });
            d->imageConnections << connect(img, &KisImage::sigNodeChanged, this, [this]() { if (isVisible()) d->refreshTimer->start(); });
            d->imageConnections << connect(img, &KisImage::sigImageUpdated, this, [this]() { if (isVisible()) d->thumbTimer->start(); });
        }
    }
    if (!image || !isVisible()) return;

    QList<Row> rows;
    std::function<void(KisNodeSP, int)> walk = [&](KisNodeSP parent, int depth) {
        for (int i = int(parent->childCount()) - 1; i >= 0; --i) {
            KisNodeSP child = parent->at(i);
            if (!qobject_cast<KisLayer *>(child.data())) continue; // masks: under their layer
            rows << Row{child, depth};
            if (qobject_cast<KisGroupLayer *>(child.data())) walk(child, depth + 1);
            for (int m = int(child->childCount()) - 1; m >= 0; --m) {
                if (qobject_cast<KisFilterMask *>(child->at(m).data())) rows << Row{child->at(m), depth + 1};
            }
        }
    };
    walk(image->rootLayer(), 0);

    int layerCount = 0;
    for (const Row &r : rows) {
        KisNodeSP node = r.node;
        if (isAdjustment(node)) {
            if (!qobject_cast<KisFilterMask *>(node.data())) ++layerCount;
            continue;
        }
        if (!d->list->thumbs.contains(node.data())) {
            d->list->thumbs.insert(node.data(), canvasThumbnail(node, image->bounds(), QSize(88, 112)));
        }
        ++layerCount;
    }
    d->list->rows = rows;
    d->list->active = d->activeNode();
    d->list->update();

    if (d->previewImage.isNull()) {
        d->previewImage = canvasThumbnail(image->rootLayer(), image->bounds(), QSize(176, 176));
    }
    d->preview->update();

    KisLayer *layer = qobject_cast<KisLayer *>(d->list->active.data());
    KisPaintLayer *paint = qobject_cast<KisPaintLayer *>(d->list->active.data());
    d->clipBtn->setChecked(layer && layer->alphaChannelDisabled());
    d->clipBtn->setEnabled(layer);
    d->lockBtn->setChecked(paint && paint->alphaLocked());
    d->lockBtn->setEnabled(paint);
    d->lineArtBtn->setChecked(d->list->active && d->list->active->colorLabelIndex() == KisTouchFillPanel::lineArtLabel());
    d->lineArtBtn->setEnabled(layer);
    d->blendBtn->update();
    d->opacity->update();
    if (setTitle) setTitle(i18np("Layers (1)", "Layers (%1)", layerCount));
}

void KisTouchLayerPanel::addAdjustment(const QString &filterId, const QString &label, bool mask)
{
    KisImageSP image = d->image.toStrongRef();
    if (!image) image = d->vm->image().toStrongRef();
    KisFilterSP filter = KisFilterRegistry::instance()->value(filterId);
    if (!image || !filter) return;
    KisFilterConfigurationSP config = filter->defaultConfiguration(KisGlobalResourcesInterface::instance());
    if (!config) return;

    KisNodeSP active = d->activeNode();
    if (active && !qobject_cast<KisLayer *>(active.data())) active = active->parent(); // a mask: its layer
    KisNodeCommandsAdapter adapter(d->vm);
    KisNodeSP added;
    if (mask) {
        KisLayerSP layer = qobject_cast<KisLayer *>(active.data());
        if (!layer || layer.data() == image->rootLayer().data()) return;
        KisFilterMaskSP m = new KisFilterMask(image, label);
        m->setFilter(config->cloneWithResourcesSnapshot());
        m->initSelection(layer);
        adapter.addNode(m, layer, layer->childCount());
        added = m;
    } else {
        KisNodeSP parent = active ? active->parent() : KisNodeSP();
        KisNodeSP above = active;
        if (!parent) {
            parent = image->rootLayer();
            above = parent->lastChild();
        }
        KisAdjustmentLayerSP layer = new KisAdjustmentLayer(image, label, config->cloneWithResourcesSnapshot(), nullptr);
        adapter.addNode(layer, parent, above);
        added = layer;
    }
    d->vm->nodeManager()->slotNonUiActivatedNode(added);
    // Its settings right away, as when a filter is chosen; later, tap it again.
    QPointer<KisTouchLayerPanel> guard(this);
    QTimer::singleShot(150, this, [guard, added]() {
        if (!guard) return;
        guard->d->vm->nodeManager()->nodeProperties(added);
        guard->refresh();
    });
}
