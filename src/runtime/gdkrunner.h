#pragma once

#include "../auth/authclient.h"
#include "../core/instance.h"

#include <QObject>
#include <QProcess>

class GdkRunner final : public QObject {
    Q_OBJECT
public:
    explicit GdkRunner(QObject *parent = nullptr);
    bool launch(const Instance &instance, const std::optional<AccountSession> &account, QString *error = nullptr);
    void terminate();
    bool running() const;
signals:
    void outputReceived(const QString &line);
    void finished(int exitCode, QProcess::ExitStatus status);
private:
    QProcess m_process;
};
