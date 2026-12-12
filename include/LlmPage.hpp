#ifndef LLMPAGE_H
#define LLMPAGE_H

#include <QWidget>

class QCheckBox;
class QDoubleSpinBox;
class QPushButton;
class QLabel;
class QTextEdit;
class QPlainTextEdit;
class QLineEdit;

class LlmPage : public QWidget {
    Q_OBJECT
public:
    explicit LlmPage(QWidget *parent = nullptr);

    QCheckBox *chk_export;
    QCheckBox *chk_allow_torpedo;
    QCheckBox *chk_allow_arm;
    QCheckBox *chk_allow_mode;
    QDoubleSpinBox *spin_torpedo_gap;
    QPushButton *btn_revoke_all;
    QPushButton *btn_cancel_sequence;
    QLabel *lbl_path;
    QLabel *lbl_bridge_state;
    QLabel *lbl_assistant_state;
    QLabel *lbl_sequence_state;
    QTextEdit *chat_log;
    QLineEdit *chat_input;
    QPushButton *btn_send;
    QPlainTextEdit *json_preview;

    void set_assistant_state(const QString &state);
    void set_bridge_active(bool active);
    void set_sequence_state(const QString &text, bool running);
    void append_user(const QString &text);
    void append_assistant(const QString &text, const QString &meta);
    void append_system(const QString &text);
    void set_preview(const QString &json_text);
};

#endif // LLMPAGE_H
