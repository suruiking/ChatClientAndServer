#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <QString>
#include <QJsonObject>
#include <QList>
#include<QJsonArray>

// 通信规则协议

enum class MsgType {
    Invalid = 0,      // 无效
    LoginRequest,     // 登录请求
    LoginResponse,    // 登录回应
    RegisterRequest,  // 注册请求
    RegisterResponse, // 注册回应
    TextMessage,      // 文本聊天
    SystemMessage,    // 系统提示消息
    OnlineUserList,   // 在线用户列表
    PrivateHistoryRequest, // 请求私聊历史

    FriendRequestSend = 22,       // 发起好友请求
    FriendRequestNotify = 23,     // 服务器推送收到请求
    FriendRequestHandle = 24,     // 接受/拒绝
    FriendRequestHandleResult = 25,

    FriendListRequest = 26,       // 拉好友列表（建议保留，用来刷新）
    FriendListResponse = 27,

    ImageMessage = 28,            // 图片消息
    FileMessage  = 29,            // 普通文件消息

    UpdateAvatar = 30             // 更新头像

};

//好友请求
struct FriendRequestSendData {
    QString toId;    // 目标 userId 或 account（你UI里让用户填啥都行）
    QString remark;  // 附言，可空
};

struct FriendRequestNotifyData {
    QString fromId;
    QString fromNickname;
    QString remark;
    QString time;
};

struct FriendRequestHandleData {
    QString fromId;   // 你要处理谁的申请
    bool accept;      // true 接受 false 拒绝
};

struct FriendListResponseData {
    QJsonArray friends; // [{userId,nickname,account,online}]
};

struct UserBriefInfo {
    QString userId;
    QString account;
    QString nickname;
    QString avatar;
};
struct FriendRequestInfo {
    QString fromId;
    QString fromNickname;
    QString remark;
    QString time;
};


// 系统消息类型
struct SystemMessageData
{
    QString text;   // 系统提示内容
    QString time;   // 时间戳
};

// 私聊历史请求
struct PrivateHistoryRequestData
{
    QString peerId;   // 对方 userId
    int     limit;    // 拉多少条
};

// 注册请求
struct RegisterRequest {
    QString account;
    QString password;
    QString nickname;
};

// 注册回应
struct RegisterResponse {
    int code;
    QString msg;
};

// 登录请求
struct LoginRequest {
    QString account;
    QString password;
};

// 登录回应
struct LoginResponse {
    int code;
    QString msg;
    QString userId;
    QString nickname;
    QString token;
    QString avatar;
};

// 文本聊天消息
struct TextMessageData
{
    QString fromId;
    QString toId;
    QString content;
    QString time;
    QString nickname;
};

// 基础数据包
struct Packet
{
    MsgType type;
    int seq;
    QString token;
    QJsonObject data;
};




#endif // PROTOCOL_H
