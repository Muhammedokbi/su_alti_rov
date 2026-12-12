#ifndef COMPASSWIDGET_H
#define COMPASSWIDGET_H

#include <QWidget>

class CompassWidget : public QWidget {
    Q_OBJECT
public:
    explicit CompassWidget(QWidget *parent = nullptr);
    void set_heading(float degrees);
    void clear_heading();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    float heading;
    bool valid;
};

#endif // COMPASSWIDGET_H
