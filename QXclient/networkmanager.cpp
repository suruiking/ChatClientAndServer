#include "networkmanager.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include "Protocol.h"
#include <QJsonArray>
#include "usermanager.h"

NetworkManager::NetworkManager(QObject *parent)
    : QObject{parent}
    , m_socket(new QTcpSocket(this))
{
    connect(m_socket, &QTcpSocket::readyRead,
            this, &NetworkManager::onReadyRead);

    connect(m_socket, &QTcpSocket::connected,
            this, &NetworkManager::onConnected);

    connect(m_socket, &QTcpSocket::disconnected,
            this, &NetworkManager::onDisconnected);

    connect(m_socket,
            qOverload<QAbstractSocket::SocketError>(&QTcpSocket::errorOccurred),
            this,
            &NetworkManager::onSocketError);
}

void NetworkManager::connectToServer(const QString &host, quint16 port)
{
    auto state = m_socket->state();

    if (state == QAbstractSocket::ConnectedState ||
        state == QAbstractSocket::ConnectingState) {
        return;
    }

    m_socket->connectToHost(host, port);
}

void NetworkManager::disconnectFromServer()
{
    m_socket->disconnectFromHost();
}

void NetworkManager::sendLoginRequest(const LoginRequest &req)
{
    auto state = m_socket->state();

    if (state == QAbstractSocket::UnconnectedState ||
        state == QAbstractSocket::ClosingState) {
        emit errorOccured("未连接服务器");
        return;
    }

    Packet p;
    p.type = MsgType::LoginRequest;
    p.seq = ++m_seqCounter;
    p.token = QString();

    QJsonObject data;
    data["account"] = req.account;
    data["password"] = req.password;
    p.data = data;

    QByteArray bytes = encodePacket(p);
    m_socket->write(bytes);
}

void NetworkManager::sendRegisterRequest(const RegisterRequest &req)
{
    auto state = m_socket->state();
    if (state == QAbstractSocket::UnconnectedState ||
        state == QAbstractSocket::ClosingState) {
        emit errorOccured("未连接服务器");
        return;
    }

    Packet p;
    p.type  = MsgType::RegisterRequest;
    p.seq   = ++m_seqCounter;
    p.token = UserManager::instance()->token();

    QJsonObject data;
    data["account"]  = req.account;
    data["password"] = req.password;
    data["nickname"] = req.nickname;
    p.data = data;

    QByteArray bytes = encodePacket(p);
    m_socket->write(bytes);
}

void NetworkManager::sendTextMessage(const TextMessageData &msg)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        emit errorOccured("未连接服务器");
        return;
    }
    Packet p;
    p.type = MsgType::TextMessage;
    p.seq  = ++m_seqCounter;
    p.token = QString();

    QJsonObject data;
    data["fromId"]  = msg.fromId;
    data["toId"]    = msg.toId;
    data["content"] = msg.content;
    data["time"]    = msg.time;
    data["nickname"] = msg.nickname;

    p.data = data;

    QByteArray bytes = encodePacket(p);
    m_socket->write(bytes);
}

void NetworkManager::sendImageMessage(const TextMessageData &msg)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        emit errorOccured("未连接服务器");
        return;
    }

    Packet p;
    p.type = MsgType::ImageMessage;
    p.seq  = ++m_seqCounter;
    p.token = QString();

    QJsonObject data;
    data["fromId"]  = msg.fromId;
    data["toId"]    = msg.toId;
    data["content"] = msg.content;   // Base64 图片
    data["time"]    = msg.time;
    data["nickname"] = msg.nickname;
    p.data = data;

    m_socket->write(encodePacket(p));
}

void NetworkManager::sendFileMessage(const TextMessageData &msg)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        emit errorOccured("未连接服务器");
        return;
    }

    Packet p;
    p.type = MsgType::FileMessage;
    p.seq  = ++m_seqCounter;
    p.token = QString();

    QJsonObject data;
    data["fromId"]  = msg.fromId;
    data["toId"]    = msg.toId;
    data["content"] = msg.content;   // JSON 字符串（name/size/data）
    data["time"]    = msg.time;
    data["nickname"] = msg.nickname;
    p.data = data;

    m_socket->write(encodePacket(p));
}

void NetworkManager::requestPrivateHistory(const QString &peerId, int limit)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    Packet p;
    p.type = MsgType::PrivateHistoryRequest;
    p.seq  = ++m_seqCounter;
    p.token = UserManager::instance()->token();

    QJsonObject d;
    d["peerId"] = peerId;
    d["limit"]  = limit;

    p.data = d;

    QByteArray bytes = encodePacket(p);
    m_socket->write(bytes);
}

void NetworkManager::sendFriendRequest(const QString &toId, const QString &remark)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        emit errorOccured("未连接服务器");
        return;
    }
    qDebug() << "[NET] sendFriendRequest to" << toId << "remark" << remark;

    Packet p;
    p.type = MsgType::FriendRequestSend;
    p.seq  = ++m_seqCounter;
    p.token = UserManager::instance()->token();

    QJsonObject d;
    d["toId"] = toId;
    d["remark"] = remark;
    p.data = d;

    qint64 n = m_socket->write(encodePacket(p));
    m_socket->flush();
    qDebug() << "[NET] bytes written =" << n;
}

void NetworkManager::handleFriendRequest(const QString &fromId, bool accept)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    Packet p;
    p.type = MsgType::FriendRequestHandle;
    p.seq  = ++m_seqCounter;
    p.token = UserManager::instance()->token();

    QJsonObject d;
    d["fromId"] = fromId;
    d["accept"] = accept;
    p.data = d;

    m_socket->write(encodePacket(p));
}

void NetworkManager::requestFriendList()
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    Packet p;
    p.type = MsgType::FriendListRequest;
    p.seq  = ++m_seqCounter;
    p.token = UserManager::instance()->token();
    p.data = QJsonObject();

    m_socket->write(encodePacket(p));
}

void NetworkManager::sendUpdateAvatar(const QString &base64Data)
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    Packet p;
    p.type = MsgType::UpdateAvatar;
    p.seq  = ++m_seqCounter;
    p.token = UserManager::instance()->token();

    QJsonObject d;
    d["avatar"] = base64Data;
    p.data = d;

    m_socket->write(encodePacket(p));
}

//接收消息
void NetworkManager::onReadyRead()
{
    m_buffer += m_socket->readAll();
    Packet p;
    while (decodeOnePacket(m_buffer, p)) {
        if (p.type == MsgType::Invalid) {
            continue;
        }
        handlePacket(p);
    }
}

void NetworkManager::onConnected()
{
    emit connected();
}

void NetworkManager::onDisconnected()
{
    emit disconnected();
}

void NetworkManager::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    emit errorOccured(m_socket->errorString());
}

QByteArray NetworkManager::encodePacket(const Packet &p)
{
    QJsonObject obj;
    obj["type"] = static_cast<int>(p.type);
    obj["seq"] = p.seq;
    obj["token"] = p.token;
    obj["data"] = p.data;

    QJsonDocument doc(obj);
    return doc.toJson(QJsonDocument::Compact) + "\n";
}

bool NetworkManager::decodeOnePacket(QByteArray &buffer, Packet &outPacket)
{
    int idx = buffer.indexOf('\n');
    if (idx < 0)
        return false;

    QByteArray line = buffer.left(idx);
    buffer.remove(0, idx + 1);

    if (line.trimmed().isEmpty()) {
        outPacket.type = MsgType::Invalid;
        return true;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "JSON parse error:" << err.errorString();
        outPacket.type = MsgType::Invalid;
        return true;
    }
    QJsonObject obj = doc.object();
    outPacket.type = static_cast<MsgType>(obj["type"].toInt());
    outPacket.seq = obj["seq"].toInt();
    outPacket.token = obj["token"].toString();
    outPacket.data = obj["data"].toObject();

    return true;
}

void NetworkManager::handlePacket(const Packet &p)
{
    switch (p.type) {
    case MsgType::LoginResponse:
    {
        LoginResponse resp;
        QJsonObject d = p.data;

        resp.code = d["code"].toInt();
        resp.msg = d["msg"].toString();
        resp.userId = d["userId"].toString();
        resp.nickname = d["nickname"].toString();
        resp.token = d["token"].toString();
        resp.avatar = d["avatar"].toString();

        emit loginResult(resp);
        break;
    }
    case MsgType::RegisterResponse:
    {
        RegisterResponse resp;
        QJsonObject d = p.data;
        resp.code = d["code"].toInt();
        resp.msg  = d["msg"].toString();

        emit registerResult(resp);
        break;
    }
    case MsgType::TextMessage:
    case MsgType::ImageMessage:
    case MsgType::FileMessage:
    {
        TextMessageData msg;
        QJsonObject d = p.data;

        msg.fromId  = d["fromId"].toString();
        msg.toId    = d["toId"].toString();
        QString rawContent = d["content"].toString();
        msg.time    = d["time"].toString();
        msg.nickname = d["nickname"].toString();

        // 给图片/文件加前缀，界面根据前缀判断显示方式
        if (p.type == MsgType::ImageMessage) {
            msg.content = "[IMAGE]" + rawContent;
        } else if (p.type == MsgType::FileMessage) {
            msg.content = "[FILE]" + rawContent;
        } else {
            msg.content = rawContent;
        }

        emit textMessageArrived(msg);
        break;
    }
    case MsgType::SystemMessage: {
        QJsonObject d = p.data;
        SystemMessageData msg;
        msg.text = d["text"].toString();
        msg.time = d["time"].toString();
        qDebug() << "[NET] system text =" << msg.text;
        emit systemMessageArrived(msg);
        break;
    }
    case MsgType::OnlineUserList:
    {
        QJsonObject d = p.data;
        QJsonArray arr = d["users"].toArray();

        QList<UserBrief> list;
        for (const QJsonValue &v : arr) {
            QJsonObject o = v.toObject();
            QString id   = o["userId"].toString();
            QString nick = o["nickname"].toString();
            list.append(UserBrief(id, nick));
        }

        emit onlineUsersUpdated(list);
        break;
    }
    case MsgType::FriendRequestNotify:
    {
        QJsonObject d = p.data;
        FriendRequestNotifyData r;
        r.fromId = d["fromId"].toString();
        r.fromNickname = d["fromNickname"].toString();
        r.remark = d["remark"].toString();
        r.time = d["time"].toString();
        qDebug() << "[NET] FriendRequestNotify from" << r.fromId
                 << r.fromNickname << "remark" << r.remark;
        emit friendRequestNotified(r);
        break;
    }

    case MsgType::FriendRequestHandleResult:
    {
        QJsonObject d = p.data;
        qDebug() << "[NET] FriendHandleResult code=" << d["code"].toInt()
                 << "msg=" << d["msg"].toString();
        emit friendHandleResultArrived(
            d["code"].toInt(),
            d["msg"].toString(),
            d["fromId"].toString(),
            d["accept"].toBool()
            );
        break;
    }

    case MsgType::FriendListResponse:
    {
        QJsonArray arr = p.data["friends"].toArray();
        QList<UserBriefInfo> list;
        for (const auto &v : arr) {
            QJsonObject o = v.toObject();
            UserBriefInfo u;
            u.userId = o["userId"].toString();
            u.nickname = o["nickname"].toString();
            u.account = o["account"].toString();
            u.avatar = o["avatar"].toString();
            list.append(u);
        }
        emit friendListArrived(list);
        break;
    }

    default:
        qDebug() << "接收服务器消息失败" << static_cast<int>(p.type);
        break;
    }
}
