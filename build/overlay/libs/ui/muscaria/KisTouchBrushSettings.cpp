/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchBrushSettings.h"

#include <QBuffer>
#include <QButtonGroup>
#include <QDialog>
#include <QImageReader>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QDateTime>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <klocalizedstring.h>

#include <KoColor.h>
#include <KoFileDialog.h>
#include <kis_node.h>
#include <kis_paint_device.h>
#include <kis_painter.h>
#include <kis_selection.h>
#include <KisPaintOpPresetUpdateProxy.h>
#include <KisResourceModel.h>
#include <KisResourceTypes.h>
#include <KisResourceUserOperations.h>
#include <KisViewManager.h>
#include <kis_canvas_resource_provider.h>
#include <kis_paintop_box.h>
#include <kis_config.h>
#include <kis_paintop_preset.h>
#include <kis_paintop_settings.h>

#include "KisTouchBrushFiles.h"
#include "KisTouchBrushOptions.h"
#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int ROW = 44;
const int LABEL_W = 132;

QFont sized(QFont f, int px, bool bold = false)
{
    f.setPixelSize(px);
    f.setBold(bold);
    return f;
}

/// A row of equal, rounded choices: tabs, on/off, round/square.
class ChoiceRow : public QWidget
{
public:
    QStringList options;
    std::function<int()> current;
    std::function<void(int)> chosen;
    bool momentary {false}; // buttons: only show the press

    explicit ChoiceRow(QWidget *parent) : QWidget(parent) { setFixedHeight(ROW); }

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
        p.setFont(sized(font(), 15));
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

QWidget *labelled(const QString &text, QWidget *control, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    row->setFixedHeight(ROW);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(12, 0, 6, 0);
    l->setSpacing(4);
    QLabel *label = new QLabel(text, row);
    label->setFont(sized(label->font(), 17)); // V7b: as large as ibis's labels
    label->setStyleSheet("color: white;");
    label->setFixedWidth(LABEL_W);
    label->setWordWrap(true);
    l->addWidget(label);
    l->addWidget(control, 1);
    return row;
}

/// A name box sized for a finger (Qt's input dialog is desktop-sized). Empty: cancelled.
QString askName(QWidget *parent, const QString &title, const QString &suggestion)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setStyleSheet("QDialog { background: #46484d; }"
                      "QLabel { color: white; font-size: 18px; }"
                      "QLineEdit { background: #2c2e33; color: white; border: 1px solid #5b5d63;"
                      " border-radius: 6px; padding: 8px 10px; font-size: 18px; min-height: 30px; }"
                      "QPushButton { background: #5b5d63; color: white; border: none; border-radius: 8px;"
                      " font-size: 17px; min-height: 44px; min-width: 110px; }"
                      "QPushButton:default { background: #4859b5; }");
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(14);
    l->addWidget(new QLabel(title, &dlg));
    QLineEdit *edit = new QLineEdit(suggestion, &dlg);
    edit->selectAll();
    l->addWidget(edit);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), &dlg);
    QPushButton *ok = new QPushButton(i18n("Save"), &dlg);
    ok->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    l->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(edit, &QLineEdit::returnPressed, &dlg, &QDialog::accept);
    dlg.setMinimumWidth(qMin(460, parent ? parent->width() - 32 : 460));
    return dlg.exec() == QDialog::Accepted ? edit->text().trimmed() : QString();
}

/// The sheet for a brush from a picture: where the picture comes from, mono or colour,
/// and a name. Returns false when cancelled.
bool askPictureBrush(QWidget *parent, bool hasSelection, int *source, bool *colour, QString *name)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(i18n("Brush from a picture"));
    dlg.setStyleSheet("QDialog { background: #46484d; }"
                      "QLabel { color: white; font-size: 18px; }"
                      "QLabel#hint { color: #c8cad0; font-size: 15px; }"
                      "QLineEdit { background: #2c2e33; color: white; border: 1px solid #5b5d63;"
                      " border-radius: 6px; padding: 8px 10px; font-size: 18px; min-height: 30px; }"
                      "QPushButton { background: #5b5d63; color: white; border: none; border-radius: 8px;"
                      " font-size: 17px; min-height: 44px; min-width: 110px; padding: 0 10px; }"
                      "QPushButton:checked, QPushButton:default { background: #4859b5; }");
    QVBoxLayout *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(12);
    l->addWidget(new QLabel(i18n("Brush from a picture"), &dlg));
    auto pair = [&](const QString &a, const QString &b, int current) {
        QHBoxLayout *row = new QHBoxLayout;
        QButtonGroup *g = new QButtonGroup(&dlg);
        int i = 0;
        for (const QString &t : {a, b}) {
            QPushButton *btn = new QPushButton(t, &dlg);
            btn->setCheckable(true);
            btn->setChecked(i == current);
            g->addButton(btn, i++);
            row->addWidget(btn, 1);
        }
        l->addLayout(row);
        return g;
    };
    QButtonGroup *from = pair(i18n("A photo"), hasSelection ? i18n("The selection") : i18n("This layer"), 0);
    QButtonGroup *kind = pair(i18n("Brush colour"), i18n("Its own colours"), 0);
    QLabel *hint = new QLabel(i18n("Brush colour: dark parts paint in the colour you pick.\n"
                                   "Its own colours: the picture is stamped as it is."), &dlg);
    hint->setObjectName("hint");
    hint->setWordWrap(true);
    l->addWidget(hint);
    QLineEdit *edit = new QLineEdit(*name, &dlg);
    edit->selectAll();
    l->addWidget(edit);
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    QPushButton *cancel = new QPushButton(i18n("Cancel"), &dlg);
    QPushButton *ok = new QPushButton(i18n("Make"), &dlg);
    ok->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    l->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.setMinimumWidth(qMin(480, parent ? parent->width() - 32 : 480));
    if (dlg.exec() != QDialog::Accepted || edit->text().trimmed().isEmpty()) return false;
    *source = from->checkedId();
    *colour = kind->checkedId() == 1;
    *name = edit->text().trimmed();
    return true;
}

/// A picture made ready as a brush tip: at most 300 px, and for a mono tip a grey picture
/// where black paints (transparent parts become white, and the greys are stretched so the
/// lightest part paints nothing).
QImage tipFromPicture(QImage img, bool colour)
{
    if (img.isNull()) return img;
    if (qMax(img.width(), img.height()) > 300) img = img.scaled(300, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (colour) return img.convertToFormat(QImage::Format_ARGB32);
    QImage flat(img.size(), QImage::Format_ARGB32);
    flat.fill(Qt::white);
    {
        QPainter p(&flat);
        p.drawImage(0, 0, img);
    }
    QImage grey = flat.convertToFormat(QImage::Format_Grayscale8);
    int lo = 255, hi = 0;
    for (int y = 0; y < grey.height(); ++y) {
        const uchar *line = grey.constScanLine(y);
        for (int x = 0; x < grey.width(); ++x) { lo = qMin(lo, int(line[x])); hi = qMax(hi, int(line[x])); }
    }
    if (hi > lo) {
        for (int y = 0; y < grey.height(); ++y) {
            uchar *line = grey.scanLine(y);
            for (int x = 0; x < grey.width(); ++x) line[x] = uchar((line[x] - lo) * 255 / (hi - lo));
        }
    }
    return grey;
}

} // namespace

struct KisTouchBrushSettings::Private
{
    KisTouchBrushSettings *q {nullptr};
    KisViewManager *vm {nullptr};
    QVariantMap opts;
    QStackedWidget *pages {nullptr};
    ChoiceRow *tabs {nullptr};
    QLabel *notice {nullptr};
    QList<QWidget *> fullOnly; // hidden for engines without the simple options
    QList<QWidget *> outlineOnly; // shown for the two-colour outline brushes
    QWidget *ownRow {nullptr};    // Rename and Delete, for the brushes under Custom
    QList<QWidget *> repaint;  // everything showing a value
    KisResourceModel *patterns {nullptr};
    DragList *patternList {nullptr};
    int tab {0};

    KisPaintOpPresetSP preset() const { return vm->canvasResourceProvider()->currentPreset(); }
    bool full() const { return opts.value("full").toBool(); }
    qreal num(const QString &key) const { return opts.value(key).toDouble(); }

    void read()
    {
        KisPaintOpPresetSP p = preset();
        opts = p && p->settings() ? KisTouchBrushOptions::read(p->settings()) : QVariantMap();
    }
    void apply(const QString &key, const QVariant &value)
    {
        KisPaintOpPresetSP p = preset();
        if (!p || !p->settings()) return;
        KisTouchBrushOptions::write(p->settings(), key, value);
        p->setDirty(true);
        if (QPointer<KisPaintOpPresetUpdateProxy> proxy = p->updateProxy()) proxy->notifySettingsChanged();
        read();
        for (QWidget *w : repaint) w->update();
    }
    void refreshAll()
    {
        read();
        const bool f = full();
        for (QWidget *w : fullOnly) w->setVisible(f);
        const bool o = opts.value("outline").toInt() > 0;
        for (QWidget *w : outlineOnly) w->setVisible(o);
        notice->setVisible(!f && !o);
        KisPaintOpPresetSP p = preset();
        if (ownRow) ownRow->setVisible(p && KisTouchBrushFiles::isCustom(p->name()));
        tabs->setVisible(f);
        if (!f) pages->setCurrentIndex(0);
        for (QWidget *w : repaint) w->update();
    }

    /// A slider for one option key, with its own scale and label.
    TouchSlider *slider(const QString &key, qreal lo, qreal hi, std::function<QString(qreal)> format,
                        bool logScale = false, qreal stepBy = 0)
    {
        TouchSlider *s = new TouchSlider(q);
        s->setFixedHeight(ROW);
        s->value = [this, key]() { return num(key); };
        s->setValue = [this, key, lo, hi](qreal v) { apply(key, qBound(lo, v, hi)); };
        if (logScale) {
            s->toT = [lo, hi](qreal v) { return qLn(qMax(lo, v) / lo) / qLn(hi / lo); };
            s->fromT = [lo, hi](qreal t) { return lo * qPow(hi / lo, t); };
        } else {
            s->toT = [lo, hi](qreal v) { return (v - lo) / (hi - lo); };
            s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
        }
        const qreal by = stepBy > 0 ? stepBy : (hi - lo) / 100.0;
        s->step = [by, logScale](qreal v, int dir) { return logScale ? v * (dir > 0 ? 1.1 : 1 / 1.1) : v + dir * by; };
        s->format = format;
        s->released = [this]() { if (q->changed) q->changed(); };
        repaint << s;
        return s;
    }
    /// Shape → Picture: make a new brush (a copy of this one) with a tip from a photo or
    /// from the layer, and list it under Custom.
    void makeFromPicture()
    {
        KisPaintOpPresetSP p = preset();
        if (!p || !p->settings()) return;
        QWidget *win = q->window();
        KisSelectionSP selection = vm->selection();
        int source = 0;
        bool colour = false;
        QString label = p->name();
        label.remove(QRegularExpression("^[a-z]\\) "));
        label.remove(QRegularExpression("^My "));
        QString name = i18n("My %1", label);
        if (!askPictureBrush(win, selection, &source, &colour, &name)) return;

        QImage picture;
        if (source == 0) {
            KoFileDialog dialog(win, KoFileDialog::OpenFile, "MuscariaBrushPicture");
            dialog.setCaption(i18n("Pick a picture for the brush"));
            dialog.setMimeTypeFilters({"image/png", "image/jpeg", "image/webp", "image/gif", "image/bmp"});
            const QString file = dialog.filename();
            if (file.isEmpty()) return;
            QImageReader reader(file);
            reader.setAutoTransform(true);
            picture = reader.read();
        } else {
            KisNodeSP node = vm->activeNode();
            KisPaintDeviceSP dev = node ? node->projection() : KisPaintDeviceSP();
            if (dev) {
                QRect r = dev->exactBounds();
                if (selection) r &= selection->selectedExactRect();
                if (!r.isEmpty()) {
                    KisPaintDeviceSP part = new KisPaintDevice(dev->colorSpace());
                    if (selection) KisPainter::copyAreaOptimized(r.topLeft(), dev, part, r, selection);
                    else KisPainter::copyAreaOptimized(r.topLeft(), dev, part, r);
                    picture = part->convertToQImage(nullptr, r.x(), r.y(), r.width(), r.height());
                }
            }
        }
        if (picture.isNull()) {
            KisTouchBrushFiles::tell(win, i18n("That picture couldn't be read, or the layer is empty."));
            return;
        }
        const QImage tip = tipFromPicture(picture, colour);

        // The tip, saved as a brush resource.
        QString fileName = name;
        fileName.replace(QRegularExpression("[^A-Za-z0-9_-]+"), "_");
        fileName = "muscaria_custom_" + fileName + "_" + QString::number(QDateTime::currentMSecsSinceEpoch() % 1000000) + ".png";
        QByteArray bytes;
        {
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            tip.save(&buffer, "PNG");
        }
        QBuffer in(&bytes);
        in.open(QIODevice::ReadOnly);
        KisResourceModel brushes(ResourceType::Brushes);
        KoResourceSP brush = brushes.importResource(fileName, &in, false);
        if (!brush) {
            KisTouchBrushFiles::tell(win, i18n("The brush tip couldn't be saved."));
            return;
        }

        // The brush: this one, with the new tip at the size it has now.
        KisPaintOpPresetSP copy = p->clone().dynamicCast<KisPaintOpPreset>();
        const qreal size = qMax<qreal>(4, p->settings()->paintOpSize());
        const qreal scale = size / qMax(1, qMax(tip.width(), tip.height()));
        const QString definition = QString("<Brush type=\"png_brush\" filename=\"%1\" md5sum=\"%2\" scale=\"%3\" "
                                           "spacing=\"%4\" useAutoSpacing=\"0\" autoSpacingCoeff=\"1\" angle=\"0\" "
                                           "BrushVersion=\"2\" brushApplication=\"%5\"/>")
                .arg(brush->filename(), brush->md5Sum(), QString::number(scale), "0.3")
                .arg(colour ? 1 : 0);
        copy->settings()->setProperty("brush_definition", definition);
        copy->settings()->setProperty("requiredBrushFile", brush->filename());
        copy->settings()->setProperty("requiredBrushFilesList", brush->filename());
        copy->setName(name);
        copy->setFilename(name + copy->defaultFileExtension());
        if (!KisResourceUserOperations::addResourceWithUserInput(win, copy)) return;
        KisTouchBrushFiles::rememberCustom(copy->name());
        KisPaintopBox *box = vm->paintOpBox();
        QMetaObject::invokeMethod(box, "slotReloadPreset"); // the original keeps its settings
        box->resourceSelected(copy);
        refreshAll();
        if (q->brushChanged) q->brushChanged();
    }

    ChoiceRow *choice(const QStringList &options, std::function<int()> current, std::function<void(int)> chosen)
    {
        ChoiceRow *c = new ChoiceRow(q);
        c->options = options;
        c->current = current;
        c->chosen = [this, chosen](int i) {
            chosen(i);
            if (q->changed) q->changed();
        };
        repaint << c;
        return c;
    }
};

static QString percent(qreal v) { return QString::number(qRound(v * 100)) + "%"; }

KisTouchBrushSettings::KisTouchBrushSettings(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent), d(new Private)
{
    d->q = this;
    d->vm = viewManager;

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // ---- ‹ and the tabs
    QWidget *top = new QWidget(this);
    QHBoxLayout *topLayout = new QHBoxLayout(top);
    topLayout->setContentsMargins(8, 2, 8, 2);
    topLayout->setSpacing(6);
    ChoiceRow *backBtn = new ChoiceRow(top);
    backBtn->options = QStringList(i18n("‹ Brushes"));
    backBtn->momentary = true;
    backBtn->setFixedWidth(104);
    backBtn->chosen = [this](int) { if (back) back(); };
    topLayout->addWidget(backBtn, 0, Qt::AlignLeft);
    d->tabs = new ChoiceRow(top);
    d->tabs->options = QStringList() << i18n("Basic") << i18n("Shape") << i18n("Jitter") << i18n("Texture");
    d->tabs->current = [this]() { return d->tab; };
    d->tabs->chosen = [this](int i) {
        d->tab = i;
        d->pages->setCurrentIndex(i);
        d->tabs->update();
    };
    topLayout->addWidget(d->tabs, 1);
    layout->addWidget(top);

    d->pages = new QStackedWidget(this);
    auto page = [this]() {
        QWidget *w = new QWidget(d->pages);
        QVBoxLayout *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 2, 0, 0);
        l->setSpacing(0);
        d->pages->addWidget(w);
        return l;
    };

    // ---- Basic
    {
        QVBoxLayout *l = page();
        d->notice = new QLabel(this);
        d->notice->setWordWrap(true);
        d->notice->setFont(sized(d->notice->font(), 15));
        d->notice->setStyleSheet("color: white; padding: 14px;");
        d->notice->setText(i18n("This kind of brush keeps its settings in Krita's full editor. "
                                "Size and opacity are below; tap More… for the rest."));
        l->addWidget(d->notice);
        QWidget *rows[] = {
            labelled(i18n("Start taper"), d->slider("taper", 0, 400, [](qreal v) -> QString {
                return v < 1 ? i18n("off") : QString::number(qRound(v));
            }, false, 5), this),
            labelled(i18n("Pressure → size"), d->slider("sizePressure", 0, 1, percent), this),
            labelled(i18n("Pressure → opacity"), d->slider("opacityPressure", 0, 1, percent), this),
            labelled(i18n("Thinner when fast"), d->slider("speedSize", 0, 1, percent), this),
            labelled(i18n("Fainter when fast"), d->slider("speedOpacity", 0, 1, percent), this),
        };
        for (QWidget *r : rows) {
            l->addWidget(r);
            d->fullOnly << r;
        }
        // The outline brushes: body and outline in one stroke.
        QWidget *outlineRows[] = {
            labelled(i18n("Outline"), d->choice({i18n("Round body"), i18n("Only outline")},
                [this]() { return d->opts.value("outline").toInt() == 2 ? 1 : 0; },
                [this](int i) { d->apply("outline", i + 1); }), this),
            labelled(i18n("Outline width"), d->slider("outlineWidth", 0.02, 0.6, percent), this),
            labelled(i18n("Outline colour"), d->choice({i18n("Black"), i18n("White"), i18n("Current")},
                [this]() {
                    const QString c = d->opts.value("outlineColor").toString().toLower();
                    return c == "#000000" ? 0 : c == "#ffffff" ? 1 : 2;
                },
                [this](int i) {
                    QString c = i == 0 ? "#000000" : "#ffffff";
                    if (i == 2) {
                        // Take the colour picked now; the body then uses the next colour picked.
                        c = d->vm->canvasResourceProvider()->fgColor().toQColor().name();
                    }
                    d->apply("outlineColor", c);
                }), this),
        };
        for (QWidget *r : outlineRows) {
            l->addWidget(r);
            d->outlineOnly << r;
        }
        l->addStretch(1);
    }

    // ---- Shape
    {
        QVBoxLayout *l = page();
        l->addWidget(labelled(i18n("Tip"), d->choice({i18n("Round"), i18n("Square"), i18n("Picture")},
            [this]() { return d->opts.value("tip").toInt(); },
            [this](int i) {
                if (i < 2) d->apply("tip", i);
                else QTimer::singleShot(0, this, [this]() { d->makeFromPicture(); });
            }), this));
        l->addWidget(labelled(i18n("Hardness"), d->slider("hardness", 0, 1, percent), this));
        l->addWidget(labelled(i18n("Roundness"), d->slider("roundness", 0.05, 1, percent), this));
        l->addWidget(labelled(i18n("Angle"), d->slider("angle", 0, 180, [](qreal v) -> QString {
            return QString::number(qRound(v)) + "°";
        }, false, 5), this));
        l->addWidget(labelled(i18n("Spacing"), d->slider("spacing", 0.01, 2, percent, true), this));
        l->addWidget(labelled(i18n("Follow stroke"), d->choice({i18n("Off"), i18n("On")},
            [this]() { return d->opts.value("followStroke").toBool() ? 1 : 0; },
            [this](int i) { d->apply("followStroke", i == 1); }), this));
        l->addStretch(1);
    }

    // ---- Jitter
    {
        QVBoxLayout *l = page();
        l->addWidget(labelled(i18n("Scatter"), d->slider("scatter", 0, 1, percent), this));
        l->addWidget(labelled(i18n("Size"), d->slider("sizeJitter", 0, 1, percent), this));
        l->addWidget(labelled(i18n("Opacity"), d->slider("opacityJitter", 0, 1, percent), this));
        l->addWidget(labelled(i18n("Angle"), d->slider("angleJitter", 0, 1, [](qreal v) -> QString {
            return QString::number(qRound(v * 360)) + "°";
        }), this));
        l->addStretch(1);
    }

    // ---- Texture
    {
        QVBoxLayout *l = page();
        l->addWidget(labelled(i18n("Texture"), d->choice({i18n("Off"), i18n("On")},
            [this]() { return d->opts.value("texture").toBool() ? 1 : 0; },
            [this](int i) {
                // Turning it on with no pattern yet: take the first one.
                if (i == 1 && d->opts.value("textureMd5").toString().isEmpty() && d->patterns->rowCount() > 0) {
                    d->apply("textureMd5", d->patterns->index(0, 0).data(Qt::UserRole + KisAbstractResourceModel::MD5));
                } else {
                    d->apply("texture", i == 1);
                }
            }), this));
        l->addWidget(labelled(i18n("Scale"), d->slider("textureScale", 0.1, 4, percent, true), this));
        l->addWidget(labelled(i18n("Strength"), d->slider("textureStrength", 0, 1, percent), this));

        d->patterns = new KisResourceModel(ResourceType::Patterns, this);
        d->patternList = new DragList(this);
        d->patternList->background = QColor(0x3b, 0x3d, 0x42);
        d->patternList->count = [this]() { return d->patterns->rowCount(); };
        d->patternList->rowHeight = []() { return 48; };
        d->patternList->paintRow = [this](QPainter &p, int row, const QRectF &r, bool pressed) {
            const QModelIndex idx = d->patterns->index(row, 0);
            const bool current = d->opts.value("texture").toBool()
                    && idx.data(Qt::UserRole + KisAbstractResourceModel::MD5).toString() == d->opts.value("textureMd5").toString();
            if (current || pressed) p.fillRect(r, current ? ACCENT : OPEN_BG);
            const QImage thumb = idx.data(Qt::UserRole + KisAbstractResourceModel::Thumbnail).value<QImage>();
            const QRectF pic(r.left() + 12, r.top() + 5, 38, 38);
            if (!thumb.isNull()) p.drawImage(pic, thumb);
            p.setPen(Qt::white);
            p.setFont(sized(p.font(), 15));
            // "02b_rough-canvas.png" -> "rough canvas"
            QString name = idx.data(Qt::UserRole + KisAbstractResourceModel::Name).toString();
            name.remove(QRegularExpression("\\.(png|jpe?g|pat|bmp|gif)$", QRegularExpression::CaseInsensitiveOption));
            name.remove(QRegularExpression("^\\d+[a-z]?_"));
            name.replace('_', ' ').replace('-', ' ');
            p.drawText(r.adjusted(62, 0, -10, 0), Qt::AlignVCenter | Qt::AlignLeft,
                       p.fontMetrics().elidedText(name, Qt::ElideRight, int(r.width() - 72)));
        };
        d->patternList->tapped = [this](int row, const QPointF &) {
            d->apply("textureMd5", d->patterns->index(row, 0).data(Qt::UserRole + KisAbstractResourceModel::MD5));
            if (changed) changed();
        };
        d->repaint << d->patternList;
        l->addWidget(d->patternList, 1);
    }
    layout->addWidget(d->pages, 1);

    // ---- Reset, Save, Save as new, More settings
    ChoiceRow *buttons = new ChoiceRow(this);
    buttons->momentary = true;
    buttons->options = QStringList() << i18n("Reset") << i18n("Save") << i18n("Save as new") << i18n("More…");
    buttons->chosen = [this](int i) {
        KisPaintOpPresetSP p = d->preset();
        if (!p) return;
        KisPaintopBox *box = d->vm->paintOpBox();
        if (i == 0) {
            QMetaObject::invokeMethod(box, "slotReloadPreset");
        } else if (i == 1) {
            if (KisResourceUserOperations::updateResourceWithUserInput(window(), p)) p->setDirty(false);
        } else if (i == 2) {
            QString label = p->name();
            label.remove(QRegularExpression("^[a-z]\\) "));
            const QString name = askName(window(), i18n("Name the new brush"), i18n("%1 copy", label));
            if (name.isEmpty()) return;
            KisPaintOpPresetSP copy = p->clone().dynamicCast<KisPaintOpPreset>();
            copy->setName(name);
            copy->setFilename(name + copy->defaultFileExtension());
            if (!KisResourceUserOperations::addResourceWithUserInput(window(), copy)) return;
            KisTouchBrushFiles::rememberCustom(copy->name());
            QMetaObject::invokeMethod(box, "slotReloadPreset"); // the original keeps its settings
            box->resourceSelected(copy);
        } else {
            if (moreSettings) moreSettings();
            return;
        }
        d->refreshAll();
        if (brushChanged) brushChanged();
    };
    // ---- Rename and Delete, for your own brushes (the ones under Custom)
    ChoiceRow *own = new ChoiceRow(this);
    own->momentary = true;
    own->options = QStringList() << i18n("Rename") << i18n("Delete");
    own->chosen = [this](int i) {
        KisPaintOpPresetSP p = d->preset();
        if (!p) return;
        KisResourceModel model(ResourceType::PaintOpPresets);
        const QString oldName = p->name();
        if (i == 0) {
            const QString name = askName(window(), i18n("Rename the brush"), oldName);
            if (name.isEmpty() || name == oldName) return;
            if (!model.renameResource(p, name)) return;
            // The Custom list goes by name: keep the old name while another brush has it.
            if (model.resourcesForName(oldName).isEmpty()) KisTouchBrushFiles::renameCustom(oldName, name);
            else KisTouchBrushFiles::rememberCustom(name);
        } else {
            if (!KisTouchBrushFiles::confirm(window(), i18n("Delete the brush \"%1\"?", oldName), i18n("Delete"))) return;
            const QModelIndex idx = model.indexForResource(p);
            if (!idx.isValid() || !model.setResourceInactive(idx)) return;
            if (KisResourceModel(ResourceType::PaintOpPresets).resourcesForName(oldName).isEmpty()) {
                KisTouchBrushFiles::forgetCustom(oldName);
            }
            // Carry on with the first brush of ours, as a fresh start would.
            KisResourceModel all(ResourceType::PaintOpPresets);
            const QVector<KoResourceSP> pen = all.resourcesForName("G-Pen");
            KoResourceSP next = !pen.isEmpty() ? pen.first() : (all.rowCount() ? all.resourceForIndex(all.index(0, 0)) : KoResourceSP());
            if (next) d->vm->paintOpBox()->resourceSelected(next);
            d->refreshAll();
            if (brushChanged) brushChanged();
            if (back) back();
            return;
        }
        d->refreshAll();
        if (brushChanged) brushChanged();
    };
    d->ownRow = new QWidget(this);
    QHBoxLayout *ol = new QHBoxLayout(d->ownRow);
    ol->setContentsMargins(8, 0, 8, 6);
    ol->addWidget(own);
    layout->addWidget(d->ownRow);
    d->ownRow->hide();

    QWidget *buttonRow = new QWidget(this);
    QHBoxLayout *bl = new QHBoxLayout(buttonRow);
    bl->setContentsMargins(8, 0, 8, 0);
    bl->addWidget(buttons);
    layout->addWidget(buttonRow);
}

KisTouchBrushSettings::~KisTouchBrushSettings()
{
    delete d;
}

void KisTouchBrushSettings::reload()
{
    d->refreshAll();
}
