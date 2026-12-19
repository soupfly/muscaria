/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchText.h"

#include <QDir>
#include <QDirIterator>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <klocalizedstring.h>

#include <KoCanvasBase.h>
#include <KoColor.h>
#include <KoProperties.h>
#include <KoResourcePaths.h>
#include <KoSelectedShapesProxy.h>
#include <KoSelection.h>
#include <KoShapeController.h>
#include <KoShapeControllerBase.h>
#include <KoShapeFactoryBase.h>
#include <KoShapeRegistry.h>
#include <KoSvgTextShape.h>
#include <KoToolManager.h>
#include <kundo2command.h>

#include <KisViewManager.h>
#include <canvas/kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_image.h>
#include <kis_selection.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const char *CANCEL_STYLE =
    "QPushButton { background: #5b5d63; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #4b4d53; }";
const char *ADD_STYLE =
    "QPushButton { background: #4859b5; color: #ffffff; font-size: 16px; border: none; border-radius: 6px; padding: 9px 18px; }"
    "QPushButton:pressed { background: #3a4891; }";

struct FontChoice {
    QString family; // as fontconfig and Qt know it
    QString label;
};

/// The fonts in build/overlay/packaging/android/apk/assets/fonts/muscaria, then the
/// phone's own sans serif.
QList<FontChoice> fontChoices()
{
    return {
        {"Comic Neue", i18n("Comic")},
        {"Bangers", i18n("Shout")},
        {"Patrick Hand", i18n("Hand")},
        {"Caveat", i18n("Script")},
        {"Fredoka", i18n("Round")},
        {"Anton", i18n("Tall")},
        {"Lora", i18n("Book")},
        {"sans-serif", i18n("Plain")},
    };
}

/// Lets Qt draw the previews in the bundled fonts too (Krita's text itself goes through
/// fontconfig, which finds them through etc/fonts/conf.d/60-muscaria-fonts.conf).
void registerBundledFonts()
{
    static bool done = false;
    if (done) return;
    done = true;
    const QString dir = KoResourcePaths::getApplicationRoot() + "/share/fonts/muscaria";
    QDirIterator it(dir, {"*.ttf", "*.otf"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFontDatabase::addApplicationFont(it.next());
    }
}

QString escaped(const QString &s)
{
    return s.toHtmlEscaped();
}

/// Font picker: a row of tiles, each showing "Aa" in its font.
class FontRow : public QWidget
{
public:
    int current {0};
    std::function<void()> changed;

    explicit FontRow(QWidget *parent) : QWidget(parent) { setFixedHeight(128); }

protected:
    QRectF tileRect(int i) const
    {
        const int cols = 4;
        const qreal w = width() / qreal(cols);
        return QRectF((i % cols) * w + 3, (i / cols) * 64 + 2, w - 6, 60);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QList<FontChoice> fonts = fontChoices();
        for (int i = 0; i < fonts.size(); ++i) {
            const QRectF r = tileRect(i);
            p.setPen(Qt::NoPen);
            p.setBrush(i == current ? QColor(0x48, 0x59, 0xb5) : QColor(0x5b, 0x5d, 0x63));
            p.drawRoundedRect(r, 6, 6);
            QFont f(fonts[i].family == "sans-serif" ? font().family() : fonts[i].family);
            f.setPixelSize(24);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(r.adjusted(0, 2, 0, -20), Qt::AlignCenter, "Aa");
            QFont small = font();
            small.setPixelSize(12);
            p.setFont(small);
            p.drawText(r.adjusted(0, 36, 0, -2), Qt::AlignCenter, fonts[i].label);
        }
    }
    void mousePressEvent(QMouseEvent *e) override { e->accept(); }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        e->accept();
        if (e->button() != Qt::LeftButton) return;
        for (int i = 0; i < fontChoices().size(); ++i) {
            if (tileRect(i).contains(e->pos())) {
                current = i;
                update();
                if (changed) changed();
                return;
            }
        }
    }
};

} // namespace

struct KisTouchTextPanel::Private
{
    KisViewManager *vm {nullptr};
    QPlainTextEdit *edit {nullptr};
    FontRow *fonts {nullptr};
    PaintedWidget *preview {nullptr};
    qreal size {8};      // percent of the canvas's shorter side
    qreal outline {0};   // percent of the text size
    bool vertical {false};
    QPushButton *directionBtn {nullptr};

    QString text() const
    {
        const QString t = edit->toPlainText().trimmed();
        return t.isEmpty() ? i18n("Text") : t;
    }

    void addText()
    {
        KisImageSP image = vm->image().toStrongRef();
        KisCanvas2 *canvas = vm->canvasBase();
        KoShapeFactoryBase *factory = KoShapeRegistry::instance()->value("KoSvgTextShapeID");
        if (!image || !canvas || !factory) return;

        // Sizes in points: shapes live in document coordinates.
        const QRectF docBounds = image->pixelToDocument(QRectF(image->bounds()));
        const qreal fontPt = qMax(1.0, qMin(docBounds.width(), docBounds.height()) * size / 100.0);
        const QColor ink = vm->canvasResourceProvider()->fgColor().toQColor();
        const QColor halo = ink.lightness() > 128 ? Qt::black : Qt::white;
        const FontChoice font = fontChoices().value(fonts->current);

        QString style = QString("font-family:'%1';font-size:%2;fill:%3;text-anchor:middle;white-space:pre-wrap;")
                            .arg(font.family)
                            .arg(fontPt, 0, 'f', 2)
                            .arg(ink.name());
        if (vertical) style += "writing-mode:vertical-rl;text-orientation:upright;";
        if (outline > 0) {
            style += QString("stroke:%1;stroke-width:%2;stroke-linejoin:round;paint-order:stroke;")
                         .arg(halo.name())
                         .arg(fontPt * outline / 100.0 * 2, 0, 'f', 2);
        }
        const QString svg = QString("<text style=\"%1\">%2</text>").arg(style, escaped(text()));

        // In the middle of the selection, or of the canvas.
        QRectF area = docBounds;
        if (KisSelectionSP sel = image->globalSelection()) {
            const QRect r = sel->selectedExactRect();
            if (!r.isEmpty()) area = image->pixelToDocument(QRectF(r));
        }
        const int lines = text().count('\n') + 1;
        QPointF origin = area.center();
        if (!vertical) origin.ry() += fontPt * 0.35 - (lines - 1) * fontPt * 0.6;

        KoProperties *params = new KoProperties();
        params->setProperty("svgText", svg);
        params->setProperty("defs", QString("<defs/>"));
        params->setProperty("shapeRect", QVariant(docBounds));
        params->setProperty("origin", QVariant(origin));
        KoSvgTextShape *shape = dynamic_cast<KoSvgTextShape *>(
            factory->createShape(params, canvas->shapeController()->resourceManager()));
        delete params;
        if (!shape) return;

        KUndo2Command *command = new KUndo2Command(kundo2_i18n("Add text"));
        KoShapeContainer *parent =
            canvas->shapeController()->documentBase()->createParentForShapes({shape}, false, command);
        canvas->shapeController()->addShape(shape, parent, command);
        canvas->addCommand(command);

        // Select it with the move tool, so a drag puts it in place.
        QPointer<KisCanvas2> guard(canvas);
        QTimer::singleShot(200, vm, [guard, shape]() {
            if (!guard) return;
            KoSelection *selection = guard->selectedShapesProxy()->selection();
            if (selection) {
                selection->deselectAll();
                selection->select(shape);
            }
            KoToolManager::instance()->switchToolRequested("InteractionTool");
        });
    }
};

KisTouchTextPanel::KisTouchTextPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private)
{
    d->vm = viewManager;
    registerBundledFonts();

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    d->edit = new QPlainTextEdit(this);
    d->edit->setPlaceholderText(i18n("Type your text here"));
    d->edit->setFixedHeight(84);
    d->edit->setStyleSheet("QPlainTextEdit { background: #ffffff; color: #1d1e21; font-size: 18px; border-radius: 6px; padding: 4px; }");
    layout->addWidget(d->edit);

    d->preview = new PaintedWidget(this);
    d->preview->setFixedHeight(96);
    d->preview->painter = [this](QPainter &p, const QRect &r) {
        // Light grey, so a white or a black outline both show.
        p.fillRect(r, QColor(0xd9, 0xdb, 0xdf));
        const FontChoice font = fontChoices().value(d->fonts->current);
        QFont f(font.family == "sans-serif" ? this->font().family() : font.family);
        f.setPixelSize(qBound(14, int(d->size * 5), 60));
        p.setFont(f);
        const QColor ink = d->vm->canvasResourceProvider()->fgColor().toQColor();
        QString t = d->text().split('\n').first();
        if (d->vertical) {
            QStringList chars;
            for (const QChar &c : t.left(4)) chars << QString(c);
            t = chars.join('\n');
        }
        QPainterPath path;
        const QFontMetricsF fm(f);
        const QStringList lines = t.split('\n');
        qreal y = r.center().y() - fm.height() * lines.size() / 2 + fm.ascent();
        for (const QString &line : lines) {
            path.addText(r.center().x() - fm.horizontalAdvance(line) / 2, y, f, line);
            y += fm.height();
        }
        if (d->outline > 0) {
            const QColor halo = ink.lightness() > 128 ? Qt::black : Qt::white;
            p.setPen(QPen(halo, f.pixelSize() * d->outline / 100.0 * 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(path);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPath(path);
    };
    layout->addWidget(d->preview);
    connect(d->edit, &QPlainTextEdit::textChanged, d->preview, QOverload<>::of(&QWidget::update));

    d->fonts = new FontRow(this);
    d->fonts->changed = [this]() { d->preview->update(); };
    layout->addWidget(d->fonts);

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
            d->preview->update();
        };
        s->toT = [lo, hi](qreal v) { return (v - lo) / (hi - lo); };
        s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
        s->step = [stepBy](qreal v, int dir) { return v + dir * stepBy; };
        s->format = [](qreal v) { return QString::number(qRound(v)); };
        row->addWidget(label);
        row->addWidget(s, 1);
        layout->addWidget(rowW);
    };
    addSlider(i18n("Size"), &d->size, 2, 30, 1);
    addSlider(i18n("Outline"), &d->outline, 0, 20, 1);

    QHBoxLayout *buttons = new QHBoxLayout();
    d->directionBtn = new QPushButton(i18n("Across"), this);
    d->directionBtn->setStyleSheet(CANCEL_STYLE);
    connect(d->directionBtn, &QPushButton::clicked, this, [this]() {
        d->vertical = !d->vertical;
        d->directionBtn->setText(d->vertical ? i18n("Down") : i18n("Across"));
        d->preview->update();
    });
    buttons->addWidget(d->directionBtn);
    QPushButton *editBtn = new QPushButton(i18n("Edit text"), this);
    editBtn->setStyleSheet(CANCEL_STYLE);
    connect(editBtn, &QPushButton::clicked, this, [this]() {
        // Krita's own text tool: tap a text on the canvas to change it.
        KoToolManager::instance()->switchToolRequested("SvgTextTool");
        if (closePanel) closePanel();
    });
    buttons->addWidget(editBtn);
    buttons->addStretch(1);
    QPushButton *add = new QPushButton(i18n("Add"), this);
    add->setStyleSheet(ADD_STYLE);
    connect(add, &QPushButton::clicked, this, [this]() {
        d->addText();
        d->edit->clear();
        if (closePanel) closePanel();
    });
    buttons->addWidget(add);
    layout->addLayout(buttons);

    QLabel *note = new QLabel(i18n("Uses the current colour. After adding, drag the text into place."), this);
    note->setWordWrap(true);
    note->setStyleSheet("color: #d3d5da; font-size: 12px;");
    layout->addWidget(note);
}

KisTouchTextPanel::~KisTouchTextPanel()
{
    delete d;
}

void KisTouchTextPanel::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    d->preview->update();
}
