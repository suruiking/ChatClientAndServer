#include "chatserver.h"
#include "Protocol.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QDataStream>
#include <QDateTime>
#include <QJsonArray>


ChatServer::ChatServer(QObject *parent)
    : QObject{parent}
    , m_server(new QTcpServer(this))  // ← 必须先创建！

{
    connect(m_server, &QTcpServer::newConnection,
            this, &ChatServer::onNewConnection);

    bool ok = databaseManager::instance().init();
    if (ok) {
        emit logMessage("数据库初始化成功");
    } else {
        emit logMessage("数据库初始化失败，注册/登录不可用");
    }
}

//开启监听
bool ChatServer::start(quint16 port)
{
    if (!m_server->listen(QHostAddress::Any, port)) {
        QString msg = QString("监听端口 %1 失败: %2")
                          .arg(port)
                          .arg(m_server->errorString());
        qCritical() << msg;
        emit logMessage(msg);
        return false;
    }

    QString msg = QString("服务器启动，监听端口 %1").arg(port);
    qInfo() << msg;
    emit logMessage(msg);
    return true;
}

//停止监听
void ChatServer::stop()
{
    for (QTcpSocket *socket : m_clients) {
        if (!socket) continue;
        QString peer = QString("%1:%2")
                           .arg(socket->peerAddress().toString())
                           .arg(socket->peerPort());
        emit logMessage("主动断开客户端: " + peer);//日志信号

        socket->disconnectFromHost();
        socket->deleteLater();
    }
    m_clients.clear();
    m_buffers.clear();

    // 再关闭监听
    if (m_server && m_server->isListening()) {
        quint16 port = m_server->serverPort();
        m_server->close();
        emit logMessage(QString("服务器停止监听端口 %1").arg(port));
    }
}

//进群和出群的广播
void ChatServer::broadcastSystemMessage(const QString &text)
{
    Packet p;
    p.type = MsgType::SystemMessage;
    p.seq  = 0;  // 不追踪也行

    QJsonObject d;
    d["text"] = text;
    d["time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    p.data = d;

    broadcoast(p, nullptr);   // 给所有在线客户端发
}

//广播在线人数
void ChatServer::broadcastOnlineUsers()
{
    Packet p;
    p.type = MsgType::OnlineUserList;
    p.seq  = 0;
    p.token.clear();

    QJsonArray arr;
    for (auto it = m_userInfos.begin(); it != m_userInfos.end(); ++it) {
        const UserInfo &u = it.value();
        QJsonObject obj;
        obj["userId"]   = u.userId;
        obj["nickname"] = u.nickname;
        arr.append(obj);
    }

    QJsonObject d;
    d["users"] = arr;
    p.data = d;

    broadcoast(p, nullptr);
}

void ChatServer::sendRecentHistoryTo(QTcpSocket *socket)
{
    if (!socket) return;

    QList<TextMessageData> msgs;
    if (!databaseManager::instance().loadRecentGroupMessages(msgs, 50)) {
        return;
    }

    for (const TextMessageData &m : msgs) {
        Packet p;
        p.type  = MsgType::TextMessage;
        p.seq   = 0;
        p.token.clear();

        QJsonObject d;
        d["fromId"]   = m.fromId;
        d["toId"]     = m.toId;          // 群聊一般是空
        d["content"]  = m.content;
        d["time"]     = m.time;
        d["nickname"] = "";              // 不管了，客户端会用 fromId 做兜底

        p.data = d;

        sendToClient(socket, p);
    }

    // ★ 可选：发一条系统消息告诉他“以上是历史记录”
    if (!msgs.isEmpty()) {
        Packet sys;
        sys.type = MsgType::SystemMessage;
        sys.seq  = 0;

        QJsonObject sd;
        sd["text"] = QString("以上为最近 %1 条群聊记录").arg(msgs.size());
        sd["time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

        sys.data = sd;
        sendToClient(socket, sys);
    }
}



/* ================= 连接管理 ================= */

//新连接槽函数
void ChatServer::onNewConnection()
{

    while (m_server->hasPendingConnections()) {
        QTcpSocket *socket = m_server->nextPendingConnection();
        if (!socket) continue;

        m_clients.append(socket);
        m_buffers.insert(socket, QByteArray());

        QString peer = QString("%1:%2")
                           .arg(socket->peerAddress().toString())
                           .arg(socket->peerPort());

        emit logMessage("客户端连接: " + peer);
        emit clientConnected(peer);//客户端连上信号

        connect(socket, &QTcpSocket::readyRead,
                this, &ChatServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected,
                this, &ChatServer::onClientDisconnected);
        connect(socket, &QTcpSocket::errorOccurred,
                this, &ChatServer::onSocketError);
    }
}


void ChatServer::onClientDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    QString peer = QString("%1:%2")
                       .arg(socket->peerAddress().toString())
                       .arg(socket->peerPort());

    emit logMessage("客户端断开: " + peer);
    emit clientDisconnected(peer);

    // ★ 在从 m_userInfos 删除之前，拿到用户信息
    if (m_userInfos.contains(socket)) {
        UserInfo info = m_userInfos.value(socket);
        QString text = QString("%1 离开了聊天室").arg(info.nickname);
        broadcastSystemMessage(text);
        m_userInfos.remove(socket);
        // ★ 在线表发生变化，广播最新列表
        broadcastOnlineUsers();
    }

    m_clients.removeAll(socket);
    m_buffers.remove(socket);


    socket->deleteLater();
}

void ChatServer::onSocketError(QAbstractSocket::SocketError socketError)
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    QString peer = QString("%1:%2")
                       .arg(socket->peerAddress().toString())
                       .arg(socket->peerPort());

    QString msg = QString("客户端 %1 套接字错误: %2")
                      .arg(peer)
                      .arg(socket->errorString());
    qWarning() << msg;
    emit logMessage(msg);

    // 出错也当断开处理
    if (socket->state() == QAbstractSocket::UnconnectedState) {
        onClientDisconnected();
    }
}

/* ================= 收包 / 拆包 ================= */


//接收客户端信息，收包
void ChatServer::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    QByteArray &buffer = m_buffers[socket];
    buffer.append(socket->readAll());

    Packet p;
    while (decodeOnePacket(buffer, p)) {
        handlePacketFrom(socket, p);
    }
}

QByteArray ChatServer::encodePacket(const Packet &p)
{
    QJsonObject obj;
    obj["type"]  = static_cast<int>(p.type);
    obj["seq"]   = p.seq;
    obj["token"] = p.token;
    obj["data"]  = p.data;

    QJsonDocument doc(obj);
    // 和客户端一样：一行 JSON，结尾加 '\n'
    return doc.toJson(QJsonDocument::Compact) + "\n";
}

//json转基础
bool ChatServer::decodeOnePacket(QByteArray &buffer, Packet &out)
{
    // 查找一行的换行符
    int idx = buffer.indexOf('\n');
    if (idx < 0)
        return false;   // 数据还不完整

    // 取出一行
    QByteArray line = buffer.left(idx);
    buffer.remove(0, idx + 1);

    if (line.trimmed().isEmpty())
        return false;

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "JSON parse error:" << err.errorString();
        return false;
    }

    QJsonObject obj = doc.object();
    out.type  = static_cast<MsgType>(obj["type"].toInt());
    out.seq   = obj["seq"].toInt();
    out.token = obj["token"].toString();
    out.data  = obj["data"].toObject();
    return true;
}


/* ================= 消息处理 ================= */

void ChatServer::handlePacketFrom(QTcpSocket *socket, const Packet &p)
{
    // ★ 方便后续获取当前用户信息
    QString currentUserId;
    if (m_userInfos.contains(socket)) {
        currentUserId = m_userInfos[socket].userId;
    }

    switch (p.type) {
    case MsgType::RegisterRequest://注册流程
    {
        QJsonObject d = p.data;
        QString acc      = d["account"].toString();
        QString pwd      = d["password"].toString();
        QString nickname = d["nickname"].toString();

        int code = 0;
        QString msg;
        databaseManager::instance().registerUser(acc, pwd, nickname, code, msg);

        Packet out;
        out.type  = MsgType::RegisterResponse;
        out.seq   = p.seq;
        out.token = QString();

        QJsonObject rd;
        rd["code"] = code;//注册结果码
        rd["msg"]  = msg;//注册结果说明
        out.data = rd;

        sendToClient(socket, out);
        break;
    }
    case MsgType::LoginRequest: // 登录
    {
        QJsonObject d = p.data;
        QString acc = d["account"].toString();
        QString pwd = d["password"].toString();

        LoginResponse resp;
        databaseManager::instance().loginUser(acc, pwd, resp);

        // ★ 先检查：这个 userId 是否已经在线
        if (resp.code == 0) {
            bool alreadyOnline = false;
            for (auto it = m_userInfos.begin(); it != m_userInfos.end(); ++it) {
                if (it.value().userId == resp.userId) {   // 同一个 userId
                    alreadyOnline = true;
                    break;
                }
            }
            if (alreadyOnline) {
                resp.code = -2;
                resp.msg  = "该账号已在其他地方登录";
            }
        }

        // ★ 组登录响应
        Packet out;
        out.type  = MsgType::LoginResponse;
        out.seq   = p.seq;
        out.token = resp.token;

        QJsonObject rd;
        rd["code"]     = resp.code;
        rd["msg"]      = resp.msg;
        rd["userId"]   = resp.userId;      // 一律用 resp.userId
        rd["nickname"] = resp.nickname;
        rd["token"]    = resp.token;
        rd["avatar"]   = resp.avatar;
        out.data = rd;

        sendToClient(socket, out);

        // ★ 只有真·成功才加入在线列表
        if (resp.code == 0) {
            UserInfo info;
            info.userId   = resp.userId;   // 别用 acc
            info.nickname = resp.nickname;
            m_userInfos.insert(socket, info);

            sendRecentHistoryTo(socket);

            // ============================================
            // ★★★ 新增：推送离线的好友请求 ★★★
            // ============================================
            // 查一下该用户有没有未处理的请求
            QList<FriendRequestInfo> pendingList = db()->getPendingFriendRequests(resp.userId);

            for (const FriendRequestInfo &req : pendingList) {
                Packet notify;
                notify.type = MsgType::FriendRequestNotify; // 告诉客户端：有好友请求
                notify.seq  = 0;
                notify.token = "";

                QJsonObject reqData;
                reqData["fromId"]       = req.fromId;
                reqData["fromNickname"] = req.fromNickname;
                reqData["remark"]       = req.remark;
                reqData["time"]         = req.time;

                notify.data = reqData;

                // 发送给当前登录的这个客户端
                sendToClient(socket, notify);
            }
            // ============================================
            // ★★★ 新增结束 ★★★
            // ============================================

            QString text = QString("%1 加入了聊天室").arg(resp.nickname);
            broadcastSystemMessage(text);
            broadcastOnlineUsers();
        }

        break;
    }

    //toId 为空 → 群发（保持原样）
    //toId 不为空 → 只发给目标用户 + 自己
    case MsgType::TextMessage:
    case MsgType::ImageMessage:
    case MsgType::FileMessage:
    {
        QJsonObject d = p.data;

        // 1. 补时间
        QString now = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        d["time"] = now;

        // 2. 补 fromId / nickname，保证一定来自登录用户
        auto itUser = m_userInfos.find(socket);
        if (itUser != m_userInfos.end()) {
            d["fromId"]   = itUser->userId;
            d["nickname"] = itUser->nickname;
        } else {
            // 理论上不会到这，兜个底
            if (d["nickname"].toString().isEmpty())
                d["nickname"] = d["fromId"].toString();
        }

        QString fromId  = d["fromId"].toString();
        QString toId    = d["toId"].toString().trimmed();
        QString content = d["content"].toString();
        QString timeStr = d["time"].toString();

        Packet out = p;
        out.data = d;

        if (toId.isEmpty()) {
            // ★ 群聊：先存库，再群发
            databaseManager::instance().saveMessage(fromId, "", content, timeStr);
            broadcoast(out, nullptr);
        } else {
            // ★ 私聊：找目标
            QTcpSocket *targetSocket = nullptr;

            for (auto it2 = m_userInfos.begin(); it2 != m_userInfos.end(); ++it2) {
                if (it2.value().userId == toId) {
                    targetSocket = it2.key();
                    break;
                }
            }

            if (targetSocket) {
                // 目标在线，先存库，再发
                databaseManager::instance().saveMessage(fromId, toId, content, timeStr);

                sendToClient(targetSocket, out);
                if (targetSocket != socket)
                    sendToClient(socket, out);
            } else {
                // 目标不在线：仍然先存库
                databaseManager::instance().saveMessage(fromId, toId, content, timeStr);

                // ★ 关键变化：
                //  1) 仍然把这条私聊消息回给发送者自己，这样客户端照常显示“我发出的消息”
                sendToClient(socket, out);

                //  2) 再额外给一条系统提示，说明对方当前不在线
                Packet sys;
                sys.type = MsgType::SystemMessage;
                sys.seq  = 0;

                QJsonObject sd;
                sd["text"] = QString("用户 %1 当前不在线，消息已保存").arg(toId);
                sd["time"] = now;
                sys.data   = sd;

                sendToClient(socket, sys);
            }
        }

        break;
    }
    case MsgType::PrivateHistoryRequest:
    {
        QJsonObject d = p.data;
        QString peerId = d["peerId"].toString();
        int limit      = d["limit"].toInt();
        if (limit <= 0) limit = 50;

        // 找出这个 socket 对应的当前用户
        auto it = m_userInfos.find(socket);
        if (it == m_userInfos.end()) {
            // 未登录就请求历史？直接无视
            break;
        }

        QString myId = it->userId;

        QList<TextMessageData> msgs;
        if (!databaseManager::instance().loadPrivateMessages(myId, peerId, msgs, limit)) {
            break;
        }

        // 一条条发回去，用 TextMessage 类型，让客户端走原来的显示逻辑
        for (TextMessageData &m : msgs) {
            // 填昵称（尽量，用在线表里的，离线的话就算了）
            QString nick;
            // fromId 是谁，就去 m_userInfos 里找匹配的昵称（只对在线的能找到）
            for (auto it2 = m_userInfos.begin(); it2 != m_userInfos.end(); ++it2) {
                if (it2.value().userId == m.fromId) {
                    nick = it2.value().nickname;
                    break;
                }
            }
            m.nickname = nick;

            Packet out;
            out.type  = MsgType::TextMessage;
            out.seq   = 0;
            out.token.clear();

            QJsonObject jd;
            jd["fromId"]   = m.fromId;
            jd["toId"]     = m.toId;
            jd["content"]  = m.content;
            jd["time"]     = m.time;
            jd["nickname"] = m.nickname;

            out.data = jd;

            sendToClient(socket, out);
        }

        // ★ 最后发一条系统消息提醒“以上为最近 N 条私聊记录”
        if (!msgs.isEmpty()) {
            Packet sys;
            sys.type = MsgType::SystemMessage;
            sys.seq  = 0;

            QJsonObject sd;
            sd["text"] = QString("以上为你与 %1 的最近 %2 条私聊记录").arg(peerId).arg(msgs.size());
            sd["time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

            sys.data = sd;
            sendToClient(socket, sys);
        }

        break;
    }
        //发送好友请求
    case MsgType::FriendRequestSend: {
        auto itUser = m_userInfos.find(socket);
        if (itUser == m_userInfos.end()) return; // 未登录别来烦
        QString fromId = itUser->userId;
        qDebug() << "[SRV] got FriendRequestSend from" << fromId
                 << "raw toId=" << p.data["toId"].toString();

        // ★★★ 修改开始：支持输入账号查找 ★★★
        QString inputId = p.data["toId"].toString().trimmed();
        QString toId = inputId; // 默认假设用户输入的是 ID

        QString foundId = db()->getUserIdByAccount(inputId);
        if (!foundId.isEmpty()) {
            toId = foundId;
        }
        qDebug() << "[SRV] normalized toId =" << toId;

        QString remark = p.data["remark"].toString();

        if (toId.isEmpty() || toId == fromId) {
            sendSystemMessage(socket, "不能添加自己");
            return;
        }

        if (!db()->userExistsById(toId)) {
            sendSystemMessage(socket, "目标用户不存在");
            return;
        }

        if (db()->areFriends(fromId, toId)) {
            sendSystemMessage(socket, "你们已经是好友了");
            return;
        }

        // 尝试写入/更新好友请求，如果失败（比如记录已存在）也不视为致命错误，继续往下推通知
        if (!db()->insertFriendRequest(fromId, toId, remark)) {
            // 已有待处理请求时忽略，不当作错误
        }

        // 打印当前在线用户，方便对比
        // 可选：如需调试在线用户可在此添加日志

        // 如果对方在线，推送通知
        QTcpSocket* peerSock = socketForUser(toId);
        if (peerSock) {
            Packet notify;
            notify.type = MsgType::FriendRequestNotify;
            notify.seq  = ++m_seqCounter;
            notify.token = "";

            QJsonObject d;
            d["fromId"] = fromId;
            d["fromNickname"] = itUser->nickname;
            d["remark"] = remark;
            d["time"] = nowStr();
            notify.data = d;
            peerSock->write(encodePacket(notify));
            peerSock->flush();
        }

        sendSystemMessage(socket, "好友请求已发送");
        break;
    }
        //处理好友请求
    case MsgType::FriendRequestHandle: {
        auto itUser = m_userInfos.find(socket);
        if (itUser == m_userInfos.end()) return;
        QString toId = itUser->userId; // 当前登录者

        QString fromId = p.data["fromId"].toString();
        bool accept = p.data["accept"].toBool();

        bool ok = db()->handleFriendRequest(fromId, toId, accept);

        Packet resp;
        resp.type=MsgType::FriendRequestHandleResult;
        resp.seq=++m_seqCounter;

        QJsonObject d;
        d["code"]= ok?0:-1;
        d["msg"]= ok?(accept?"已添加好友":"已拒绝请求"):"处理失败";
        d["fromId"]=fromId;
        d["accept"]=accept;
        resp.data=d;
        socket->write(encodePacket(resp));

        if (ok && accept) {
            // 通知对方“已同意”
            QTcpSocket* peerSock = socketForUser(fromId);
            if (peerSock) {
                sendSystemMessage(peerSock,
                                  QString("%1 已同意你的好友请求").arg(itUser->nickname));
            }
            // 双方在线列表/好友列表刷新（可选）
        }
        break;
    }
        //拉好友列表
    case MsgType::FriendListRequest: {
        auto itUser = m_userInfos.find(socket);
        if (itUser == m_userInfos.end()) return;
        QString myId = itUser->userId;

        auto friends = db()->getFriendList(myId);
        QJsonArray arr;
        for (auto &f: friends) {
            QJsonObject o;
            o["userId"]=f.userId;
            o["nickname"]=f.nickname;
            o["account"]=f.account;
            o["online"]= (socketForUser(f.userId)!=nullptr);
            o["avatar"]=f.avatar;
            arr.append(o);
        }

        Packet resp;
        resp.type=MsgType::FriendListResponse;
        resp.seq=++m_seqCounter;
        QJsonObject d;
        d["friends"]=arr;
        resp.data=d;
        socket->write(encodePacket(resp));
        break;
    }

    case MsgType::UpdateAvatar: {
        auto itUser = m_userInfos.find(socket);
        if (itUser == m_userInfos.end())
            break;

        QString avatarData = p.data["avatar"].toString();
        if (avatarData.isEmpty())
            break;

        if (!db()->updateAvatar(itUser->userId, avatarData)) {
            qWarning() << "[DB] update avatar failed for" << itUser->userId;
        }
        break;
    }

    default:
        qWarning() << "Unknown packet type:" << static_cast<int>(p.type);
        break;
    }
}

//发送到客户端
void ChatServer::sendToClient(QTcpSocket *socket, const Packet &p)
{
    if (!socket) return;
    QByteArray bytes = encodePacket(p);
    socket->write(bytes);
}

//群发
void ChatServer::broadcoast(const Packet &p, QTcpSocket *exclude)
{
    QByteArray bytes = encodePacket(p);
    for (QTcpSocket *c : m_clients) {
        if (!c) continue;
        if (c == exclude) continue;
        c->write(bytes);
    }
}

QTcpSocket *ChatServer::socketForUser(const QString &userId)
{
    for (auto it = m_userInfos.begin(); it != m_userInfos.end(); ++it) {
        if (it.value().userId == userId) {
            return it.key();
        }
    }
    return nullptr;
}

void ChatServer::sendSystemMessage(QTcpSocket *socket, const QString &text)
{
    if (!socket) return;

    Packet p;
    p.type = MsgType::SystemMessage;
    p.seq  = 0;

    QJsonObject d;
    d["text"] = text;
    d["time"] = nowStr();
    p.data = d;

    sendToClient(socket, p);
}

QString ChatServer::nowStr() const
{
 return QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
}
