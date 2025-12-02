#pragma once

#include <QWidget>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>

class ChatBubble : public QWidget
{
    Q_OBJECT
public:
    // 气泡类型：我方 / 对方 / 系统提示
    enum Type { Me, Other, System };

    // 根据类型 + 昵称 + 头像 + 文本内容 构造一条气泡消息
    explicit ChatBubble(Type type,
                        const QString &name,
                        const QString &avatar,
                        const QString &msg,
                        QWidget *parent = nullptr);

private:
    // 实际创建布局和控件（头像、名字、文本/图片/文件按钮等）
    void initUi(Type type,
                const QString &name,
                const QString &avatar,
                const QString &msg);
};



