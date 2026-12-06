#pragma once

#include "../core/instance.h"
#include "../auth/authclient.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTabWidget;

class LoginDialog final : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);
    void setPrompt(const DevicePrompt &prompt);
    void setStatus(const QString &status);
    void setError(const QString &error);
signals:
    void cancelled();
private:
    QLabel *m_code = nullptr;
    QLabel *m_status = nullptr;
    QLineEdit *m_error = nullptr;
    QUrl m_url;
};

class InstanceEditDialog final : public QDialog {
    Q_OBJECT
public:
    explicit InstanceEditDialog(const Instance &instance, QWidget *parent = nullptr);
    Instance instance() const;
    void appendConsoleLine(const QString &line);
private:
    Instance m_instance;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_gameDir = nullptr;
    QLineEdit *m_executable = nullptr;
    QLineEdit *m_runner = nullptr;
    QLineEdit *m_titleId = nullptr;
    QLineEdit *m_version = nullptr;
    QLineEdit *m_publisher = nullptr;
    QPlainTextEdit *m_console = nullptr;
};
