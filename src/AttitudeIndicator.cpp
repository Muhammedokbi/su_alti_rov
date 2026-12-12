#include "AttitudeIndicator.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPolygonF>
#include <QFont>
#include <cmath>

AttitudeIndicator::AttitudeIndicator(QWidget *parent)
    : QWidget(parent), roll(0.0f), pitch(0.0f) {
    setMinimumSize(136, 136);
    setMaximumSize(220, 220);
}

void AttitudeIndicator::set_attitude(float r, float p) {
    roll = r;
    pitch = p;
    update();
}

void AttitudeIndicator::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    int side = qMin(width(), height());
    QPointF center(width() / 2.0, height() / 2.0);
    qreal radius = side / 2.0 - 6;

    QPainterPath clipPath;
    clipPath.addEllipse(center, radius, radius);
    painter.setClipPath(clipPath);

    painter.save();
    painter.translate(center);
    // NOT: Kullanici testinde sola/saga yatirma gorseldeki donme yonuyle ters
    // geliyordu; isaret ceviridi (eskiden -roll idi).
    painter.rotate(roll);

    qreal pitchOffset = pitch * (radius / 45.0);

    // Gökyüzü
    QRectF skyRect(-radius * 2, -radius * 2 + pitchOffset, radius * 4, radius * 2);
    painter.fillRect(skyRect, QColor(64, 118, 168));
    // Zemin
    QRectF groundRect(-radius * 2, pitchOffset, radius * 4, radius * 2);
    painter.fillRect(groundRect, QColor(96, 66, 44));
    // Ufuk çizgisi
    painter.setPen(QPen(QColor(240, 242, 246), 2.0));
    painter.drawLine(QPointF(-radius * 2, pitchOffset), QPointF(radius * 2, pitchOffset));

    // Pitch işaretleri
    painter.setPen(QPen(QColor(240, 242, 246, 220), 1.4));
    QFont f("Sans", 7, QFont::DemiBold);
    painter.setFont(f);
    for (int p = -30; p <= 30; p += 10) {
        if (p == 0) continue;
        qreal y = pitchOffset - p * (radius / 45.0);
        qreal lineLen = (p % 20 == 0) ? radius * 0.50 : radius * 0.34;
        painter.drawLine(QPointF(-lineLen / 2, y), QPointF(lineLen / 2, y));
        QString txt = QString::number(std::abs(p));
        painter.drawText(QPointF(-lineLen / 2 - 18, y + 4), txt);
        painter.drawText(QPointF(lineLen / 2 + 6, y + 4), txt);
    }

    painter.restore();

    // Sarı üst üçgen
    painter.setClipping(false);
    painter.setBrush(QColor(242, 193, 78));
    painter.setPen(Qt::NoPen);
    QPolygonF topTri;
    topTri << QPointF(center.x(), center.y() - radius + 5)
           << QPointF(center.x() - 8, center.y() - radius + 17)
           << QPointF(center.x() + 8, center.y() - radius + 17);
    painter.drawPolygon(topTri);

    // Turuncu uçak (daha büyük)
    painter.setBrush(QColor(242, 193, 78));
    painter.setPen(QPen(QColor(20, 20, 24), 1.2));
    QPolygonF plane;
    plane << QPointF(center.x() - 22, center.y())
          << QPointF(center.x() - 8, center.y())
          << QPointF(center.x(), center.y() + 8)
          << QPointF(center.x() + 8, center.y())
          << QPointF(center.x() + 22, center.y())
          << QPointF(center.x() + 22, center.y() + 5)
          << QPointF(center.x() + 8, center.y() + 5)
          << QPointF(center.x() + 8, center.y() + 12)
          << QPointF(center.x() - 8, center.y() + 12)
          << QPointF(center.x() - 8, center.y() + 5)
          << QPointF(center.x() - 22, center.y() + 5);
    painter.drawPolygon(plane);

    // Dış çerçeve
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(48, 49, 58), 3));
    painter.drawEllipse(center, radius, radius);
}
