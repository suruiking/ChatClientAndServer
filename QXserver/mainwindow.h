#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include"chatserver.h"


QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    //打开和停止服务器
    void startServer();
    void stopServer();


private slots:
    void on_btnStart_clicked();   // 启动服务器按钮

    void onLogMessage(const QString &msg);
    void onClientConnected(const QString &peer);
    void onClientDisconnected(const QString &peer);
private:
    Ui::MainWindow *ui;
    ChatServer *m_server;         // 服务器核心对象
     bool m_running = false; //是否在运行
};
#endif // MAINWINDOW_H
