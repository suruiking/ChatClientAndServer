#include "mainwindow.h"

#include <QApplication>
#include"loginwindow.h"
#include "networkmanager.h"
#include<QFile>


int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QFile f(":/qss/style.qss");
    if (f.open(QFile::ReadOnly)) {
        a.setStyleSheet(QString::fromUtf8(f.readAll()));
    }
    NetworkManager net;
    LoginWindow login(&net);
    MainWindow mainwin(&net);

    QObject::connect(&login, &LoginWindow::loginSuccess, [&]() {
        mainwin.initAfterLogin();   // ★ 登录成功后刷新标题等
        mainwin.show();
        login.close();
    });

    login.show();

    return a.exec();
}
