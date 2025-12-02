#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include"Protocol.h"
#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QCoreApplication>
#include <QDebug>

class databaseManager : public QObject
{
    Q_OBJECT
public:
    // 封装 SQLite 访问：用户、消息、好友、头像等所有持久化逻辑
    explicit databaseManager(QObject *parent = nullptr);

    // 单例接口
    static databaseManager&instance();
    // 初始化数据库：打开 SQLite，并创建 users 表、默认 admin 账号等
    void initAdminAccount();
    // 打开数据库，建表并创建默认管理员账号
    bool init();

    // 注册用户：生成一条 users 记录，并设置 RegisterResponse 的 code / msg
    bool registerUser(const QString &account,
                       const QString &password,
                       const QString &nickname,
                       int &code,
                       QString &msg);

    // 登录用户：校验账号/密码并填充 LoginResponse
    bool loginUser(const QString &account,
                   const QString &password,
                   LoginResponse &resp);

    // 保存一条聊天消息（群聊 or 私聊）
    bool saveMessage(const QString &fromId,
                     const QString &toId,
                     const QString &content,
                     const QString &time);

     // 内部工具：确保 messages 表存在（如果老版本数据库没有则补建）
     bool ensureMessageTable();

    // 读取最近 N 条群聊消息（toId 为空的）
    bool loadRecentGroupMessages(QList<TextMessageData> &out, int limit);

     // 加载两个人之间最近 N 条私聊消息
     bool loadPrivateMessages(const QString &u1,
                              const QString &u2,
                              QList<TextMessageData> &out,
                              int limit);

    // 写入一条好友申请记录
    bool insertFriendRequest(const QString& fromId, const QString& toId, const QString& remark);

    // 处理好友申请：accept=1 时插 friends 表，并更新 request 状态
    bool handleFriendRequest(const QString& fromId, const QString& toId, bool accept);

    // 获取指定用户的好友列表
    QList<UserBriefInfo> getFriendList(const QString& userId);

    // 检查两人是否已是好友，防止重复添加
    bool areFriends(const QString& a, const QString& b);

    // 通过账号查 userId（用于添加好友）
    QString getUserIdByAccount(const QString &account);

    // 获取尚未处理的好友请求列表（用于登录时一次性推送）
    QList<FriendRequestInfo> getPendingFriendRequests(const QString &userId);

    // 判断某个 userId 是否存在
    bool userExistsById(const QString &userId);

    // 更新用户头像（base64）
    bool updateAvatar(const QString &userId, const QString &avatarBase64);





private:
    QSqlDatabase m_db;
};

#endif // DATABASEMANAGER_H
