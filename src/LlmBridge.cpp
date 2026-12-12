#include "LlmBridge.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QBuffer>
#include <QJsonDocument>

LlmBridge::LlmBridge(const QString &runtime_dir, QObject *parent)
    : QObject(parent), dir(runtime_dir) {
    QDir().mkpath(dir);
    const QFileInfo stale(dir + "/outbox.json");
    if (stale.exists()) last_outbox_mtime = stale.lastModified();
    poll_timer.setInterval(250);
    connect(&poll_timer, &QTimer::timeout, this, &LlmBridge::poll);
    poll_timer.start();
}

void LlmBridge::set_enabled(bool on) {
    active = on;
}

bool LlmBridge::write_atomic(const QString &file_name, const QByteArray &bytes) {
    QSaveFile f(dir + "/" + file_name);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(bytes);
    return f.commit();
}

void LlmBridge::write_snapshot(const QJsonObject &snapshot) {
    if (!active) return;
    write_atomic("telemetry.json", QJsonDocument(snapshot).toJson(QJsonDocument::Indented));
}

void LlmBridge::write_frame(const QString &file_name, const QImage &img) {
    if (!active || img.isNull()) return;
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPG", 80);
    write_atomic(file_name, bytes);
}

void LlmBridge::write_command_result(const QJsonObject &result) {
    write_atomic("command_result.json", QJsonDocument(result).toJson(QJsonDocument::Compact));
}

void LlmBridge::send_to_assistant(const QString &text) {
    QJsonObject o;
    o["id"] = QString("gui-%1-%2").arg(QDateTime::currentMSecsSinceEpoch()).arg(++message_counter);
    o["text"] = text;
    o["ts"] = QDateTime::currentMSecsSinceEpoch();
    write_atomic("inbox.json", QJsonDocument(o).toJson(QJsonDocument::Compact));
}

void LlmBridge::poll() {
    const QString cmd_path = dir + "/command.json";
    if (QFileInfo::exists(cmd_path)) {
        QFile f(cmd_path);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = f.readAll();
            f.close();
            QFile::remove(cmd_path);
            const QJsonDocument doc = QJsonDocument::fromJson(bytes);
            if (doc.isObject()) emit command_received(doc.object());
        }
    }

    const QString out_path = dir + "/outbox.json";
    const QFileInfo out_info(out_path);
    if (out_info.exists() && out_info.lastModified() != last_outbox_mtime) {
        last_outbox_mtime = out_info.lastModified();
        QFile f(out_path);
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (doc.isObject()) emit assistant_reply(doc.object());
        }
    }

    QString now_state = "offline";
    const QFileInfo st(dir + "/assistant_status.json");
    if (st.exists() && st.lastModified().secsTo(QDateTime::currentDateTime()) <= 6) {
        now_state = "ready";
        QFile f(st.filePath());
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            if (o.contains("state")) now_state = o["state"].toString();
        }
    }
    if (now_state != state) {
        state = now_state;
        emit assistant_state_changed(state);
    }
}
