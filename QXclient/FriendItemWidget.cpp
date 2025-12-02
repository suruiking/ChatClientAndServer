#include "FriendItemWidget.h"

#include <QByteArray>
#include <QPixmap>

FriendItemWidget::FriendItemWidget(const QString &userId,
                                   const QString &nickname,
                                   const QString &account,
                                   const QString &avatarBase64,
                                   bool isOnline,
                                   QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "FriendItemWidget { "
        "  background-color: #ffffff; "
        "  border-radius: 12px; "
        "  border: 1px solid transparent; "
        "}");
    setFixedHeight(70);

    initUi(nickname, account, isOnline, avatarBase64);
}

void FriendItemWidget::initUi(const QString &nickname,
                              const QString &account,
                              bool isOnline,
                              const QString &avatarBase64)
{
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(15, 10, 20, 10);
    mainLayout->setSpacing(15);

    // avatar
    m_lbAvatar = new QLabel(this);
    m_lbAvatar->setFixedSize(40, 40);
    m_lbAvatar->setScaledContents(true);
    m_lbAvatar->setStyleSheet(
        "background-color: #0f172a; "
        "border-radius: 20px;");
    applyAvatar(avatarBase64);

    // center info
    auto *centerWidget = new QWidget(this);
    centerWidget->setStyleSheet("background: transparent; border: none;");
    auto *centerLayout = new QVBoxLayout(centerWidget);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(2);
    centerLayout->setAlignment(Qt::AlignVCenter);

    auto *lbNick = new QLabel(nickname, this);
    lbNick->setStyleSheet(
        "font-size: 14px; font-weight: bold; "
        "color: #0f172a; background: transparent; border: none;");

    auto *lbId = new QLabel(QString("ID: %1").arg(account), this);
    lbId->setStyleSheet(
        "font-size: 12px; color: #94a3b8; "
        "background: transparent; border: none;");

    centerLayout->addWidget(lbNick);
    centerLayout->addWidget(lbId);

    // right status
    auto *statusWidget = new QWidget(this);
    statusWidget->setStyleSheet("background: transparent; border: none;");
    auto *statusLayout = new QHBoxLayout(statusWidget);
    statusLayout->setContentsMargins(0, 0, 0, 0);
    statusLayout->setSpacing(6);

    m_lbDot = new QLabel(this);
    m_lbDot->setFixedSize(8, 8);

    m_lbStatus = new QLabel(this);
    m_lbStatus->setStyleSheet(
        "font-size: 12px; font-weight: bold; "
        "color: #334155; background: transparent; border: none;");
    statusLayout->addWidget(m_lbDot);
    statusLayout->addWidget(m_lbStatus);

    setOnline(isOnline);

    mainLayout->addWidget(m_lbAvatar);
    mainLayout->addWidget(centerWidget);
    mainLayout->addWidget(statusWidget);
    mainLayout->addStretch();
}

void FriendItemWidget::setOnline(bool online)
{
    m_isOnline = online;
    if (!m_lbDot || !m_lbStatus) return;

    QString dotColor = online ? "#22c55e" : "#ef4444";
    m_lbDot->setStyleSheet(
        QString("background-color:%1; border-radius:4px; border:none;")
            .arg(dotColor));
    m_lbStatus->setText(online ? QString::fromUtf8(u8"在线")
                               : QString::fromUtf8(u8"离线"));
}

void FriendItemWidget::enterEvent(QEvent *event)
{
    setStyleSheet(
        "FriendItemWidget { "
        "  background-color: #f8fafc; "
        "  border-radius: 12px; "
        "}");
    QWidget::enterEvent(event);
}

void FriendItemWidget::leaveEvent(QEvent *event)
{
    setStyleSheet(
        "FriendItemWidget { "
        "  background-color: #ffffff; "
        "  border-radius: 12px; "
        "  border: 1px solid transparent; "
        "}");
    QWidget::leaveEvent(event);
}

void FriendItemWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    emit itemDoubleClicked(m_userId);
    QWidget::mouseDoubleClickEvent(event);
}

void FriendItemWidget::applyAvatar(const QString &avatarBase64)
{
    if (!m_lbAvatar)
        return;

    if (avatarBase64.isEmpty()) {
        m_lbAvatar->setPixmap(QPixmap());
        return;
    }

    QPixmap pix;
    if (pix.loadFromData(QByteArray::fromBase64(avatarBase64.toLatin1()))) {
        m_lbAvatar->setPixmap(pix);
    }
}


