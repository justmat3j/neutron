#include "authclient.h"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QSettings>
#include <QUrlQuery>
#include <QDebug>

#include <algorithm>

namespace {
const QUrl deviceCodeUrl(QStringLiteral("https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode"));
const QUrl tokenUrl(QStringLiteral("https://login.microsoftonline.com/consumers/oauth2/v2.0/token"));
const QUrl xblUrl(QStringLiteral("https://user.auth.xboxlive.com/user/authenticate"));
const QUrl xstsUrl(QStringLiteral("https://xsts.auth.xboxlive.com/xsts/authorize"));
const QString scopes = QStringLiteral("XboxLive.signin offline_access");

QNetworkRequest jsonRequest(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("x-xbl-contract-version", "1");
    return request;
}

QString oauthError(const QJsonObject &obj)
{
    const QString code = obj.value(QStringLiteral("error")).toString();
    const QString detail = obj.value(QStringLiteral("error_description")).toString();
    if (code.isEmpty()) return QStringLiteral("Microsoft returned an unreadable response.");
    return detail.isEmpty() ? code : QStringLiteral("%1: %2").arg(code, detail);
}
}

AuthClient::AuthClient(QObject *parent) : QObject(parent)
{
    connect(&m_pollTimer, &QTimer::timeout, this, &AuthClient::pollToken);
}

QString AuthClient::defaultClientId() { return QStringLiteral("cef78cde-be7e-4b86-8813-c0441d6fbcb9"); }

QString AuthClient::clientId()
{
    return defaultClientId();
}

QString AuthClient::accountsFilePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath(QStringLiteral("neutron/accounts.json"));
}

std::optional<AccountSession> AuthClient::loadSession(QString *error)
{
    QFile file(accountsFilePath());
    if (!file.exists()) return std::nullopt;
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return std::nullopt;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) *error = QStringLiteral("Saved account data is invalid: %1").arg(parseError.errorString());
        return std::nullopt;
    }
    const auto obj = doc.object();
    AccountSession session{obj.value("refresh_token").toString(), obj.value("xsts_token").toString(),
                           obj.value("uhs").toString(), obj.value("gamertag").toString(), obj.value("xuid").toString()};
    if (session.refreshToken.isEmpty() || session.xstsToken.isEmpty()) {
        if (error) *error = QStringLiteral("Saved account data is missing required session fields.");
        return std::nullopt;
    }
    return session;
}

bool AuthClient::saveSession(const AccountSession &s, QString *error)
{
    const QString path = accountsFilePath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error) *error = QStringLiteral("Could not create the Neutron configuration directory.");
        return false;
    }
    const QJsonObject obj{{"refresh_token", s.refreshToken}, {"xsts_token", s.xstsToken}, {"uhs", s.userHash},
                          {"gamertag", s.gamertag}, {"xuid", s.xuid}};
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = file.errorString();
        return false;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented)) < 0 || !file.flush()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

bool AuthClient::clearSession(QString *error)
{
    QFile file(accountsFilePath());
    if (!file.exists()) return true;
    if (!file.remove()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}

void AuthClient::beginSignIn()
{
    if (m_active) return;
    m_active = true;
    emit statusChanged(QStringLiteral("Requesting a Microsoft device code…"));
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("client_id"), clientId());
    form.addQueryItem(QStringLiteral("scope"), scopes);
    QNetworkRequest request(deviceCodeUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    auto *reply = m_network.post(request, form.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (!m_active) { reply->deleteLater(); return; }
        const QByteArray bytes = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qWarning().noquote() << "Microsoft device-code HTTP status:" << status;
        const auto obj = QJsonDocument::fromJson(bytes).object();
        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            reply->deleteLater(); m_active = false;
            emit signInFailed(obj.contains("error") ? oauthError(obj) : QStringLiteral("Device-code request failed (HTTP %1): %2").arg(status).arg(reply->errorString())); return;
        }
        DevicePrompt prompt;
        prompt.deviceCode = obj.value("device_code").toString();
        prompt.userCode = obj.value("user_code").toString();
        prompt.verificationUrl = QUrl(obj.value("verification_uri").toString(QStringLiteral("https://www.microsoft.com/link")));
        prompt.intervalSeconds = std::max(1, obj.value("interval").toInt(5));
        prompt.expiresInSeconds = obj.value("expires_in").toInt(900);
        if (prompt.deviceCode.isEmpty() || prompt.userCode.isEmpty()) {
            reply->deleteLater(); m_active = false; emit signInFailed(QStringLiteral("Microsoft did not return a device code.")); return;
        }
        m_deviceCode = prompt.deviceCode;
        m_pollInterval = prompt.intervalSeconds;
        m_remainingPolls = std::max(1, prompt.expiresInSeconds / m_pollInterval);
        emit promptReady(prompt);
        emit statusChanged(QStringLiteral("Waiting for Microsoft account approval…"));
        reply->deleteLater();
        m_pollTimer.start(m_pollInterval * 1000);
    });
}

void AuthClient::pollToken()
{
    if (!m_active) return;
    m_pollTimer.stop();
    if (--m_remainingPolls <= 0) { cancelSignIn(); emit signInFailed(QStringLiteral("Microsoft sign-in expired. Start again.")); return; }
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("urn:ietf:params:oauth:grant-type:device_code"));
    form.addQueryItem(QStringLiteral("client_id"), clientId());
    form.addQueryItem(QStringLiteral("device_code"), m_deviceCode);
    QNetworkRequest request(tokenUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    auto *reply = m_network.post(request, form.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const QByteArray bytes = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto obj = QJsonDocument::fromJson(bytes).object();
        qWarning().noquote() << "Microsoft token poll HTTP status:" << status << "OAuth error:" << obj.value("error").toString();
        reply->deleteLater();
        const QString error = obj.value("error").toString();
        if (error == QStringLiteral("authorization_pending")) { m_pollTimer.start(m_pollInterval * 1000); return; }
        if (error == QStringLiteral("slow_down")) { m_pollInterval += 5; m_pollTimer.start(m_pollInterval * 1000); return; }
        if (!error.isEmpty()) { m_active = false; m_pollTimer.stop(); emit signInFailed(oauthError(obj)); return; }
        if (status < 200 || status >= 300 || obj.value("access_token").toString().isEmpty()) {
            m_active = false; m_pollTimer.stop(); emit signInFailed(QStringLiteral("Microsoft token request failed (HTTP %1).").arg(status)); return;
        }
        m_pollTimer.stop();
        m_refreshToken = obj.value("refresh_token").toString();
        requestXboxUserToken(obj.value("access_token").toString(), m_refreshToken);
    });
}

void AuthClient::refreshSession()
{
    if (m_active) return;
    QString loadError;
    const auto session = loadSession(&loadError);
    if (!session) {
        emit signInFailed(loadError.isEmpty() ? QStringLiteral("No saved account session was found.") : loadError);
        return;
    }
    m_active = true;
    emit statusChanged(QStringLiteral("Refreshing Microsoft account session…"));
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"), QStringLiteral("refresh_token"));
    form.addQueryItem(QStringLiteral("client_id"), clientId());
    form.addQueryItem(QStringLiteral("refresh_token"), session->refreshToken);
    form.addQueryItem(QStringLiteral("scope"), scopes);
    QNetworkRequest request(tokenUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    auto *reply = m_network.post(request, form.query(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply, prior = *session] {
        if (!m_active) { reply->deleteLater(); return; }
        const QByteArray bytes = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto obj = QJsonDocument::fromJson(bytes).object();
        qWarning().noquote() << "Microsoft refresh-token HTTP status:" << status << "OAuth error:" << obj.value("error").toString();
        reply->deleteLater();
        const QString accessToken = obj.value("access_token").toString();
        if (reply->error() != QNetworkReply::NoError || accessToken.isEmpty()) {
            m_active = false;
            emit signInFailed(obj.contains("error") ? oauthError(obj) : QStringLiteral("Microsoft token refresh failed (HTTP %1).").arg(status));
            return;
        }
        const QString nextRefreshToken = obj.value("refresh_token").toString();
        m_refreshToken = nextRefreshToken.isEmpty() ? prior.refreshToken : nextRefreshToken;
        requestXboxUserToken(accessToken, m_refreshToken);
    });
}

void AuthClient::requestXboxUserToken(const QString &accessToken, const QString &refreshToken)
{
    const QJsonObject body{{"Properties", QJsonObject{{"AuthMethod", "RPS"}, {"SiteName", "user.auth.xboxlive.com"}, {"RpsTicket", QStringLiteral("d=") + accessToken}}},
                           {"RelyingParty", "http://auth.xboxlive.com"}, {"TokenType", "JWT"}};
    auto *reply = m_network.post(jsonRequest(xblUrl), QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, refreshToken] {
        if (!m_active) { reply->deleteLater(); return; }
        const QByteArray bytes = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qWarning().noquote() << "Xbox user-token HTTP status:" << status;
        const auto obj = QJsonDocument::fromJson(bytes).object(); reply->deleteLater();
        const QString token = obj.value("Token").toString();
        if (reply->error() != QNetworkReply::NoError || token.isEmpty()) { m_active = false; emit signInFailed(QStringLiteral("Xbox user-token request failed (HTTP %1): %2").arg(status).arg(obj.value("Message").toString(reply->errorString()))); return; }
        requestXsts(token, refreshToken);
    });
}

void AuthClient::requestXsts(const QString &userToken, const QString &refreshToken)
{
    const QJsonObject body{{"Properties", QJsonObject{{"SandboxId", "RETAIL"}, {"UserTokens", QJsonArray{userToken}}}},
                           {"RelyingParty", "http://xboxlive.com"}, {"TokenType", "JWT"}};
    auto *reply = m_network.post(jsonRequest(xstsUrl), QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, refreshToken] {
        if (!m_active) { reply->deleteLater(); return; }
        const QByteArray bytes = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto obj = QJsonDocument::fromJson(bytes).object();
        qWarning().noquote() << "Xbox XSTS HTTP status:" << status << "XErr:" << obj.value("XErr").toVariant().toString();
        reply->deleteLater();
        const QString token = obj.value("Token").toString();
        if (reply->error() != QNetworkReply::NoError || token.isEmpty()) {
            m_active = false;
            const QString xerr = obj.value("XErr").toVariant().toString();
            const QString message = obj.value("Message").toString();
            emit signInFailed(xerr.isEmpty() ? QStringLiteral("XSTS request failed (HTTP %1): %2").arg(status).arg(message) : QStringLiteral("XSTS error %1: %2").arg(xerr, message)); return;
        }
        const auto claims = obj.value("DisplayClaims").toObject().value("xui").toArray();
        const auto claim = claims.isEmpty() ? QJsonObject{} : claims.first().toObject();
        AccountSession session{refreshToken, token, claim.value("uhs").toString(), claim.value("gtg").toString(), claim.value("xid").toString()};
        if (session.userHash.isEmpty() || session.gamertag.isEmpty() || session.xuid.isEmpty()) {
            m_active = false;
            emit signInFailed(QStringLiteral("XSTS succeeded but did not include uhs, gtg, and xid account claims."));
            return;
        }
        m_active = false;
        QString error;
        if (!saveSession(session, &error)) { emit signInFailed(QStringLiteral("Signed in, but could not save account session: %1").arg(error)); return; }
        emit signInFinished(session);
    });
}

void AuthClient::cancelSignIn()
{
    m_active = false; m_pollTimer.stop(); m_deviceCode.clear(); m_refreshToken.clear();
}

