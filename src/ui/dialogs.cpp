#include "dialogs.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Microsoft sign-in"));
    setModal(false);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(QStringLiteral("Open Microsoft's sign-in page and enter this device code:"), this));
    m_code = new QLabel(QStringLiteral("Waiting for a device code…"), this);
    m_code->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_code->setAlignment(Qt::AlignCenter);
    m_code->setStyleSheet(QStringLiteral("font-size: 30px; font-weight: 700; padding: 14px"));
    layout->addWidget(m_code);
    auto *buttons = new QHBoxLayout;
    auto *copy = new QPushButton(QStringLiteral("Copy Code"), this);
    auto *open = new QPushButton(QStringLiteral("Open microsoft.com/link"), this);
    buttons->addWidget(copy); buttons->addWidget(open); layout->addLayout(buttons);
    connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(m_code->text()); });
    connect(open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(m_url); });
    m_status = new QLabel(QStringLiteral("Starting sign-in…"), this); layout->addWidget(m_status);
    m_error = new QLineEdit(this); m_error->setReadOnly(true); m_error->setVisible(false); layout->addWidget(m_error);
    auto *close = new QDialogButtonBox(QDialogButtonBox::Cancel, this); layout->addWidget(close);
    connect(close, &QDialogButtonBox::rejected, this, [this] { emit cancelled(); reject(); });
    resize(460, 245);
}

void LoginDialog::setPrompt(const DevicePrompt &prompt) { m_code->setText(prompt.userCode); m_url = prompt.verificationUrl; }
void LoginDialog::setStatus(const QString &status) { m_status->setText(status); }
void LoginDialog::setError(const QString &error) { m_error->setText(error); m_error->setVisible(true); m_status->setText(QStringLiteral("Sign-in failed.")); }

InstanceEditDialog::InstanceEditDialog(const Instance &instance, QWidget *parent) : QDialog(parent), m_instance(instance)
{
    setWindowTitle(QStringLiteral("Edit Instance — %1").arg(instance.name));
    resize(600, 440);
    auto *layout = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);
    auto *package = new QWidget(tabs); auto *packageForm = new QFormLayout(package);
    m_name = new QLineEdit(instance.name, package); m_gameDir = new QLineEdit(instance.gameDirectory, package);
    m_executable = new QLineEdit(instance.executable, package); m_titleId = new QLineEdit(instance.titleId, package);
    m_version = new QLineEdit(instance.version, package); m_publisher = new QLineEdit(instance.publisher, package);
    packageForm->addRow(QStringLiteral("Name"), m_name); packageForm->addRow(QStringLiteral("Game folder"), m_gameDir);
    packageForm->addRow(QStringLiteral("Executable (relative)"), m_executable); packageForm->addRow(QStringLiteral("TitleId"), m_titleId);
    packageForm->addRow(QStringLiteral("Version"), m_version); packageForm->addRow(QStringLiteral("Publisher"), m_publisher);
    tabs->addTab(package, QStringLiteral("Package & Version"));
    auto *runtime = new QWidget(tabs); auto *runtimeForm = new QFormLayout(runtime);
    m_runner = new QLineEdit(instance.runner, runtime); runtimeForm->addRow(QStringLiteral("Wine / Proton executable"), m_runner);
    runtimeForm->addRow(new QLabel(QStringLiteral("Experimental runner adapter. No GDK shim is included."), runtime));
    tabs->addTab(runtime, QStringLiteral("GDK & Wine Runtime"));
    auto *account = new QWidget(tabs); auto *accountLayout = new QVBoxLayout(account);
    accountLayout->addWidget(new QLabel(QStringLiteral("Account variables are exposed to the process when a session exists. Offline mode is reserved."), account));
    tabs->addTab(account, QStringLiteral("Account & Offline Mode"));
    m_console = new QPlainTextEdit(tabs); m_console->setReadOnly(true); tabs->addTab(m_console, QStringLiteral("Console Log"));
    QFile log(QDir(instance.directory()).filePath(QStringLiteral("console.log")));
    if (log.open(QIODevice::ReadOnly | QIODevice::Text)) m_console->setPlainText(QString::fromUtf8(log.readAll()));
    layout->addWidget(tabs);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this); layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
}

Instance InstanceEditDialog::instance() const
{
    Instance out = m_instance;
    out.name = m_name->text().trimmed(); out.gameDirectory = m_gameDir->text().trimmed();
    out.executable = m_executable->text().trimmed(); out.titleId = m_titleId->text().trimmed();
    out.version = m_version->text().trimmed(); out.publisher = m_publisher->text().trimmed(); out.runner = m_runner->text().trimmed();
    return out;
}

void InstanceEditDialog::appendConsoleLine(const QString &line) { m_console->appendPlainText(line); }
