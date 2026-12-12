#include "LlmPage.hpp"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDateTime>
#include <QScrollBar>

namespace {
QFrame *makeCard() {
    QFrame *card = new QFrame();
    card->setObjectName("card");
    return card;
}

QLabel *makeSection(const QString &text) {
    QLabel *l = new QLabel(text);
    l->setObjectName("section_label");
    return l;
}

QLabel *makeNote(const QString &text) {
    QLabel *l = new QLabel(text);
    l->setObjectName("hint_label");
    l->setWordWrap(true);
    return l;
}

QString stamp() {
    return QDateTime::currentDateTime().toString("HH:mm:ss");
}
}

LlmPage::LlmPage(QWidget *parent) : QWidget(parent) {
    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    QFrame *left = makeCard();
    left->setFixedWidth(330);
    QVBoxLayout *l = new QVBoxLayout(left);
    l->setContentsMargins(18, 16, 18, 16);
    l->setSpacing(10);

    QLabel *title = new QLabel("LLM Asistan");
    title->setObjectName("card_title");
    l->addWidget(title);

    lbl_bridge_state = new QLabel();
    lbl_assistant_state = new QLabel();
    l->addWidget(lbl_bridge_state);
    l->addWidget(lbl_assistant_state);

    chk_export = new QCheckBox("Verileri JSON'a aktar");
    chk_export->setChecked(true);
    l->addWidget(chk_export);
    lbl_path = new QLabel();
    lbl_path->setObjectName("hint_label");
    lbl_path->setWordWrap(true);
    lbl_path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(lbl_path);

    QFrame *div = new QFrame();
    div->setObjectName("divider");
    div->setFixedHeight(1);
    l->addWidget(div);

    l->addWidget(makeSection("ASİSTANA VERİLEN İZİNLER"));
    l->addWidget(makeNote("Varsayılan hepsi kapalı. İzin verilmeyen komutu uygulama reddeder; "
                          "acil durdurma ve DISARM her zaman çalışır."));
    chk_allow_torpedo = new QCheckBox("Torpido ateşleyebilir");
    chk_allow_arm = new QCheckBox("ARM edebilir");
    chk_allow_mode = new QCheckBox("Otonom / IMU modunu değiştirebilir");
    l->addWidget(chk_allow_torpedo);
    l->addWidget(chk_allow_arm);
    l->addWidget(chk_allow_mode);

    QHBoxLayout *gap = new QHBoxLayout();
    QLabel *gapLbl = new QLabel("Torpidolar arası bekleme");
    gapLbl->setObjectName("stat_name");
    spin_torpedo_gap = new QDoubleSpinBox();
    spin_torpedo_gap->setRange(3.5, 60.0);
    spin_torpedo_gap->setSingleStep(0.5);
    spin_torpedo_gap->setDecimals(1);
    spin_torpedo_gap->setSuffix(" sn");
    gap->addWidget(gapLbl, 1);
    gap->addWidget(spin_torpedo_gap);
    l->addLayout(gap);
    l->addWidget(makeNote("Torpido darbesi 3 sn sürer; bekleme bundan kısa olamaz. "
                          "Sıralı atış için ROV ARMED ve izin açık olmalı."));

    btn_revoke_all = new QPushButton("Tüm İzinleri Kapat");
    l->addWidget(btn_revoke_all);

    lbl_sequence_state = new QLabel("Sıralı atış: yok");
    lbl_sequence_state->setObjectName("stat_name");
    l->addWidget(lbl_sequence_state);
    btn_cancel_sequence = new QPushButton("Sıralı Atışı İptal Et");
    btn_cancel_sequence->setObjectName("btn_emergency");
    btn_cancel_sequence->setMinimumHeight(40);
    btn_cancel_sequence->setEnabled(false);
    l->addWidget(btn_cancel_sequence);
    l->addStretch(1);
    root->addWidget(left);

    QFrame *mid = makeCard();
    QVBoxLayout *m = new QVBoxLayout(mid);
    m->setContentsMargins(18, 16, 18, 16);
    m->setSpacing(10);
    m->addWidget(makeSection("ASİSTANLA KONUŞ"));
    chat_log = new QTextEdit();
    chat_log->setReadOnly(true);
    chat_log->setObjectName("terminal_log");
    m->addWidget(chat_log, 1);
    QHBoxLayout *inRow = new QHBoxLayout();
    chat_input = new QLineEdit();
    chat_input->setPlaceholderText("Örn: IMU durumu nedir?  /  Torpidoları sırayla ateşle");
    chat_input->setMinimumHeight(34);
    btn_send = new QPushButton("Gönder");
    btn_send->setObjectName("btn_connect");
    btn_send->setMinimumHeight(34);
    inRow->addWidget(chat_input, 1);
    inRow->addWidget(btn_send);
    m->addLayout(inRow);
    root->addWidget(mid, 1);

    QFrame *right = makeCard();
    right->setFixedWidth(430);
    QVBoxLayout *r = new QVBoxLayout(right);
    r->setContentsMargins(18, 16, 18, 16);
    r->setSpacing(10);
    r->addWidget(makeSection("CANLI JSON (asistanın okuduğu veri)"));
    json_preview = new QPlainTextEdit();
    json_preview->setReadOnly(true);
    json_preview->setObjectName("terminal_log");
    json_preview->setLineWrapMode(QPlainTextEdit::NoWrap);
    r->addWidget(json_preview, 1);
    root->addWidget(right);

    set_assistant_state("offline");
    set_bridge_active(true);
}

void LlmPage::set_assistant_state(const QString &state) {
    if (state == "ready") {
        lbl_assistant_state->setText("Asistan: ÇEVRİMİÇİ");
        lbl_assistant_state->setStyleSheet("color:#3ddc97;font-weight:bold;");
    } else if (state == "loading") {
        lbl_assistant_state->setText("Asistan: model yükleniyor...");
        lbl_assistant_state->setStyleSheet("color:#f2c14e;font-weight:bold;");
    } else {
        lbl_assistant_state->setText("Asistan: çevrimdışı");
        lbl_assistant_state->setStyleSheet("color:#f87171;font-weight:bold;");
    }
}

void LlmPage::set_bridge_active(bool active) {
    lbl_bridge_state->setText(active ? "JSON köprüsü: AKTİF" : "JSON köprüsü: kapalı");
    lbl_bridge_state->setStyleSheet(active ? "color:#3ddc97;font-weight:bold;" : "color:#f87171;font-weight:bold;");
}

void LlmPage::set_sequence_state(const QString &text, bool running) {
    lbl_sequence_state->setText(text);
    btn_cancel_sequence->setEnabled(running);
}

void LlmPage::append_user(const QString &text) {
    chat_log->append(QString("<span style='color:#8b8e97'>[%1] Sen:</span> %2").arg(stamp(), text.toHtmlEscaped()));
}

void LlmPage::append_assistant(const QString &text, const QString &meta) {
    chat_log->append(QString("<span style='color:#f2c14e'>[%1] Asistan:</span> %2 <span style='color:#5c5f68'>%3</span>")
                         .arg(stamp(), text.toHtmlEscaped().replace("\n", "<br>"), meta.toHtmlEscaped()));
}

void LlmPage::append_system(const QString &text) {
    chat_log->append(QString("<span style='color:#5c5f68'>[%1] %2</span>").arg(stamp(), text.toHtmlEscaped()));
}

void LlmPage::set_preview(const QString &json_text) {
    if (json_preview->toPlainText() == json_text) return;
    const int scroll = json_preview->verticalScrollBar()->value();
    json_preview->setPlainText(json_text);
    json_preview->verticalScrollBar()->setValue(scroll);
}
