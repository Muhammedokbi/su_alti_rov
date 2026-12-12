#ifndef ATATURKBANNER_H
#define ATATURKBANNER_H

#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

class AtaturkBanner : public QWidget {
    Q_OBJECT
public:
    explicit AtaturkBanner(QWidget *parent = nullptr);
    QSize sizeHint() const override;
    void setClickable(bool on);

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QPixmap source;
    QPixmap scaled;
    QSize scaled_for;
    QTimer timer;
    QElapsedTimer clock;
    bool clickable = true;
};

#endif // ATATURKBANNER_H
