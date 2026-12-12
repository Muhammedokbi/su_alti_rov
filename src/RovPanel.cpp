#include "RovPanel.hpp"

#include <QSerialPortInfo>
#include <QDir>
#include <QFileInfoList>
#include <QFrame>

namespace {
QFrame *makeCard() {
    QFrame *card = new QFrame();
    card->setObjectName("card");
    return card;
}

QLabel *makeSectionLabel(const QString &text) {
    QLabel *l = new QLabel(text);
    l->setObjectName("section_label");
    return l;
}

QLabel *makeHint(const QString &text) {
    QLabel *l = new QLabel(text);
    l->setObjectName("hint_label");
    l->setAlignment(Qt::AlignCenter);
    return l;
}

QFrame *makeDivider() {
    QFrame *d = new QFrame();
    d->setObjectName("divider");
    d->setFixedHeight(1);
    return d;
}

QLabel *makeLed(bool isGreen, bool isActive) {
    QLabel *l = new QLabel();
    l->setFixedSize(8, 8);
    const char *on  = isGreen ? "#3ddc97" : "#ef4444";
    const char *off = isGreen ? "#173a2c" : "#3a1a1d";
    l->setStyleSheet(QString("background-color: %1; border-radius: 4px;").arg(isActive ? on : off));
    return l;
}
}

RovPanel::RovPanel(const QString &title, bool mini, QWidget *parent)
    : QWidget(parent), isMini(mini) {

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    // ====== Satir 1: Kamera | Bilgi karti ======
    QHBoxLayout *row1 = new QHBoxLayout();
    row1->setSpacing(12);

    QFrame *videoCard = makeCard();
    QVBoxLayout *videoLayout = new QVBoxLayout(videoCard);
    videoLayout->setContentsMargins(10, 10, 10, 10);

    lbl_cam_stream = new QLabel("Kamera Bekleniyor...");
    lbl_cam_stream->setObjectName("cam_stream");
    lbl_cam_stream->setAlignment(Qt::AlignCenter);
    lbl_cam_stream->setMinimumSize(360, 180);
    lbl_cam_stream->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    lbl_cam_fps     = new QLabel("FPS: 0");
    lbl_cam_res     = new QLabel("Çözünürlük: ---");
    lbl_cam_bitrate = new QLabel("Veri Hızı: 0 KB/s");
    lbl_cam_ping    = new QLabel("Ping: --- ms");
    lbl_cam_fps->setObjectName("cam_fps");
    lbl_cam_res->setObjectName("cam_res");
    lbl_cam_bitrate->setObjectName("cam_bitrate");
    lbl_cam_ping->setObjectName("cam_ping");

    btn_snapshot = new QPushButton("📷 Foto");
    btn_snapshot->setObjectName("btn_snapshot");
    btn_snapshot->setCursor(Qt::PointingHandCursor);
    btn_record = new QPushButton("⏺ Kayıt");
    btn_record->setObjectName("btn_record");
    btn_record->setCursor(Qt::PointingHandCursor);

    QHBoxLayout *videoFooter = new QHBoxLayout();
    videoFooter->setContentsMargins(4, 2, 4, 0);
    videoFooter->setSpacing(4);
    videoFooter->addWidget(lbl_cam_fps);
    videoFooter->addWidget(lbl_cam_res);
    videoFooter->addWidget(lbl_cam_bitrate);
    videoFooter->addWidget(lbl_cam_ping);
    videoFooter->addStretch(1);
    videoFooter->addWidget(btn_snapshot);
    videoFooter->addWidget(btn_record);

    videoLayout->setSpacing(8);
    videoLayout->addWidget(lbl_cam_stream, 1);
    videoLayout->addLayout(videoFooter);
    row1->addWidget(videoCard, 1);

    QFrame *infoCard = makeCard();
    infoCard->setFixedWidth(272);
    QVBoxLayout *info = new QVBoxLayout(infoCard);
    info->setContentsMargins(18, 16, 18, 16);
    info->setSpacing(8);

    QLabel *infoTitle = new QLabel(isMini ? "Mini ROV" : "Ana ROV");
    infoTitle->setObjectName("card_title");
    lbl_status = new QLabel("Durum: Bekleniyor...");
    lbl_status->setObjectName("lbl_status");
    lbl_status->setWordWrap(true);
    lbl_status->setMinimumHeight(30);
    lbl_status->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    info->addWidget(infoTitle);
    info->addWidget(lbl_status);

    port_combo = new QComboBox();
    port_combo->setMinimumHeight(28);
    for (const QSerialPortInfo &pi : QSerialPortInfo::availablePorts()) {
        QString portName = pi.systemLocation();
        if (portName.contains("ttyUSB") || portName.contains("ttyACM") || pi.vendorIdentifier() != 0) {
            port_combo->addItem(portName);
        }
    }
    if (port_combo->count() == 0) port_combo->addItem("/dev/ttyUSB0");

    baud_combo = new QComboBox();
    baud_combo->setMinimumHeight(28);
    baud_combo->addItems({"9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600"});
    baud_combo->setCurrentText("115200");

    btn_connect = new QPushButton("Bağlan");
    btn_connect->setObjectName("btn_connect");
    btn_connect->setMinimumHeight(34);
    btn_connect->setCursor(Qt::PointingHandCursor);

    if (isMini) {
        QHBoxLayout *portRow = new QHBoxLayout();
        portRow->setSpacing(6);
        portRow->addWidget(port_combo, 3);
        portRow->addWidget(baud_combo, 2);
        info->addLayout(portRow);
    } else {
        port_combo->hide();
        baud_combo->hide();
    }
    info->addWidget(btn_connect);
    info->addWidget(makeDivider());

    QHBoxLayout *battRow = new QHBoxLayout();
    QVBoxLayout *battLeft = new QVBoxLayout();
    battLeft->setSpacing(0);
    battLeft->addWidget(makeSectionLabel("BATARYA"));
    lbl_voltage = new QLabel("---");
    lbl_voltage->setObjectName("stat_value");
    battLeft->addWidget(lbl_voltage);
    lbl_battery = new QLabel("---");
    lbl_battery->setObjectName("big_val");
    lbl_battery->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    battRow->addLayout(battLeft);
    battRow->addStretch(1);
    battRow->addWidget(lbl_battery);
    info->addLayout(battRow);

    QHBoxLayout *depthRow = new QHBoxLayout();
    depthRow->addWidget(makeSectionLabel("DERİNLİK (m)"));
    depthRow->addStretch(1);
    lbl_alt = new QLabel("---");
    lbl_alt->setObjectName("hud_val");
    depthRow->addWidget(lbl_alt);
    info->addLayout(depthRow);

    bar_alt = new QProgressBar();
    bar_alt->setOrientation(Qt::Horizontal);
    bar_alt->setRange(0, 100);
    bar_alt->setValue(15);
    bar_alt->setTextVisible(false);
    bar_alt->setFixedHeight(6);
    info->addWidget(bar_alt);
    info->addWidget(makeDivider());

    QGridLayout *stats = new QGridLayout();
    stats->setHorizontalSpacing(8);
    stats->setVerticalSpacing(7);
    int srow = 0;
    auto addStat = [&](const QString &name, QWidget *value) {
        QLabel *n = new QLabel(name);
        n->setObjectName("stat_name");
        stats->addWidget(n, srow, 0);
        stats->addWidget(value, srow, 1, Qt::AlignRight);
        ++srow;
    };

    lbl_speed = new QLabel("---");
    lbl_speed->setObjectName("hud_val");
    lbl_servo_status = new QLabel(isMini ? "Kapalı" : "3/3");
    lbl_servo_status->setObjectName("servo_status");
    lbl_lamp_status = new QLabel("Kapalı");
    lbl_lamp_status->setObjectName("lamp_status");
    lbl_servo_status->setStyleSheet("color:#f87171;font-weight:bold;");
    lbl_lamp_status->setStyleSheet("color:#f87171;font-weight:bold;");

    addStat("Dikey Hız (m/s)", lbl_speed);
    addStat(isMini ? "AUX 1 Servo" : "Torpido", lbl_servo_status);
    addStat(isMini ? "Lamba" : "IMU Dengeleme", lbl_lamp_status);

    if (!isMini) {
        lbl_stabilize_status = new QLabel("Kapalı");
        lbl_stabilize_status->setObjectName("lamp_status");
        lbl_stabilize_status->setStyleSheet("color:#f87171;font-weight:bold;");
        addStat("Sabitleme Modu", lbl_stabilize_status);

        QWidget *nemBox = new QWidget();
        QHBoxLayout *nemLayout = new QHBoxLayout(nemBox);
        nemLayout->setContentsMargins(0, 0, 0, 0);
        nemLayout->setSpacing(8);
        lbl_humidity = new QLabel("---");
        lbl_dht_temp = new QLabel("---");
        lbl_humidity->setObjectName("hud_val");
        lbl_dht_temp->setObjectName("hud_val");
        nemLayout->addWidget(lbl_humidity);
        nemLayout->addWidget(lbl_dht_temp);
        addStat("Nem / Sıcaklık", nemBox);
    } else {
        lbl_stabilize_status = nullptr;
        lbl_humidity = nullptr;
        lbl_dht_temp = nullptr;
    }
    info->addLayout(stats);
    info->addStretch(1);
    row1->addWidget(infoCard);
    root->addLayout(row1, 1);

    // ====== Satir 2: Kontrol | Yonelim + Pusula ======
    QHBoxLayout *row2 = new QHBoxLayout();
    row2->setSpacing(12);

    QFrame *controlCard = makeCard();
    QHBoxLayout *controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(18, 14, 18, 14);
    controlLayout->setSpacing(16);

    btn_turn_left  = new QPushButton("Sola\nDön");
    btn_turn_right = new QPushButton("Sağa\nDön");
    btn_forward    = new QPushButton("İleri");
    btn_backward   = new QPushButton("Geri");
    btn_left       = new QPushButton("Sol");
    btn_right      = new QPushButton("Sağ");
    btn_up         = new QPushButton("Z+");
    btn_down       = new QPushButton("Z-");
    for (QPushButton *b : {btn_turn_left, btn_turn_right, btn_forward, btn_backward,
                            btn_left, btn_right, btn_up, btn_down}) {
        b->setObjectName("dir_btn");
        b->setFixedSize(56, 42);
    }

    QVBoxLayout *dirBlock = new QVBoxLayout();
    dirBlock->setSpacing(6);
    dirBlock->addWidget(makeSectionLabel("YÖN KONTROLÜ"));

    QHBoxLayout *dirRow = new QHBoxLayout();
    dirRow->setSpacing(10);
    dirRow->addStretch(1);

    QVBoxLayout *turnCol = new QVBoxLayout();
    turnCol->setSpacing(6);
    turnCol->addStretch();
    turnCol->addWidget(btn_turn_left);
    turnCol->addWidget(btn_turn_right);
    turnCol->addStretch();
    dirRow->addLayout(turnCol);

    QWidget *dpadBox = new QWidget();
    dpadBox->setFixedSize(3 * 56 + 2 * 6, 3 * 42 + 2 * 6);
    QGridLayout *dpad = new QGridLayout(dpadBox);
    dpad->setContentsMargins(0, 0, 0, 0);
    dpad->setSpacing(6);
    dpad->addWidget(btn_forward,  0, 1);
    dpad->addWidget(btn_left,     1, 0);
    dpad->addWidget(btn_right,    1, 2);
    dpad->addWidget(btn_backward, 2, 1);
    dirRow->addWidget(dpadBox);

    QVBoxLayout *depthCol = new QVBoxLayout();
    depthCol->setSpacing(6);
    depthCol->addStretch();
    depthCol->addWidget(btn_up);
    depthCol->addWidget(btn_down);
    depthCol->addStretch();
    dirRow->addLayout(depthCol);
    dirRow->addStretch(1);

    dirBlock->addLayout(dirRow);
    dirBlock->addWidget(makeHint("Sol Stick: ileri/geri/yanal  ·  Sağ Stick: dönüş / Z"));
    controlLayout->addLayout(dirBlock);
    controlLayout->addStretch(1);

    QVBoxLayout *motorBlock = new QVBoxLayout();
    motorBlock->setSpacing(8);
    motor_diagram = new MotorDiagramWidget();
    motor_diagram->setMaximumSize(150, 150);
    motorBlock->addWidget(motor_diagram, 0, Qt::AlignCenter);
    btn_stabilize = new QPushButton("ARM Et");
    btn_stabilize->setObjectName("btn_stabilize");
    btn_stabilize->setMinimumHeight(38);
    btn_stabilize->setCursor(Qt::PointingHandCursor);
    motorBlock->addWidget(btn_stabilize);
    motorBlock->addWidget(makeHint("(Start)"));
    controlLayout->addLayout(motorBlock);
    row2->addWidget(controlCard, 3);

    QFrame *attCard = makeCard();
    QVBoxLayout *attLayout = new QVBoxLayout(attCard);
    attLayout->setContentsMargins(18, 14, 18, 14);
    attLayout->setSpacing(8);
    attLayout->addWidget(makeSectionLabel("YÖNELİM"));

    QHBoxLayout *dials = new QHBoxLayout();
    dials->setSpacing(10);
    attitude_indicator = new AttitudeIndicator();
    compass = new CompassWidget();
    dials->addWidget(attitude_indicator, 1, Qt::AlignCenter);
    dials->addWidget(compass, 1, Qt::AlignCenter);
    attLayout->addLayout(dials, 1);

    lbl_roll  = new QLabel("---");
    lbl_pitch = new QLabel("---");
    lbl_yaw   = new QLabel("---");
    QHBoxLayout *attVals = new QHBoxLayout();
    attVals->setSpacing(8);
    auto addAttVal = [&](const QString &name, QLabel *value) {
        value->setObjectName("attval");
        value->setAlignment(Qt::AlignCenter);
        QLabel *n = new QLabel(name);
        n->setObjectName("att_title");
        n->setAlignment(Qt::AlignCenter);
        QFrame *tile = new QFrame();
        tile->setObjectName("tile");
        QVBoxLayout *tl = new QVBoxLayout(tile);
        tl->setContentsMargins(6, 5, 6, 5);
        tl->setSpacing(0);
        tl->addWidget(n);
        tl->addWidget(value);
        attVals->addWidget(tile, 1);
    };
    addAttVal("ROLL", lbl_roll);
    addAttVal("PITCH", lbl_pitch);
    addAttVal("YAW", lbl_yaw);
    attLayout->addLayout(attVals);
    row2->addWidget(attCard, 2);
    root->addLayout(row2);

    // ====== Satir 3: Hizli komutlar ======
    QFrame *cmdCard = makeCard();
    QHBoxLayout *cmdLayout = new QHBoxLayout(cmdCard);
    cmdLayout->setContentsMargins(18, 12, 18, 12);
    cmdLayout->setSpacing(6);

    btn_emergency = new QPushButton("ACİL\nDURDURMA");
    btn_emergency->setObjectName("btn_emergency");
    btn_emergency->setMinimumSize(90, 56);
    btn_emergency->setCursor(Qt::PointingHandCursor);
    QVBoxLayout *emCol = new QVBoxLayout();
    emCol->setSpacing(4);
    emCol->addWidget(btn_emergency);
    emCol->addWidget(makeHint("(L3 / Space)"));
    cmdLayout->addLayout(emCol);

    auto addCmd = [&](QPushButton *&btn, const QString &text, QLabel *&ledOut, const QString &hint) {
        QVBoxLayout *v = new QVBoxLayout();
        v->setSpacing(4);
        QHBoxLayout *ledRow = new QHBoxLayout();
        ledRow->setSpacing(4);
        ledRow->addStretch();
        QLabel *redLed = makeLed(false, true);
        QLabel *grnLed = makeLed(true, false);
        ledRow->addWidget(redLed);
        ledRow->addWidget(grnLed);
        ledRow->addStretch();
        v->addLayout(ledRow);

        btn = new QPushButton(text);
        btn->setObjectName("cmd_btn");
        btn->setMinimumSize(60, 38);
        btn->setCursor(Qt::PointingHandCursor);
        v->addWidget(btn);
        v->addWidget(makeHint(hint));

        grnLed->setProperty("redPartner", QVariant::fromValue<void*>(redLed));
        grnLed->setProperty("isGreen", true);
        ledOut = grnLed;
        cmdLayout->addLayout(v);
    };

    if (!isMini) {
        addCmd(btn_autonomous,     "Otonom",          led_autonomous, "(RB)");
        addCmd(btn_manual,         "Manuel",          led_manual,     "(Back)");
        addCmd(btn_minirov_launch, "MiniROV\nBırak",  led_minirov,    " ");
        addCmd(btn_torpedo1,       "Torpido 1",       led_torpedo1,   "(A)");
        addCmd(btn_torpedo2,       "Torpido 2",       led_torpedo2,   "(B)");
        addCmd(btn_torpedo3,       "Torpido 3",       led_torpedo3,   "(X)");
    } else {
        btn_autonomous = nullptr;
        btn_manual = nullptr;
        btn_minirov_launch = nullptr;
        btn_torpedo1 = nullptr;
        btn_torpedo2 = nullptr;
        btn_torpedo3 = nullptr;
        led_autonomous = nullptr;
        led_manual = nullptr;
        led_minirov = nullptr;
        led_torpedo1 = nullptr;
        led_torpedo2 = nullptr;
        led_torpedo3 = nullptr;
    }

    cmdLayout->addStretch(1);

    QFrame *vsep = new QFrame();
    vsep->setObjectName("divider");
    vsep->setFixedWidth(1);
    cmdLayout->addWidget(vsep);

    QVBoxLayout *lampColorCol = new QVBoxLayout();
    lampColorCol->setSpacing(6);

    QHBoxLayout *colorRow = new QHBoxLayout();
    colorRow->setSpacing(8);
    colorRow->addWidget(makeSectionLabel("RENK"));
    color_btn = new ColorPickerButton();
    color_btn->setMinimumSize(96, 28);
    color_btn->setMaximumWidth(130);
    colorRow->addWidget(color_btn);
    lampColorCol->addLayout(colorRow);

    lampColorCol->addWidget(makeSectionLabel(isMini ? "LAMBA" : "IMU DENGELEME"));

    auto addToggle = [&](QPushButton *&btn, QLabel *&led, const QString &text,
                         bool isGreen, bool active, const QString &tip) {
        QVBoxLayout *v = new QVBoxLayout();
        v->setSpacing(3);
        QHBoxLayout *ledRow = new QHBoxLayout();
        ledRow->addStretch();
        led = makeLed(isGreen, active);
        led->setProperty("isGreen", isGreen);
        ledRow->addWidget(led);
        ledRow->addStretch();
        v->addLayout(ledRow);
        btn = new QPushButton(text);
        btn->setMinimumSize(54, 32);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        v->addWidget(btn);
        return v;
    };
    QHBoxLayout *toggleRow = new QHBoxLayout();
    toggleRow->setSpacing(8);
    toggleRow->addLayout(addToggle(btn_lamp_on, led_lamp_on, isMini ? "Aç" : "IMU Aç", true, false,
                                   isMini ? "(A)" : "Yatış ve eğim düzeltmesi"));
    toggleRow->addLayout(addToggle(btn_lamp_off, led_lamp_off, isMini ? "Kapa" : "IMU Kapat", false, true,
                                   isMini ? "(B)" : "Manuel dengeleme kapalı"));
    btn_lamp_on->setObjectName("lamp_on");
    btn_lamp_off->setObjectName("lamp_off");
    lampColorCol->addLayout(toggleRow);
    cmdLayout->addLayout(lampColorCol);
    root->addWidget(cmdCard);

    // ====== Satir 4: Kumanda ======
    QFrame *padCard = makeCard();
    QVBoxLayout *padLayout = new QVBoxLayout(padCard);
    padLayout->setContentsMargins(18, 12, 18, 12);
    padLayout->setSpacing(8);

    QHBoxLayout *joyRow = new QHBoxLayout();
    joyRow->setSpacing(8);
    joyRow->addWidget(makeSectionLabel("KUMANDA"));
    joy_combo = new QComboBox();
    joy_combo->setMinimumHeight(28);
    QDir devInput("/dev/input");
    QFileInfoList js_list = devInput.entryInfoList(QStringList() << "js*", QDir::System);
    for (const QFileInfo &fi : js_list) joy_combo->addItem(fi.absoluteFilePath());
    if (joy_combo->count() == 0) {
        joy_combo->addItem("/dev/input/js0");
        joy_combo->addItem("/dev/input/js1");
    }
    btn_joy_connect = new QPushButton("Kol Bağla");
    btn_joy_connect->setMinimumHeight(30);
    btn_joy_connect->setCursor(Qt::PointingHandCursor);
    lbl_pad_status = new QLabel("Durum: Kol Bağlı Değil");
    lbl_pad_status->setObjectName("pad_status");
    joyRow->addWidget(joy_combo, 1);
    joyRow->addWidget(btn_joy_connect);
    joyRow->addSpacing(8);
    joyRow->addWidget(lbl_pad_status);
    padLayout->addLayout(joyRow);

    QHBoxLayout *padInfo = new QHBoxLayout();
    lbl_pad_axes = new QLabel("Sol Stick: X:0.00 Y:0.00  Sağ Stick: X:0.00 Y:0.00");
    lbl_pad_axes->setObjectName("pad_axes");
    lbl_pad_buttons = new QLabel("Basılan Tuş: Yok");
    lbl_pad_buttons->setObjectName("pad_buttons");
    padInfo->addWidget(lbl_pad_axes);
    padInfo->addStretch(1);
    padInfo->addWidget(lbl_pad_buttons);
    padLayout->addLayout(padInfo);
    root->addWidget(padCard);

    // ====== Terminal ======
    terminal_log = new QTextEdit();
    terminal_log->setReadOnly(true);
    terminal_log->setObjectName("terminal_log");
    terminal_log->setMinimumHeight(60);
    terminal_log->setMaximumHeight(130);
    root->addWidget(terminal_log);
}
