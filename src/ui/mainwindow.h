#pragma once

#include "../auth/authclient.h"
#include "../runtime/gdkrunner.h"

#include <QMainWindow>

#include <QStringList>

class QLabel;
class QListWidget;
class QComboBox;
class LoginDialog;
class InstanceEditDialog;
class QPlainTextEdit;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
private:
    void refreshInstances();
    void updateAccount();
    void addInstance();
    void editSelected();
    void launchSelected();
    void startXodusInstall();
    void startXodusDownload();
    void importXodusInstance();
    QString selectedId() const;
    QListWidget *m_instances = nullptr;
    QPlainTextEdit *m_console = nullptr;
    QComboBox *m_accounts = nullptr;
    QLabel *m_status = nullptr;
    AuthClient m_auth;
    GdkRunner m_runner;
    QProcess m_xodus;
    bool m_xodusLoginPending = false;
    bool m_xodusDownloadPending = false;
    std::optional<AccountSession> m_account;
    LoginDialog *m_login = nullptr;
    InstanceEditDialog *m_editor = nullptr;
    QString m_runningInstanceId;
    QString m_xodusInstanceId;
    QString m_xodusGameDirectory;
    QString m_xodusOutput;
    QStringList m_consoleLines;
};
