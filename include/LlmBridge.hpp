#ifndef LLMBRIDGE_H
#define LLMBRIDGE_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QTimer>
#include <QImage>
#include <QDateTime>

class LlmBridge : public QObject {
    Q_OBJECT
public:
    explicit LlmBridge(const QString &runtime_dir, QObject *parent = nullptr);

    QString runtime_dir() const { return dir; }
    void set_enabled(bool on);
    bool enabled() const { return active; }
    bool assistant_online() const { return state == "ready"; }
    QString assistant_state() const { return state; }

    void write_snapshot(const QJsonObject &snapshot);
    void write_frame(const QString &file_name, const QImage &img);
    void write_command_result(const QJsonObject &result);
    void send_to_assistant(const QString &text);

signals:
    void command_received(const QJsonObject &cmd);
    void assistant_reply(const QJsonObject &reply);
    void assistant_state_changed(const QString &state);

private slots:
    void poll();

private:
    bool write_atomic(const QString &file_name, const QByteArray &bytes);

    QString dir;
    bool active = true;
    QString state = "offline";
    QTimer poll_timer;
    QDateTime last_outbox_mtime;
    qint64 message_counter = 0;
};

#endif // LLMBRIDGE_H
