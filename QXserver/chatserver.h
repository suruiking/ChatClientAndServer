#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QByteArray>
#include"Protocol.h"
#include"databasemanager.h"
#include <QMap>
#include<QDateTime>

//用户信息定义
struct UserInfo
{
    QString password;  // 登录密码（当前版本只在内存中简单持有）
    QString nickname;  // 昵称
    QString userId;    // 用户 ID
};
class ChatServer : public QObject
{
    Q_OBJECT
public:
    explicit ChatServer(QObject *parent = nullptr);

    // 启动服务器监听指定端口
    bool start(quint16 port);
    // 停止服务器监听并断开所有客户端
    void stop() ;
    // 向所有在线用户群发一条系统消息
    void broadcastSystemMessage(const QString &text);
    // 广播在线用户列表（用于客户端刷新“在线”文案和好友状态）
    void broadcastOnlineUsers();

     // 登录成功后给新用户推送最近的群聊 & 私聊历史
     void sendRecentHistoryTo(QTcpSocket *socket);




signals:
    void logMessage(const QString &msg);          // 日志输出到界面
    void clientConnected(const QString &peer);    // 有客户端连上
    void clientDisconnected(const QString &peer); // 客户端断开


private slots:
    void onNewConnection();                       // 有客户端连上来
    void onReadyRead();                           // 某个 socket 有数据可读
    void onClientDisconnected();                  // 客户端断开
    void onSocketError(QAbstractSocket::SocketError socketError); // 连接错误

private:

    // 将基础 Packet 打包为 JSON 文本发送
    QByteArray encodePacket(const Packet&p);
    // 从缓冲区中解出一条完整 Packet
    bool decodeOnePacket(QByteArray &buffer, Packet &out);
    // 核心分发函数：按 MsgType 处理来自某个客户端的消息
    void handlePacketFrom(QTcpSocket *socket, const Packet &p);

    // 把一个 Packet 发送给指定客户端
    void sendToClient(QTcpSocket*socket,const Packet &p);
    // 把一个 Packet 发送给所有在线客户端，可选排除某个发送者
    void broadcoast(const Packet&p,QTcpSocket*exclude=nullptr);

private:
    QTcpServer*m_server;                          // 监听端口的服务器对象
    QList<QTcpSocket*>m_clients;                  // 当前所有已连接的客户端
    QHash<QTcpSocket*,QByteArray> m_buffers;      // 每个客户端对应的拆包缓冲区

    QHash<QTcpSocket*, UserInfo> m_userInfos;     // 登录后的用户信息（userId/nickname）


    int m_seqCounter = 0;                         // 服务器侧的自增 seq
    // 方便数据库调用（跟 cpp 里的写法一致）
    databaseManager* db() { return &databaseManager::instance(); }

    // 根据 userId 找到对应的在线 socket（私聊/点对点发送用）
    QTcpSocket* socketForUser(const QString& userId);

    // 给单个客户端发系统消息
    void sendSystemMessage(QTcpSocket* socket, const QString& text);

    // 当前时间字符串（用于日志 & 消息时间戳）
    QString nowStr() const;



};

#endif // CHATSERVER_H
