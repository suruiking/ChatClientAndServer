#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "Protocol.h"
#include "networkmanager.h"
#include <QListWidgetItem>
#include <QMap>
#include <QList>
#include <QButtonGroup>
#include <QSet>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // 主聊天窗口，持有网络层指针 net
    MainWindow(NetworkManager *net, QWidget *parent = nullptr);
    ~MainWindow();

    // 登录成功后调用：根据登录信息初始化标题、头像、好友列表等
    void initAfterLogin();

    // 根据一条消息计算所属会话 ID：
    //  群聊 -> "group"，私聊 -> "user:<对方ID>"
    QString sessionIdForMessage(const TextMessageData &msg) const;

    // 将一条消息追加到当前聊天窗口（使用 ChatBubble 气泡）
    void appendMessageToView(const TextMessageData &msg);

    // 重新根据 m_currentSessionId 把该会话的所有消息刷新到聊天窗口
    void refreshCurrentSessionView();

protected:
    // 监听头像 label 的点击事件，用于更换头像
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // 发送文本消息按钮
    void on_btnSend_clicked();
    // 表情按钮：弹出表情面板
    void on_btnToolSmile_clicked();
    // 文件/图片按钮：弹出文件选择框并发送
    void on_btnToolFolder_clicked();

    // 收到文本/图片/文件消息（统一按 TextMessageData 处理）
    void onTextMessageArrived(const TextMessageData &msg);

    // 收到系统消息（目前按你的需求，聊天窗口里不展示）
    void onSystemMessageArrived(const SystemMessageData &msg);

    // 服务器推送在线用户列表，用于更新在线状态 / 好友卡片状态
    void onOnlineUsersUpdated(const QList<UserBrief> &users);

    // 点击左侧会话列表（群聊或某个好友）切换当前会话
    void onOnlineUserItemClicked(QListWidgetItem *item);

    // 左侧“消息 / 好友”侧边按钮切换主页面
    void onSideBarButtonClicked(int id);

    // （旧版列表双击好友开始聊天，当前由 FriendItemWidget 的信号替代，保留作为备选）
    void onFriendItemDoubleClicked(QListWidgetItem *item);

    // 顶部搜索按钮：根据输入的 ID / 账号发送好友请求
    void on_btnTopSearch_clicked();

    // 顶部通知按钮：逐条处理好友请求
    void on_btnTopNotify_clicked();

    // 收到完整好友列表时刷新好友页 UI + 好友缓存
    void onFriendListArrived(const QList<UserBriefInfo>& friends);
    // 收到新的好友请求通知
    void onFriendRequestNotified(const FriendRequestNotifyData &req);
    // 处理自己同意/拒绝好友请求后的结果
    void onFriendHandleResult(int code, const QString &msg,
                              const QString &fromId, bool accept);



private:
    // 在左侧会话列表中按 userId 查找对应项（群聊传空字符串）
    QListWidgetItem *findChatSessionItem(const QString &userId) const;
    // 确保左侧存在对应会话项，不存在则创建；返回该项指针
    QListWidgetItem *ensureChatSessionItem(const QString &userId,
                                           const QString &displayName);
    // 初始化左侧聊天会话列表（目前只包含“群聊大厅”）
    void initChatSessionList();
    // 根据 userId 生成展示名：优先用好友昵称，其次用 fallbackNick，再退回 userId
    QString displayNameForUser(const QString &userId,
                               const QString &fallbackNick = QString()) const;
    // 判断输入的 ID / 账号是否已经在好友列表中（防止重复添加）
    bool isAlreadyFriend(const QString &input) const;
    Ui::MainWindow *ui;
    NetworkManager *m_socket;
    QString m_currentChatUserId;
    //一个id对应一串消息列表
    QMap<QString, QList<TextMessageData>> m_sessionMessages;
    QString m_currentSessionId;
    QButtonGroup *m_sideBarGroup;              // 左侧“消息 / 好友”按钮组
    // 待处理好友请求缓存队列
    QList<FriendRequestNotifyData> m_pendingRequests;
    // 好友信息缓存，便于显示昵称
    QMap<QString, UserBriefInfo> m_friendInfoMap;
    // 当前在线用户 ID 集合
    QSet<QString> m_onlineUserIds;
    // 已经拉取过历史记录的私聊会话（user:xxx）
    QSet<QString> m_loadedPrivateSessions;

    // 各个会话的未读消息数（key = "group" 或 "user:xxx"）
    QMap<QString, int> m_unreadCounts;

    // 根据会话 ID 和未读数，刷新左侧列表里对应项的标题（加红点/数字）
    void updateChatSessionTitle(QListWidgetItem *item, const QString &sessionId);

    void updateSelfAvatarLabel(const QString &base64);
    void updateTargetAvatarLabel(const QString &userId);
    QString avatarForUser(const QString &userId) const;
};

#endif // MAINWINDOW_H
