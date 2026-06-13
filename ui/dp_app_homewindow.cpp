/**
 * @file dp_app_homewindow.cpp
 * @brief Home window implementation.
 */

#include "dp_app_homewindow.h"
#include "ui_dp_app_homewindow.h"

#include "dp_app_aboutpage.h"

HomeWindow::HomeWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_ui(new Ui::HomeWindow)
    , m_aboutPage(nullptr)
{
    m_ui->setupUi(this);

    m_aboutPage = new AboutPage(this);
    m_ui->stkPages->addWidget(m_aboutPage);
    m_ui->stkPages->setCurrentIndex(0);
}

HomeWindow::~HomeWindow()
{
    delete m_ui;
}
