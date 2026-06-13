#include <QApplication>

#include "ui/dp_app_loginwindow.h"
#include "ui/dp_app_homewindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    LoginWindow loginWin;

    QObject::connect(&loginWin, &LoginWindow::sigLoginSucceeded,
                     [&loginWin](const QString &username) {
        HomeWindow *homeWin = new HomeWindow(username);
        homeWin->setAttribute(Qt::WA_DeleteOnClose);
        homeWin->show();
        loginWin.close();
    });

    loginWin.show();

    return app.exec();
}
