#include "CompassWidget.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QFont>
#include <cmath>

CompassWidget::CompassWidget(QWidget *parent)
    : QWidget(parent), heading(0.0f), valid(false) {
    setMinimumSize(136, 136);
    setMaximumSize(220, 220);
}

void CompassWidget::set_heading(float degrees) {
    heading = std::fmod(std::fmod(degrees, 360.0f) + 360.0f, 360.0f);
    valid = true;
    update();
}

void CompassWidget::clear_heading() {
    valid = false;
    update();
}

void CompassWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QPointF c(width() / 2.0, height() / 2.0);
    const qreal R = qMin(width(), height()) / 2.0 - 4;

    QRadialGradient bg(c, R);
    bg.setColorAt(0.0, QColor(34, 35, 41));
    bg.setColorAt(1.0, QColor(22, 23, 27));
    p.setPen(QPen(QColor(48, 49, 58), 1.5));
    p.setBrush(bg);
    p.drawEllipse(c, R, R);

    p.save();
    p.translate(c);
    p.rotate(-heading);

    QFont small("Sans", 7, QFont::DemiBold);
    p.setFont(small);
    for (int deg = 0; deg < 360; deg += 5) {
        const bool major = deg % 30 == 0;
        const bool mid = deg % 10 == 0;
        const qreal len = major ? 9 : (mid ? 6 : 3.5);
        p.setPen(QPen(major ? QColor(210, 212, 220) : QColor(92, 94, 104), major ? 1.6 : 1.0));
        p.save();
        p.rotate(deg);
        p.drawLine(QPointF(0, -R + 3), QPointF(0, -R + 3 + len));
        p.restore();
    }

    QFont cardinal("Sans", 11, QFont::Bold);
    p.setFont(cardinal);
    const char *names[4] = {"N", "E", "S", "W"};
    for (int i = 0; i < 4; ++i) {
        p.save();
        p.rotate(i * 90);
        p.translate(0, -R + 26);
        p.rotate(-i * 90 + heading);
        p.setPen(i == 0 ? QColor(242, 193, 78) : QColor(225, 227, 233));
        p.drawText(QRectF(-12, -10, 24, 20), Qt::AlignCenter, names[i]);
        p.restore();
    }
    p.restore();

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(242, 193, 78));
    QPolygonF pointer;
    pointer << QPointF(c.x(), c.y() - R - 1)
            << QPointF(c.x() - 5, c.y() - R + 9)
            << QPointF(c.x() + 5, c.y() - R + 9);
    p.drawPolygon(pointer);

    const qreal inner = R * 0.46;
    p.setPen(QPen(QColor(58, 60, 70), 1.2));
    p.setBrush(QColor(28, 29, 34));
    p.drawEllipse(c, inner, inner);

    p.setPen(valid ? QColor(244, 245, 247) : QColor(110, 112, 122));
    QFont big("Sans", 13, QFont::Bold);
    p.setFont(big);
    p.drawText(QRectF(c.x() - inner, c.y() - inner, inner * 2, inner * 2), Qt::AlignCenter,
               valid ? QString::number(static_cast<int>(std::round(heading)) % 360) + "°" : "---");
}
