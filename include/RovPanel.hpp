#ifndef ROVPANEL_H
#define ROVPANEL_H

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QGroupBox>
#include <QPushButton>
#include <QComboBox>
#include <QTextEdit>
#include <QProgressBar>

#include "AttitudeIndicator.hpp"
#include "CompassWidget.hpp"
#include "ColorPickerButton.hpp"
#include "MotorDiagramWidget.hpp"

// Tek bir ROV (Ana ya da Mini) icin tum panel
class RovPanel : public QWidget {
    Q_OBJECT
public:
    explicit RovPanel(const QString &title, bool mini, QWidget *parent = nullptr);
    bool isMini = false;

    QComboBox *port_combo;
    QComboBox *baud_combo;
    QPushButton *btn_connect;
    QLabel *lbl_status;

    // Ana ROV'da BNO055 IMU'dan roll/pitch/yaw gelir (bkz. EspRovThread ATT:
    // satiri). Mini ROV'da IMU yok, bu alanlar hep "---" olarak kalir.
    QLabel *lbl_roll;
    QLabel *lbl_pitch;
    QLabel *lbl_yaw;
    AttitudeIndicator *attitude_indicator;
    CompassWidget *compass;
    QProgressBar *bar_alt;

    QLabel *lbl_alt;
    QLabel *lbl_speed;

    QLabel *lbl_voltage;
    QLabel *lbl_battery;
    QLabel *lbl_servo_status;
    QLabel *lbl_lamp_status;
    QLabel *lbl_stabilize_status; // Ana ROV'da sabitleme (IMU) modu; Mini'de nullptr
    QLabel *lbl_humidity;         // DHT11 nem (%) - Ana ROV'da; Mini'de nullptr
    QLabel *lbl_dht_temp;         // DHT11 sicaklik (C) - Ana ROV'da; Mini'de nullptr

    QLabel *lbl_cam_fps;
    QLabel *lbl_cam_bitrate;
    QLabel *lbl_cam_res;
    QLabel *lbl_cam_ping;
    QLabel *lbl_cam_stream;
    QPushButton *btn_snapshot;  // anlik goruntu (PNG, ~/rov_media/)
    QPushButton *btn_record;    // video kaydi ac/kapa (MJPEG-AVI, ~/rov_media/)

    QPushButton *btn_turn_left;
    QPushButton *btn_turn_right;
    QPushButton *btn_forward;
    QPushButton *btn_backward;
    QPushButton *btn_left;
    QPushButton *btn_right;
    QPushButton *btn_up;          // Z+
    QPushButton *btn_down;        // Z-
    QPushButton *btn_stabilize;   // ARM Et / DISARM Et

    // Motorlarin canli durumunu gosteren diyagram (8 motor, bkz. MotorDiagramWidget)
    MotorDiagramWidget *motor_diagram;

    QPushButton *btn_emergency;
    QPushButton *btn_autonomous;
    QPushButton *btn_manual;
    QPushButton *btn_minirov_launch;
    QPushButton *btn_torpedo1;
    QPushButton *btn_torpedo2;
    QPushButton *btn_torpedo3;
    QLabel *led_autonomous;
    QLabel *led_manual;
    QLabel *led_minirov;
    QLabel *led_torpedo1;
    QLabel *led_torpedo2;
    QLabel *led_torpedo3;
    QPushButton *color_btn;
    QPushButton *btn_lamp_on;
    QPushButton *btn_lamp_off;
    QLabel *led_lamp_on;
    QLabel *led_lamp_off;

    QComboBox *joy_combo;
    QPushButton *btn_joy_connect;
    QLabel *lbl_pad_status;
    QLabel *lbl_pad_axes;
    QLabel *lbl_pad_buttons;

    QTextEdit *terminal_log;
};

#endif // ROVPANEL_H
