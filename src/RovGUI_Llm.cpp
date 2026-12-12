#include "RovGUI.hpp"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDateTime>
#include <QImage>
#include <QStackedWidget>
#include <QProcess>
#include <QFileInfo>
#include <cmath>

namespace {
QJsonValue num(double v) {
    return std::isfinite(v) ? QJsonValue(v) : QJsonValue();
}

QJsonValue fresh_num(double v, qint64 stamp_ms) {
    return stamp_ms > 0 ? num(v) : QJsonValue();
}

QJsonArray pulses_json(const std::array<int, 8> &p) {
    QJsonArray a;
    for (int v : p) a.append(v);
    return a;
}

QJsonObject warning(const QString &level, const QString &code, const QString &text) {
    QJsonObject o;
    o["level"] = level;
    o["code"] = code;
    o["text"] = text;
    return o;
}
}

void RovGUI::setup_llm() {
    llm_bridge = new LlmBridge(QString(ROV_LLM_DIR) + "/runtime", this);
    llm_bridge->set_enabled(settings.llmExport);

    llm_timer = new QTimer(this);
    connect(llm_timer, &QTimer::timeout, this, &RovGUI::on_llm_tick);
    llm_timer->start(200);

    llm_torpedo_timer = new QTimer(this);
    llm_torpedo_timer->setSingleShot(true);
    connect(llm_torpedo_timer, &QTimer::timeout, this, &RovGUI::on_llm_torpedo_step);

    LlmPage *page = ui.llmPage;
    page->lbl_path->setText("Dosya konumu: " + llm_bridge->runtime_dir() + "/telemetry.json");
    sync_llm_page();

    connect(page->chk_export, &QCheckBox::toggled, this, &RovGUI::on_llm_permissions_changed);
    connect(page->chk_allow_torpedo, &QCheckBox::toggled, this, &RovGUI::on_llm_permissions_changed);
    connect(page->chk_allow_arm, &QCheckBox::toggled, this, &RovGUI::on_llm_permissions_changed);
    connect(page->chk_allow_mode, &QCheckBox::toggled, this, &RovGUI::on_llm_permissions_changed);
    connect(page->spin_torpedo_gap, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double) { on_llm_permissions_changed(); });
    connect(page->btn_revoke_all, &QPushButton::clicked, this, [this]() {
        LlmPage *pg = ui.llmPage;
        pg->chk_allow_torpedo->setChecked(false);
        pg->chk_allow_arm->setChecked(false);
        pg->chk_allow_mode->setChecked(false);
    });
    connect(page->btn_cancel_sequence, &QPushButton::clicked, this,
            [this]() { cancel_llm_sequence("operatör iptal etti"); });
    connect(page->btn_send, &QPushButton::clicked, this, &RovGUI::on_llm_send);
    connect(page->chat_input, &QLineEdit::returnPressed, this, &RovGUI::on_llm_send);

    connect(llm_bridge, &LlmBridge::command_received, this, &RovGUI::on_llm_command);
    connect(llm_bridge, &LlmBridge::assistant_reply, this, &RovGUI::on_llm_reply);
    connect(llm_bridge, &LlmBridge::assistant_state_changed, page, &LlmPage::set_assistant_state);
    start_llm_assistant();
}

void RovGUI::start_llm_assistant() {
    const QString llm_dir = ROV_LLM_DIR;
    const QString bin = llm_dir + "/rov-assistant/target/release/rov-assistant";
    const QFileInfo status(llm_bridge->runtime_dir() + "/assistant_status.json");
    if (status.exists() && status.lastModified().secsTo(QDateTime::currentDateTime()) <= 6) {
        ui.llmPage->append_system("Çalışan bir asistan bulundu, yenisi başlatılmadı.");
        return;
    }
    if (!QFileInfo::exists(bin)) {
        ui.llmPage->append_system("Asistan programı derlenmemiş: cd LLM/rov-assistant && cargo build --release");
        log_message("[LLM] Asistan programı bulunamadı: " + bin);
        return;
    }
    llm_proc = new QProcess(this);
    llm_proc->setProcessChannelMode(QProcess::MergedChannels);
    connect(llm_proc, &QProcess::readyRead, this, [this]() {
        const QString out = QString::fromUtf8(llm_proc->readAll()).trimmed();
        for (const QString &line : out.split('\n', Qt::SkipEmptyParts)) log_message("[LLM-ASİSTAN] " + line);
    });
    connect(llm_proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
                log_message(QString("[LLM] Asistan süreci sonlandı (kod %1).").arg(code));
                ui.llmPage->append_system(QString("Asistan süreci sonlandı (kod %1).").arg(code));
            });
    llm_proc->start(bin, QStringList() << "serve" << "--llm-dir" << llm_dir);
    ui.llmPage->append_system("Asistan başlatıldı, model yükleniyor...");
    log_message("[LLM] Asistan süreci başlatıldı.");
}

void RovGUI::sync_llm_page() {
    LlmPage *page = ui.llmPage;
    const QSignalBlocker b1(page->chk_export), b2(page->chk_allow_torpedo),
                         b3(page->chk_allow_arm), b4(page->chk_allow_mode), b5(page->spin_torpedo_gap);
    page->chk_export->setChecked(settings.llmExport);
    page->chk_allow_torpedo->setChecked(settings.llmAllowTorpedo);
    page->chk_allow_arm->setChecked(settings.llmAllowArm);
    page->chk_allow_mode->setChecked(settings.llmAllowMode);
    page->spin_torpedo_gap->setValue(settings.llmTorpedoGapSec);
    page->set_bridge_active(settings.llmExport);
    if (llm_bridge) llm_bridge->set_enabled(settings.llmExport);
}

void RovGUI::on_llm_permissions_changed() {
    LlmPage *page = ui.llmPage;
    settings.llmExport = page->chk_export->isChecked();
    settings.llmAllowTorpedo = page->chk_allow_torpedo->isChecked();
    settings.llmAllowArm = page->chk_allow_arm->isChecked();
    settings.llmAllowMode = page->chk_allow_mode->isChecked();
    settings.llmTorpedoGapSec = static_cast<float>(page->spin_torpedo_gap->value());
    settings.save();
    llm_bridge->set_enabled(settings.llmExport);
    page->set_bridge_active(settings.llmExport);
    log_message(QString("[LLM] İzinler: export=%1 torpido=%2 arm=%3 mod=%4")
                    .arg(settings.llmExport).arg(settings.llmAllowTorpedo)
                    .arg(settings.llmAllowArm).arg(settings.llmAllowMode));
    if (!settings.llmAllowTorpedo) cancel_llm_sequence("torpido izni kapatıldı");
}

void RovGUI::update_frame_stats(const QImage &img, bool ana) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    qint64 &last = ana ? ana_frame_ms : mini_frame_ms;
    if (img.isNull() || now - last < 1000) return;
    last = now;

    const QImage g = img.scaled(160, 120, Qt::KeepAspectRatio, Qt::FastTransformation)
                         .convertToFormat(QImage::Format_Grayscale8);
    double sum = 0.0, grad = 0.0;
    long n = 0, gn = 0;
    for (int y = 0; y < g.height(); ++y) {
        const uchar *row = g.constScanLine(y);
        const uchar *next = y + 1 < g.height() ? g.constScanLine(y + 1) : nullptr;
        for (int x = 0; x < g.width(); ++x) {
            sum += row[x];
            ++n;
            if (x + 1 < g.width()) { grad += std::abs(row[x] - row[x + 1]); ++gn; }
            if (next) { grad += std::abs(row[x] - next[x]); ++gn; }
        }
    }
    const double brightness = n ? sum / n : -1.0;
    const double sharpness = gn ? grad / gn : -1.0;
    (ana ? ana_brightness : mini_brightness) = brightness;
    (ana ? ana_sharpness : mini_sharpness) = sharpness;
    if (settings.llmExport && llm_bridge) {
        llm_bridge->write_frame(ana ? "ana_frame.jpg" : "mini_frame.jpg", img);
    }
}

QJsonObject RovGUI::build_llm_snapshot() const {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QJsonObject root;
    root["schema"] = 1;
    root["ts_ms"] = now;
    root["iso"] = QDateTime::currentDateTime().toString(Qt::ISODate);

    QJsonObject ana;
    QJsonObject link;
    link["connected"] = ana_esp_thread != nullptr;
    link["status"] = ana_link_status;
    ana["link"] = link;
    ana["armed"] = ana_armed;
    ana["stabilize"] = ana_stabilize;
    ana["autonomous"] = ana_autonomous;

    QJsonObject att;
    att["valid"] = ana_att_ms > 0;
    att["age_s"] = ana_att_ms > 0 ? QJsonValue((now - ana_att_ms) / 1000.0) : QJsonValue();
    att["roll_deg"] = fresh_num(ana_roll, ana_att_ms);
    att["pitch_deg"] = fresh_num(ana_pitch, ana_att_ms);
    att["yaw_deg"] = fresh_num(ana_yaw, ana_att_ms);
    ana["attitude"] = att;

    ana["depth_m"] = fresh_num(ana_current_depth, ana_depth_ms);
    ana["vertical_speed_ms"] = fresh_num(ana_vspeed, ana_depth_ms);
    ana["depth_target_m"] = ana_autonomous ? num(ana_depth_target) : QJsonValue();

    QJsonObject bat;
    bat["volts"] = fresh_num(ana_battery_v, ana_batt_ms);
    bat["percent"] = ana_batt_ms > 0 ? QJsonValue(ana_battery_pct) : QJsonValue();
    ana["battery"] = bat;

    QJsonObject env;
    env["humidity_pct"] = fresh_num(ana_humidity, ana_nem_ms);
    env["temperature_c"] = fresh_num(ana_dht_temp, ana_nem_ms);
    ana["environment"] = env;

    QJsonObject tor;
    tor["remaining"] = ana_torpedo_remaining;
    QJsonArray fired;
    for (int i = 0; i < 3; ++i) fired.append(ana_torpedo_fired[i]);
    tor["fired"] = fired;
    tor["sequence_running"] = !llm_torpedo_queue.isEmpty();
    ana["torpedo"] = tor;

    ana["motors_us"] = pulses_json(ana_last_pulses);

    QJsonObject cam;
    cam["connected"] = ana_cam_connected;
    cam["fps"] = ana_cam_fps;
    cam["kbps"] = num(ana_cam_kbps);
    cam["width"] = ana_cam_w;
    cam["height"] = ana_cam_h;
    cam["ping_ms"] = ana_ping_ms >= 0 ? QJsonValue(ana_ping_ms) : QJsonValue();
    cam["brightness"] = ana_brightness >= 0 ? QJsonValue(ana_brightness) : QJsonValue();
    cam["sharpness"] = ana_sharpness >= 0 ? QJsonValue(ana_sharpness) : QJsonValue();
    cam["frame_file"] = "ana_frame.jpg";
    cam["frame_age_s"] = ana_frame_ms > 0 ? QJsonValue((now - ana_frame_ms) / 1000.0) : QJsonValue();
    ana["camera"] = cam;

    QJsonObject joy;
    joy["connected"] = ana_joy_thread != nullptr;
    ana["joystick"] = joy;
    root["ana"] = ana;

    QJsonObject mini;
    QJsonObject mlink;
    mlink["connected"] = mini_esp_thread != nullptr;
    mlink["status"] = mini_link_status;
    mini["link"] = mlink;
    mini["armed"] = mini_armed;
    mini["lamp_on"] = mini_lamp_on;
    mini["motors_us"] = pulses_json(mini_last_pulses);
    QJsonObject mcam;
    mcam["fps"] = mini_cam_fps;
    mcam["kbps"] = num(mini_cam_kbps);
    mcam["width"] = mini_cam_w;
    mcam["height"] = mini_cam_h;
    mcam["ping_ms"] = mini_ping_ms >= 0 ? QJsonValue(mini_ping_ms) : QJsonValue();
    mcam["brightness"] = mini_brightness >= 0 ? QJsonValue(mini_brightness) : QJsonValue();
    mcam["sharpness"] = mini_sharpness >= 0 ? QJsonValue(mini_sharpness) : QJsonValue();
    mcam["frame_file"] = "mini_frame.jpg";
    mini["camera"] = mcam;
    QJsonObject mjoy;
    mjoy["connected"] = mini_joy_thread != nullptr;
    mini["joystick"] = mjoy;
    root["mini"] = mini;

    QJsonArray warns;
    if (!ana_esp_thread) {
        warns.append(warning("warn", "ana_link_down", "Ana ROV ESP32 bağlantısı yok."));
    } else {
        if (ana_att_ms == 0) warns.append(warning("warn", "no_imu", "IMU verisi gelmiyor."));
        else if (now - ana_att_ms > 3000) warns.append(warning("crit", "imu_stale", "IMU verisi 3 sn'den uzun süredir güncellenmiyor."));
    }
    if (ana_batt_ms > 0) {
        if (ana_battery_pct <= 20) warns.append(warning("crit", "battery_low", QString("Pil kritik: %%1 (%2 V).").arg(ana_battery_pct).arg(ana_battery_v, 0, 'f', 2)));
        else if (ana_battery_pct <= 35) warns.append(warning("warn", "battery_mid", QString("Pil azalıyor: %%1 (%2 V).").arg(ana_battery_pct).arg(ana_battery_v, 0, 'f', 2)));
    }
    if (ana_nem_ms > 0 && ana_humidity >= 70.0f) {
        warns.append(warning("crit", "humidity_high", QString("Gövde içi nem yüksek: %%1 (su sızıntısı olabilir).").arg(ana_humidity, 0, 'f', 1)));
    }
    if (ana_att_ms > 0 && (std::fabs(ana_roll) > 30.0f || std::fabs(ana_pitch) > 30.0f)) {
        warns.append(warning("warn", "tilt_high", QString("Eğim yüksek: roll %1°, pitch %2°.").arg(ana_roll, 0, 'f', 1).arg(ana_pitch, 0, 'f', 1)));
    }
    if (!ana_cam_connected) warns.append(warning("warn", "ana_cam_down", "Ana ROV kamerası bağlı değil."));
    if (ana_ping_ms > 150) warns.append(warning("warn", "ana_ping_high", QString("Ana ROV ağ gecikmesi yüksek: %1 ms.").arg(ana_ping_ms)));
    if (ana_cam_connected && ana_sharpness >= 0 && ana_sharpness < 1.5) warns.append(warning("warn", "ana_image_flat", "Kamera görüntüsü çok düz/bulanık (netlik düşük)."));
    if (ana_cam_connected && ana_brightness >= 0 && ana_brightness < 25) warns.append(warning("warn", "ana_image_dark", "Kamera görüntüsü çok karanlık."));
    root["warnings"] = warns;

    QJsonObject perms;
    perms["torpedo"] = settings.llmAllowTorpedo;
    perms["arm"] = settings.llmAllowArm;
    perms["mode"] = settings.llmAllowMode;
    perms["torpedo_gap_s"] = settings.llmTorpedoGapSec;
    root["permissions"] = perms;

    QJsonArray log;
    for (const QString &l : recent_log) log.append(l);
    root["recent_log"] = log;
    return root;
}

void RovGUI::on_llm_tick() {
    if (!settings.llmExport) return;
    const QJsonObject snap = build_llm_snapshot();
    llm_bridge->write_snapshot(snap);
    if (++llm_tick_count % 5 == 0 && ui.stack->currentIndex() == 1) {
        ui.llmPage->set_preview(QString::fromUtf8(QJsonDocument(snap).toJson(QJsonDocument::Indented)));
    }
}

void RovGUI::on_llm_send() {
    LlmPage *page = ui.llmPage;
    const QString text = page->chat_input->text().trimmed();
    if (text.isEmpty()) return;
    page->chat_input->clear();
    page->append_user(text);
    if (!llm_bridge->assistant_online()) {
        page->append_system("Asistan henüz hazır değil; mesaj sıraya alındı, hazır olunca yanıtlanacak.");
    }
    llm_bridge->send_to_assistant(text);
}

void RovGUI::on_llm_reply(const QJsonObject &reply) {
    QString meta;
    const QString intent = reply["intent"].toString();
    if (!intent.isEmpty()) {
        meta = QString("[%1 %2]").arg(intent).arg(reply["score"].toDouble(), 0, 'f', 2);
    }
    ui.llmPage->append_assistant(reply["text"].toString(), meta);
}

void RovGUI::llm_reply(const QJsonObject &cmd, bool ok, const QString &message) {
    QJsonObject r;
    r["id"] = cmd["id"];
    r["ok"] = ok;
    r["message"] = message;
    r["ts_ms"] = QDateTime::currentMSecsSinceEpoch();
    llm_bridge->write_command_result(r);
    const QString line = QString("%1 → %2: %3").arg(cmd["action"].toString(), ok ? "KABUL" : "RED", message);
    log_message("[LLM] " + line);
    ui.llmPage->append_system(line);
}

void RovGUI::cancel_llm_sequence(const QString &reason) {
    if (!llm_torpedo_timer) return;
    llm_torpedo_timer->stop();
    if (llm_torpedo_queue.isEmpty()) return;
    llm_torpedo_queue.clear();
    ui.llmPage->set_sequence_state("Sıralı atış: iptal (" + reason + ")", false);
    log_message("[LLM] Sıralı torpido atışı iptal edildi: " + reason, 0);
}

void RovGUI::on_llm_torpedo_step() {
    if (llm_torpedo_queue.isEmpty()) return;
    if (!settings.llmAllowTorpedo) { cancel_llm_sequence("torpido izni kapalı"); return; }
    if (!ana_esp_thread || !ana_armed) { cancel_llm_sequence("ROV bağlı/ARMED değil"); return; }

    const int index = llm_torpedo_queue.takeFirst();
    if (ana_torpedo_fired[index]) {
        log_message(QString("[LLM] Torpido %1 zaten ateşlenmiş, atlandı.").arg(index + 1), 0);
    } else {
        on_torpedo_fire(index);
    }
    if (llm_torpedo_queue.isEmpty()) {
        ui.llmPage->set_sequence_state("Sıralı atış: tamamlandı", false);
        return;
    }
    ui.llmPage->set_sequence_state(QString("Sıralı atış: sırada %1 torpido").arg(llm_torpedo_queue.size()), true);
    llm_torpedo_timer->start(static_cast<int>(settings.llmTorpedoGapSec * 1000.0f));
}

void RovGUI::on_llm_command(const QJsonObject &cmd) {
    const QString action = cmd["action"].toString();
    const QJsonObject params = cmd["params"].toObject();
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - static_cast<qint64>(cmd["ts_ms"].toDouble());
    if (age > 10000 || age < -5000) {
        llm_reply(cmd, false, "Komutun zaman damgası eski veya geçersiz.");
        return;
    }

    if (action == "emergency_stop") {
        on_global_emergency();
        cancel_llm_sequence("acil durdurma");
        llm_reply(cmd, true, "Acil durdurma uygulandı (motorlar nötr, DISARM).");
        return;
    }
    if (action == "disarm") {
        if (!ana_esp_thread) { llm_reply(cmd, false, "Ana ROV bağlı değil."); return; }
        cancel_llm_sequence("DISARM komutu");
        ana_esp_thread->disarm();
        llm_reply(cmd, true, "DISARM gönderildi.");
        return;
    }
    if (action == "manual") {
        on_manual_ana();
        llm_reply(cmd, true, "Manuel moda geçildi.");
        return;
    }
    if (action == "arm") {
        if (!settings.llmAllowArm) { llm_reply(cmd, false, "ARM izni verilmemiş (LLM sayfasından açılmalı)."); return; }
        if (!ana_esp_thread) { llm_reply(cmd, false, "Ana ROV bağlı değil."); return; }
        if (ana_armed) { llm_reply(cmd, true, "ROV zaten ARMED."); return; }
        ana_esp_thread->arm();
        llm_reply(cmd, true, "ARM komutu gönderildi.");
        return;
    }
    if (action == "autonomous" || action == "stabilize_on" || action == "stabilize_off") {
        if (!settings.llmAllowMode) { llm_reply(cmd, false, "Mod değiştirme izni verilmemiş (LLM sayfasından açılmalı)."); return; }
        if (action == "autonomous") {
            if (!ana_cam_connected) { llm_reply(cmd, false, "Kamera bağlı değil, otonom moda geçilemez."); return; }
            on_autonomous_ana();
            llm_reply(cmd, true, "Otonom moda geçildi.");
        } else {
            set_stabilize_mode_ana(action == "stabilize_on");
            llm_reply(cmd, true, action == "stabilize_on" ? "IMU dengelemesi açıldı." : "IMU dengelemesi kapatıldı.");
        }
        return;
    }
    if (action == "fire_torpedo" || action == "fire_torpedo_sequence") {
        if (!settings.llmAllowTorpedo) { llm_reply(cmd, false, "Torpido ateşleme izni verilmemiş (LLM sayfasından açılmalı)."); return; }
        if (!ana_esp_thread) { llm_reply(cmd, false, "Ana ROV bağlı değil."); return; }
        if (!ana_armed) { llm_reply(cmd, false, "ROV ARMED değil, torpido ateşlenmez."); return; }
        if (!llm_torpedo_queue.isEmpty()) { llm_reply(cmd, false, "Sıralı atış zaten sürüyor."); return; }

        QList<int> wanted;
        if (action == "fire_torpedo") {
            const int n = params["index"].toInt();
            if (n < 1 || n > 3) { llm_reply(cmd, false, "Torpido numarası 1-3 olmalı."); return; }
            wanted.append(n - 1);
        } else {
            const QJsonArray idx = params["indices"].toArray();
            if (idx.isEmpty()) {
                for (int i = 0; i < 3; ++i) wanted.append(i);
            } else {
                for (const QJsonValue &v : idx) {
                    const int n = v.toInt();
                    if (n >= 1 && n <= 3 && !wanted.contains(n - 1)) wanted.append(n - 1);
                }
            }
        }
        QList<int> ready;
        for (int i : wanted) if (!ana_torpedo_fired[i]) ready.append(i);
        if (ready.isEmpty()) { llm_reply(cmd, false, "Ateşlenecek hazır torpido yok (hepsi ateşlenmiş)."); return; }

        llm_torpedo_queue = ready;
        QStringList names;
        for (int i : ready) names << QString::number(i + 1);
        llm_reply(cmd, true, QString("Torpido sırası: %1 (aralık %2 sn).")
                                 .arg(names.join(" → ")).arg(settings.llmTorpedoGapSec, 0, 'f', 1));
        on_llm_torpedo_step();
        return;
    }
    llm_reply(cmd, false, "Bilinmeyen komut: " + action);
}
