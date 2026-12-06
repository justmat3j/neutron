#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

#include <optional>

struct AccountSession {
    QString refreshToken;
    QString xstsToken;
    QString userHash;
    QString gamertag;
    QString xuid;
};

struct DevicePrompt {
    QString userCode;
    QUrl verificationUrl;
    QString deviceCode;
    int intervalSeconds = 5;
    int expiresInSeconds = 900;
};

class AuthClient final : public QObject {
    Q_OBJECT
public:
    explicit AuthClient(QObject *parent = nullptr);
    static QString defaultClientId();
    static QString clientId();
    static QString accountsFilePath();
    static std::optional<AccountSession> loadSession(QString *error = nullptr);
    static bool saveSession(const AccountSession &session, QString *error = nullptr);
    static bool clearSession(QString *error = nullptr);

public slots:
    void beginSignIn();
    void refreshSession();
    void cancelSignIn();

signals:
    void promptReady(const DevicePrompt &prompt);
    void statusChanged(const QString &status);
    void signInFinished(const AccountSession &session);
    void signInFailed(const QString &message);

private:
    void pollToken();
    void requestXboxUserToken(const QString &accessToken, const QString &refreshToken);
    void requestXsts(const QString &userToken, const QString &refreshToken);
    QNetworkAccessManager m_network;
    QTimer m_pollTimer;
    QString m_deviceCode;
    QString m_refreshToken;
    int m_pollInterval = 5;
    int m_remainingPolls = 0;
    bool m_active = false;
};

Q_DECLARE_METATYPE(AccountSession)
Q_DECLARE_METATYPE(DevicePrompt)
