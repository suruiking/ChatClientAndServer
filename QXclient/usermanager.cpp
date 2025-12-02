#include "usermanager.h"

UserManager* UserManager::s_instance = nullptr;

UserManager::UserManager(QObject *parent)
    : QObject{parent}
{

}

UserManager *UserManager::instance()
{
    if(!s_instance){
        s_instance=new UserManager();
    }
    return s_instance;
}

void UserManager::setLoginInfo(const LoginResponse &resp)
{
    m_userId=resp.userId;
    m_nickname = resp.nickname;
    m_token    = resp.token;
    m_avatar   = resp.avatar;

}

void UserManager::setAccount(const QString &account)
{
    m_account = account;
}

void UserManager::setAvatar(const QString &avatar)
{
    m_avatar = avatar;
}

