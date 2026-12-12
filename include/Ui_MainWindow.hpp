#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QWidget>
#include <QHBoxLayout>
#include <QPushButton>

#include "RovPanel.hpp"
#include "LlmPage.hpp"

class QStackedWidget;

class Ui_MainWindow {
public:
    QWidget *main_widget;
    QHBoxLayout *main_layout;

    QHBoxLayout *panels_layout;
    RovPanel *anaRovPanel;
    RovPanel *miniRovPanel;
    QPushButton *btn_nav_both;
    QPushButton *btn_nav_ana;
    QPushButton *btn_nav_mini;
    QPushButton *btn_nav_llm;
    QStackedWidget *stack;
    LlmPage *llmPage;
    QPushButton *btn_settings;
    QPushButton *btn_exit;

    void setupUi(QWidget *MainWindow);
    void apply_styles(QWidget *MainWindow);
};

#endif // UI_MAINWINDOW_H
