/*
 *  SPDX-FileCopyrightText: 2016 Dmitry Kazakov <dimula73@gmail.com>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _KIS_ROUNDMARKEROP_H_
#define _KIS_ROUNDMARKEROP_H_


#include <kis_paintop.h>
#include <kis_types.h>
#include <QColor>
#include <KisStandardOptions.h>
#include <KisSpacingOption.h>
#include "KisRoundMarkerOpOptionData.h"


class QPointF;
class KisPaintOpSettings;
class KisPainter;

class KisRoundMarkerOp: public KisPaintOp
{
public:
    KisRoundMarkerOp(KisPaintOpSettingsSP settings, KisPainter* painter, KisNodeSP node, KisImageSP image);
    ~KisRoundMarkerOp() override;

protected:

    KisSpacingInformation paintAt(const KisPaintInformation& info) override;

    KisSpacingInformation updateSpacingImpl(const KisPaintInformation &info) const override;

private:
    KisSpacingInformation computeSpacing(const KisPaintInformation &info, qreal diameter) const;

    // Muscaria: a two-colour outline brush (7e). Each dab adds to two coverage masks,
    // the body (its radius) and the outer edge (radius plus the outline width), and the
    // stroke's pixels are made from both: the body colour where any dab's body reaches,
    // the outline colour around the outside of the whole stroke. The stroke is painted
    // on Krita's temporary stroke layer, so crossings within a stroke join and a new
    // stroke's outline goes over older strokes.
    void paintOutlined(const QPointF &center, qreal radius, qreal outerRadius);
    int m_outlineMode {0};       // 0 off, 1 outline round the body, 2 only the outline
    qreal m_outlineWidth {0.2};  // as a fraction of the diameter
    QColor m_outlineQColor;
    KisPaintDeviceSP m_bodyMask;
    KisPaintDeviceSP m_outerMask;

private:
    bool                      m_firstRun;
    KisPaintDeviceSP          m_tempDev;
    KisSizeOption             m_sizeOption;
    KisSpacingOption          m_spacingOption;
    QPointF                   m_lastPaintPos;
    qreal                     m_lastRadius;
    KisRoundMarkerOpOptionData   m_markerOption;
};

#endif // _KIS_ROUNDMARKEROP_H_
