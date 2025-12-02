#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <QObject>
#include "Protocol.h"
#include <QTcpSocket>
#include <QList>
#include <QPair>

using UserBrief = QPair<QString, QString>; // first: userId, second: nickname
class NetworkManager : public QObject
{
    Q_OBJECT
public:
    // 负责与服务器建立 TCP 连接、收发业务数据包的统一入口
    explicit NetworkManager(QObject *parent = nullptr);

    // 建立到指定 host/port 的连接
    void connectToServer(const QString &host, quint16 port);
    // 主动断开连接
    void disconnectFromServer();

    // 发送登录请求
    void sendLoginRequest(const LoginRequest &req);
    // 发送注册请求
    void sendRegisterRequest(const RegisterRequest &req);
    // 发送普通文本聊天消息
    void sendTextMessage(const TextMessageData &msg);
    // 发送图片 / 文件消息（底层仍然通过 Packet）
    void sendImageMessage(const TextMessageData &msg);
    void sendFileMessage(const TextMessageData &msg);

    // 请求与某个用户的最近 N 条私聊历史
    void requestPrivateHistory(const QString &peerId, int limit = 50);

    // 发起/处理好友请求 & 拉取好友列表
    void sendFriendRequest(const QString& toId, const QString& remark = QString());
    void handleFriendRequest(const QString& fromId, bool accept);
    void requestFriendList();

    // 更新自己的头像（base64 PNG）
    void sendUpdateAvatar(const QString &base64Data);

signals:
    // 连接建立 / 断开
    void connected();
    void disconnected();

    // 登录 / 注册结果
    void loginResult(const LoginResponse &resp);
    void registerResult(const RegisterResponse &resp);
    void errorOccured(const QString &msg);

    // 收到一条文本/图片/文件消息（统一封装成 TextMessageData）
    void textMessageArrived(const TextMessageData &msg);
    // 收到系统提示（未在 UI 中展示）
    void systemMessageArrived(const SystemMessageData &msg);
    // 在线用户列表更新（用于左上角“在线”文案/好友在线标记）
    void onlineUsersUpdated(const QList<UserBrief> &users);


    // 好友相关信号
    void friendRequestNotified(const FriendRequestNotifyData &req);
    void friendHandleResultArrived(int code, const QString& msg,
                                   const QString& fromId, bool accept);
    void friendListArrived(const QList<UserBriefInfo>& friends);

private slots:
    // 有数据可读时回调：拆包并交给 handlePacket
    void onReadyRead();
    // 连接成功
    void onConnected();
    // 连接断开
    void onDisconnected();
    // 套接字错误
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    QTcpSocket *m_socket;   // 底层 TCP 套接字
    int m_seqCounter = 0;   // 发送包的自增序号
    QByteArray m_buffer;    // 接收缓冲区（用来拆包）

    // 将 Packet 编码成 JSON 文本发送
    QByteArray encodePacket(const Packet &p);
    // 从缓冲区解出一个完整 Packet
    bool decodeOnePacket(QByteArray &buffer, Packet &outPacket);
    // 按 MsgType 分发处理服务器返回的数据包
    void handlePacket(const Packet &p);
};

#endif // NETWORKMANAGER_H
