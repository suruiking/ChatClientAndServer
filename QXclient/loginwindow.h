#ifndef LOGINWINDOW_H
#define LOGINWINDOW_H

#include <QWidget>
#include "protocol.h"

class NetworkManager;
namespace Ui {
class LoginWindow;
}

class LoginWindow : public QWidget
{
    Q_OBJECT

public:
    explicit LoginWindow(NetworkManager*net,QWidget *parent = nullptr);
    ~LoginWindow();

    //绘画事件
     void paintEvent(QPaintEvent *event) override;  //画出了登录界面的背景

signals:
    void loginSuccess();

private slots:
    void on_btnLogin_clicked();//点击登录按钮
    void on_btnRegister_clicked();//点击注册按钮



    void onLoginResult(const LoginResponse &resp);//统一处理登录结果
    void onRegisterResult(const RegisterResponse &resp); // ★ 新增：注册结果
    void onNetworkError(const QString &msg);//处理网络错误

private:
    Ui::LoginWindow *ui;
    NetworkManager *m_socket;
};

#endif // LOGINWINDOW_H
