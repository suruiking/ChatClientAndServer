#pragma once

#include <QWidget>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMouseEvent>

class FriendItemWidget : public QWidget
{
    Q_OBJECT
public:
    // 好友卡片：头像 + 昵称 + 账号 + 在线状态
    explicit FriendItemWidget(const QString &userId,
                              const QString &nickname,
                              const QString &account,
                              const QString &avatarBase64,
                              bool isOnline,
                              QWidget *parent = nullptr);

    // 该卡片对应的 userId（用于打开聊天会话）
    QString getUserId() const { return m_userId; }
    // 更新在线状态的小圆点和文字
    void setOnline(bool online);

signals:
    // 外部监听：双击好友卡片时发出
    void itemDoubleClicked(const QString &userId);

protected:
    // 鼠标进入/离开时改变背景高亮
    void enterEvent(QEvent *event) override;
    void leaveEvent(QEvent *event) override;
    // 双击卡片触发 itemDoubleClicked
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QString m_userId;
    bool m_isOnline = false;
    QLabel *m_lbDot = nullptr;
    QLabel *m_lbStatus = nullptr;
    QLabel *m_lbAvatar = nullptr;
    // 初始化布局与静态样式
    void initUi(const QString &nickname,
                const QString &account,
                bool isOnline,
                const QString &avatarBase64);
    // 应用 base64 头像到 m_lbAvatar 上
    void applyAvatar(const QString &avatarBase64);
};


