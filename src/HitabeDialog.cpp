#include "HitabeDialog.hpp"

#include "AtaturkBanner.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {
const char *kHitabe[] = {
    "Ey Türk gençliği! Birinci vazifen, Türk istiklâlini, Türk Cumhuriyetini, ilelebet muhafaza ve müdafaa etmektir.",
    "Mevcudiyetinin ve istikbalinin yegâne temeli budur. Bu temel, senin en kıymetli hazinendir. İstikbalde dahi, seni bu hazineden mahrum etmek isteyecek dahilî ve haricî bedhahların olacaktır. Bir gün, istiklâl ve cumhuriyeti müdafaa mecburiyetine düşersen, vazifeye atılmak için içinde bulunacağın vaziyetin imkân ve şeraitini düşünmeyeceksin! Bu imkân ve şerait, çok namüsait bir mahiyette tezahür edebilir. İstiklâl ve cumhuriyetine kastedecek düşmanlar, bütün dünyada emsali görülmemiş bir galibiyetin mümessili olabilirler. Cebren ve hile ile aziz vatanın bütün kaleleri zaptedilmiş, bütün tersanelerine girilmiş, bütün orduları dağıtılmış ve memleketin her köşesi bilfiil işgal edilmiş olabilir. Bütün bu şeraitten daha elîm ve daha vahim olmak üzere, memleketin dahilinde iktidara sahip olanlar gaflet ve dalâlet ve hattâ hıyanet içinde bulunabilirler. Hattâ bu iktidar sahipleri şahsî menfaatlerini, müstevlilerin siyasî emelleriyle tevhit edebilirler. Millet, fakr u zaruret içinde harap ve bîtap düşmüş olabilir.",
    "Ey Türk istikbalinin evlâdı! İşte, bu ahval ve şerait içinde dahi vazifen, Türk istiklâl ve cumhuriyetini kurtarmaktır! Muhtaç olduğun kudret, damarlarındaki asil kanda mevcuttur!",
};
}

HitabeDialog::HitabeDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Gençliğe Hitabe");
    setModal(true);
    resize(720, 780);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 18);
    root->setSpacing(10);

    AtaturkBanner *banner = new AtaturkBanner();
    banner->setClickable(false);
    banner->setFixedSize(240, 124);
    root->addWidget(banner, 0, Qt::AlignHCenter);

    QLabel *title = new QLabel("GENÇLİĞE HİTABE");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("color:#e9eaee;font-size:20px;font-weight:800;letter-spacing:3px;");
    root->addWidget(title);

    QTextEdit *text = new QTextEdit();
    text->setReadOnly(true);
    text->setFrameShape(QFrame::NoFrame);
    QString html;
    for (const char *p : kHitabe) {
        html += QString("<p style=\"margin:0 0 14px 0;line-height:150%%;\">%1</p>").arg(QString::fromUtf8(p));
    }
    text->setHtml(QString("<div style=\"font-size:15px;color:#d6d8de;\">%1</div>").arg(html));
    root->addWidget(text, 1);

    QLabel *sign = new QLabel("Mustafa Kemal Atatürk  ·  Nutuk, 1927");
    sign->setAlignment(Qt::AlignRight);
    sign->setStyleSheet("color:#f87171;font-size:13px;font-weight:700;");
    root->addWidget(sign);

    QHBoxLayout *row = new QHBoxLayout();
    row->addStretch(1);
    QPushButton *close = new QPushButton("Kapat");
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    row->addWidget(close);
    root->addLayout(row);
}
