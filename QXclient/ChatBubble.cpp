#include "ChatBubble.h"

#include <QDateTime>
#include <QPushButton>
#include <QFileDialog>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPixmap>
#include <QByteArray>

ChatBubble::ChatBubble(Type type,
                       const QString &name,
                       const QString &avatar,
                       const QString &msg,
                       QWidget *parent)
    : QWidget(parent)
{
    initUi(type, name, avatar, msg);
}

void ChatBubble::initUi(Type type,
                        const QString &name,
                        const QString &avatar,
                        const QString &msg)
{
    // 1. 主布局 (水平)
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(10); // 头像和内容区的间距

    // 2. 头像 (Common)
    auto *lbAvatar = new QLabel(this);
    lbAvatar->setFixedSize(40, 40);
    lbAvatar->setScaledContents(true);
    lbAvatar->setStyleSheet(
        "background-color: #e2e8f0; "
        "border-radius: 20px; "           // 圆形头像
        "border: 1px solid #cbd5e1;");
    if (!avatar.isEmpty()) {
        QPixmap pix;
        if (pix.loadFromData(QByteArray::fromBase64(avatar.toLatin1()))) {
            lbAvatar->setPixmap(pix);
        }
    }

    // 3. 内容容器 (垂直布局：上面是名字，下面是内容：文本/图片/文件)
    auto *contentWidget = new QWidget(this);
    auto *contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(4); // 名字和气泡的垂直间距

    // 3.1 名字 Label
    auto *lbName = new QLabel(name, this);
    lbName->setStyleSheet("color: #475569; font-size: 12px; font-weight: 600;");

    QWidget *contentBody = nullptr;

    // ================== 判断消息类型 ==================
    if (msg.startsWith("[FILE]")) {
        // 文件消息：解析 JSON
        QString jsonStr = msg.mid(6);
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        QJsonObject obj = doc.object();

        QString fileName = obj["name"].toString();
        qint64 fileSize  = obj["size"].toVariant().toLongLong();
        QString base64   = obj["data"].toString();

        QString btnText = QString::fromUtf8(u8"📄 %1\n大小: %2 KB")
                              .arg(fileName)
                              .arg(fileSize / 1024);

        auto *btnFile = new QPushButton(btnText, this);
        btnFile->setCursor(Qt::PointingHandCursor);
        btnFile->setStyleSheet(
            "QPushButton { "
            "  text-align: left; "
            "  background-color: #f8fafc; "
            "  border: 1px solid #cbd5e1; "
            "  border-radius: 8px; "
            "  padding: 8px 12px; "
            "  color: #334155; font-size: 13px; "
            "}"
            "QPushButton:hover { background-color: #e2e8f0; }");

        connect(btnFile, &QPushButton::clicked, this,
                [this, fileName, base64]() {
                    QString savePath = QFileDialog::getSaveFileName(
                        this,
                        QString::fromUtf8(u8"保存文件"),
                        fileName);
                    if (savePath.isEmpty())
                        return;
                    QFile out(savePath);
                    if (!out.open(QIODevice::WriteOnly))
                        return;
                    out.write(QByteArray::fromBase64(base64.toLatin1()));
                    out.close();
                    QMessageBox::information(
                        this,
                        QString::fromUtf8(u8"成功"),
                        QString::fromUtf8(u8"文件已保存"));
                });
        contentBody = btnFile;
    } else if (msg.startsWith("[IMAGE]")) {
        // 图片消息
        QString base64 = msg.mid(7);
        QByteArray bytes = QByteArray::fromBase64(base64.toLatin1());
        QPixmap pm;
        pm.loadFromData(bytes);

        auto *lbImg = new QLabel(this);
        lbImg->setPixmap(pm);
        lbImg->setScaledContents(true);
        lbImg->setMaximumWidth(220);
        lbImg->setMaximumHeight(220);
        contentBody = lbImg;
    } else {
        // 普通文本消息
        auto *lbMsg = new QLabel(msg, this);
        lbMsg->setWordWrap(true);
        lbMsg->setTextInteractionFlags(Qt::TextSelectableByMouse);
        lbMsg->setMaximumWidth(400);
        contentBody = lbMsg;
    }

    if (type == Me) {
        // --- 右侧布局 (我) ---
        if (auto *lbText = qobject_cast<QLabel *>(contentBody)) {
            // 只对普通文本应用气泡样式
            lbText->setStyleSheet(
                "background-color: #0ea5e9; "
                "color: white; "
                "border-radius: 12px; "
                "border-top-right-radius: 2px; "
                "padding: 8px 12px; "
                "font-size: 14px;");
        }

        mainLayout->addStretch();
        contentLayout->addWidget(lbName, 0, Qt::AlignRight);
        if (contentBody)
            contentLayout->addWidget(contentBody, 0, Qt::AlignRight);
        mainLayout->addWidget(contentWidget);
        mainLayout->addWidget(lbAvatar);
    } else if (type == Other) {
        // --- 左侧布局 (别人) ---
        if (auto *lbText = qobject_cast<QLabel *>(contentBody)) {
            lbText->setStyleSheet(
                "background-color: #ffffff; "
                "color: #1e293b; "
                "border: 1px solid #e2e8f0; "
                "border-radius: 12px; "
                "border-top-left-radius: 2px; "
                "padding: 8px 12px; "
                "font-size: 14px;");
        }

        mainLayout->addWidget(lbAvatar);
        contentLayout->addWidget(lbName, 0, Qt::AlignLeft);
        if (contentBody)
            contentLayout->addWidget(contentBody, 0, Qt::AlignLeft);
        mainLayout->addWidget(contentWidget);
        mainLayout->addStretch();
    } else {
        // --- 系统消息 ---
        delete lbAvatar;
        delete contentWidget;

        auto *sysLabel = new QLabel(msg, this);
        sysLabel->setAlignment(Qt::AlignCenter);
        // 允许多行显示，由 item 的 sizeHint 决定最终高度
        sysLabel->setWordWrap(true);
        sysLabel->setStyleSheet(
            "background-color: #e2e8f0; "
            "color:#475569; "
            "font-size:12px; "
            "font-weight:600; "
            "padding: 6px 12px; "
            "border-radius: 12px;");

        auto *sysLayout = new QHBoxLayout(this);
        sysLayout->setContentsMargins(0, 6, 0, 6); // 与上下消息拉开一点距离
        sysLayout->addStretch();
        sysLayout->addWidget(sysLabel);
        sysLayout->addStretch();
        setLayout(sysLayout);
    }
}



