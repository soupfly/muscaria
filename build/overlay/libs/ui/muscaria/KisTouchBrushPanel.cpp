/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchBrushPanel.h"

#include <QApplication>
#include <QGuiApplication>
#include <QInputMethod>
#include <QCache>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>

#include <KoCanvasResourceProvider.h>
#include <KoCanvasResourcesIds.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>
#include <KoToolManager.h>

#include <KisResourceModel.h>
#include <KisResourceTypes.h>
#include <KisTag.h>
#include <KisViewManager.h>
#include <KisAsynchronousStrokeUpdateHelper.h>
#include <kis_canvas_resource_provider.h>
#include <kis_config.h>
#include <kis_image.h>
#include <kis_paint_device.h>
#include <kis_paint_information.h>
#include <kis_paint_layer.h>
#include <kis_paintop_box.h>
#include <kis_paintop_preset.h>
#include <kis_paintop_settings.h>
#include <kis_resources_snapshot.h>
#include <kis_simple_stroke_strategy.h>
#include <kis_transaction.h>
#include <strokes/KisFreehandStrokeInfo.h>
#include <strokes/freehand_stroke.h>

#include "KisTouchBrushFiles.h"
#include "KisTouchBrushSettings.h"
#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int ROW_H = 80;      // ibis-sized rows (V7a: text and buttons as big as ibis's)
const int RAIL_W = 100;
const int RAIL_ROW_H = 52;
const QSize ROW_PREVIEW(300, 40);   // logical pixels
const int HEADER_H = 92;
const int BTN = 44;       // the round star and › buttons (ibis: about 45)
const int BTNS_W = 2 * BTN + 18;
const QColor INK(0x1d, 0x1e, 0x21);
const QColor ROW_BG(0xf4, 0xf4, 0xf6);
const QColor ROW_CURRENT(0xcf, 0xdc, 0xfb);
const QColor ROW_LINE(0xd7, 0xd8, 0xdc);
const QColor STAR(0xf2, 0xb1, 0x2e);
const int MAX_RECENT = 12;

const char *const SEARCH_STYLE =
    "QLineEdit { background: #2c2e33; color: #ffffff; border: 1px solid #5b5d63; border-radius: 6px;"
    " padding: 6px 10px; font-size: 16px; }";

struct Item {
    int id {-1};
    QString name;    // the resource's name: favourites and recent keep this
    QString label;   // shown: without Krita's "a) " sorting prefix
    QString md5;
    QStringList tags; // tag urls
    qreal size {-1};
};

struct Category {
    QString key;   // "all", "fav", "recent", "custom" or "tag:<url>"
    QString label;
};

/// Ends a preview stroke: tells the panel, on the GUI thread, that the image is ready.
class DoneStroke : public KisSimpleStrokeStrategy
{
public:
    explicit DoneStroke(std::function<void()> done)
        : KisSimpleStrokeStrategy(QLatin1String("MuscariaBrushPreviewDone")), m_done(std::move(done))
    {
        setClearsRedoOnStart(false);
        enableJob(JOB_INIT, true, KisStrokeJobData::BARRIER);
        enableJob(JOB_CANCEL, true, KisStrokeJobData::BARRIER);
    }
    void initStrokeCallback() override { post(); }
    void cancelStrokeCallback() override { post(); }

private:
    void post()
    {
        std::function<void()> done = m_done;
        QMetaObject::invokeMethod(qApp, [done]() { done(); }, Qt::QueuedConnection);
    }
    std::function<void()> m_done;
};

QStringList readList(const char *key)
{
    const QString s = KisConfig(true).readEntry<QString>(key, QString());
    return s.isEmpty() ? QStringList() : s.split('\n');
}

void writeList(const char *key, const QStringList &list)
{
    KisConfig(false).writeEntry<QString>(key, list.join('\n'));
}

} // namespace

struct KisTouchBrushPanel::Private
{
    KisTouchBrushPanel *q {nullptr};
    KisViewManager *vm {nullptr};
    KisResourceModel *model {nullptr};
    QList<Item> items;
    QList<int> shown;          // indexes into items, for the category or search
    QList<Category> categories;
    QString category;
    QString search;
    QStringList favourites;
    QStringList custom;
    QStringList recent;

    QWidget *header {nullptr};
    QLineEdit *searchEdit {nullptr};
    DragList *rail {nullptr};
    DragList *list {nullptr};
    TouchSlider *sizeSlider {nullptr};
    TouchSlider *opacitySlider {nullptr};
    QWidget *body {nullptr};      // the rail and the rows
    QWidget *searchRow {nullptr};
    KisTouchBrushSettings *settings {nullptr}; // the › page, in place of the two above

    void showSettings();
    void showList();

    // Previews: drawn by the brushes themselves, one at a time, kept in memory and on disk.
    struct Job {
        QString key;
        int id {-1}; // resource id; -1: the current brush, for the header
        QSize pixels;
    };
    QCache<QString, QImage> previews {16 * 1024}; // cost in KB
    QSet<QString> failed;
    QHash<QString, qreal> sizes; // by preview key; the item list is rebuilt on every open
    QList<Job> queue;
    bool rendering {false};
    int serial {0};
    QImage headerImage;
    QString headerName;
    KoCanvasResourceProvider previewResources;

    qreal dpr() const { return q->devicePixelRatioF(); }
    KisCanvasResourceProvider *provider() const { return vm->canvasResourceProvider(); }
    QString cacheDir() const
    {
        return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/brush-previews";
    }
    QSize rowPixels() const { return ROW_PREVIEW * dpr(); }
    QString rowKey(const Item &it) const
    {
        const QSize px = rowPixels();
        return QString("%1-%2x%3").arg(it.md5).arg(px.width()).arg(px.height());
    }

    void load();
    void filter();
    QString currentName() const;
    void select(int itemIndex);
    void toggleFavourite(int itemIndex);
    void addRecent(const QString &name);
    const QImage *rowPreview(int itemIndex);
    void requestHeader();
    void renderNext();
    void finish(const Job &job, const QImage &img, int jobSerial);
};

void KisTouchBrushPanel::Private::load()
{
    if (!model) model = new KisResourceModel(ResourceType::PaintOpPresets, q);
    items.clear();
    QHash<QString, QString> tagNames; // url -> name
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex idx = model->index(row, 0);
        Item it;
        it.id = idx.data(Qt::UserRole + KisAbstractResourceModel::Id).toInt();
        it.name = idx.data(Qt::UserRole + KisAbstractResourceModel::Name).toString();
        it.md5 = idx.data(Qt::UserRole + KisAbstractResourceModel::MD5).toString();
        it.label = it.name;
        static const QRegularExpression prefix("^[a-z]\\) ");
        it.label.remove(prefix);
        for (const KisTagSP &tag : model->tagsForResource(it.id)) {
            // Krita's own "My Favorites" tag would sit beside our Favourites: leave it out.
            if (!tag || !tag->active() || tag->url().contains("Favorites")) continue;
            it.tags << tag->url();
            tagNames.insert(tag->url(), tag->name());
        }
        items << it;
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return QString::localeAwareCompare(a.label, b.label) < 0;
    });

    categories = {{"all", i18n("All")}, {"fav", i18n("Favourites")}, {"recent", i18n("Recent")},
                  {"custom", i18n("Custom")}, {"do:import", i18n("Import…")}, {"do:export", i18n("Export…")}};
    QStringList ours, theirs;
    for (auto it = tagNames.constBegin(); it != tagNames.constEnd(); ++it) {
        (it.key().startsWith("Muscaria", Qt::CaseInsensitive) ? ours : theirs) << it.key();
    }
    auto byName = [&](const QString &a, const QString &b) {
        return QString::localeAwareCompare(tagNames.value(a), tagNames.value(b)) < 0;
    };
    // Our bundle tags each brush "Muscaria" and "Muscaria: <category>" (art/make_brushes.py):
    // "Muscaria" first, then the categories in this order, then any other of ours.
    static const QStringList order = {"Muscaria", "Muscaria: Pencils", "Muscaria: Inks",
        "Muscaria: Markers", "Muscaria: Airbrush", "Muscaria: Watercolour", "Muscaria: Paint",
        "Muscaria: Pastels", "Muscaria: Comic", "Muscaria: Outlines", "Muscaria: Patterns", "Muscaria: Stamps",
        "Muscaria: Blur & Erase"};
    std::sort(ours.begin(), ours.end(), [&](const QString &a, const QString &b) {
        const int ia = order.indexOf(a), ib = order.indexOf(b);
        if (ia != ib) return (ia < 0 ? order.size() : ia) < (ib < 0 ? order.size() : ib);
        return byName(a, b);
    });
    std::sort(theirs.begin(), theirs.end(), byName);
    static const QRegularExpression ourPrefix("^Muscaria: ");
    for (const QString &url : ours + theirs) {
        QString label = tagNames.value(url);
        label.remove(ourPrefix);
        categories << Category{"tag:" + url, label};
    }

    favourites = readList("MuscariaFavouriteBrushes");
    recent = readList("MuscariaRecentBrushes");
    // Brushes made with Save as new or from a picture (KisTouchBrushSettings).
    custom = readList("MuscariaCustomBrushes");
    if (category.isEmpty()) {
        category = KisConfig(true).readEntry<QString>("MuscariaBrushCategory", QString());
        bool known = false;
        for (const Category &c : categories) known |= c.key == category;
        if (!known) category = ours.isEmpty() ? QString("all") : "tag:" + ours.first();
    }
    filter();
}

void KisTouchBrushPanel::Private::filter()
{
    shown.clear();
    const QString needle = search.trimmed();
    if (!needle.isEmpty()) {
        // Search looks through every brush, whatever category is chosen.
        // The name typed in full comes first, then names that start with it, then the rest.
        QList<int> exact, start, rest;
        for (int i = 0; i < items.size(); ++i) {
            const QString &label = items[i].label;
            if (label.compare(needle, Qt::CaseInsensitive) == 0) exact << i;
            else if (label.startsWith(needle, Qt::CaseInsensitive)) start << i;
            else if (label.contains(needle, Qt::CaseInsensitive)) rest << i;
        }
        shown << exact << start << rest;
    } else if (category == "recent") {
        for (const QString &name : recent) {
            for (int i = 0; i < items.size(); ++i) {
                if (items[i].name == name) { shown << i; break; }
            }
        }
    } else {
        for (int i = 0; i < items.size(); ++i) {
            const Item &it = items[i];
            if (category == "all"
                || (category == "fav" && favourites.contains(it.name))
                || (category == "custom" && custom.contains(it.name))
                || (category.startsWith("tag:") && it.tags.contains(category.mid(4)))) {
                shown << i;
            }
        }
    }
    if (list) {
        list->resetScroll();
        const QString now = currentName();
        for (int r = 0; r < shown.size(); ++r) {
            if (items[shown[r]].name == now) { list->scrollToRow(r); break; }
        }
    }
    if (rail) rail->update();
}

QString KisTouchBrushPanel::Private::currentName() const
{
    KisPaintOpPresetSP preset = provider() ? provider()->currentPreset() : KisPaintOpPresetSP();
    return preset ? preset->name() : QString();
}

void KisTouchBrushPanel::Private::select(int itemIndex)
{
    const Item &it = items[itemIndex];
    KoResourceSP resource = model->resourceForId(it.id);
    if (!resource) return;
    if (KoToolManager::instance()->activeToolId() != "KritaShape/KisToolBrush") {
        KoToolManager::instance()->switchToolRequested("KritaShape/KisToolBrush");
    }
    vm->paintOpBox()->resourceSelected(resource);
    addRecent(it.name);
    requestHeader();
    list->update();
    sizeSlider->update();
    opacitySlider->update();
}

void KisTouchBrushPanel::Private::toggleFavourite(int itemIndex)
{
    const QString name = items[itemIndex].name;
    if (favourites.contains(name)) favourites.removeAll(name);
    else favourites << name;
    writeList("MuscariaFavouriteBrushes", favourites);
    // An unstarred row stays in Favourites until the category is opened again, so the
    // list doesn't jump under the finger.
    list->update();
}

void KisTouchBrushPanel::Private::addRecent(const QString &name)
{
    recent.removeAll(name);
    recent.prepend(name);
    while (recent.size() > MAX_RECENT) recent.removeLast();
    writeList("MuscariaRecentBrushes", recent);
}

const QImage *KisTouchBrushPanel::Private::rowPreview(int itemIndex)
{
    const Item &it = items[itemIndex];
    const QString key = rowKey(it);
    if (QImage *img = previews.object(key)) {
        if (items[itemIndex].size <= 0) items[itemIndex].size = sizes.value(key);
        return img;
    }
    if (failed.contains(key)) return nullptr;
    const QString file = cacheDir() + "/" + key + ".png";
    if (QFileInfo::exists(file)) {
        QImage img(file);
        if (!img.isNull()) {
            bool ok = false;
            const qreal size = img.text("size").toDouble(&ok);
            if (ok) {
                items[itemIndex].size = size;
                sizes.insert(key, size);
            } else if (KisPaintOpPresetSP preset = model->resourceForId(it.id).dynamicCast<KisPaintOpPreset>()) {
                // A preview cached before sizes were kept with it: ask the brush, and keep it.
                if (preset->settings()) {
                    items[itemIndex].size = preset->settings()->paintOpSize();
                    sizes.insert(key, items[itemIndex].size);
                    img.setText("size", QString::number(items[itemIndex].size));
                    img.save(file);
                }
            }
            QImage *copy = new QImage(img);
            previews.insert(key, copy, qMax(1, int(copy->sizeInBytes() / 1024)));
            return previews.object(key);
        }
    }
    for (const Job &j : queue) {
        if (j.key == key) return nullptr;
    }
    // Newest requests first: the rows on screen now.
    queue.prepend(Job{key, it.id, rowPixels()});
    QTimer::singleShot(0, q, [this]() { renderNext(); });
    return nullptr;
}

void KisTouchBrushPanel::Private::requestHeader()
{
    const QSize px = QSize(qMax(200, q->width() - 24), HEADER_H - 30) * dpr();
    queue.erase(std::remove_if(queue.begin(), queue.end(), [](const Job &j) { return j.id < 0; }), queue.end());
    queue.prepend(Job{"header", -1, px});
    headerName = currentName();
    headerName.remove(QRegularExpression("^[a-z]\\) "));
    header->update();
    QTimer::singleShot(0, q, [this]() { renderNext(); });
}

void KisTouchBrushPanel::Private::renderNext()
{
    if (rendering || queue.isEmpty() || !q->isVisible()) return;
    const Job job = queue.takeFirst();
    const int jobSerial = ++serial;

    KisPaintOpPresetSP preset;
    if (job.id < 0) {
        preset = provider()->currentPreset();
    } else {
        preset = model->resourceForId(job.id).dynamicCast<KisPaintOpPreset>();
    }
    if (!preset || !preset->settings()) {
        finish(job, QImage(), jobSerial);
        return;
    }
    KisPaintOpPresetSP proxy = preset->clone().dynamicCast<KisPaintOpPreset>();
    KisPaintOpSettingsSP settings = proxy->settings();
    if (job.id >= 0) {
        for (Item &it : items) {
            if (it.id == job.id) it.size = settings->paintOpSize();
        }
    }
    const QString engine = proxy->paintOp().id();

    // These engines draw nothing useful on an empty strip: show the brush's own icon.
    if (engine == "roundmarker" || engine == "experimentbrush" || engine == "duplicate") {
        finish(job, preset->image(), jobSerial);
        return;
    }

    const int w = job.pixels.width(), h = job.pixels.height();
    const qreal maxSize = h * 0.38;
    if (engine == "sketchbrush" || engine == "spraybrush") {
        settings->setPaintOpSize(qBound(3.0, settings->paintOpSize(), h * 0.6));
    } else {
        settings->setPaintOpSize(qBound(2.0, settings->paintOpSize(), maxSize));
    }
    // Keep big textures from swamping a small strip, as Krita's own preview does.
    const int texX = settings->getInt("Texture/Pattern/MaximumOffsetX") * 2;
    const int texY = settings->getInt("Texture/Pattern/MaximumOffsetY") * 2;
    const double texScale = settings->getDouble("Texture/Pattern/Scale");
    if (qMax(texX, texY) * texScale > 200) {
        settings->setProperty("Texture/Pattern/Scale", 200.0 / qMax(texX, texY));
    }
    proxy->setSettings(settings);

    const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
    KisImageSP image = new KisImage(0, w, h, cs, "brush preview");
    KisPaintLayerSP layer = new KisPaintLayer(image, "preview", OPACITY_OPAQUE_U8, cs);

    const bool needsPaint = engine == "colorsmudge" || engine == "deformbrush" || engine == "filter";
    if (needsPaint) {
        // Smudging and filter brushes need something to work on: soft stripes.
        KisTransaction t(layer->paintDevice());
        const int strips = 12;
        for (int i = 0; i < strips; ++i) {
            const QColor c = i % 2 ? QColor(0xc3, 0xcc, 0xe6) : QColor(0xf0, 0xd3, 0xc4);
            layer->paintDevice()->fill(QRect(w * i / strips, 0, w / strips + 1, h), KoColor(c, cs));
        }
        t.end();
    }

    // The previews' own resources, so the current brush's eraser mode, opacity or
    // mirroring don't change them.
    KoCanvasResourceProvider *live = provider()->resourceManager();
    previewResources.setForegroundColor(KoColor(needsPaint ? QColor(Qt::white) : INK, cs));
    previewResources.setBackgroundColor(KoColor(Qt::white, cs));
    previewResources.setResource(KoCanvasResource::Opacity, 1.0);
    QString op = settings->paintOpCompositeOp();
    if (op.isEmpty() || op == COMPOSITE_ERASE) op = COMPOSITE_OVER;
    previewResources.setResource(KoCanvasResource::CurrentEffectiveCompositeOp, op);
    previewResources.setResource(KoCanvasResource::CurrentCompositeOp, op);
    previewResources.setResource(KoCanvasResource::EraserMode, false);
    previewResources.setResource(KoCanvasResource::MirrorHorizontal, false);
    previewResources.setResource(KoCanvasResource::MirrorVertical, false);
    previewResources.setResource(KoCanvasResource::HdrExposure, 0.0);
    previewResources.setResource(KoCanvasResource::EffectiveZoom, 1.0);
    previewResources.setResource(KoCanvasResource::EffectiveLodAvailability, false);
    if (live) {
        previewResources.setResource(KoCanvasResource::CurrentPattern, live->resource(KoCanvasResource::CurrentPattern));
        previewResources.setResource(KoCanvasResource::CurrentGradient, live->resource(KoCanvasResource::CurrentGradient));
    }

    KisResourcesSnapshotSP resources = new KisResourcesSnapshot(image, layer, &previewResources, 0, {}, proxy);
    resources->setOpacity(settings->paintOpOpacity());
    resources->setMirroring(false, false);
    resources->setFGColorOverride(KoColor(needsPaint ? QColor(Qt::white) : INK, cs));

    KisFreehandStrokeInfo *strokeInfo = new KisFreehandStrokeInfo();
    KisStrokeId strokeId = image->startStroke(new FreehandStrokeStrategy(resources, strokeInfo, kundo2_noi18n("brush preview")));

    // A gentle wave, light at both ends and full pressure in the middle.
    const int segments = 28;
    auto pointAt = [&](int i) {
        const qreal t = qreal(i) / segments;
        const QPointF pos(w * (0.06 + 0.88 * t), h * (0.5 + 0.24 * qSin(t * 2 * M_PI)));
        KisPaintInformation pi(pos, 0.15 + 0.85 * qSin(t * M_PI));
        pi.setCurrentTime(t * 900);
        return pi;
    };
    KisPaintInformation previous = pointAt(0);
    image->addJob(strokeId, new FreehandStrokeStrategy::Data(0, previous));
    for (int i = 1; i <= segments; ++i) {
        const KisPaintInformation next = pointAt(i);
        image->addJob(strokeId, new FreehandStrokeStrategy::Data(0, previous, next));
        previous = next;
    }
    image->addJob(strokeId, new KisAsynchronousStrokeUpdateHelper::UpdateData(true));
    image->endStroke(strokeId);

    rendering = true;
    QPointer<KisTouchBrushPanel> guard(q);
    Private *self = this;
    KisImageSP keepImage = image;
    KisPaintLayerSP keepLayer = layer;
    KisStrokeId doneId = image->startStroke(new DoneStroke([guard, self, job, jobSerial, keepImage, keepLayer]() {
        if (!guard) return;
        const QImage img = keepLayer->paintDevice()->convertToQImage(0, keepImage->bounds());
        self->finish(job, img, jobSerial);
    }));
    image->endStroke(doneId);

    // A brush that never finishes must not stop the others.
    QTimer::singleShot(6000, q, [this, job, jobSerial]() {
        if (rendering && serial == jobSerial) finish(job, QImage(), jobSerial);
    });
}

void KisTouchBrushPanel::Private::finish(const Job &job, const QImage &img, int jobSerial)
{
    if (jobSerial != serial) return; // a late answer for a job given up on
    ++serial;
    rendering = false;
    if (job.id < 0) {
        headerImage = img;
        header->update();
    } else if (img.isNull()) {
        failed.insert(job.key);
        list->update();
    } else {
        QDir().mkpath(cacheDir());
        QImage stored = img;
        for (const Item &it : items) {
            if (it.id == job.id && it.size > 0) {
                stored.setText("size", QString::number(it.size));
                sizes.insert(job.key, it.size);
            }
        }
        stored.save(cacheDir() + "/" + job.key + ".png");
        QImage *copy = new QImage(img);
        previews.insert(job.key, copy, qMax(1, int(copy->sizeInBytes() / 1024)));
        list->update();
    }
    QTimer::singleShot(0, q, [this]() { renderNext(); });
}

KisTouchBrushPanel::KisTouchBrushPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent), d(new Private)
{
    d->q = this;
    d->vm = viewManager;

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ---- the current brush, big
    PaintedWidget *header = new PaintedWidget(this);
    header->setFixedHeight(HEADER_H);
    header->painter = [this](QPainter &p, const QRect &r) {
        const QRectF box = QRectF(r).adjusted(10, 4, -10, -4);
        QPainterPath path;
        path.addRoundedRect(box, 8, 8);
        p.fillPath(path, Qt::white);
        QFont f = p.font();
        f.setPixelSize(18);
        f.setBold(true);
        p.setFont(f);
        p.setPen(INK);
        p.drawText(box.adjusted(12, 4, -70, 0), Qt::AlignLeft | Qt::AlignTop,
                   p.fontMetrics().elidedText(d->headerName, Qt::ElideRight, int(box.width() - 82)));
        f.setBold(false);
        f.setPixelSize(16);
        p.setFont(f);
        p.setPen(QColor(0x6a, 0x6c, 0x73));
        p.drawText(box.adjusted(0, 4, -12, 0), Qt::AlignRight | Qt::AlignTop,
                   QString::number(d->provider()->size(), 'f', d->provider()->size() < 10 ? 1 : 0) + " px");
        if (!d->headerImage.isNull()) {
            const QRectF pic(box.left() + 2, box.top() + 26, box.width() - 4, box.height() - 28);
            p.drawImage(pic, d->headerImage);
        }
    };
    d->header = header;
    layout->addWidget(header);

    // ---- search, under the list: Android slides the app up until the box sits on the
    // keyboard, so the results above it stay in sight
    d->searchEdit = new QLineEdit(this);
    d->searchEdit->setPlaceholderText(i18n("Search brushes"));
    d->searchEdit->setClearButtonEnabled(true);
    d->searchEdit->setStyleSheet(SEARCH_STYLE);
    QWidget *searchRow = new QWidget(this);
    QHBoxLayout *searchLayout = new QHBoxLayout(searchRow);
    searchLayout->setContentsMargins(10, 6, 10, 2);
    searchLayout->addWidget(d->searchEdit);
    connect(d->searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        d->search = text;
        d->filter();
    });

    // ---- category rail and brush rows
    QWidget *body = new QWidget(this);
    QHBoxLayout *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    d->rail = new DragList(body);
    d->rail->setFixedWidth(RAIL_W);
    d->rail->background = QColor(0x3b, 0x3d, 0x42);
    d->rail->count = [this]() { return d->categories.size(); };
    d->rail->rowHeight = []() { return RAIL_ROW_H; };
    d->rail->paintRow = [this](QPainter &p, int i, const QRectF &r, bool pressed) {
        const Category &c = d->categories[i];
        const bool current = c.key == d->category && d->search.trimmed().isEmpty();
        if (current || pressed) {
            QPainterPath path;
            path.addRoundedRect(r.adjusted(5, 3, -5, -3), 6, 6);
            p.fillPath(path, current ? ACCENT : OPEN_BG);
        }
        QFont f = p.font();
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(c.key.startsWith("do:") ? QColor(0xa8, 0xb6, 0xff) : QColor(Qt::white));
        const QRectF text = r.adjusted(10, 2, -8, -2);
        p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap,
                   p.fontMetrics().elidedText(c.label, Qt::ElideRight, int(text.width() * 2 - 8)));
    };
    d->rail->tapped = [this](int i, const QPointF &) {
        // Import… and Export… do something instead of showing a category.
        if (d->categories[i].key == "do:import") {
            QTimer::singleShot(0, this, [this]() {
                KisTouchBrushFiles::importFromPicker(window());
                d->category = "custom";
                refresh();
            });
            return;
        }
        if (d->categories[i].key == "do:export") {
            QTimer::singleShot(0, this, [this]() { KisTouchBrushFiles::exportCustom(window()); });
            return;
        }
        d->category = d->categories[i].key;
        KisConfig(false).writeEntry<QString>("MuscariaBrushCategory", d->category);
        if (!d->search.isEmpty()) {
            d->searchEdit->clear(); // calls filter()
        } else {
            d->filter();
        }
    };
    bodyLayout->addWidget(d->rail);

    d->list = new DragList(body);
    d->list->background = ROW_BG;
    d->list->count = [this]() { return d->shown.size(); };
    d->list->rowHeight = []() { return ROW_H; };
    d->list->paintRow = [this](QPainter &p, int row, const QRectF &r, bool pressed) {
        const int index = d->shown[row];
        const QImage *img = d->rowPreview(index); // first: loading it fills in the size
        const Item &it = d->items[index];
        const bool current = it.name == d->currentName();
        p.fillRect(r, pressed ? ROW_CURRENT.darker(108) : current ? ROW_CURRENT : ROW_BG);
        p.fillRect(QRectF(r.left(), r.bottom() - 1, r.width(), 1), ROW_LINE);

        QFont f = p.font();
        f.setPixelSize(17);
        p.setFont(f);
        p.setPen(INK);
        const qreal right = r.right() - BTNS_W; // star and › live past here
        p.drawText(QRectF(r.left() + 12, r.top() + 4, right - r.left() - 70, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(it.label, Qt::ElideRight, int(right - r.left() - 70)));
        if (it.size > 0) {
            p.setPen(QColor(0x55, 0x57, 0x5e));
            p.drawText(QRectF(right - 62, r.top() + 4, 56, 24), Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(it.size, 'f', it.size < 10 ? 1 : 0));
        }
        const QRectF pic(r.left() + 8, r.top() + 29, right - r.left() - 14, r.height() - 33);
        if (img) {
            const QSizeF s = QSizeF(img->size()).scaled(pic.size(), Qt::KeepAspectRatio);
            p.drawImage(QRectF(pic.left(), pic.center().y() - s.height() / 2, s.width(), s.height()), *img);
        } else {
            p.setPen(QPen(QColor(0xc4, 0xc5, 0xca), 2, Qt::DotLine, Qt::RoundCap));
            p.drawLine(QPointF(pic.left() + 10, pic.center().y()), QPointF(pic.right() - 10, pic.center().y()));
        }

        // Two round buttons, as large as ibis's: the star, then ›.
        const qreal dpr = d->dpr();
        auto button = [&](const QPointF &c) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor(0xa9, 0xab, 0xb2), 1.5));
            p.setBrush(Qt::white);
            p.drawEllipse(c, BTN / 2.0, BTN / 2.0);
            p.restore();
        };
        const QPointF starC(r.right() - BTNS_W + 6 + BTN / 2.0, r.center().y());
        const QPointF moreC(r.right() - 6 - BTN / 2.0, r.center().y());
        button(starC);
        button(moreC);
        if (d->favourites.contains(it.name)) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing);
            p.translate(starC.x() - 13, starC.y() - 13);
            p.scale(26 / 24.0, 26 / 24.0);
            QPainterPath path;
            path.moveTo(12, 3);
            const QList<QPointF> pts = {{14.7, 8.6}, {20.8, 9.4}, {16.4, 13.7}, {17.4, 19.8}, {12, 17}, {6.6, 19.8}, {7.6, 13.7}, {3.2, 9.4}, {9.3, 8.6}};
            for (const QPointF &pt : pts) path.lineTo(pt);
            path.closeSubpath();
            p.fillPath(path, STAR);
            p.restore();
        } else {
            p.drawPixmap(QPointF(starC.x() - 13, starC.y() - 13), iconPixmap("star", 26, dpr, QColor(0x6a, 0x6c, 0x73)));
        }
        p.drawPixmap(QPointF(moreC.x() - 13, moreC.y() - 13), iconPixmap("next", 26, dpr, INK));
    };
    d->list->paintEmpty = [this](QPainter &p, const QRect &r) {
        QFont f = p.font();
        f.setPixelSize(15);
        p.setFont(f);
        p.setPen(QColor(0x6a, 0x6c, 0x73));
        QString text;
        if (!d->search.trimmed().isEmpty()) text = i18n("No brush is called that.");
        else if (d->category == "fav") text = i18n("No favourites yet.\nTap ☆ on a brush to add it here.");
        else if (d->category == "custom") text = i18n("No brushes of your own yet.\nOpen a brush's settings and tap\nSave as new, or Shape → Picture.");
        else if (d->category == "recent") text = i18n("Brushes you pick show up here.");
        else text = i18n("No brushes here.");
        p.drawText(QRectF(r).adjusted(20, 0, -20, 0), Qt::AlignCenter | Qt::TextWordWrap, text);
    };
    d->list->tapped = [this](int row, const QPointF &pos) {
        const int index = d->shown[row];
        const qreal w = d->list->width();
        const qreal split = w - 6 - BTN - 3; // between the two buttons
        if (pos.x() > w - BTNS_W && pos.x() <= split) {
            d->toggleFavourite(index);
        } else if (pos.x() > split) {
            d->select(index);
            d->showSettings();
        } else {
            d->select(index);
        }
        if (d->searchEdit->hasFocus()) {
            d->searchEdit->clearFocus();
            QGuiApplication::inputMethod()->hide();
        }
    };
    bodyLayout->addWidget(d->list, 1);
    layout->addWidget(body, 1);
    layout->addWidget(searchRow);
    d->body = body;
    d->searchRow = searchRow;

    d->settings = new KisTouchBrushSettings(viewManager, this);
    d->settings->hide();
    d->settings->back = [this]() { d->showList(); };
    d->settings->changed = [this]() { d->requestHeader(); };
    d->settings->moreSettings = [this]() { if (openSettings) openSettings(); };
    d->settings->brushChanged = [this]() {
        d->requestHeader();
        d->sizeSlider->update();
        d->opacitySlider->update();
    };
    layout->addWidget(d->settings, 1);

    // ---- size and opacity
    auto makeSlider = [this]() {
        TouchSlider *s = new TouchSlider(this);
        s->setFixedHeight(SLIDER_H + 4);
        return s;
    };
    d->sizeSlider = makeSlider();
    d->sizeSlider->value = [this]() { return d->provider()->size(); };
    d->sizeSlider->setValue = [this](qreal v) {
        d->provider()->setSize(qBound(1.0, v < 10 ? qRound(v * 10) / 10.0 : qRound(v), 1000.0));
        d->header->update();
    };
    d->sizeSlider->toT = [](qreal v) { return qLn(qMax(1.0, v)) / qLn(1000.0); };
    d->sizeSlider->fromT = [](qreal t) { return qPow(1000.0, t); };
    d->sizeSlider->step = [](qreal v, int dir) { return v + dir * (v < 10 ? 0.5 : v < 50 ? 1 : 5); };
    d->sizeSlider->format = [](qreal v) { return v < 10 ? QString::number(v, 'f', 1) : QString::number(qRound(v)); };
    d->sizeSlider->released = [this]() { d->requestHeader(); };

    d->opacitySlider = makeSlider();
    d->opacitySlider->checker = true;
    d->opacitySlider->value = [this]() { return d->provider()->opacity() * 100.0; };
    d->opacitySlider->setValue = [this](qreal v) { d->provider()->setOpacity(qBound(0, qRound(v), 100) / 100.0); };
    d->opacitySlider->toT = [](qreal v) { return v / 100.0; };
    d->opacitySlider->fromT = [](qreal t) { return t * 100.0; };
    d->opacitySlider->step = [](qreal v, int dir) { return v + dir; };
    d->opacitySlider->format = [](qreal v) { return QString::number(qRound(v)); };
    d->opacitySlider->released = [this]() { d->requestHeader(); };

    layout->addSpacing(4);
    layout->addWidget(d->sizeSlider);
    layout->addWidget(d->opacitySlider);
    layout->addSpacing(4);
}

void KisTouchBrushPanel::Private::showSettings()
{
    body->hide();
    searchRow->hide();
    settings->reload();
    settings->show();
}

void KisTouchBrushPanel::Private::showList()
{
    if (settings->isHidden()) return; // isVisible() is false while the whole panel is hidden
    settings->hide();
    body->show();
    searchRow->show();
    load(); // Save as new adds a brush
    list->update();
}

bool KisTouchBrushPanel::back()
{
    if (d->settings->isHidden()) return false;
    d->showList();
    return true;
}

KisTouchBrushPanel::~KisTouchBrushPanel()
{
    delete d;
}

void KisTouchBrushPanel::refresh()
{
    d->load();
    d->requestHeader();
    update();
}

void KisTouchBrushPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    // Wait for the panel's final size, so the header preview is drawn at full width.
    QTimer::singleShot(0, this, [this]() { refresh(); });
}

void KisTouchBrushPanel::hideEvent(QHideEvent *e)
{
    QWidget::hideEvent(e);
    // Rows for later are asked for again when they are on screen.
    d->queue.clear();
    d->showList(); // the next open starts at the list, as in ibis
}
