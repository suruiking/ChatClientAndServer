#ifndef PROTOCOL_H
#define PROTOCOL_H
#include<QString>
#include<QJsonObject>
#include<QJsonArray>
//通信规则协议书书

enum class MsgType {
    Invalid = 0,//无效
    LoginRequest = 1,//登录请求
    LoginResponse = 2,//登录回应
    RegisterRequest = 3,//注册请求
    RegisterResponse = 4,//注册回应
    TextMessage = 5,//文本聊天
    SystemMessage = 6,//系统消息
    OnlineUserList = 7,//在线用户列表
    PrivateHistoryRequest = 8,   // 请求私聊历史

    FriendRequestSend = 22,       // 发起好友请求
    FriendRequestNotify = 23,     // 服务器推送收到请求
    FriendRequestHandle = 24,     // 接受/拒绝
    FriendRequestHandleResult = 25,

    FriendListRequest = 26,       // 拉好友列表（建议保留，用来刷新）
    FriendListResponse = 27,

    ImageMessage = 28,            // 图片消息
    FileMessage  = 29,            // 普通文件消息

    UpdateAvatar = 30             // 更新头像请求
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



//系统消息类型
struct SystemMessageData
{
    QString text;   // 系统提示内容，如 "千咲 加入了聊天室"
    QString time;   // 时间戳 "2025-11-27 18:30:00"
};

//私聊的信息结构体
struct PrivateHistoryRequestData
{
    QString peerId;   // 对方 userId
    int     limit;    // 拉多少条
};

//注册请求
struct RegisterRequest {
    QString account;
    QString password;
    QString nickname;
};

//注册回应
struct RegisterResponse {
    int code;
    QString msg;
};

//登录请求
struct LoginRequest {
    QString account;
    QString password;
};

//登录回应
struct LoginResponse {
    int code;          //表示登录是否成功 0=success
    QString msg;       // 错误信息或者提示消息
    QString userId;
    QString nickname;
    QString token;
    QString avatar;
};


// 文本聊天消息
struct TextMessageData
{
    QString fromId;     // 发送者用户ID
    QString toId;       // 接收者用户ID（先留着，后面做单聊/群聊用）
    QString content;    // 文本内容
    QString time;       // 发送时间（可以先传空，或者用服务器时间）
    QString nickname;   // 发送者昵称

};

//设计客户端和服务器的基础消息格式
struct Packet
{
    MsgType type;
    int seq; //发的每一条消息都给一个序号，如登录请求，发送消息
    QString token;//登录成功后服务器给你的通行证
    QJsonObject data;
};


#endif // PROTOCOL_H
