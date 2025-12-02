#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "chatserver.h"
#include <QMessageBox>
#include <QFile>
#include <QTextStream>
#include <QDateTime>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    ,m_server(new ChatServer(this))
{
    ui->setupUi(this);
    setWindowTitle("ChatServer 控制台");
    this->setWindowIcon(QIcon(":/res/pp1.png"));

    // 加载样式表（优先从资源文件，如果失败则使用内置样式） 
    QFile styleFile(":/qss/server_style.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream stream(&styleFile);
        QString style = stream.readAll();
        this->setStyleSheet(style);
        styleFile.close();
    } else {
        // 资源没加载成功时的兜底样式（方便你立刻看到明显变化）
        this->setStyleSheet(
            "QMainWindow{background-color:#f8fafc;}"
            "QWidget{font-family:'Segoe UI','Microsoft YaHei';font-size:13px;color:#1e293b;}"
            "#widgetTop{background-color:#ffffff;border-bottom:1px solid #e2e8f0;padding:16px 20px;}"
            "#editPort{background-color:#f1f5f9;border:2px solid #e2e8f0;border-radius:8px;padding:6px 10px;}"
            "#btnStart{background-color:#6366f1;color:white;border-radius:8px;padding:8px 20px;font-weight:600;}"
            "#btnStart:hover{background-color:#4f46e5;}"
            "QGroupBox{background-color:#ffffff;border:2px solid #e2e8f0;border-radius:12px;"
            "margin-top:12px;padding-top:16px;font-weight:700;}"
            "QGroupBox::title{subcontrol-origin:margin;subcontrol-position:top left;"
            "left:16px;padding:0 8px;background-color:#ffffff;color:#475569;}"
            "#textLog{background-color:#0f172a;color:#e2e8f0;border-radius:8px;padding:10px;"
            "font-family:'Consolas','Courier New';font-size:12px;}"
        );
    }

    ui->labelStatus->setText("未启动");
    ui->labelStatus->setProperty("state", "stopped");
    ui->labelStatus->style()->unpolish(ui->labelStatus);
    ui->labelStatus->style()->polish(ui->labelStatus);
    ui->editPort->setText("12345");

    // 设置日志区域字体
    QFont logFont("Consolas", 10);
    logFont.setStyleHint(QFont::Monospace);
    ui->textLog->setFont(logFont);

    // 服务器日志 -> 界面日志
    connect(m_server, &ChatServer::logMessage,
            this, &MainWindow::onLogMessage);
     // 有客户端连上/断开 -> 列表更新
    connect(m_server, &ChatServer::clientConnected,
            this, &MainWindow::onClientConnected);
    connect(m_server, &ChatServer::clientDisconnected,
            this, &MainWindow::onClientDisconnected);
}

MainWindow::~MainWindow()
{
    if (m_server) {
        // 优雅停一下服务器（stop 下面会加）
        m_server->stop();
    }
    delete ui;
}

void MainWindow::startServer()
{
    if (!m_server) {
        QMessageBox::critical(this, "错误", "服务器对象不存在");
        return;
    }

    bool ok = false;
    quint16 port = ui->editPort->text().toUShort(&ok);
    if (!ok || port == 0) {
        QMessageBox::warning(this, "提示", "端口号不合法");
        return;
    }

    if (!m_server->start(port)) {
        QMessageBox::warning(this, tr("启动失败"),
                             tr("端口 %1 启动服务器失败").arg(port));
        onLogMessage(tr("启动服务器失败，端口：%1").arg(port));
        m_running = false;
        return;
    }

    m_running = true;
    ui->labelStatus->setText(tr("监听中：%1").arg(port));
    ui->labelStatus->setProperty("state", "running");
    ui->labelStatus->style()->unpolish(ui->labelStatus);
    ui->labelStatus->style()->polish(ui->labelStatus);
    ui->btnStart->setText(tr("停止服务器"));
    ui->btnStart->setProperty("state", "running");
    ui->btnStart->style()->unpolish(ui->btnStart);
    ui->btnStart->style()->polish(ui->btnStart);
    onLogMessage(tr("✓ 服务器已启动，端口：%1").arg(port));
}

void MainWindow::stopServer()
{
    if (!m_server || !m_running)
        return;

    m_server->stop();   // 下面会实现
    onLogMessage(tr("服务器已停止"));

    m_running = false;
    ui->labelStatus->setText("未启动");
    ui->labelStatus->setProperty("state", "stopped");
    ui->labelStatus->style()->unpolish(ui->labelStatus);
    ui->labelStatus->style()->polish(ui->labelStatus);
    ui->btnStart->setText(tr("启动服务器"));
    ui->btnStart->setProperty("state", "stopped");
    ui->btnStart->style()->unpolish(ui->btnStart);
    ui->btnStart->style()->polish(ui->btnStart);
    ui->listClients->clear();     // 清空在线列表
}

//启动按钮
void MainWindow::on_btnStart_clicked()
{
    if (!m_running) {
        startServer();
    } else {
        stopServer();
    }


}

//服务器有任何运行信息，都推到 UI 上显示
void MainWindow::onLogMessage(const QString &msg)
{
    QString timestamp = QDateTime::currentDateTime().toString("[yyyy-MM-dd HH:mm:ss]");
    QString formattedMsg = QString("<span style='color: #94a3b8;'>%1</span> "
                                   "<span style='color: #e2e8f0;'>%2</span>")
                              .arg(timestamp, msg);
    ui->textLog->append(formattedMsg);
    // 自动滚动到底部
    QTextCursor cursor = ui->textLog->textCursor();
    cursor.movePosition(QTextCursor::End);
    ui->textLog->setTextCursor(cursor);
}

//有客户端连上服务器时，更新“在线客户端列表”。
void MainWindow::onClientConnected(const QString &peer)
{
    QString formattedPeer = QString("🟢 %1").arg(peer);
    ui->listClients->addItem(formattedPeer);
    onLogMessage(QString("客户端连接: %1").arg(peer));
}

//有客户端断开时，从在线列表里删除这个客户端
void MainWindow::onClientDisconnected(const QString &peer)
{
    // 查找并删除匹配的项（可能带🟢前缀）
    for (int i = 0; i < ui->listClients->count(); ++i) {
        QListWidgetItem *item = ui->listClients->item(i);
        if (item && item->text().contains(peer)) {
            delete item;
            break;
        }
    }
    onLogMessage(QString("客户端断开: %1").arg(peer));
}
