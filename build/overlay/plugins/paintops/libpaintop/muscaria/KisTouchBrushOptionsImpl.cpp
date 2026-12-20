/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */

// The simple brush settings of Muscaria's touch screens (roadmap 7b), done with Krita's
// own option classes so a brush saved here opens the same in Krita's brush editor.
// kritaui calls these through KisTouchBrushOptions; see that header for the keys.

#include "../../../../libs/ui/muscaria/KisTouchBrushOptions.h"

#include <QStringList>
#include <QtMath>

#include <KisBrushModel.h>
#include <KisCurveOptionData.h>
#include <KisEmbeddedTextureData.h>
#include <KisResourcesInterface.h>
#include <KisScatterOptionData.h>
#include <KisSizeOptionData.h>
#include <KisStandardOptionData.h>
#include <KisTextureOptionData.h>
#include <brushengine/kis_paintop_settings.h>
#include <kis_paintop_preset.h>
#include <resources/KoPattern.h>
#include <KisResourceTypes.h>

namespace {

// ---- curves: Krita's "x,y;x,y;" strings, as straight lines

qreal curveY(const QString &curve, bool atEnd)
{
    const QStringList points = curve.split(';', Qt::SkipEmptyParts);
    if (points.isEmpty()) return atEnd ? 1.0 : 0.0;
    const QStringList xy = (atEnd ? points.last() : points.first()).split(',');
    return xy.size() == 2 ? xy[1].toDouble() : (atEnd ? 1.0 : 0.0);
}

QString line(qreal y0, qreal y1)
{
    return QString("0,%1;1,%2;").arg(qBound(0.0, y0, 1.0)).arg(qBound(0.0, y1, 1.0));
}

QString curveOf(const KisCurveOptionData &d, const KisSensorData &s)
{
    return d.useSameCurve ? d.commonCurve : s.curve;
}

// Before giving one sensor its own curve: the others keep the shared one they used.
void ownCurves(KisCurveOptionData &d)
{
    if (!d.useSameCurve) return;
    for (KisSensorData *s : d.sensors()) {
        if (s->isActive) s->curve = d.commonCurve;
    }
    d.useSameCurve = false;
}

bool anyActive(KisCurveOptionData &d)
{
    for (KisSensorData *s : d.sensors()) {
        if (s->isActive) return true;
    }
    return false;
}

// Turn one sensor on (with a curve) or off. Krita needs one sensor on at all times, so an
// option with nothing left is switched off (or, if it can't be, given a flat pressure).
void setSensor(KisCurveOptionData &d, KisSensorData &s, bool on, const QString &curve)
{
    ownCurves(d);
    s.isActive = on;
    if (on) s.curve = curve;
    KisSensorData &pressure = d.sensorStruct().sensorPressure;
    if (anyActive(d)) {
        if (d.isCheckable) d.isChecked = true;
        // A flat pressure left over from "nothing on" would hide the new sensor's effect:
        if (&s != &pressure && pressure.isActive && pressure.curve == line(1, 1)) pressure.isActive = false;
        if (!anyActive(d)) s.isActive = true;
    } else {
        pressure.isActive = true;
        pressure.curve = line(1, 1);
        if (d.isCheckable) d.isChecked = false;
    }
}

// How much a sensor changes the value: 1 - the curve's start (or end, for falling curves).
qreal amount(const KisCurveOptionData &d, const KisSensorData &s, bool falling = false)
{
    if (!d.isChecked || !s.isActive) return 0.0;
    const QString c = curveOf(d, s);
    return falling ? 1.0 - curveY(c, true) : 1.0 - curveY(c, false);
}

bool hasFullOptions(const KisPaintOpSettingsSP &settings)
{
    const QString engine = settings->getString("paintop");
    return engine == "paintbrush" || engine == "colorsmudge";
}

// ---- read

QVariantMap readOptions(KisPaintOpSettingsSP settings)
{
    QVariantMap m;
    m["engine"] = settings->getString("paintop");
    const bool full = hasFullOptions(settings);
    m["full"] = full;
    // The two-colour outline brushes (7e) are quick brushes with these extra keys.
    const int outline = settings->getInt("MuscariaOutline/Mode", 0);
    m["outline"] = outline;
    if (outline > 0) {
        m["outlineWidth"] = settings->getDouble("MuscariaOutline/Width", 0.2);
        m["outlineColor"] = settings->getString("MuscariaOutline/Color", "#000000");
    }
    if (!full) return m;

    KisSizeOptionData size;
    size.read(settings.data());
    const KisKritaSensorData &ss = size.sensorStruct();
    m["sizePressure"] = amount(size, ss.sensorPressure);
    m["sizeJitter"] = amount(size, ss.sensorFuzzyPerDab);
    m["speedSize"] = amount(size, ss.sensorSpeed, true);
    m["taper"] = size.isChecked && ss.sensorDistance.isActive ? ss.sensorDistance.length : 0;

    KisOpacityOptionData opacity;
    opacity.read(settings.data());
    m["opacityPressure"] = amount(opacity, opacity.sensorStruct().sensorPressure);
    m["opacityJitter"] = amount(opacity, opacity.sensorStruct().sensorFuzzyPerDab);
    m["speedOpacity"] = amount(opacity, opacity.sensorStruct().sensorSpeed, true);

    KisRotationOptionData rotation;
    rotation.read(settings.data());
    const KisKritaSensorData &rs = rotation.sensorStruct();
    m["followStroke"] = rotation.isChecked && rs.sensorDrawingAngle.isActive;
    m["angleJitter"] = rotation.isChecked && rs.sensorFuzzyPerDab.isActive
            ? curveY(curveOf(rotation, rs.sensorFuzzyPerDab), true) * rotation.strengthValue : 0.0;

    KisScatterOptionData scatter;
    scatter.read(settings.data());
    m["scatter"] = scatter.isChecked ? scatter.strengthValue / 5.0 : 0.0;

    std::optional<KisBrushModel::BrushData> brush =
            KisBrushModel::BrushData::read(settings.data(), settings->resourcesInterface());
    if (brush) {
        m["tip"] = brush->type == KisBrushModel::Auto
                ? (brush->autoBrush.generator.shape == KisBrushModel::Rectangle ? 1 : 0) : 2;
        m["soft"] = int(brush->autoBrush.generator.type);
        m["hardness"] = brush->autoBrush.generator.horizontalFade;
        m["roundness"] = brush->autoBrush.generator.ratio;
        m["angle"] = qRadiansToDegrees(brush->common.angle);
        m["spacing"] = brush->common.spacing;
    }

    KisTextureOptionData texture;
    texture.read(settings.data());
    m["texture"] = texture.isEnabled;
    m["textureScale"] = texture.scale;
    m["textureMd5"] = texture.textureData.md5sum;
    m["textureName"] = texture.textureData.name;
    KisStrengthOptionData strength;
    strength.read(settings.data());
    m["textureStrength"] = strength.isChecked ? strength.strengthValue : 1.0;
    return m;
}

// ---- write

void writeOption(KisPaintOpSettingsSP settings, const QString &key, const QVariant &value)
{
    if (key == "outline" || key == "outlineWidth" || key == "outlineColor") {
        if (settings->getInt("MuscariaOutline/Mode", 0) == 0) return; // not an outline brush
        if (key == "outline") settings->setProperty("MuscariaOutline/Mode", qBound(1, value.toInt(), 2));
        if (key == "outlineWidth") settings->setProperty("MuscariaOutline/Width", qBound(0.02, value.toDouble(), 1.0));
        if (key == "outlineColor") settings->setProperty("MuscariaOutline/Color", value.toString());
        return;
    }
    if (!hasFullOptions(settings)) return;
    KisPaintOpSettings *s = settings.data();
    const qreal v = value.toDouble();

    if (key == "sizePressure" || key == "sizeJitter" || key == "speedSize" || key == "taper") {
        KisSizeOptionData size;
        size.read(s);
        KisKritaSensorData &ss = size.sensorStruct();
        if (key == "sizePressure") setSensor(size, ss.sensorPressure, v > 0.001, line(1 - v, 1));
        if (key == "sizeJitter") setSensor(size, ss.sensorFuzzyPerDab, v > 0.001, line(1 - v, 1));
        if (key == "speedSize") setSensor(size, ss.sensorSpeed, v > 0.001, line(1, 1 - v));
        if (key == "taper") {
            ss.sensorDistance.length = qMax(1, qRound(v));
            ss.sensorDistance.isPeriodic = false;
            setSensor(size, ss.sensorDistance, v >= 1, line(0.08, 1));
        }
        size.write(s);
    } else if (key == "opacityPressure" || key == "opacityJitter" || key == "speedOpacity") {
        KisOpacityOptionData opacity;
        opacity.read(s);
        KisKritaSensorData &os = opacity.sensorStruct();
        if (key == "opacityPressure") setSensor(opacity, os.sensorPressure, v > 0.001, line(1 - v, 1));
        else if (key == "speedOpacity") setSensor(opacity, os.sensorSpeed, v > 0.001, line(1, 1 - v));
        else setSensor(opacity, os.sensorFuzzyPerDab, v > 0.001, line(1 - v, 1));
        opacity.write(s);
    } else if (key == "followStroke" || key == "angleJitter") {
        KisRotationOptionData rotation;
        rotation.read(s);
        KisKritaSensorData &rs = rotation.sensorStruct();
        rotation.strengthValue = 1.0;
        if (key == "followStroke") setSensor(rotation, rs.sensorDrawingAngle, value.toBool(), line(0, 1));
        else setSensor(rotation, rs.sensorFuzzyPerDab, v > 0.001, line(0, v));
        // Both on: the stroke's direction plus a random turn, not one times the other.
        rotation.curveMode = rs.sensorDrawingAngle.isActive && rs.sensorFuzzyPerDab.isActive ? 1 : 0;
        // A flat pressure is "no rotation" here, not "full": switch the option off then.
        if (!rs.sensorDrawingAngle.isActive && !rs.sensorFuzzyPerDab.isActive) rotation.isChecked = false;
        rotation.write(s);
    } else if (key == "scatter") {
        KisScatterOptionData scatter;
        scatter.read(s);
        scatter.isChecked = v > 0.001;
        scatter.strengthValue = qBound(0.0, v * 5.0, 5.0);
        ownCurves(scatter);
        for (KisSensorData *sensor : scatter.sensors()) sensor->isActive = false;
        scatter.sensorStruct().sensorPressure.isActive = true; // the amount, not pressure
        scatter.sensorStruct().sensorPressure.curve = line(1, 1);
        scatter.write(s);
    } else if (key == "tip" || key == "soft" || key == "hardness" || key == "roundness"
               || key == "angle" || key == "spacing") {
        std::optional<KisBrushModel::BrushData> brush =
                KisBrushModel::BrushData::read(s, settings->resourcesInterface());
        if (!brush) return;
        KisBrushModel::AutoBrushGeneratorData &g = brush->autoBrush.generator;
        if (key == "tip") {
            if (value.toInt() == 2) return; // a picture tip is picked in Krita's editor (or 7f)
            if (brush->type != KisBrushModel::Auto) {
                // From a picture tip to a plain one: keep the size it had.
                g.diameter = KisBrushModel::effectiveSizeForBrush(*brush);
                brush->type = KisBrushModel::Auto;
            }
            g.shape = value.toInt() == 1 ? KisBrushModel::Rectangle : KisBrushModel::Circle;
        }
        if (key == "soft") g.type = KisBrushModel::AutoBrushGeneratorType(qBound(0, value.toInt(), 2));
        if (key == "hardness") g.horizontalFade = g.verticalFade = qBound(0.0, v, 1.0);
        if (key == "roundness") g.ratio = qBound(0.05, v, 1.0);
        if (key == "angle") brush->common.angle = qDegreesToRadians(v);
        if (key == "spacing") {
            brush->common.spacing = qBound(0.01, v, 2.0);
            brush->common.useAutoSpacing = false;
        }
        brush->write(s);
    } else if (key == "texture" || key == "textureScale" || key == "textureMd5") {
        KisTextureOptionData texture;
        texture.read(s);
        if (key == "texture") texture.isEnabled = value.toBool();
        if (key == "textureScale") texture.scale = qBound(0.1, v, 4.0);
        if (key == "textureMd5") {
            KoPatternSP pattern = settings->resourcesInterface()
                    ->source<KoPattern>(ResourceType::Patterns)
                    .bestMatch(value.toString(), QString(), QString());
            if (!pattern) return;
            texture.textureData = KisEmbeddedTextureData::fromPattern(pattern);
            texture.maximumOffsetX = pattern->width() / 2;
            texture.maximumOffsetY = pattern->height() / 2;
            texture.isEnabled = true;
        }
        texture.write(s);
    } else if (key == "textureStrength") {
        KisStrengthOptionData strength;
        strength.read(s);
        ownCurves(strength);
        strength.isChecked = true;
        for (KisSensorData *sensor : strength.sensors()) sensor->isActive = false;
        strength.sensorStruct().sensorPressure.isActive = true;
        strength.sensorStruct().sensorPressure.curve = line(1, 1);
        strength.strengthValue = qBound(0.0, v, 1.0);
        strength.write(s);
    }
}

struct Installer {
    Installer() { KisTouchBrushOptions::install(readOptions, writeOption); }
} installer;

} // namespace
