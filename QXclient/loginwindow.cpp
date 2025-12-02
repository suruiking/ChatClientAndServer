#include "loginwindow.h"
#include "ui_loginwindow.h"
#include"usermanager.h"
#include"networkmanager.h"
#include<QMessageBox>
#include <QInputDialog>
#include <QPainter>
#include <QLinearGradient>

LoginWindow::LoginWindow(NetworkManager *net,QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::LoginWindow)
    ,m_socket(net)
{
    ui->setupUi(this);
    this->setWindowIcon(QIcon(":/res/staff_1024.jpg"));

    this->setFixedSize(360, 500);

    connect(m_socket, &NetworkManager::loginResult,
            this, &LoginWindow::onLoginResult);
    //其实就套接字发送了注册结果信号，然后就调用回应的函数
    connect(m_socket, &NetworkManager::registerResult,
            this, &LoginWindow::onRegisterResult);   // ★ 新增
    connect(m_socket, &NetworkManager::errorOccured,
            this, &LoginWindow::onNetworkError);
}

LoginWindow::~LoginWindow()
{
    delete ui;
}

void LoginWindow::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient g(rect().topLeft(), rect().bottomLeft());
    g.setColorAt(0.0, QColor("#e7f6ff"));   // 顶部浅蓝
    g.setColorAt(0.5, QColor("#f4f9ff"));   // 过渡
    g.setColorAt(1.0, QColor("#ffffff"));   // 底部白色

    p.fillRect(rect(), g);

    QWidget::paintEvent(event);
}

//登录
void LoginWindow::on_btnLogin_clicked()
{
    QString acc = ui->lineEditAccount->text().trimmed();
    QString pwd = ui->lineEditPassword->text();

    if (acc.isEmpty() || pwd.isEmpty()) {
        QMessageBox::warning(this, "提示", "账号和密码不能为空");
        return;
    }
    UserManager::instance()->setAccount(acc);
    QString host = "127.0.0.1";
    quint16 port = 12345;

     m_socket->connectToServer(host, port);

    // 2. 组装请求
    LoginRequest req;
    req.account = acc;
    req.password = pwd;
    m_socket->sendLoginRequest(req);


}
//注册按钮
void LoginWindow::on_btnRegister_clicked()
{
    // 1. 先向用户要账号
    bool ok = false;
    QString acc = QInputDialog::getText(
        this,
        "注册",
        "请输入账号：",
        QLineEdit::Normal,
        "",
        &ok);
    acc = acc.trimmed();
    if (!ok || acc.isEmpty()) {
        // 用户取消或者没输，直接返回，不弹什么警告
        return;
    }

    // 2. 再要密码
    QString pwd = QInputDialog::getText(
        this,
        "注册",
        "请输入密码：",
        QLineEdit::Password,
        "",
        &ok);
    if (!ok || pwd.isEmpty()) {
        return;
    }

    // 3. 再要昵称（可以默认用账号）
    QString nickname = QInputDialog::getText(
        this,
        "注册",
        "请输入昵称：",
        QLineEdit::Normal,
        acc,
        &ok);
    nickname = nickname.trimmed();
    if (!ok || nickname.isEmpty()) {
        return;
    }

    // 4. 连接服务器
    UserManager::instance()->setAccount(acc);
    QString host = "127.0.0.1";
    quint16 port = 12345;
    m_socket->connectToServer(host, port);

    // 5. 发送注册请求
    RegisterRequest req;
    req.account  = acc;
    req.password = pwd;
    req.nickname = nickname;
    m_socket->sendRegisterRequest(req);
}

//统一处理登录结果
void LoginWindow::onLoginResult(const LoginResponse &resp)
{
    if(resp.code!=0){
        QMessageBox::warning(this, "失败", resp.msg);
        return;
    }
    UserManager::instance()->setLoginInfo(resp);

    emit loginSuccess();//发出信号
}

//处理注册结果的回应
void LoginWindow::onRegisterResult(const RegisterResponse &resp)
{
    if (resp.code != 0) {
        QMessageBox::warning(this, "注册失败", resp.msg);
        return;
    }

    QMessageBox::information(this, "注册成功", "注册成功，请使用该账号登录");
}

void LoginWindow::onNetworkError(const QString &msg)
{
QMessageBox::warning(this, "网络错误", msg);
}
