#include "AtaturkBanner.hpp"

#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <cmath>

namespace {
constexpr double kPortraitEdge = 0.30;
constexpr double kAmplitude = 0.07;
constexpr double kWaves = 1.7;
constexpr double kSpeed = 3.2;
constexpr int kStripPx = 1;

double smooth(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}
}

AtaturkBanner::AtaturkBanner(QWidget *parent) : QWidget(parent), source(":/ataturk.png") {
    setAttribute(Qt::WA_TranslucentBackground);
    setToolTip("Gençliğe Hitabe için tıkla");
    setCursor(Qt::PointingHandCursor);
    timer.setInterval(40);
    connect(&timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void AtaturkBanner::setClickable(bool on) {
    clickable = on;
    setCursor(on ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setToolTip(on ? "Gençliğe Hitabe için tıkla" : QString());
}

void AtaturkBanner::mouseReleaseEvent(QMouseEvent *event) {
    if (clickable && event->button() == Qt::LeftButton && rect().contains(event->pos())) emit clicked();
    QWidget::mouseReleaseEvent(event);
}

QSize AtaturkBanner::sizeHint() const {
    return QSize(80, 40);
}

void AtaturkBanner::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    clock.start();
    timer.start();
}

void AtaturkBanner::hideEvent(QHideEvent *event) {
    QWidget::hideEvent(event);
    timer.stop();
}

void AtaturkBanner::paintEvent(QPaintEvent *) {
    if (source.isNull() || width() < 8 || height() < 8) return;

    const qreal dpr = devicePixelRatioF();
    const double margin = kAmplitude * height();
    const QSizeF avail(width(), height() - 2.0 * margin);
    const QSize target = QSizeF(source.size()).scaled(avail, Qt::KeepAspectRatio).toSize() * dpr;
    if (scaled_for != target) {
        scaled = source.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        scaled_for = target;
    }

    const int w = scaled.width();
    const int h = scaled.height();
    const double t = clock.isValid() ? clock.elapsed() / 1000.0 : 0.0;

    QImage frame(QSize(width(), height()) * dpr, QImage::Format_ARGB32_Premultiplied);
    frame.setDevicePixelRatio(dpr);
    frame.fill(Qt::transparent);

    const double originX = (width() - w / dpr) / 2.0;
    const double originY = (height() - h / dpr) / 2.0;
    const double amp = kAmplitude * h;

    QPainter fp(&frame);
    fp.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int x = 0; x < w; x += kStripPx) {
        const int sw = std::min(kStripPx, w - x);
        const double phase = (x + sw / 2.0) / w;
        const double ramp = smooth((phase - kPortraitEdge) / (1.0 - kPortraitEdge));
        const double arg = phase * 2.0 * M_PI * kWaves - t * kSpeed;
        const double dy = ramp * amp * std::sin(arg);
        const QPointF to(originX + x / dpr, originY + dy / dpr);
        fp.drawPixmap(to, scaled, QRectF(x, 0, sw, h));
    }
    fp.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    for (int x = 0; x < w; x += kStripPx) {
        const int sw = std::min(kStripPx, w - x);
        const double phase = (x + sw / 2.0) / w;
        const double ramp = smooth((phase - kPortraitEdge) / (1.0 - kPortraitEdge));
        const double shade = ramp * std::cos(phase * 2.0 * M_PI * kWaves - t * kSpeed);
        const QColor c = shade > 0 ? QColor(0, 0, 0, int(shade * 70)) : QColor(255, 255, 255, int(-shade * 55));
        fp.fillRect(QRectF(originX + x / dpr, 0, sw / dpr, height()), c);
    }
    fp.end();

    QPainter p(this);
    p.drawImage(0, 0, frame);
}
