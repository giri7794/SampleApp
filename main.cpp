#include <QApplication>
#include <QSettings>
#include <string>

#include "ui/dp_app_loginwindow.h"
#include "ui/dp_app_homewindow.h"
#include "module/logging/dp_wrp_loggingpro.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    /* Read product ID from settings.ini for log file naming. */
    const QString appDir = app.applicationDirPath();
    QSettings cfg(appDir + QLatin1String("/settings.ini"), QSettings::IniFormat);
    const std::string productId =
        cfg.value(QLatin1String("product_id"), QLatin1String("PRODUCT"))
           .toString().toStdString();
    const std::string reportsDir = (appDir + QLatin1String("/Reports")).toStdString();

    InitializeLogging(productId.c_str(), reportsDir.c_str());
    LogAction("system", "Application", "Startup", "SUCCESS");

    LoginWindow loginWin;

    QObject::connect(&loginWin, &LoginWindow::sigLoginSucceeded,
                     [&loginWin](const QString &username) {
        HomeWindow *homeWin = new HomeWindow(username);
        homeWin->setAttribute(Qt::WA_DeleteOnClose);
        homeWin->showMaximized();
        loginWin.close();
    });

    loginWin.show();

    const int result = app.exec();

    LogAction("system", "Application", "Shutdown", "SUCCESS");
    ShutdownLogging();

    return result;
}
