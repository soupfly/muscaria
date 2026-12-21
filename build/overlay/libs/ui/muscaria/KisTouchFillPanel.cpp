/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "KisTouchFillPanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <KConfigGroup>
#include <KSharedConfig>
#include <klocalizedstring.h>

#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>
#include <KoPattern.h>
#include <KoToolBase.h>
#include <KoToolManager.h>
#include <KisResourceModel.h>
#include <KisResourceTypes.h>
#include <KisViewManager.h>
#include <kis_canvas2.h>
#include <kis_canvas_resource_provider.h>
#include <kis_config.h>

#include "KisTouchWidgets.h"

using namespace MuscariaTouch;

namespace {

const int ROW = 44;
const int LABEL_W = 132;

// Krita's own names for the settings' values.
const QString INSIDE_LINES = "allRegionsExceptFilledWithSpecificColor";
const QString EVERYTHING = "allRegions";

QFont sized(QFont f, int px)
{
    f.setPixelSize(px);
    return f;
}

QWidget *labelled(const QString &text, QWidget *control, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    row->setFixedHeight(ROW);
    QHBoxLayout *l = new QHBoxLayout(row);
    l->setContentsMargins(12, 0, 6, 0);
    l->setSpacing(4);
    QLabel *label = new QLabel(text, row);
    label->setFont(sized(label->font(), 17));
    label->setStyleSheet("color: white;");
    label->setFixedWidth(LABEL_W);
    label->setWordWrap(true);
    l->addWidget(label);
    l->addWidget(control, 1);
    return row;
}

KConfigGroup groupFor(KisTouchFillPanel::Tool tool)
{
    return KSharedConfig::openConfig()->group(KisTouchFillPanel::toolId(tool));
}

QString blackXml()
{
    return KoColor(Qt::black, KoColorSpaceRegistry::instance()->rgb8()).toXML();
}

/// Muscaria's starting settings for one tool. The fill and lasso tools name some keys
/// differently.
void writeDefaults(KisTouchFillPanel::Tool tool)
{
    KConfigGroup g = groupFor(tool);
    const bool lasso = tool != KisTouchFillPanel::Fill;
    g.writeEntry("fillWith", "foregroundColor");
    g.writeEntry("useCustomBlendingOptions", true);
    g.writeEntry("customOpacity", 100);
    g.writeEntry("customCompositeOp", COMPOSITE_OVER);
    g.writeEntry("muscariaBlend", COMPOSITE_OVER);
    g.writeEntry("antiAlias", true);
    g.writeEntry("stopGrowingAtDarkestPixel", true);
    g.writeEntry("colorLabels", QString::number(KisTouchFillPanel::lineArtLabel()));
    g.writeEntry("useActiveLayer", false);
    g.writeEntry("useSelectionAsBoundary", true);
    if (lasso) {
        g.writeEntry("enclosingMethod", "lasso");
        g.writeEntry("regionSelectionMethod", INSIDE_LINES);
        g.writeEntry("muscariaRegions", INSIDE_LINES);
        g.writeEntry("regionSelectionColor", blackXml());
        g.writeEntry("regionSelectionInvert", false);
        g.writeEntry("regionSelectionIncludeContourRegions", false);
        g.writeEntry("reference", "allLayers");
        g.writeEntry("fillThreshold", 20);
        g.writeEntry("expand", 2);
        g.writeEntry("closeGapAmount", 0);
    } else {
        g.writeEntry("whatToFill", "fillContiguousRegion");
        g.writeEntry("contiguousFillMode", "floodFill");
        g.writeEntry("sampleLayersMode", "allLayers");
        g.writeEntry("thresholdAmount", 20);
        g.writeEntry("growSelection", 2);
        g.writeEntry("closeGapAmount", 3);
        g.writeEntry("featherAmount", 0);
        g.writeEntry("continuousFillMode", "fillSimilarRegions");
    }
    g.sync();
}

/// The lasso tool set to erase everything inside the loop, or back to filling.
void setLassoErase(bool erase)
{
    KConfigGroup g = groupFor(KisTouchFillPanel::LassoFill);
    const bool erasing = KisTouchFillPanel::lassoErases();
    if (erase && !erasing) {
        g.writeEntry("muscariaBlend", g.readEntry("customCompositeOp", COMPOSITE_OVER));
        g.writeEntry("muscariaRegions", g.readEntry("regionSelectionMethod", INSIDE_LINES));
        g.writeEntry("useCustomBlendingOptions", true);
        g.writeEntry("customCompositeOp", COMPOSITE_ERASE);
        g.writeEntry("regionSelectionMethod", EVERYTHING);
        g.writeEntry("regionSelectionIncludeContourRegions", true);
    } else if (!erase && erasing) {
        g.writeEntry("customCompositeOp", g.readEntry("muscariaBlend", COMPOSITE_OVER));
        const QString regions = g.readEntry("muscariaRegions", INSIDE_LINES);
        g.writeEntry("regionSelectionMethod", regions);
        g.writeEntry("regionSelectionIncludeContourRegions", regions == EVERYTHING);
    }
}

} // namespace

struct KisTouchFillPanel::Private
{
    KisTouchFillPanel *q;
    KisViewManager *vm;
    Tool tool {Fill};
    int tab {0};
    ChoiceRow *tabs {nullptr};
    QStackedWidget *pages {nullptr};
    QList<QWidget *> repaint;
    QWidget *patternBox {nullptr};
    KisResourceModel *patterns {nullptr};

    bool lasso() const { return tool != Fill; }
    KConfigGroup group() const { return groupFor(tool); }
    QString str(const QString &key, const QString &def) const { return group().readEntry(key, def); }
    int num(const QString &key, int def) const { return group().readEntry(key, def); }
    bool flag(const QString &key, bool def) const { return group().readEntry(key, def); }

    template <typename T>
    void write(const QString &key, const T &value)
    {
        KConfigGroup g = group();
        g.writeEntry(key, value);
        changed();
    }

    /// The tool reads its settings again (patch 0014), and the panel redraws.
    void changed()
    {
        group().sync();
        if (KisCanvas2 *canvas = vm->canvasBase()) {
            if (KoToolBase *t = KoToolManager::instance()->toolById(canvas, toolId(tool))) {
                QMetaObject::invokeMethod(t, "muscariaReloadConfiguration");
            }
        }
        refresh();
    }

    void refresh()
    {
        pages->setCurrentIndex((lasso() ? 2 : 0) + tab);
        if (patternBox) patternBox->setVisible(!lasso() && str("fillWith", "") == "pattern");
        for (QWidget *w : repaint) w->update();
    }

    ChoiceRow *choice(const QStringList &options, std::function<int()> current, std::function<void(int)> chosen)
    {
        ChoiceRow *c = new ChoiceRow(q);
        c->options = options;
        c->current = current;
        c->chosen = chosen;
        repaint << c;
        return c;
    }

    TouchSlider *slider(const QString &key, int lo, int hi, int def, const QString &unit)
    {
        TouchSlider *s = new TouchSlider(q);
        s->setFixedHeight(ROW);
        s->value = [this, key, def]() { return qreal(num(key, def)); };
        s->setValue = [this, key, lo, hi](qreal v) {
            KConfigGroup g = group();
            g.writeEntry(key, qBound(lo, qRound(v), hi));
            for (QWidget *w : repaint) w->update();
        };
        s->toT = [lo, hi](qreal v) { return (v - lo) / qreal(hi - lo); };
        s->fromT = [lo, hi](qreal t) { return lo + t * (hi - lo); };
        s->step = [](qreal v, int dir) { return v + dir; };
        // -> QString: Krita builds with QStringBuilder, and a deduced type would keep
        // references to temporaries that are gone by the time the text is drawn.
        s->format = [unit](qreal v) -> QString { return QString::number(qRound(v)) + unit; };
        s->released = [this]() { changed(); };
        repaint << s;
        return s;
    }

    /// Opacity of the fill; a fill now has its own, not the brush's.
    TouchSlider *opacitySlider()
    {
        TouchSlider *s = slider("customOpacity", 0, 100, 100, "%");
        s->checker = true;
        auto released = s->released;
        s->released = [this, released]() {
            KConfigGroup g = group();
            g.writeEntry("useCustomBlendingOptions", true);
            released();
        };
        return s;
    }

    ChoiceRow *blendRow()
    {
        static const QStringList ids = {COMPOSITE_OVER, COMPOSITE_MULT, COMPOSITE_SCREEN, COMPOSITE_OVERLAY};
        return choice({i18n("Normal"), i18n("Multiply"), i18n("Screen"), i18n("Overlay")},
            [this]() {
                const QString op = str("customCompositeOp", COMPOSITE_OVER);
                return op == COMPOSITE_ERASE ? ids.indexOf(str("muscariaBlend", COMPOSITE_OVER)) : ids.indexOf(op);
            },
            [this](int i) {
                KConfigGroup g = group();
                g.writeEntry("useCustomBlendingOptions", true);
                g.writeEntry("muscariaBlend", ids[i]);
                // While erasing, the blend mode waits for Colour or Pattern.
                if (g.readEntry("customCompositeOp", COMPOSITE_OVER) != COMPOSITE_ERASE) {
                    g.writeEntry("customCompositeOp", ids[i]);
                }
                changed();
            });
    }

    ChoiceRow *referenceRow()
    {
        const QString key = lasso() ? "reference" : "sampleLayersMode";
        static const QStringList values = {"allLayers", "currentLayer", "colorLabeledLayers"};
        return choice({i18n("Canvas"), i18n("This layer"), i18n("Line art")},
            [this, key]() { return qMax(0, values.indexOf(str(key, "allLayers"))); },
            [this, key](int i) {
                KConfigGroup g = group();
                g.writeEntry(key, values[i]);
                g.writeEntry("colorLabels", QString::number(lineArtLabel()));
                g.writeEntry("useActiveLayer", false);
                changed();
            });
    }

    ChoiceRow *onOff(const QString &key, bool def)
    {
        return choice({i18n("Off"), i18n("On")},
            [this, key, def]() { return flag(key, def) ? 1 : 0; },
            [this, key](int i) { write(key, i == 1); });
    }

    ChoiceRow *resetRow()
    {
        ChoiceRow *r = choice({i18n("Reset")}, nullptr, [this](int) {
            const bool erasing = tool == LassoEraser;
            writeDefaults(tool);
            if (erasing) setLassoErase(true);
            changed();
        });
        r->momentary = true;
        return r;
    }

    QVBoxLayout *page()
    {
        QWidget *w = new QWidget(pages);
        QVBoxLayout *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 2, 0, 0);
        l->setSpacing(0);
        pages->addWidget(w);
        return l;
    }

    void buildPatternList(QVBoxLayout *l)
    {
        patterns = new KisResourceModel(ResourceType::Patterns, q);
        DragList *list = new DragList(q);
        list->background = QColor(0x3b, 0x3d, 0x42);
        list->count = [this]() { return patterns->rowCount(); };
        list->rowHeight = []() { return 48; };
        list->paintRow = [this](QPainter &p, int row, const QRectF &r, bool pressed) {
            const QModelIndex idx = patterns->index(row, 0);
            KoPatternSP now = vm->canvasResourceProvider()->currentPattern();
            const bool current = now && idx.data(Qt::UserRole + KisAbstractResourceModel::MD5).toString() == now->md5Sum();
            if (current || pressed) p.fillRect(r, current ? ACCENT : OPEN_BG);
            const QImage thumb = idx.data(Qt::UserRole + KisAbstractResourceModel::Thumbnail).value<QImage>();
            if (!thumb.isNull()) p.drawImage(QRectF(r.left() + 12, r.top() + 5, 38, 38), thumb);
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
        list->tapped = [this](int row, const QPointF &) {
            KoResourceSP res = patterns->resourceForIndex(patterns->index(row, 0));
            if (res) vm->canvasResourceProvider()->slotPatternActivated(res);
            refresh();
        };
        repaint << list;
        patternBox = list;
        l->addWidget(list, 1);
    }
};

KisTouchFillPanel::KisTouchFillPanel(KisViewManager *viewManager, QWidget *parent)
    : QWidget(parent)
    , d(new Private{this, viewManager})
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    d->tabs = new ChoiceRow(this);
    d->tabs->options = QStringList() << i18n("‹ Tools") << i18n("Basic") << i18n("More");
    d->tabs->current = [this]() { return d->tab + 1; };
    d->tabs->chosen = [this](int i) {
        if (i == 0) {
            if (back) back();
            return;
        }
        d->tab = i - 1;
        d->refresh();
    };
    d->repaint << d->tabs;
    QWidget *tabRow = new QWidget(this);
    QHBoxLayout *tl = new QHBoxLayout(tabRow);
    tl->setContentsMargins(8, 0, 8, 0);
    tl->addWidget(d->tabs);
    layout->addWidget(tabRow);

    d->pages = new QStackedWidget(this);

    // ---- Fill, Basic: what to fill with, and how far it spreads
    {
        QVBoxLayout *l = d->page();
        l->addWidget(labelled(i18n("Fill with"), d->choice({i18n("Colour"), i18n("Pattern"), i18n("Erase")},
            [this]() {
                if (d->str("customCompositeOp", COMPOSITE_OVER) == COMPOSITE_ERASE) return 2;
                return d->str("fillWith", "") == "pattern" ? 1 : 0;
            },
            [this](int i) {
                KConfigGroup g = d->group();
                const bool erasing = g.readEntry("customCompositeOp", COMPOSITE_OVER) == COMPOSITE_ERASE;
                if (i == 2) {
                    // The eraser bucket: a fill in Krita's Erase blend mode.
                    if (!erasing) g.writeEntry("muscariaBlend", g.readEntry("customCompositeOp", COMPOSITE_OVER));
                    g.writeEntry("useCustomBlendingOptions", true);
                    g.writeEntry("customCompositeOp", COMPOSITE_ERASE);
                    g.writeEntry("fillWith", "foregroundColor");
                } else {
                    if (erasing) g.writeEntry("customCompositeOp", g.readEntry("muscariaBlend", COMPOSITE_OVER));
                    g.writeEntry("fillWith", i == 1 ? "pattern" : "foregroundColor");
                }
                d->changed();
            }), this));
        l->addWidget(labelled(i18n("Strength"), d->slider("thresholdAmount", 0, 100, 20, QString()), this));
        l->addWidget(labelled(i18n("Expansion"), d->slider("growSelection", -10, 20, 2, " px"), this));
        l->addWidget(labelled(i18n("Close gaps"), d->slider("closeGapAmount", 0, 32, 3, " px"), this));
        l->addWidget(labelled(i18n("Look at"), d->referenceRow(), this));
        d->buildPatternList(l);
        l->addStretch(1);
    }
    // ---- Fill, More
    {
        QVBoxLayout *l = d->page();
        l->addWidget(labelled(i18n("Swipe to fill more"), d->choice({i18n("Off"), i18n("On")},
            [this]() { return d->str("continuousFillMode", "fillSimilarRegions") == "doNotUse" ? 0 : 1; },
            [this](int i) { d->write("continuousFillMode", QString(i == 1 ? "fillSimilarRegions" : "doNotUse")); }), this));
        l->addWidget(labelled(i18n("Anti-aliasing"), d->onOff("antiAlias", true), this));
        l->addWidget(labelled(i18n("Opacity"), d->opacitySlider(), this));
        l->addWidget(labelled(i18n("Blend"), d->blendRow(), this));
        l->addWidget(labelled(QString(), d->resetRow(), this));
        l->addStretch(1);
    }
    // ---- Lasso fill and Lasso eraser, Basic
    {
        QVBoxLayout *l = d->page();
        l->addWidget(labelled(i18n("Shape"), d->choice({i18n("Lasso"), i18n("Rectangle"), i18n("Ellipse")},
            [this]() { return qMax(0, QStringList({"lasso", "rectangle", "ellipse"}).indexOf(d->str("enclosingMethod", "lasso"))); },
            [this](int i) { d->write("enclosingMethod", QStringList({"lasso", "rectangle", "ellipse"})[i]); }), this));
        l->addWidget(labelled(i18n("Fills"), d->choice({i18n("Inside lines"), i18n("Everything")},
            [this]() { return d->str("regionSelectionMethod", INSIDE_LINES) == EVERYTHING ? 1 : 0; },
            [this](int i) {
                KConfigGroup g = d->group();
                const QString regions = i == 1 ? EVERYTHING : INSIDE_LINES;
                g.writeEntry("regionSelectionMethod", regions);
                g.writeEntry("muscariaRegions", regions);
                g.writeEntry("regionSelectionColor", blackXml());
                g.writeEntry("regionSelectionIncludeContourRegions", i == 1);
                d->changed();
            }), this));
        l->addWidget(labelled(i18n("Then"), d->choice({i18n("Fill"), i18n("Erase")},
            [this]() { return lassoErases() ? 1 : 0; },
            [this](int i) {
                setLassoErase(i == 1);
                d->tool = i == 1 ? LassoEraser : LassoFill;
                d->changed();
            }), this));
        l->addWidget(labelled(i18n("Look at"), d->referenceRow(), this));
        l->addWidget(labelled(i18n("Close gaps"), d->slider("closeGapAmount", 0, 32, 0, " px"), this));
        l->addStretch(1);
    }
    // ---- Lasso, More
    {
        QVBoxLayout *l = d->page();
        l->addWidget(labelled(i18n("Strength"), d->slider("fillThreshold", 0, 100, 20, QString()), this));
        l->addWidget(labelled(i18n("Expansion"), d->slider("expand", -10, 20, 2, " px"), this));
        l->addWidget(labelled(i18n("Anti-aliasing"), d->onOff("antiAlias", true), this));
        l->addWidget(labelled(i18n("Opacity"), d->opacitySlider(), this));
        l->addWidget(labelled(i18n("Blend"), d->blendRow(), this));
        l->addWidget(labelled(QString(), d->resetRow(), this));
        l->addStretch(1);
    }
    layout->addWidget(d->pages, 1);
    d->refresh();
}

KisTouchFillPanel::~KisTouchFillPanel()
{
    delete d;
}

void KisTouchFillPanel::setTool(Tool tool)
{
    if (tool != Fill) setLassoErase(tool == LassoEraser);
    d->tool = tool;
    d->changed();
}

QString KisTouchFillPanel::toolId(Tool tool)
{
    return tool == Fill ? QStringLiteral("KritaFill/KisToolFill") : QStringLiteral("KisToolEncloseAndFill");
}

bool KisTouchFillPanel::isFillTool(const QString &id)
{
    return id == toolId(Fill) || id == toolId(LassoFill);
}

bool KisTouchFillPanel::lassoErases()
{
    const KConfigGroup g = groupFor(LassoFill);
    return g.readEntry("useCustomBlendingOptions", false)
            && g.readEntry("customCompositeOp", QString(COMPOSITE_OVER)) == COMPOSITE_ERASE;
}

void KisTouchFillPanel::applyDefaultsOnce()
{
    KisConfig cfg(true);
    if (cfg.readEntry<bool>("MuscariaFillDefaults", false)) return;
    writeDefaults(Fill);
    writeDefaults(LassoFill);
    KisConfig(false).writeEntry<bool>("MuscariaFillDefaults", true);
}

int KisTouchFillPanel::lineArtLabel()
{
    return 8; // Krita's grey label
}
