#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QObject>
#include <QString>
#include "protocol.h"

class UserManager : public QObject
{
    Q_OBJECT
public:
    // 进程内单例，保存当前登录用户的基础信息（userId / nickname / token / avatar）
    explicit UserManager(QObject *parent = nullptr);

    // 获取全局单例
    static UserManager*instance();

    // 登录成功后由网络层调用：把 LoginResponse 内容存入单例
    void setLoginInfo(const LoginResponse&resp);
    // 只读访问接口
    QString userId()const{return m_userId;}//取 userId
    QString nickname() const { return m_nickname; }
    QString token() const { return m_token; }
    QString account() const { return m_account; }
    QString avatar() const { return m_avatar; }
    // 记录当前使用的账号（用于防止添加自己）
    void setAccount(const QString &account);
    // 更新本地缓存的头像（base64）
    void setAvatar(const QString &avatar);



private:
    QString m_userId;     // 用户 ID
    QString m_nickname;   // 昵称
    QString m_token;      // 身份令牌（简单版）
    QString m_account;    // 登录账号
    QString m_avatar;     // 头像 base64
    static UserManager*s_instance; // 单例对象指针
};

#endif // USERMANAGER_H
