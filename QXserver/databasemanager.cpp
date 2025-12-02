#include "databasemanager.h"
#include<QSqlError>

databaseManager::databaseManager(QObject *parent)
    : QObject{parent}
{

}

databaseManager &databaseManager::instance()
{
    static databaseManager inst;
    return inst;
}

// ★★★ 统一建表逻辑，看起来更清爽 ★★★
bool databaseManager::init()
{
    if (m_db.isOpen()) return true;

    QString dbPath = QCoreApplication::applicationDirPath() + "/chat_users.db";
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(dbPath);

    if (!m_db.open()) {
        qWarning() << "打开数据库失败:" << m_db.lastError().text();
        return false;
    }

    QSqlQuery query(m_db);

    // 1. 用户表 (Users)
    query.exec(
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  account TEXT UNIQUE NOT NULL,"
        "  password TEXT NOT NULL,"
        "  nickname TEXT NOT NULL,"
        "  avatar TEXT"
        ")"
        );

    // 2. 消息表 (Messages) - 包含私聊和群聊
    query.exec(
        "CREATE TABLE IF NOT EXISTS messages ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  from_id TEXT NOT NULL,"
        "  to_id TEXT,"
        "  content TEXT NOT NULL,"
        "  time TEXT NOT NULL,"
        "  is_private INTEGER NOT NULL"  // 0=群聊, 1=私聊
        ")"
        );

    // 3. 好友关系表 (Friends) - 双向存储
    query.exec(
        "CREATE TABLE IF NOT EXISTS friends ("
        "  user_id TEXT,"
        "  friend_id TEXT,"
        "  PRIMARY KEY(user_id, friend_id)"
        ")"
        );

    // 4. 好友申请表 (FriendRequests)
    // status: 0=待处理, 1=已同意, 2=已拒绝
    query.exec(
        "CREATE TABLE IF NOT EXISTS friend_requests ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  from_id TEXT,"
        "  to_id TEXT,"
        "  msg TEXT,"
        "  status INTEGER,"
        "  time TEXT"
        ")"
        );

    // 初始化默认管理员账号
    initAdminAccount();

    return true;
}

void databaseManager::initAdminAccount()
{
    QSqlQuery query(m_db);
    query.prepare("SELECT id FROM users WHERE account = ?");
    query.addBindValue("admin");
    if (query.exec() && !query.next()) {
        QSqlQuery ins(m_db);
        ins.prepare("INSERT INTO users(account, password, nickname) VALUES(?,?,?)");
        ins.addBindValue("admin");
        ins.addBindValue("123456");
        ins.addBindValue("管理员");
        ins.exec();
    }
}
//注册用户
bool databaseManager::registerUser(const QString &account, const QString &password, const QString &nickname, int &code, QString &msg)
{
    code = 0;
    msg.clear();

    if (!m_db.isOpen()) {
        code = 1;
        msg  = "服务器数据库未打开";
        return false;
    }

    if (account.isEmpty() || password.isEmpty()) {
        code = 2;
        msg  = "账号和密码不能为空";
        return true;
    }

    // 检查是否已存在
    QSqlQuery q(m_db);
    q.prepare("SELECT id FROM users WHERE account = ?");
    q.addBindValue(account);
    if (!q.exec()) {
        code = 3;
        msg  = "查询用户失败: " + q.lastError().text();
        return false;
    }
    if (q.next()) {
        code = 4;
        msg  = "账号已存在";
        return true;
    }

    // 插入新用户
    QSqlQuery ins(m_db);
    ins.prepare("INSERT INTO users(account, password, nickname) VALUES(?,?,?)");
    ins.addBindValue(account);
    ins.addBindValue(password);
    ins.addBindValue(nickname.isEmpty() ? account : nickname);
    if (!ins.exec()) {
        code = 5;
        msg  = "注册失败: " + ins.lastError().text();
        return false;
    }

    code = 0;
    msg  = "注册成功";
    return true;
}

bool databaseManager::loginUser(const QString &account, const QString &password, LoginResponse &resp)
{
    resp.code = 0;
    resp.msg.clear();
    resp.userId.clear();
    resp.nickname.clear();
    resp.token.clear();
    resp.avatar.clear();

    if (!m_db.isOpen()) {
        resp.code = 1;
        resp.msg  = "服务器数据库未打开";
        return false;
    }

    QSqlQuery q(m_db);
    q.prepare("SELECT id, password, nickname, avatar FROM users WHERE account = ?");
    q.addBindValue(account);
    if (!q.exec()) {
        resp.code = 2;
        resp.msg  = "查询用户失败: " + q.lastError().text();
        return false;
    }

    if (!q.next()) {
        resp.code = 3;
        resp.msg  = "账号不存在";
        return true;
    }

    int id         = q.value(0).toInt();
    QString dbPwd  = q.value(1).toString();
    QString nick   = q.value(2).toString();
    QString avatar = q.value(3).toString();

    if (dbPwd != password) {
        resp.code = 4;
        resp.msg  = "密码错误";
        return true;
    }

    resp.code     = 0;
    resp.msg      = "ok";
    resp.userId   = QString::number(id);
    resp.nickname = nick;
    resp.token    = QString("token-%1").arg(resp.userId);
    resp.avatar   = avatar;
    return true;
}

bool databaseManager::saveMessage(const QString &fromId, const QString &toId, const QString &content, const QString &time)
{
    if (!m_db.isOpen()) {
        qDebug() << "数据库未打开，无法保存消息";
        return false;
    }

    QSqlQuery q(m_db);
    q.prepare("INSERT INTO messages (from_id, to_id, content, time, is_private) "
              "VALUES (?, ?, ?, ?, ?)");

    q.addBindValue(fromId);
    q.addBindValue(toId);
    q.addBindValue(content);
    q.addBindValue(time);
    q.addBindValue(toId.isEmpty() ? 0 : 1);  // 空 toId = 群聊

    if (!q.exec()) {
        qDebug() << "保存消息失败:" << q.lastError().text();
        return false;
    }

    return true;
}

bool databaseManager::ensureMessageTable()
{
    if (!m_db.isOpen()) {
        qDebug() << "数据库未打开，无法创建 messages 表";
        return false;
    }

    QSqlQuery q(m_db);

    // 简单消息表：from / to / content / time / 是否私聊
    const char *sql =
        "CREATE TABLE IF NOT EXISTS messages ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  from_id TEXT NOT NULL,"
        "  to_id TEXT,"                 // 群聊就为空字符串或 NULL
        "  content TEXT NOT NULL,"
        "  time TEXT NOT NULL,"
        "  is_private INTEGER NOT NULL" // 0 群聊，1 私聊
        ");";

    if (!q.exec(sql)) {
        qDebug() << "创建 messages 表失败:" << q.lastError().text();
        return false;
    }

    return true;
}

//加载群组信息
bool databaseManager::loadRecentGroupMessages(QList<TextMessageData> &out, int limit)
{
    out.clear();

    if (!m_db.isOpen()) {
        qDebug() << "数据库未打开，无法加载历史消息";
        return false;
    }

    if (limit <= 0) limit = 50; // 默认最多 50 条

    QSqlQuery q(m_db);
    // 只取群聊：is_private = 0
    q.prepare("SELECT from_id, to_id, content, time "
              "FROM messages "
              "WHERE is_private = 0 "
              "ORDER BY id DESC "
              "LIMIT ?");
    q.addBindValue(limit);

    if (!q.exec()) {
        qDebug() << "查询历史消息失败:" << q.lastError().text();
        return false;
    }

    // 现在是按 id DESC 查出来的，最新在前
    // 通常我们希望按时间从旧到新显示，所以用个临时栈反转一下
    QList<TextMessageData> temp;

    while (q.next()) {
        TextMessageData msg;
        msg.fromId  = q.value(0).toString();
        msg.toId    = q.value(1).toString();   // 群聊一般是空
        msg.content = q.value(2).toString();
        msg.time    = q.value(3).toString();
        msg.nickname.clear();                  // 昵称没存表里，客户端会用 fromId 兜底

        temp.append(msg);
    }

    // 反转：从旧到新
    for (int i = temp.size() - 1; i >= 0; --i) {
        out.append(temp.at(i));
    }

    return true;
}


//两个人之间的私聊历史已经可以通过这个函数拿到了。
bool databaseManager::loadPrivateMessages(const QString &u1, const QString &u2, QList<TextMessageData> &out, int limit)
{
    out.clear();

    if (!m_db.isOpen()) {
        qDebug() << "数据库未打开，无法加载私聊消息";
        return false;
    }

    if (limit <= 0) limit = 50;

    QSqlQuery q(m_db);
    q.prepare(
        "SELECT from_id, to_id, content, time "
        "FROM messages "
        "WHERE is_private = 1 "
        "  AND ((from_id = ? AND to_id = ?) "
        "    OR (from_id = ? AND to_id = ?)) "
        "ORDER BY id DESC "
        "LIMIT ?"
        );
    q.addBindValue(u1);
    q.addBindValue(u2);
    q.addBindValue(u2);
    q.addBindValue(u1);
    q.addBindValue(limit);

    if (!q.exec()) {
        qDebug() << "查询私聊历史失败:" << q.lastError().text();
            return false;
    }

    QList<TextMessageData> temp;
    while (q.next()) {
        TextMessageData m;
        m.fromId  = q.value(0).toString();
        m.toId    = q.value(1).toString();
        m.content = q.value(2).toString();
        m.time    = q.value(3).toString();
        m.nickname.clear();  // 昵称后面客户端/服务器再处理
        temp.append(m);
    }

    // 反转，从旧到新
    for (int i = temp.size() - 1; i >= 0; --i) {
        out.append(temp.at(i));
    }

    return true;
}

//写入好友申请
bool databaseManager::insertFriendRequest(const QString &fromId, const QString &toId, const QString &remark)
{
    if (!m_db.isOpen()) return false;

    // 已经是好友就别插
    QSqlQuery chkFriend(m_db);
    chkFriend.prepare("SELECT 1 FROM friends WHERE user_id=? AND friend_id=?");
    chkFriend.addBindValue(fromId);
    chkFriend.addBindValue(toId);
    if (chkFriend.exec() && chkFriend.next()) {
        return false;
    }

    // 已有待处理申请也别插
    QSqlQuery chkReq(m_db);
    chkReq.prepare("SELECT 1 FROM friend_requests "
                   "WHERE from_id=? AND to_id=? AND status=0");
    chkReq.addBindValue(fromId);
    chkReq.addBindValue(toId);
    if (chkReq.exec() && chkReq.next()) {
        // 已经有一条待处理的记录：视为“刷新请求”，更新备注和时间
        QSqlQuery up(m_db);
        up.prepare("UPDATE friend_requests "
                   "SET msg=?, time=? "
                   "WHERE from_id=? AND to_id=? AND status=0");
        up.addBindValue(remark);
        up.addBindValue(QDateTime::currentDateTime()
                            .toString("yyyy-MM-dd HH:mm:ss"));
        up.addBindValue(fromId);
        up.addBindValue(toId);
        return up.exec();
    }

    QSqlQuery ins(m_db);
    ins.prepare("INSERT INTO friend_requests(from_id,to_id,msg,status,time) "
                "VALUES(?,?,?,?,?)");
    ins.addBindValue(fromId);
    ins.addBindValue(toId);
    ins.addBindValue(remark);
    ins.addBindValue(0);
    ins.addBindValue(QDateTime::currentDateTime()
                         .toString("yyyy-MM-dd HH:mm:ss"));
    return ins.exec();
}

//处理申请
bool databaseManager::handleFriendRequest(const QString &fromId,
                                          const QString &toId,
                                          bool accept)
{
    if (!m_db.isOpen()) return false;

    int status = accept ? 1 : 2;

    // 先更新 friend_requests 里对应的 pending 记录
    QSqlQuery up(m_db);
    up.prepare("UPDATE friend_requests SET status=? "
               "WHERE from_id=? AND to_id=? AND status=0");
    up.addBindValue(status);
    up.addBindValue(fromId);
    up.addBindValue(toId);

    if (!up.exec()) {
        return false;
    }

    int affected = up.numRowsAffected();

    // 没有命中 pending 记录，说明 fromId/toId 对不上，直接失败
    if (affected != 1) {
        return false;
    }

    // 拒绝请求：只更新状态即可
    if (!accept) return true;

    // 同意：双向写入 friends 表
    QSqlQuery ins(m_db);
    ins.prepare("INSERT OR IGNORE INTO friends(user_id,friend_id) VALUES(?,?)");
    ins.addBindValue(fromId);
    ins.addBindValue(toId);
    if (!ins.exec()) {
        return false;
    }

    ins.prepare("INSERT OR IGNORE INTO friends(user_id,friend_id) VALUES(?,?)");
    ins.addBindValue(toId);
    ins.addBindValue(fromId);
    if (!ins.exec()) {
        return false;
    }

    return true;
}

//获取好友列表
QList<UserBriefInfo> databaseManager::getFriendList(const QString &userId)
{
    QList<UserBriefInfo> out;
    if (!m_db.isOpen()) return out;

    QSqlQuery q(m_db);
    q.prepare(
        "SELECT u.id, u.account, u.nickname, u.avatar "
        "FROM friends f "
        "JOIN users u ON u.id = f.friend_id "
        "WHERE f.user_id=?"
        );
    q.addBindValue(userId);

    if (!q.exec()) return out;

    while (q.next()) {
        UserBriefInfo info;
        info.userId   = q.value(0).toString();
        info.account  = q.value(1).toString();
        info.nickname = q.value(2).toString();
        info.avatar   = q.value(3).toString();
        out.append(info);
    }
    return out;
}

bool databaseManager::updateAvatar(const QString &userId, const QString &avatarBase64)
{
    if (!m_db.isOpen())
        return false;

    QSqlQuery q(m_db);
    q.prepare("UPDATE users SET avatar = ? WHERE id = ?");
    q.addBindValue(avatarBase64);
    q.addBindValue(userId);
    return q.exec();
}

bool databaseManager::areFriends(const QString &a, const QString &b)
{
    if (!m_db.isOpen()) return false;
    QSqlQuery q(m_db);
    q.prepare("SELECT 1 FROM friends WHERE user_id=? AND friend_id=?");
    q.addBindValue(a);
    q.addBindValue(b);
    return q.exec() && q.next();
}

QString databaseManager::getUserIdByAccount(const QString &account)
{
    // 1. 如果数据库没开，直接返回空
    if (!m_db.isOpen()) return QString();

    // 2. 准备 SQL 查询语句
    QSqlQuery q(m_db);
    q.prepare("SELECT id FROM users WHERE account = ?");
    q.addBindValue(account);

    // 3. 执行查询
    if (q.exec() && q.next()) {
        // 查到了，把 ID 转成字符串返回
        return q.value(0).toString();
    }

    // 4. 没查到，返回空
    return QString();
}

bool databaseManager::userExistsById(const QString &userId)
{
    if (!m_db.isOpen())
        return false;

    QSqlQuery q(m_db);
    q.prepare("SELECT 1 FROM users WHERE id = ?");
    q.addBindValue(userId);
    return q.exec() && q.next();
}

QList<FriendRequestInfo> databaseManager::getPendingFriendRequests(const QString &userId)
{
    QList<FriendRequestInfo> list;

    // 1. 如果数据库没开，直接返回空列表
    if (!m_db.isOpen()) return list;

    QSqlQuery q(m_db);

    // 2. 联合查询 (Join Query)
    // 目的：不仅要从 friend_requests 表拿请求信息，
    // 还要顺便去 users 表查一下发送者的昵称 (nickname)，
    // 这样客户端收到通知时能显示 "Tom 请求加你为好友"，而不是 "用户123 请求..."
    q.prepare("SELECT r.from_id, r.msg, r.time, u.nickname "
              "FROM friend_requests r "
              "JOIN users u ON u.id = r.from_id "
              "WHERE r.to_id = ? AND r.status = 0 "  // status=0 代表待处理
              "ORDER BY r.id ASC");

    q.addBindValue(userId);

    // 3. 执行并遍历结果
    if (q.exec()) {
        while (q.next()) {
            FriendRequestInfo info;
            info.fromId       = q.value(0).toString(); // r.from_id
            info.remark       = q.value(1).toString(); // r.msg
            info.time         = q.value(2).toString(); // r.time
            info.fromNickname = q.value(3).toString(); // u.nickname

            list.append(info);
        }
    }

    // 4. 返回列表
    return list;
}




