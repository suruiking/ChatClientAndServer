#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "usermanager.h"
#include "ChatBubble.h"
#include "FriendItemWidget.h"

#include <QDateTime>
#include <QDebug>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPixmap>
#include <QTextBlockFormat>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextEdit>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGridLayout>
#include <QPushButton>
#include <QBuffer>
#include <QImage>
#include <QMouseEvent>
#include <QByteArray>

namespace {
QString escapeHtml(const QString &text)
{
    QString s = text;
    s.replace("&", "&amp;");
    s.replace("<", "&lt;");
    s.replace(">", "&gt;");
    s.replace("\"", "&quot;");
    s.replace("'", "&#39;");
    s.replace("\n", "<br>");
    return s;
}

QPixmap pixmapFromBase64(const QString &base64)
{
    if (base64.isEmpty())
        return QPixmap();
    QPixmap pix;
    if (!pix.loadFromData(QByteArray::fromBase64(base64.toLatin1())))
        return QPixmap();
    return pix;
}

void setLabelAvatar(QLabel *label, const QString &base64, const QString &fallbackResource)
{
    if (!label)
        return;

    QPixmap pix = pixmapFromBase64(base64);
    if (pix.isNull() && !fallbackResource.isEmpty()) {
        pix.load(fallbackResource);
    }
    if (!pix.isNull()) {
        label->setPixmap(pix);
    } else {
        label->setPixmap(QPixmap());
    }
}
}

MainWindow::MainWindow(NetworkManager *net, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_socket(net)
    , m_currentChatUserId(QString())
{
    ui->setupUi(this);
    setWindowTitle("ChatPlus");


     this->setWindowIcon(QIcon(":/res/staff_1024.jpg"));

    ui->labelProfile->installEventFilter(this);
    ui->labelProfile->setCursor(Qt::PointingHandCursor);

    ui->listWidgetMessages->setSelectionMode(QAbstractItemView::NoSelection);
    ui->listWidgetMessages->setFocusPolicy(Qt::NoFocus);
    // 系统消息和普通消息高度不一样，关闭统一行高，按各自 sizeHint 渲染
    ui->listWidgetMessages->setUniformItemSizes(false);

    initChatSessionList();
    m_currentSessionId = "group";
    ui->labelTargetName->setText("Group Chat");

    connect(m_socket, &NetworkManager::textMessageArrived,
            this, &MainWindow::onTextMessageArrived);
    connect(m_socket, &NetworkManager::systemMessageArrived,
            this, &MainWindow::onSystemMessageArrived);
    connect(ui->listWidgetChat, &QListWidget::itemClicked,
            this, &MainWindow::onOnlineUserItemClicked);
    connect(m_socket, &NetworkManager::onlineUsersUpdated,
            this, &MainWindow::onOnlineUsersUpdated);
    connect(m_socket, &NetworkManager::errorOccured,
            this, [this](const QString &msg) {
                if (auto *listWidget = findChild<QListWidget*>("listWidgetMessages")) {
                    auto *item = new QListWidgetItem(listWidget);
                    auto *bubble = new ChatBubble(ChatBubble::System,
                                                  QString(),
                                                  QString(),
                                                  QString("[Network] %1").arg(msg),
                                                  listWidget);
                    item->setSizeHint(bubble->sizeHint());
                    listWidget->setItemWidget(item, bubble);
                    listWidget->scrollToBottom();
                }
                QMessageBox::warning(this, "Network Error", msg);
            });
    connect(m_socket, &NetworkManager::disconnected,
            this, [this]() {
                if (auto *listWidget = findChild<QListWidget*>("listWidgetMessages")) {
                    auto *item = new QListWidgetItem(listWidget);
                    auto *bubble = new ChatBubble(ChatBubble::System,
                                                  QString(),
                                                  QString(),
                                                  QString("Disconnected from server"),
                                                  listWidget);
                    item->setSizeHint(bubble->sizeHint());
                    listWidget->setItemWidget(item, bubble);
                    listWidget->scrollToBottom();
                }
            });

    connect(m_socket, &NetworkManager::friendRequestNotified,
            this, &MainWindow::onFriendRequestNotified);
    connect(m_socket, &NetworkManager::friendHandleResultArrived,
            this, &MainWindow::onFriendHandleResult);
connect(m_socket, &NetworkManager::friendListArrived,
            this, &MainWindow::onFriendListArrived);

    // 好友页目前用 scrollArea/gridLayout，不再有 listFriendsView
    // connect(ui->listFriendsView, &QListWidget::itemDoubleClicked,
    //         this, &MainWindow::onFriendItemDoubleClicked);

    m_sideBarGroup = new QButtonGroup(this);
    m_sideBarGroup->addButton(ui->btnSideMsg, 0);
    m_sideBarGroup->addButton(ui->btnSideFriends, 1);
    m_sideBarGroup->setExclusive(true);
    connect(m_sideBarGroup, QOverload<int>::of(&QButtonGroup::buttonClicked),
            this, &MainWindow::onSideBarButtonClicked);

    ui->btnSideMsg->setChecked(true);
    ui->stackedWidgetMain->setCurrentIndex(0);
}

MainWindow::~MainWindow()
{
    delete ui;
}

// Toggle between friends page and messages page
void MainWindow::onSideBarButtonClicked(int id)
{
    ui->stackedWidgetMain->setCurrentIndex(id);
    if (id == 1) {
        m_socket->requestFriendList();
    }
}

void MainWindow::initAfterLogin()
{
    QString nick = UserManager::instance()->nickname();
    if (!nick.isEmpty()) {
        setWindowTitle(QString("ChatPlus - %1").arg(nick));
    } else {
        setWindowTitle("ChatPlus");
    }
    updateSelfAvatarLabel(UserManager::instance()->avatar());
    updateTargetAvatarLabel(m_currentChatUserId);

    m_socket->requestFriendList();
}

void MainWindow::initChatSessionList()
{
    ui->listWidgetChat->clear();
    auto *groupItem = new QListWidgetItem(
        QString::fromUtf8("\xE7\xBE\xA4\xE8\x81\x8A\xE5\xA4\xA7\xE5\x8E\x85"));
    // 会话项高度适中：有卡片感但不太占空间
    groupItem->setSizeHint(QSize(0, 40));
    groupItem->setData(Qt::UserRole, QString());
    ui->listWidgetChat->addItem(groupItem);
    ui->listWidgetChat->setCurrentItem(groupItem);
    // 初始化群聊未读显示
    updateChatSessionTitle(groupItem, "group");
}

QListWidgetItem *MainWindow::findChatSessionItem(const QString &userId) const
{
    for (int i = 0; i < ui->listWidgetChat->count(); ++i) {
        auto *item = ui->listWidgetChat->item(i);
        if (item && item->data(Qt::UserRole).toString() == userId) {
            return item;
        }
    }
    return nullptr;
}
QListWidgetItem *MainWindow::ensureChatSessionItem(const QString &userId,
                                                   const QString &displayName)
{
    if (auto *item = findChatSessionItem(userId)) {
        if (!displayName.isEmpty()) {
            item->setText(displayName);
        }
        return item;
    }

    auto *item = new QListWidgetItem(displayName);
    item->setSizeHint(QSize(0, 40));
    item->setData(Qt::UserRole, userId);
    ui->listWidgetChat->addItem(item);
    return item;
}

void MainWindow::updateChatSessionTitle(QListWidgetItem *item, const QString &sessionId)
{
    if (!item)
        return;

    // 1. 计算基础标题：群聊 or 某个好友
    QString baseTitle;
    if (sessionId == "group") {
        baseTitle = displayNameForUser(QString());
    } else if (sessionId.startsWith("user:")) {
        const QString peerId = sessionId.mid(5);
        baseTitle = displayNameForUser(peerId);
    } else {
        baseTitle = item->text();
    }

    // 2. 取未读数
    int unread = m_unreadCounts.value(sessionId, 0);

    // 3. 根据未读数拼接标题，并在有未读时把整行文字标红
    if (unread > 0) {
        item->setText(QString("%1 [%2]").arg(baseTitle).arg(unread));
        item->setForeground(QBrush(QColor("#e11d48")));          // 未读：红色
    } else {
        item->setText(baseTitle);
        item->setForeground(QBrush(QColor("#64748b")));          // 无未读：默认灰色
    }
}

QString MainWindow::displayNameForUser(const QString &userId,
                                       const QString &fallbackNick) const
{
    if (userId.isEmpty()) {
        return QString::fromUtf8(u8"群聊大厅");
    }

    auto it = m_friendInfoMap.constFind(userId);
    if (it != m_friendInfoMap.constEnd() && !it->nickname.isEmpty()) {
        return QString("%1 (%2)").arg(it->nickname, userId);
    }

    if (!fallbackNick.isEmpty()) {
        return QString("%1 (%2)").arg(fallbackNick, userId);
    }

    return userId;
}

bool MainWindow::isAlreadyFriend(const QString &input) const
{
    QString value = input.trimmed();
    if (value.isEmpty()) {
        return false;
    }

    QString myId = UserManager::instance()->userId();
    QString myAccount = UserManager::instance()->account();
    if (value == myId || value == myAccount) {
        return true;
    }

    for (auto it = m_friendInfoMap.constBegin(); it != m_friendInfoMap.constEnd(); ++it) {
        if (it.key() == value || it.value().account == value) {
            return true;
        }
    }
    return false;
}
QString MainWindow::sessionIdForMessage(const TextMessageData &msg) const
{
    if (msg.toId.isEmpty()) {
        return "group";
    }

    QString myId = UserManager::instance()->userId();
    QString peerId;

    if (msg.fromId == myId) {
        peerId = msg.toId;
    } else if (msg.toId == myId) {
        peerId = msg.fromId;
    } else {
        return "group";
    }

    return "user:" + peerId;
}

void MainWindow::appendMessageToView(const TextMessageData &msg)
{
    if (auto *listWidget = findChild<QListWidget*>("listWidgetMessages")) {
        QString myId = UserManager::instance()->userId();
        bool isMe = (!myId.isEmpty() && msg.fromId == myId);

        ChatBubble::Type type = isMe ? ChatBubble::Me : ChatBubble::Other;
        // 还原到之前版本：用 displayNameForUser 显示，会显示 "昵称 (id)" 格式
        QString name = isMe
                ? UserManager::instance()->nickname()
                : displayNameForUser(msg.fromId, msg.nickname);
        QString avatar = avatarForUser(msg.fromId);

        auto *item = new QListWidgetItem(listWidget);
        auto *bubble = new ChatBubble(type, name, avatar, msg.content);
        item->setSizeHint(bubble->sizeHint());
        listWidget->setItemWidget(item, bubble);
        listWidget->scrollToBottom();
        return;
    }

    QString myId = UserManager::instance()->userId();
    bool isMe = (!myId.isEmpty() && msg.fromId == myId);

    QString name;
    if (isMe) {
        name = "Me";
    } else if (!msg.nickname.isEmpty()) {
        name = msg.nickname;
    } else if (!msg.fromId.isEmpty()) {
        name = msg.fromId;
    } else {
        name = "Unknown";
    }

    QString timeStr = msg.time.isEmpty()
            ? QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")
            : msg.time;

    bool isPrivate = !msg.toId.isEmpty();
    QString prefix = isPrivate ? "(P) " : "";
    QString safeContent = escapeHtml(msg.content);
    QString bgColor = isMe ? "#95ec69" : "#f5f5f5";

    QString html = QString(
                       "<span style='font-size:10px; color:#888;'>"
                       "%1%2 [%3]"
                       "</span><br/>"
                       "<span style='display:inline-block; "
                       "background:%4; border-radius:6px; "
                       "padding:6px 10px; max-width:70%%; "
                       "font-size:13px; color:#000; "
                       "border:1px solid #d0d0d0; "
                       "text-align:left;'>"
                       "%5"
                       "</span>")
                       .arg(prefix)
                       .arg(name)
                       .arg(timeStr)
                       .arg(bgColor)
                       .arg(safeContent);

    // 如果没有 listWidgetMessages（极端兜底情况），可以在这里考虑写到日志或忽略
    Q_UNUSED(html);
}

void MainWindow::refreshCurrentSessionView()
{
    if (auto *listWidget = findChild<QListWidget*>("listWidgetMessages")) {
        listWidget->clear();
    }

    const QList<TextMessageData> &list = m_sessionMessages[m_currentSessionId];
    for (const TextMessageData &msg : list) {
        appendMessageToView(msg);
    }
}

void MainWindow::on_btnSend_clicked()
{
    QString text = ui->lineEditMessage->text().trimmed();
    if (text.isEmpty())
        return;

    TextMessageData msg;
    msg.fromId   = UserManager::instance()->userId();
    msg.toId     = m_currentChatUserId;
    msg.content  = text;
    msg.time     = QString();
    msg.nickname = UserManager::instance()->nickname();

    m_socket->sendTextMessage(msg);
    ui->lineEditMessage->clear();
}

void MainWindow::on_btnToolFolder_clicked()
{
    // 1. 选择文件（所有类型），优先显示图片
    QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("选择文件或图片"),
        QString(),
        tr("All Files (*);;Images (*.png *.jpg *.jpeg *.bmp *.gif)"));

    if (filePath.isEmpty())
        return;

    QFileInfo info(filePath);
    qint64 fileSize = info.size();
    QString fileName = info.fileName();
    QString suffix = info.suffix().toLower();

    // 2. 简单大小限制（50MB）
    if (fileSize > 50 * 1024 * 1024) {
        QMessageBox::warning(this,
                             QString::fromUtf8(u8"文件过大"),
                             QString::fromUtf8(u8"暂不支持发送超过 50MB 的文件"));
        return;
    }

    // 3. 读取二进制
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this,
                             QString::fromUtf8(u8"错误"),
                             QString::fromUtf8(u8"无法读取文件"));
        return;
    }
    QByteArray data = f.readAll();
    f.close();

    bool isImage = (suffix == "png" || suffix == "jpg" || suffix == "jpeg"
                    || suffix == "bmp" || suffix == "gif");

    TextMessageData msg;
    msg.fromId   = UserManager::instance()->userId();
    msg.toId     = m_currentChatUserId;
    msg.nickname = UserManager::instance()->nickname();
    msg.time     = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    if (isImage) {
        // 图片：直接 Base64
        msg.content = QString::fromLatin1(data.toBase64());
        m_socket->sendImageMessage(msg);
    } else {
        // 普通文件：打包成 JSON
        QJsonObject obj;
        obj["name"] = fileName;
        obj["size"] = static_cast<qint64>(fileSize);
        obj["data"] = QString::fromLatin1(data.toBase64());

        QJsonDocument doc(obj);
        msg.content = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));

        m_socket->sendFileMessage(msg);
    }
}

void MainWindow::on_btnToolSmile_clicked()
{
    // 创建 Popup 窗口
    QWidget *popup = new QWidget(this, Qt::Popup);
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setStyleSheet(
        "background-color: #ffffff;"
        "border: 1px solid #e2e8f0;"
        "border-radius: 8px;");

    // 网格布局
    auto *layout = new QGridLayout(popup);
    layout->setSpacing(8);
    layout->setContentsMargins(12, 12, 12, 12);

    // 常用表情集合（纯文本，不改协议）
    QStringList emojis = {
        "😀", "😁", "😂", "🤣", "😃", "😄", "😅", "😆",
        "😉", "😊", "😋", "😎", "😍", "😘", "🥰", "😗",
        "😙", "😚", "🙂", "🤗", "🤩", "🤔", "🤨", "😐",
        "😑", "😶", "🙄", "😏", "😣", "😥", "😮",
        "🤐", "😯", "😪", "😫", "😴", "😌", "😛", "😜",
        "😝", "🤤", "😒", "😓", "😔", "😕", "🙃", "🤑"
    };

    int row = 0;
    int col = 0;
    const int maxCol = 6;

    for (const QString &emoji : emojis) {
        auto *btn = new QPushButton(emoji, popup);
        btn->setFixedSize(40, 40);
        btn->setFlat(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { border: none; font-size: 20px; }"
            "QPushButton:hover { background-color: #f1f5f9; border-radius: 4px; }");

        connect(btn, &QPushButton::clicked, this,
                [this, popup, emoji]() {
                    ui->lineEditMessage->insert(emoji);
                    popup->close();
                });

        layout->addWidget(btn, row, col);
        ++col;
        if (col >= maxCol) {
            col = 0;
            ++row;
        }
    }

    // 计算显示位置：出现在表情按钮上方
    // 让弹窗根据内容自适应大小
    popup->adjustSize();

    if (auto *btnSmile = findChild<QPushButton*>("btnToolSmile")) {
        QPoint btnPos = btnSmile->mapToGlobal(QPoint(0, 0));
        int width = popup->width();
        int height = popup->height();

        int x = btnPos.x() - width / 2 + btnSmile->width() / 2;
        int y = btnPos.y() - height - 10;

        if (x < 0) x = 0;
        if (y < 0) y = 0;

        popup->move(x, y);
    }

    popup->show();
}

void MainWindow::onTextMessageArrived(const TextMessageData &msg)
{
    QString sid = sessionIdForMessage(msg);
    m_sessionMessages[sid].append(msg);

    QListWidgetItem *sessionItem = nullptr;
    if (sid.startsWith("user:")) {
        QString peerId = sid.mid(5);
        QString myId = UserManager::instance()->userId();
        QString fallback = (msg.fromId == myId) ? QString() : msg.nickname;
        QString display = displayNameForUser(peerId, fallback);
        sessionItem = ensureChatSessionItem(peerId, display);
    } else {
        sessionItem = ensureChatSessionItem(QString(), displayNameForUser(QString()));
    }

    if (sid == m_currentSessionId) {
        // 当前会话，直接显示，不计入未读
        appendMessageToView(msg);
    } else {
        // 其他会话：累加未读数，并更新左侧标题
        m_unreadCounts[sid] = m_unreadCounts.value(sid, 0) + 1;
        updateChatSessionTitle(sessionItem, sid);
    }
}

void MainWindow::onSystemMessageArrived(const SystemMessageData &msg)
{
    Q_UNUSED(msg);
    // 按你的需求，暂时不在聊天窗口显示任何系统通知气泡
}

void MainWindow::onOnlineUsersUpdated(const QList<UserBrief> &users)
{
    m_onlineUserIds.clear();
    for (const auto &u : users) {
        // UserBrief 在当前工程里是 QPair<QString,QString>，first 作为 userId
        m_onlineUserIds.insert(u.first);
    }

    // 状态文案：这里只显示固定的“在线”
    ui->labelStatusText->setText(QString::fromUtf8(u8"在线"));
    QListWidgetItem *groupItem =
        ensureChatSessionItem(QString(), displayNameForUser(QString()));
    updateChatSessionTitle(groupItem, "group");

    // 同步更新好友列表中的在线状态
    if (ui->gridLayout_friends) {
        int count = ui->gridLayout_friends->count();
        for (int i = 0; i < count; ++i) {
            QLayoutItem *item = ui->gridLayout_friends->itemAt(i);
            if (!item) continue;
            QWidget *w = item->widget();
            auto *friendWidget = qobject_cast<FriendItemWidget *>(w);
            if (!friendWidget) continue;
            const QString uid = friendWidget->getUserId();
            bool online = m_onlineUserIds.contains(uid);
            friendWidget->setOnline(online);
        }
    }
}

void MainWindow::onOnlineUserItemClicked(QListWidgetItem *item)
{
    if (!item) return;

    m_currentChatUserId = item->data(Qt::UserRole).toString();
    updateTargetAvatarLabel(m_currentChatUserId);

    if (m_currentChatUserId.isEmpty()) {
        // 群聊大厅
        m_currentSessionId = "group";
        ui->labelTargetName->setText("Group Chat");
        // 进入群聊时清零群聊未读
        m_unreadCounts["group"] = 0;
        updateChatSessionTitle(item, "group");
    } else {
        // 私聊会话
        m_currentSessionId = "user:" + m_currentChatUserId;
        // 标题始终使用纯净的好友名称，不把未读数字 [n] 带进来
        QString pureName = displayNameForUser(m_currentChatUserId);
        ui->labelTargetName->setText(QString("Chatting with %1").arg(pureName));

        // 只在“本地还没有这条会话的任何消息”且“还没拉过历史”时向服务器拉取，
        // 避免：已经收到一条实时消息，再去拉历史时把同一条再追加一遍。
        QList<TextMessageData> &list = m_sessionMessages[m_currentSessionId];
        if (!m_loadedPrivateSessions.contains(m_currentSessionId)
            && list.isEmpty()) {
            m_loadedPrivateSessions.insert(m_currentSessionId);
            m_socket->requestPrivateHistory(m_currentChatUserId, 50);
        }

        // 进入某个私聊会话，清空该会话未读
        m_unreadCounts[m_currentSessionId] = 0;
        updateChatSessionTitle(item, m_currentSessionId);
    }

    refreshCurrentSessionView();
}

void MainWindow::on_btnTopSearch_clicked()
{
    bool ok = false;
    QString target = QInputDialog::getText(
        this,
        QString::fromUtf8(u8"添加好友"),
        QString::fromUtf8(u8"请输入对方用户ID或账号："),
        QLineEdit::Normal,
        "",
        &ok
        ).trimmed();
    if (!ok || target.isEmpty())
        return;

    if (target == UserManager::instance()->userId() ||
        target == UserManager::instance()->account()) {
        QMessageBox::information(
            this,
            QString::fromUtf8(u8"添加好友"),
            QString::fromUtf8(u8"不能添加自己为好友"));
        return;
    }

    if (isAlreadyFriend(target)) {
        QMessageBox::information(
            this,
            QString::fromUtf8(u8"添加好友"),
            QString::fromUtf8(u8"该用户已在你的好友列表，请勿重复添加"));
        return;
    }

    QString remark = QInputDialog::getText(
        this,
        QString::fromUtf8(u8"好友附言"),
        QString::fromUtf8(u8"请输入附言（可留空）："),
        QLineEdit::Normal,
        "",
        &ok
        ).trimmed();
    if (!ok)
        remark.clear();

    m_socket->sendFriendRequest(target, remark);
}
void MainWindow::on_btnTopNotify_clicked()
{
    if (m_pendingRequests.isEmpty()) {
        QMessageBox::information(
            this,
            QString::fromUtf8(u8"好友请求"),
            QString::fromUtf8(u8"暂无新的好友请求"));
        return;
    }

    auto r = m_pendingRequests.takeFirst();
    ui->btnTopNotify->setText(
        QString::fromUtf8(u8"通知(%1)").arg(m_pendingRequests.size()));

    QString text = QString::fromUtf8(u8"来自 %1(%2)\n附言：%3\n时间：%4\n是否同意？")
                       .arg(r.fromNickname,
                            r.fromId,
                            r.remark.isEmpty()
                                ? QString::fromUtf8(u8"（无）")
                                : r.remark,
                            r.time);

    auto ret = QMessageBox::question(
        this,
        QString::fromUtf8(u8"好友请求"),
        text,
        QMessageBox::Yes | QMessageBox::No);

    bool accept = (ret == QMessageBox::Yes);
    m_socket->handleFriendRequest(r.fromId, accept);
}
void MainWindow::onFriendListArrived(const QList<UserBriefInfo> &friends)
{
    // 1. 清空现有的好友列表 UI
    QGridLayout *layout = ui->gridLayout_friends;
    QLayoutItem *child = nullptr;
    while ((child = layout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            delete child->widget();
        }
        delete child;
    }

    // 2. 更新数据缓存
    m_friendInfoMap.clear();

    int row = 0;
    for (const auto &f : friends) {
        m_friendInfoMap.insert(f.userId, f);
        QString text = QString("%1 (%2)").arg(f.nickname, f.userId);

        // 同步更新聊天列表中的显示名称
        if (auto *chatItem = findChatSessionItem(f.userId)) {
            chatItem->setText(text);
        }

        bool isOnline = m_onlineUserIds.contains(f.userId);

        auto *itemWidget = new FriendItemWidget(
            f.userId,
            f.nickname,
            f.account.isEmpty() ? f.userId : f.account,
            f.avatar,
            isOnline,
            ui->scrollAreaWidgetContents);

        connect(itemWidget, &FriendItemWidget::itemDoubleClicked,
                this, [this, text](const QString &uid) {
                    ui->stackedWidgetMain->setCurrentIndex(0);
                    ui->btnSideMsg->setChecked(true);

                    QListWidgetItem *chatItem =
                        ensureChatSessionItem(uid, text);
                    ui->listWidgetChat->setCurrentItem(chatItem);
                    onOnlineUserItemClicked(chatItem);
                });

        layout->addWidget(itemWidget, row++, 0);
    }

    auto *verticalSpacer =
        new QSpacerItem(20, 40, QSizePolicy::Minimum,
                        QSizePolicy::Expanding);
    layout->addItem(verticalSpacer, row, 0);

    // 好友资料（昵称、头像）更新后，刷新当前会话里的气泡，
    // 这样登录后收到的历史消息也能补上头像和昵称
    if (!m_currentSessionId.isEmpty()) {
        refreshCurrentSessionView();
    }

    updateTargetAvatarLabel(m_currentChatUserId);
}
void MainWindow::onFriendRequestNotified(const FriendRequestNotifyData &req)
{
    m_pendingRequests.append(req);
    ui->btnTopNotify->setText(
        QString::fromUtf8(u8"通知(%1)").arg(m_pendingRequests.size()));
    QMessageBox::information(
        this,
        QString::fromUtf8(u8"好友请求"),
        QString::fromUtf8(u8"收到来自 %1(%2) 的好友请求\n点击通知按钮可处理")
            .arg(req.fromNickname, req.fromId));
    onSystemMessageArrived(
        {QString::fromUtf8(u8"收到好友请求：%1").arg(req.fromNickname),
         req.time});
}

void MainWindow::onFriendHandleResult(int code, const QString &msg,
                                      const QString &, bool)
{
    if (code == 0) {
        onSystemMessageArrived(
            {msg, QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")});
        m_socket->requestFriendList();
    } else {
        QMessageBox::warning(this,
                             QString::fromUtf8(u8"好友请求"),
                             msg);
    }
}
void MainWindow::onFriendItemDoubleClicked(QListWidgetItem *item)
{
    if (!item) return;

    QString userId = item->data(Qt::UserRole).toString();
    if (userId.isEmpty())
        return;

    QString display = displayNameForUser(userId, item->text());
    QListWidgetItem *chatItem = ensureChatSessionItem(userId, display);
    ui->stackedWidgetMain->setCurrentIndex(0);
    ui->btnSideMsg->setChecked(true);
    ui->listWidgetChat->setCurrentItem(chatItem);
    onOnlineUserItemClicked(chatItem);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->labelProfile &&
        event->type() == QEvent::MouseButtonRelease) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (!mouseEvent || mouseEvent->button() != Qt::LeftButton) {
            return QMainWindow::eventFilter(watched, event);
        }

        QString fileName = QFileDialog::getOpenFileName(
            this,
            tr("更换头像"),
            QString(),
            tr("Images (*.png *.jpg *.jpeg *.bmp)"));
        if (fileName.isEmpty())
            return true;

        QImage img(fileName);
        if (img.isNull()) {
            QMessageBox::warning(
                this,
                tr("无效图片"),
                tr("无法读取所选图片文件"));
            return true;
        }

        img = img.scaled(200, 200, Qt::KeepAspectRatio,
                         Qt::SmoothTransformation);
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        img.save(&buffer, "PNG");
        QString base64 = QString::fromLatin1(bytes.toBase64());

        m_socket->sendUpdateAvatar(base64);
        UserManager::instance()->setAvatar(base64);
        updateSelfAvatarLabel(base64);
        updateTargetAvatarLabel(m_currentChatUserId);
        return true;
    }

    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::updateSelfAvatarLabel(const QString &base64)
{
    setLabelAvatar(ui->labelProfile, base64, QStringLiteral(":/res/gg1.jpg"));
}

void MainWindow::updateTargetAvatarLabel(const QString &userId)
{
    if (userId.isEmpty()) {
        setLabelAvatar(ui->labelTargetAvatar, QString(),
                       QStringLiteral(":/res/gg1.jpg"));
        return;
    }

    setLabelAvatar(ui->labelTargetAvatar,
                   avatarForUser(userId),
                   QStringLiteral(":/res/gg1.jpg"));
}

QString MainWindow::avatarForUser(const QString &userId) const
{
    if (userId.isEmpty())
        return QString();

    if (userId == UserManager::instance()->userId()) {
        return UserManager::instance()->avatar();
    }

    auto it = m_friendInfoMap.constFind(userId);
    if (it != m_friendInfoMap.constEnd())
        return it->avatar;

    return QString();
}




















