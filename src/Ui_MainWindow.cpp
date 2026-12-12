#include "Ui_MainWindow.hpp"

#include <QLabel>
#include <QFrame>
#include <QVBoxLayout>
#include <QButtonGroup>
#include <QStackedWidget>
#include "AtaturkBanner.hpp"
#include "HitabeDialog.hpp"

void Ui_MainWindow::setupUi(QWidget *MainWindow) {
    MainWindow->setWindowTitle("Su Altı ROV Kontrol Arayüzü");
    MainWindow->setObjectName("app_root");
    main_widget = MainWindow;

    main_layout = new QHBoxLayout(MainWindow);
    main_layout->setContentsMargins(14, 14, 14, 14);
    main_layout->setSpacing(14);

    QFrame *sidebar = new QFrame();
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(96);
    QVBoxLayout *side = new QVBoxLayout(sidebar);
    side->setContentsMargins(10, 16, 10, 16);
    side->setSpacing(6);

    AtaturkBanner *banner = new AtaturkBanner();
    banner->setFixedHeight(44);
    QObject::connect(banner, &AtaturkBanner::clicked, MainWindow, [MainWindow]() {
        HitabeDialog dialog(MainWindow);
        dialog.exec();
    });
    side->addWidget(banner);
    side->addSpacing(4);

    QLabel *brand = new QLabel("SuGaca");
    brand->setObjectName("brand");
    brand->setAlignment(Qt::AlignCenter);
    side->addWidget(brand);
    side->addSpacing(14);

    auto makeNav = [&](const QString &text, const QString &tip, bool checkable) {
        QPushButton *b = new QPushButton(text);
        b->setObjectName("nav_btn");
        b->setCheckable(checkable);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(58);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };

    btn_nav_both = makeNav("◫\nİkili", "Ana ve Mini ROV yan yana", true);
    btn_nav_ana  = makeNav("▣\nAna", "Sadece Ana ROV", true);
    btn_nav_mini = makeNav("▢\nMini", "Sadece Mini ROV", true);
    btn_nav_llm  = makeNav("✦\nLLM", "LLM asistan: JSON köprüsü, izinler, sohbet", true);
    btn_nav_both->setChecked(true);
    QButtonGroup *navGroup = new QButtonGroup(MainWindow);
    navGroup->setExclusive(true);
    navGroup->addButton(btn_nav_both);
    navGroup->addButton(btn_nav_ana);
    navGroup->addButton(btn_nav_mini);
    navGroup->addButton(btn_nav_llm);
    side->addWidget(btn_nav_both);
    side->addWidget(btn_nav_ana);
    side->addWidget(btn_nav_mini);
    side->addWidget(btn_nav_llm);
    side->addStretch(1);

    btn_settings = makeNav("⚙\nAyarlar", "Ağ ve kontrol ayarları", false);
    btn_exit     = makeNav("⏻\nÇıkış", "Uygulamayı kapat", false);
    btn_settings->setObjectName("btn_settings");
    btn_exit->setObjectName("btn_exit");
    side->addWidget(btn_settings);
    side->addWidget(btn_exit);

    main_layout->addWidget(sidebar);

    stack = new QStackedWidget();
    QWidget *dashboard = new QWidget();
    panels_layout = new QHBoxLayout(dashboard);
    panels_layout->setContentsMargins(0, 0, 0, 0);
    panels_layout->setSpacing(14);

    anaRovPanel  = new RovPanel("ANA ROV",  false);
    miniRovPanel = new RovPanel("MİNİ ROV", true);

    panels_layout->addWidget(anaRovPanel,  1);
    panels_layout->addWidget(miniRovPanel, 1);
    llmPage = new LlmPage();
    stack->addWidget(dashboard);
    stack->addWidget(llmPage);
    main_layout->addWidget(stack, 1);

    QObject::connect(btn_nav_both, &QPushButton::clicked, MainWindow, [this]() {
        stack->setCurrentIndex(0);
        anaRovPanel->show();
        miniRovPanel->show();
    });
    QObject::connect(btn_nav_ana, &QPushButton::clicked, MainWindow, [this]() {
        stack->setCurrentIndex(0);
        anaRovPanel->show();
        miniRovPanel->hide();
    });
    QObject::connect(btn_nav_mini, &QPushButton::clicked, MainWindow, [this]() {
        stack->setCurrentIndex(0);
        anaRovPanel->hide();
        miniRovPanel->show();
    });
    QObject::connect(btn_nav_llm, &QPushButton::clicked, MainWindow, [this]() {
        stack->setCurrentIndex(1);
    });
    QObject::connect(btn_exit, &QPushButton::clicked, MainWindow, [MainWindow]() {
        MainWindow->window()->close();
    });

    apply_styles(MainWindow->window());
}

void Ui_MainWindow::apply_styles(QWidget *MainWindow) {
    const QString style = R"(
    QWidget {
        background: transparent;
        color: #e9eaee;
        font-family: 'Inter', 'DejaVu Sans', 'Segoe UI', sans-serif;
        font-size: 12px;
    }
    QMainWindow, QWidget#app_root, QDialog, QMessageBox {
        background-color: #0b0c0f;
    }
    QToolTip {
        background-color: #1d1e23;
        color: #e9eaee;
        border: 1px solid #2a2b33;
        padding: 4px 8px;
    }

    QFrame#sidebar {
        background-color: #111216;
        border: 1px solid #1d1e24;
        border-radius: 24px;
    }
    QLabel#brand {
        background-color: #e9eaee;
        color: #0b0c0f;
        font-size: 13px;
        font-weight: 800;
        border-radius: 14px;
        min-height: 46px;
        max-height: 46px;
    }
    QPushButton#nav_btn, QPushButton#btn_settings, QPushButton#btn_exit {
        background-color: transparent;
        color: #7b7e87;
        border: none;
        border-radius: 16px;
        font-size: 12px;
        font-weight: 600;
        padding: 6px 0;
    }
    QPushButton#nav_btn:hover, QPushButton#btn_settings:hover {
        background-color: #1b1c21;
        color: #e9eaee;
    }
    QPushButton#nav_btn:checked {
        background-color: #26272e;
        color: #ffffff;
    }
    QPushButton#btn_exit:hover {
        background-color: #3a1a1d;
        color: #f87171;
    }

    QFrame#card {
        background-color: #16171b;
        border: 1px solid #1f2026;
        border-radius: 20px;
    }
    QFrame#tile {
        background-color: #1d1e23;
        border-radius: 12px;
    }
    QFrame#divider {
        background-color: #24252c;
        border: none;
    }

    QLabel#card_title {
        font-size: 17px;
        font-weight: 700;
        color: #f4f5f7;
    }
    QLabel#section_label {
        font-size: 10px;
        font-weight: 700;
        color: #7b7e87;
    }
    QLabel#hint_label {
        font-size: 10px;
        color: #5c5f68;
    }
    QLabel#stat_name {
        color: #8b8e97;
    }
    QLabel#stat_value {
        font-size: 12px;
        color: #8b8e97;
    }
    QLabel#hud_val {
        font-size: 13px;
        font-weight: 700;
        color: #f4f5f7;
    }
    QLabel#big_val {
        font-size: 22px;
        font-weight: 700;
        color: #f2c14e;
    }
    QLabel#att_title {
        font-size: 9px;
        font-weight: 700;
        color: #7b7e87;
    }
    QLabel#attval {
        font-size: 15px;
        font-weight: 700;
        color: #f4f5f7;
    }
    QLabel#servo_status, QLabel#lamp_status {
        font-size: 13px;
        font-weight: 700;
    }
    QLabel#lbl_status {
        font-size: 11px;
        color: #8b8e97;
    }

    QLabel#cam_stream {
        background-color: #050506;
        color: #5c5f68;
        border-radius: 14px;
        font-size: 14px;
    }
    QLabel#cam_fps, QLabel#cam_res, QLabel#cam_bitrate, QLabel#cam_ping {
        background-color: #1d1e23;
        color: #e9eaee;
        font-size: 11px;
        font-weight: 600;
        border-radius: 10px;
        padding: 4px 8px;
    }
    QLabel#cam_fps  { color: #3ddc97; }
    QLabel#cam_ping { color: #f2c14e; }

    QLabel#pad_status {
        font-size: 12px;
        color: #f87171;
        font-weight: 700;
    }
    QLabel#pad_axes {
        color: #8b8e97;
    }
    QLabel#pad_buttons {
        color: #f2c14e;
        font-weight: 700;
    }

    QPushButton {
        background-color: #202127;
        color: #e9eaee;
        border: 1px solid #2a2b33;
        border-radius: 10px;
        padding: 5px 12px;
        font-weight: 600;
    }
    QPushButton:hover   { background-color: #2a2b33; }
    QPushButton:pressed { background-color: #34353e; }

    QPushButton#btn_connect, QPushButton#btn_stabilize {
        background-color: #e9eaee;
        color: #0b0c0f;
        border: none;
        border-radius: 12px;
        font-size: 13px;
        font-weight: 700;
    }
    QPushButton#btn_connect:hover, QPushButton#btn_stabilize:hover { background-color: #ffffff; }
    QPushButton#btn_connect:pressed, QPushButton#btn_stabilize:pressed { background-color: #c9cbd2; }

    QPushButton#dir_btn {
        background-color: #202127;
        border: 1px solid #2a2b33;
        border-radius: 14px;
        font-size: 12px;
        font-weight: 700;
        padding: 0;
    }
    QPushButton#dir_btn:pressed {
        background-color: #f2c14e;
        color: #0b0c0f;
        border: 1px solid #f2c14e;
    }

    QPushButton#btn_emergency {
        background-color: #dc2626;
        color: #ffffff;
        font-size: 13px;
        font-weight: 800;
        border: none;
        border-radius: 14px;
    }
    QPushButton#btn_emergency:hover   { background-color: #ef4444; }
    QPushButton#btn_emergency:pressed { background-color: #991b1b; }

    QPushButton#cmd_btn {
        background-color: #202127;
        border: 1px solid #2a2b33;
        font-size: 11px;
        padding: 4px 4px;
    }
    QPushButton#cmd_btn:hover { background-color: #2a2b33; }

    QPushButton#btn_snapshot, QPushButton#btn_record {
        background-color: #202127;
        color: #f4f5f7;
        border: 1px solid #2a2b33;
        border-radius: 12px;
        padding: 5px 9px;
        font-size: 11px;
    }
    QPushButton#btn_snapshot:hover, QPushButton#btn_record:hover {
        background-color: #2a2b33;
    }

    QComboBox {
        background-color: #202127;
        color: #e9eaee;
        border: 1px solid #2a2b33;
        border-radius: 9px;
        padding: 3px 8px;
    }
    QComboBox QAbstractItemView {
        background-color: #1d1e23;
        color: #e9eaee;
        border: 1px solid #2a2b33;
        selection-background-color: #34353e;
        outline: none;
    }

    QLineEdit, QSpinBox, QDoubleSpinBox {
        background-color: #202127;
        color: #e9eaee;
        border: 1px solid #2a2b33;
        border-radius: 8px;
        padding: 3px 8px;
        selection-background-color: #34353e;
    }
    QCheckBox {
        spacing: 8px;
    }
    QCheckBox::indicator {
        width: 16px;
        height: 16px;
        border-radius: 5px;
        border: 1px solid #3a3b44;
        background-color: #202127;
    }
    QCheckBox::indicator:checked {
        background-color: #f2c14e;
        border: 1px solid #f2c14e;
    }
    QSpinBox, QDoubleSpinBox, QLineEdit {
        min-height: 24px;
    }
    QDialog QPushButton {
        min-height: 24px;
    }
    QGroupBox {
        border: 1px solid #24252c;
        border-radius: 14px;
        margin-top: 14px;
        padding-top: 10px;
        font-weight: 600;
    }
    QGroupBox::title {
        subcontrol-origin: margin;
        left: 14px;
        padding: 0 6px;
        color: #8b8e97;
    }

    QProgressBar {
        border: none;
        background-color: #26272e;
        border-radius: 3px;
    }
    QProgressBar::chunk {
        background-color: #f2c14e;
        border-radius: 3px;
    }

    QTextEdit#terminal_log, QPlainTextEdit#terminal_log {
        background-color: #0f1013;
        color: #8fb4ff;
        font-family: 'DejaVu Sans Mono', 'Courier New', monospace;
        font-size: 11px;
        border: 1px solid #1f2026;
        border-radius: 16px;
        padding: 6px 10px;
    }
    QScrollBar:vertical {
        background: transparent;
        width: 8px;
        margin: 4px 2px;
    }
    QScrollBar::handle:vertical {
        background: #2f3037;
        border-radius: 3px;
        min-height: 24px;
    }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    QStatusBar {
        background: transparent;
        color: #8b8e97;
    }
    )";
    MainWindow->setStyleSheet(style);
}
