/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchAnimation.h"

#include <QMessageBox>
#include <QDebug>
#include <QHash>
#include <algorithm>
#include <memory>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>

#include <KAcceleratorManager>
#include <klocalizedstring.h>

#include <KisDocument.h>
#include <KisPart.h>
#include <KisResourceLocator.h>
#include <KoFileDialog.h>
#include <kactioncollection.h>
#include <KisPlaybackEngine.h>
#include <KisViewManager.h>
#include <canvas/KisCanvasAnimationState.h>
#include <canvas/kis_canvas2.h>
#include <animation/KisFrameDisplayProxy.h>
#include <kis_action.h>
#include <kis_action_manager.h>
#include <kis_command_utils.h>
#include <kis_image.h>
#include <kis_image_animation_interface.h>
#include <kis_keyframe_channel.h>
#include <kis_layer.h>
#include <kis_node.h>
#include <kis_paint_device.h>
#include <kis_paint_layer.h>
#include <kis_processing_applicator.h>
#include <kis_raster_keyframe_channel.h>
#include <kis_time_span.h>
#include <kis_transaction.h>
#include <kundo2command.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int BTN_W = 52;
const int CELL_W = 64;

enum Edit { AddBlank, Duplicate, Clear, Delete };

/// Adds, copies, clears or removes the frame at @p time on the layer's picture
/// ("content" channel), as one undo step. Mirrors what Krita's timeline does.
void editFrame(KisImageSP image, KisNodeSP node, Edit edit, int time, int from = -1)
{
    if (!image || !node) return;
    const QString channelId = KisKeyframeChannel::Raster.id();
    KUndo2MagicString name = edit == AddBlank ? kundo2_i18n("Add frame")
                           : edit == Duplicate ? kundo2_i18n("Duplicate frame")
                           : edit == Clear ? kundo2_i18n("Clear frame")
                                           : kundo2_i18n("Delete frame");
    KUndo2Command *cmd = new KisCommandUtils::LambdaCommand(name, [image, node, edit, time, from, channelId]() mutable -> KUndo2Command * {
        std::unique_ptr<KUndo2Command> result(new KUndo2Command());
        KisKeyframeChannel *channel = node->getKeyframeChannel(channelId);
        if (!channel) {
            if (edit == Delete || edit == Clear) return nullptr;
            // First frame of a layer: frame 0 keeps what is already drawn.
            node->enableAnimation();
            channel = node->getKeyframeChannel(channelId, true);
            if (!channel) return nullptr;
        }
        switch (edit) {
        case AddBlank:
            if (channel->keyframeAt(time)) return nullptr;
            channel->addKeyframe(time, result.get());
            break;
        case Duplicate:
            if (channel->keyframeAt(time) || !channel->keyframeAt(from)) return nullptr;
            channel->copyKeyframe(from, time, result.get());
            break;
        case Clear: {
            KisPaintDeviceSP device = node->paintDevice();
            if (!channel->keyframeAt(time) || !device || image->animationInterface()->currentTime() != time) return nullptr;
            const QRect dirty = device->extent();
            KisTransaction transaction(kundo2_i18n("Clear"), device, result.get());
            device->clear();
            (void)transaction.endAndTake();
            node->setDirty(dirty);
            break;
        }
        case Delete:
            if (!channel->keyframeAt(time) || channel->keyframeCount() <= 1) return nullptr;
            channel->removeKeyframe(time, result.get());
            break;
        }
        return result.release();
    });
    KisProcessingApplicator::runSingleCommandStroke(image, cmd, KisStrokeJobData::BARRIER, KisStrokeJobData::EXCLUSIVE);
}

/// Makes the frame at @p time last @p beats frames: the later frames move along (8k).
void holdFrame(KisImageSP image, KisNodeSP node, int time, int beats)
{
    if (!image || !node || beats < 1) return;
    const QString channelId = KisKeyframeChannel::Raster.id();
    KUndo2Command *cmd = new KisCommandUtils::LambdaCommand(kundo2_i18n("Hold frame"), [image, node, time, beats, channelId]() -> KUndo2Command * {
        KisKeyframeChannel *channel = node->getKeyframeChannel(channelId);
        if (!channel || !channel->keyframeAt(time)) return nullptr;
        const int next = channel->nextKeyframeTime(time);
        if (next < 0) return nullptr; // the last frame: its length is the animation's end
        const int delta = time + beats - next;
        if (!delta) return nullptr;
        QList<int> later;
        for (int t : channel->allKeyframeTimes()) if (t > time) later << t;
        std::sort(later.begin(), later.end());
        if (delta > 0) std::reverse(later.begin(), later.end());
        std::unique_ptr<KUndo2Command> result(new KUndo2Command());
        for (int t : later) channel->moveKeyframe(t, t + delta, result.get());
        return result.release();
    });
    KisProcessingApplicator::runSingleCommandStroke(image, cmd, KisStrokeJobData::BARRIER, KisStrokeJobData::EXCLUSIVE);
}

/// The sound for the animation, copied into the app's folder so it stays (8k).
void pickSound(QWidget *parent, KisDocument *doc)
{
    if (!doc) return;
    KoFileDialog dialog(parent, KoFileDialog::ImportFile, "MuscariaSound");
    dialog.setCaption(i18n("Pick a sound (MP3, WAV, OGG, M4A)"));
    const QString picked = dialog.filename();
    if (picked.isEmpty()) return;
    const QString dir = KisResourceLocator::instance()->resourceLocationBase() + "/sounds";
    QDir().mkpath(dir);
    QString name = QFileInfo(picked).fileName();
    if (name.isEmpty() || name.contains(':') || !name.contains('.')) name = "sound.mp3";
    QString target = dir + "/" + name;
    for (int n = 2; QFile::exists(target) && n < 1000; ++n) target = dir + "/" + QFileInfo(name).completeBaseName() + QString(" (%1).").arg(n) + QFileInfo(name).suffix();
    QFile in(picked), out(target);
    qint64 total = 0;
    if (in.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly)) {
        // Read until nothing comes back: atEnd() is not reliable for Android content links.
        for (;;) {
            const QByteArray chunk = in.read(1 << 20);
            if (chunk.isEmpty()) break;
            total += out.write(chunk);
        }
        out.close();
    }
    if (total <= 0) {
        QFile::remove(target);
        QMessageBox::warning(parent, i18n("Sound"), i18n("That sound could not be read. Try a sound saved on the phone itself."));
        return;
    }
    doc->setAudioTracks({QFileInfo(target)});
}

} // namespace

struct KisTouchAnimationStrip::Private
{
    KisViewManager *vm {nullptr};
    QTimer *tick {nullptr};
    int ticks {0};

    // What the strip shows; compared on every tick to see what changed.
    KisNodeSP layer;
    QList<int> keys;
    int current {0};
    QPointer<KisFrameDisplayProxy> watchedProxy;
    int length {1};
    bool playing {false};
    bool onion {false};
    QHash<int, QImage> thumbs;

    int scroll {0};
    QPoint press;
    int pressScroll {0};
    bool moved {false};

    KisImageSP image() const { return vm ? vm->image().toStrongRef() : KisImageSP(); }

    KisKeyframeChannel *channel() const
    {
        return layer ? layer->getKeyframeChannel(KisKeyframeChannel::Raster.id()) : nullptr;
    }

    QAction *action(const QString &name) const
    {
        QAction *a = vm && vm->actionManager() ? vm->actionManager()->actionByName(name) : nullptr;
        if (!a && vm) a = vm->actionCollection()->action(name);
        return a;
    }

    bool isPlaying() const
    {
        KisCanvas2 *canvas = vm ? vm->canvasBase() : nullptr;
        return canvas && canvas->animationState() && canvas->animationState()->playbackState() == PLAYING;
    }

    QImage thumbnail(int time, const QSize &size) const
    {
        KisImageSP img = image();
        KisKeyframeChannel *ch = channel();
        KisPaintDeviceSP device = layer ? layer->paintDevice() : nullptr;
        if (!img || !device) return QImage();
        KisPaintDeviceSP frame = device;
        if (ch) {
            KisRasterKeyframeSP key = ch->keyframeAt<KisRasterKeyframe>(time);
            if (!key) return QImage();
            frame = new KisPaintDevice(device->colorSpace());
            // Without the image's bounds the thumbnail would clip to nothing.
            frame->setDefaultBounds(device->defaultBounds());
            key->writeFrameToDevice(frame);
        }
        QImage art = frame->createThumbnailUncached(size.width(), size.height(), img->bounds(), 4) /* oversampled, so thin lines show */;
        QImage out(art.size(), QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::white);
        QPainter p(&out);
        p.drawImage(0, 0, art);
        return out;
    }

    QSize thumbSize() const
    {
        KisImageSP img = image();
        const QSize box(CELL_W - 10, HEIGHT - 34);
        if (!img) return box;
        return img->bounds().size().scaled(box, Qt::KeepAspectRatio).expandedTo(QSize(4, 4));
    }

    /// Reads the image; returns true when something on the strip changed.
    bool poll()
    {
        KisImageSP img = image();
        KisNodeSP active = vm ? KisNodeSP(vm->activeLayer()) : KisNodeSP();
        if (active && !qobject_cast<KisPaintLayer *>(active.data())) active = nullptr;
        bool changed = false;
        if (active != layer) {
            layer = active;
            thumbs.clear();
            changed = true;
        }
        QList<int> k;
        if (KisKeyframeChannel *ch = channel()) {
            k = ch->allKeyframeTimes().values();
            std::sort(k.begin(), k.end());
        }
        if (k != keys) {
            keys = k;
            thumbs.clear();
            changed = true;
        }
        int now = img ? img->animationInterface()->currentUITime() : 0;
        // While playing, the frame on screen.
        KisCanvas2 *canvas = vm ? vm->canvasBase() : nullptr;
        if (canvas && canvas->animationState() && canvas->animationState()->displayProxy() && isPlaying()) {
            now = canvas->animationState()->displayProxy()->activeFrame();
        }
        if (now != current) { current = now; changed = true; }
        const int len = keys.isEmpty() ? 1 : keys.last() + 1;
        // Playback runs over exactly the strip's frames.
        if (img && !keys.isEmpty()) {
            const KisTimeSpan range = img->animationInterface()->documentPlaybackRange();
            if (range.start() != 0 || range.end() != qMax(1, keys.last())) {
                img->animationInterface()->setDocumentRange(KisTimeSpan::fromTimeToTime(0, qMax(1, keys.last())));
            }
        }
        if (len != length) { length = len; changed = true; }
        const bool play = isPlaying();
        if (play != playing) { playing = play; changed = true; }
        KisPaintLayer *paintLayer = qobject_cast<KisPaintLayer *>(layer.data());
        const bool on = paintLayer && paintLayer->onionSkinEnabled();
        if (on != onion) { onion = on; changed = true; }
        return changed;
    }

    /// The frame under @p x, or -1; length means the add button cell.
    int cellAt(int x, int width) const
    {
        const int left = 2 * BTN_W;
        if (x < left || x > width) return -1;
        const int i = (x - left + scroll) / CELL_W;
        return i <= length ? i : -1;
    }

    void keepCurrentInView(int width)
    {
        const int visible = width - 2 * BTN_W;
        const int pos = current * CELL_W;
        if (pos - scroll < 0) scroll = pos;
        if (pos + CELL_W - scroll > visible) scroll = pos + CELL_W - visible;
        scroll = qBound(0, scroll, qMax(0, (length + 1) * CELL_W - visible));
    }

    void goTo(int time, bool regenerate = false)
    {
        KisImageSP img = image();
        if (!img) return;
        if (!regenerate) {
            img->animationInterface()->requestTimeSwitchWithUndo(time);
            return;
        }
        // A frame that was just made: wait for it, then redraw it, or the canvas keeps
        // showing the frame before.
        KisImageWSP weak(img);
        QTimer::singleShot(120, [weak, time]() {
            KisImageSP image = weak.toStrongRef();
            if (!image) return;
            image->waitForDone();
            image->animationInterface()->switchCurrentTimeAsync(time, KisImageAnimationInterface::STAO_FORCE_REGENERATION);
        });
    }

    /// Makes the document's frame range reach @p last, so playback covers every frame.
    void extendRange(int last)
    {
        KisImageSP img = image();
        if (!img) return;
        const KisTimeSpan range = img->animationInterface()->documentPlaybackRange();
        if (range.end() < last) {
            img->animationInterface()->setDocumentRange(KisTimeSpan::fromTimeToTime(qMax(0, range.start()), last));
        }
    }

    void addFrame()
    {
        KisImageSP img = image();
        if (!img || !layer) return;
        const int time = keys.isEmpty() ? 1 : qMax(length, keys.last() + 1);
        if (keys.isEmpty()) {
            editFrame(img, layer, AddBlank, 0); // keeps the current drawing as frame 1
            // A flip book: start slower than Krita's film speed.
            if (img->animationInterface()->framerate() == 24) img->animationInterface()->setFramerate(8);
        }
        editFrame(img, layer, AddBlank, time);
        extendRange(time);
        goTo(time, true);
    }
};

void KisTouchAnimationStrip::watchDisplay()
{
    // While playing, move the highlight the moment a new frame is shown, instead of on the
    // next tick, so it never trails the canvas.
    KisCanvas2 *canvas = d->vm ? d->vm->canvasBase() : nullptr;
    KisFrameDisplayProxy *proxy = canvas && canvas->animationState() ? canvas->animationState()->displayProxy() : nullptr;
    if (proxy == d->watchedProxy) return;
    if (d->watchedProxy) disconnect(d->watchedProxy, nullptr, this, nullptr);
    d->watchedProxy = proxy;
    if (!proxy) return;
    connect(proxy, &KisFrameDisplayProxy::sigFrameDisplayRefreshed, this, [this]() {
        if (!d->watchedProxy || !d->isPlaying()) return;
        // Emitted just after a frame's picture went to the canvas, so this is that frame.
        const int now = d->watchedProxy->activeFrame();
        if (now == d->current) return;
        d->current = now;
        d->keepCurrentInView(width());
        repaint();
    });
}

KisTouchAnimationStrip::KisTouchAnimationStrip(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    setFixedHeight(HEIGHT);
    d->tick = new QTimer(this);
    d->tick->setInterval(150);
    connect(d->tick, &QTimer::timeout, this, [this]() {
        watchDisplay();
        const bool changed = d->poll();
        // The frame being drawn on gets a fresh picture about once a second.
        if (++d->ticks % 7 == 0 && !d->playing) d->thumbs.remove(d->current);
        if (changed) d->keepCurrentInView(width());
        if (changed || !d->thumbs.contains(d->current)) update();
        d->tick->setInterval(d->playing ? 40 : 150);
    });
}

KisTouchAnimationStrip::~KisTouchAnimationStrip()
{
    delete d;
}

void KisTouchAnimationStrip::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    d->thumbs.clear();
    d->poll();
    d->keepCurrentInView(width());
    d->tick->start();
}

void KisTouchAnimationStrip::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    d->tick->stop();
}

void KisTouchAnimationStrip::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x34, 0x36, 0x3b, 235));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    const qreal dpr = devicePixelRatioF();
    auto button = [&](int x, const QString &icon, bool on) {
        const QRectF r(x + 4, 8, BTN_W - 8, height() - 16);
        p.setPen(Qt::NoPen);
        p.setBrush(on ? QColor(0x48, 0x59, 0xb5) : QColor(0x5b, 0x5d, 0x63));
        p.drawRoundedRect(r, 6, 6);
        const int s = 26;
        p.drawPixmap(QPointF(r.center().x() - s / 2.0, r.center().y() - s / 2.0), iconPixmap(icon, s, dpr));
    };
    button(0, d->playing ? "stop" : "play", d->playing);
    button(BTN_W, "onion", d->onion);

    p.setClipRect(QRect(2 * BTN_W, 0, width() - 2 * BTN_W, height()));
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    const QSize thumb = d->thumbSize();
    for (int i = 0; i <= d->length; ++i) {
        const int x = 2 * BTN_W + i * CELL_W - d->scroll;
        if (x + CELL_W < 2 * BTN_W || x > width()) continue;
        const QRectF cell(x + 3, 6, CELL_W - 6, height() - 12);
        if (i == d->length) {
            // The add button after the last frame.
            p.setPen(QPen(QColor(0x8a, 0x8c, 0x92), 1.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(cell, 6, 6);
            const int s = 26;
            p.drawPixmap(QPointF(cell.center().x() - s / 2.0, cell.center().y() - s / 2.0), iconPixmap("plus", s, dpr));
            continue;
        }
        const bool key = d->keys.isEmpty() ? i == 0 : d->keys.contains(i);
        const QRectF pic(cell.center().x() - thumb.width() / 2.0, cell.top() + 2, thumb.width(), thumb.height());
        if (key) {
            if (!d->thumbs.contains(i)) d->thumbs.insert(i, d->thumbnail(i, thumb * dpr));
            const QImage &img = d->thumbs[i];
            if (!img.isNull()) {
                p.drawImage(pic, img);
            } else {
                p.fillRect(pic, Qt::white);
            }
        } else {
            // A held frame: the previous picture carries on.
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x5b, 0x5d, 0x63));
            p.drawRoundedRect(pic.adjusted(0, pic.height() / 2 - 2, 0, -pic.height() / 2 + 2), 2, 2);
        }
        if (i == d->current) {
            p.setPen(QPen(QColor(0x7d, 0x8c, 0xff), 3));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(pic.adjusted(-2, -2, 2, 2), 3, 3);
        }
        p.setPen(i == d->current ? Qt::white : QColor(0xd3, 0xd5, 0xda));
        p.drawText(QRectF(cell.left(), cell.bottom() - 16, cell.width(), 16), Qt::AlignCenter, QString::number(i + 1));
    }
}

void KisTouchAnimationStrip::mousePressEvent(QMouseEvent *e)
{
    e->accept();
    if (e->button() == Qt::RightButton) {
        // A long press arrives as a right click on this Qt.
        QMenu menu(this);
        menu.setStyleSheet(MENU_STYLE);
        KAcceleratorManager::setNoAccel(&menu);
        KisImageSP img = d->image();
        if (!img) return;
        if (e->pos().x() < BTN_W) {
            const int fps = img->animationInterface()->framerate();
            for (int rate : {4, 6, 8, 12, 15, 24}) {
                QAction *a = menu.addAction(i18n("%1 frames a second", rate), [img, rate]() {
                    img->animationInterface()->setFramerate(rate);
                });
                a->setCheckable(true);
                a->setChecked(rate == fps);
            }
            KisDocument *doc = d->vm->document();
            if (doc) {
                menu.addSeparator();
                const QVector<QFileInfo> tracks = doc->getAudioTracks();
                menu.addAction(tracks.isEmpty() ? i18n("Add a sound…") : i18n("Change the sound…"), [this, doc]() { pickSound(this, doc); });
                if (!tracks.isEmpty()) {
                    const qreal level = doc->getAudioLevel();
                    QAction *mute = menu.addAction(i18n("Mute the sound"), [doc, level]() { doc->setAudioVolume(level > 0 ? 0.0 : 1.0); });
                    mute->setCheckable(true);
                    mute->setChecked(level <= 0);
                    menu.addAction(i18n("Remove the sound"), [doc]() { doc->setAudioTracks({}); });
                }
            }
        } else {
            const int i = d->cellAt(e->pos().x(), width());
            if (i < 0 || i >= d->length) return;
            d->goTo(i);
            const bool key = d->keys.contains(i);
            const int target = d->keys.isEmpty() ? 1 : qMax(d->length, d->keys.last() + 1);
            menu.addAction(i18n("Duplicate to a new frame at the end"), [this, img, i, target]() {
                if (d->keys.isEmpty()) editFrame(img, d->layer, AddBlank, 0);
                const int from = d->channel() ? d->channel()->activeKeyframeTime(i) : 0;
                editFrame(img, d->layer, Duplicate, target, qMax(0, from));
                d->extendRange(target);
                d->goTo(target, true);
            });
            if (key) {
                const int next = d->channel() ? d->channel()->nextKeyframeTime(i) : -1;
                if (next > i) {
                    QMenu *hold = menu.addMenu(i18n("Show this frame for"));
                    hold->setStyleSheet(MENU_STYLE);
                    for (int beats : {1, 2, 3, 4, 6, 8, 12}) {
                        QAction *a = hold->addAction(i18np("1 beat", "%1 beats", beats), [this, img, i, beats]() {
                            holdFrame(img, d->layer, i, beats);
                            QTimer::singleShot(200, this, [this]() {
                                if (KisKeyframeChannel *ch = d->channel()) d->extendRange(ch->lastKeyframeTime());
                            });
                        });
                        a->setCheckable(true);
                        a->setChecked(next - i == beats);
                    }
                }
                menu.addAction(i18n("Clear this frame"), [this, img, i]() { editFrame(img, d->layer, Clear, i); });
                if (d->keys.size() > 1) {
                    menu.addAction(i18n("Delete this frame"), [this, img, i]() { editFrame(img, d->layer, Delete, i); });
                }
            } else {
                menu.addAction(i18n("Start a new drawing here"), [this, img, i]() {
                    if (d->keys.isEmpty()) editFrame(img, d->layer, AddBlank, 0);
                    editFrame(img, d->layer, AddBlank, i);
                });
            }
        }
        menu.exec(e->globalPos());
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    d->press = e->pos();
    d->pressScroll = d->scroll;
    d->moved = false;
}

void KisTouchAnimationStrip::mouseMoveEvent(QMouseEvent *e)
{
    e->accept();
    if (d->moved || qAbs(e->pos().x() - d->press.x()) > 12) {
        d->moved = true;
        const int visible = width() - 2 * BTN_W;
        d->scroll = qBound(0, d->pressScroll - (e->pos().x() - d->press.x()), qMax(0, (d->length + 1) * CELL_W - visible));
        update();
    }
}

void KisTouchAnimationStrip::mouseReleaseEvent(QMouseEvent *e)
{
    e->accept();
    if (e->button() != Qt::LeftButton || d->moved) return;
    const int x = e->pos().x();
    if (x < BTN_W) {
        if (KisPlaybackEngine *engine = KisPart::instance()->playbackEngine()) {
            if (d->isPlaying()) engine->stop(); else engine->play();
        }
    } else if (x < 2 * BTN_W) {
        // Onion skin is a setting of each layer in Krita.
        if (KisPaintLayer *paintLayer = qobject_cast<KisPaintLayer *>(d->layer.data())) {
            paintLayer->setOnionSkinEnabled(!paintLayer->onionSkinEnabled());
            paintLayer->setDirty();
        }
    } else {
        const int i = d->cellAt(x, width());
        if (i == d->length) {
            d->addFrame();
        } else if (i >= 0) {
            d->goTo(i);
        }
    }
    d->poll();
    update();
}
