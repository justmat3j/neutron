#include "mainwindow.h"
#include "dialogs.h"
#include "../core/gameconfig.h"
#include "../core/instance.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QPlainTextEdit>
#include <QDockWidget>
#include <QPushButton>
#include <QFile>
#include <QStandardPaths>
#include <QDirIterator>
#include <QStatusBar>
#include <QToolBar>
#include <QUuid>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_auth(), m_runner()
{
    setWindowTitle(QStringLiteral("Neutron Launcher")); resize(1100, 720);
    auto *toolbar = addToolBar(QStringLiteral("Actions")); toolbar->setMovable(false);
    const auto action = [toolbar](const QString &text, auto slot) { QAction *a = toolbar->addAction(text); QObject::connect(a, &QAction::triggered, slot); };
    action(QStringLiteral("+ Add Instance"), [this] { addInstance(); });
    action(QStringLiteral("Launch"), [this] { launchSelected(); });
    action(QStringLiteral("Edit Instance"), [this] { editSelected(); });
    action(QStringLiteral("Kill"), [this] { m_runner.terminate(); });
    action(QStringLiteral("Console"), [this] { if (auto *dock = findChild<QDockWidget *>(QStringLiteral("consoleDock"))) dock->setVisible(!dock->isVisible()); });
    toolbar->addSeparator();
    m_accounts = new QComboBox(toolbar); m_accounts->setMinimumWidth(210); toolbar->addWidget(m_accounts);
    m_accounts->addItem(QStringLiteral("Add Microsoft Account"));
    connect(m_accounts, qOverload<int>(&QComboBox::activated), this, [this](int index) {
        if (!m_account && index == 0) { m_auth.beginSignIn(); return; }
        if (m_account && index == 1) { QMessageBox::information(this, QStringLiteral("Microsoft account"), QStringLiteral("Gamertag: %1\nXUID: %2").arg(m_account->gamertag, m_account->xuid)); return; }
        if (m_account && index == 2) { m_auth.beginSignIn(); return; }
        if (m_account && index == 3) {
            if (m_xodus.state() != QProcess::NotRunning) m_xodus.kill();
            m_xodusLoginPending = false;
            m_xodusDownloadPending = false;
            m_auth.cancelSignIn();
            QString error;
            if (!AuthClient::clearSession(&error)) QMessageBox::critical(this, QStringLiteral("Sign out failed"), error);
            else { m_account.reset(); updateAccount(); m_status->setText(QStringLiteral("Signed out. The local session was removed.")); }
        }
    });

    m_instances = new QListWidget(this); m_instances->setViewMode(QListView::IconMode); m_instances->setIconSize(QSize(72, 72));
    m_instances->setGridSize(QSize(155, 125)); m_instances->setResizeMode(QListView::Adjust); m_instances->setMovement(QListView::Static);
    m_instances->setContextMenuPolicy(Qt::CustomContextMenu); setCentralWidget(m_instances);
    auto *consoleDock = new QDockWidget(QStringLiteral("Instance Console"), this); consoleDock->setObjectName(QStringLiteral("consoleDock"));
    m_console = new QPlainTextEdit(consoleDock); m_console->setReadOnly(true); consoleDock->setWidget(m_console); addDockWidget(Qt::BottomDockWidgetArea, consoleDock); consoleDock->hide();
    connect(m_instances, &QListWidget::itemDoubleClicked, this, [this] { launchSelected(); });
    connect(m_instances, &QListWidget::customContextMenuRequested, this, [this](const QPoint &point) {
        auto *item = m_instances->itemAt(point); if (!item) return; m_instances->setCurrentItem(item);
        QMenu menu(this); menu.addAction(QStringLiteral("Launch"), this, &MainWindow::launchSelected); menu.addAction(QStringLiteral("Edit Instance"), this, &MainWindow::editSelected);
        menu.addAction(QStringLiteral("Remove Instance"), this, [this] { const auto id = selectedId(); if (QMessageBox::question(this, QStringLiteral("Remove instance"), QStringLiteral("Remove this instance and its Wine prefix?")) == QMessageBox::Yes) { QString error; if (!InstanceManager::remove(id, &error)) QMessageBox::critical(this, QStringLiteral("Remove failed"), error); refreshInstances(); } });
        menu.exec(m_instances->mapToGlobal(point));
    });
    m_status = new QLabel(QStringLiteral("Ready — no game compatibility has been verified."), this); statusBar()->addWidget(m_status, 1);
    m_xodus.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_xodus, &QProcess::readyRead, this, [this] {
        const QString output = QString::fromLocal8Bit(m_xodus.readAll());
        m_xodusOutput += output;
        m_console->appendPlainText(output);
        m_status->setText(output.trimmed().right(180));
    });
    connect(&m_xodus, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this](int code, QProcess::ExitStatus status) {
        if (m_xodusLoginPending) {
            m_xodusLoginPending = false;
            if (code == 0 && status == QProcess::NormalExit) startXodusDownload();
            else {
                const bool tokioPanic = m_xodusOutput.contains(QStringLiteral("tokio_unstable"));
                const QString detail = tokioPanic
                    ? QStringLiteral("This xodus-cli build panicked before sign-in. It was built with tokio-console support but without the required tokio_unstable compiler cfg. Reinstall a release build, or rebuild Xodus with RUSTFLAGS=\"--cfg tokio_unstable\".")
                    : QStringLiteral("Xodus login exited with code %1. Review the captured Xodus output in Console.").arg(code);
                m_status->setText(detail);
                QMessageBox::warning(this, QStringLiteral("Xodus could not start sign-in"), detail + QStringLiteral("\n\nXodus output:\n") + m_xodusOutput.left(4000));
            }
            return;
        }
        if (m_xodusDownloadPending) {
            m_xodusDownloadPending = false;
            if (code == 0 && status == QProcess::NormalExit) importXodusInstance();
            else QMessageBox::warning(this, QStringLiteral("Xodus download failed"), QStringLiteral("Xodus exited with code %1. Its license or Store error is shown in the Console.").arg(code));
            return;
        }
    });

    QString loadError; m_account = AuthClient::loadSession(&loadError); updateAccount(); refreshInstances();
    if (!loadError.isEmpty()) m_status->setText(loadError);
    connect(&m_auth, &AuthClient::promptReady, this, [this](const DevicePrompt &prompt) {
        if (!m_login) {
            m_login = new LoginDialog(this);
            connect(m_login, &LoginDialog::cancelled, &m_auth, &AuthClient::cancelSignIn);
            connect(m_login, &QDialog::rejected, &m_auth, &AuthClient::cancelSignIn);
        }
        m_login->setPrompt(prompt); m_login->show();
    });
    connect(&m_auth, &AuthClient::statusChanged, this, [this](const QString &s) { m_status->setText(s); if (m_login) m_login->setStatus(s); });
    connect(&m_auth, &AuthClient::signInFailed, this, [this](const QString &e) { m_status->setText(e); if (m_login) m_login->setError(e); });
    connect(&m_auth, &AuthClient::signInFinished, this, [this](const AccountSession &session) { m_account = session; updateAccount(); m_status->setText(QStringLiteral("Signed in as %1 (%2)").arg(session.gamertag, session.xuid)); if (m_login) m_login->accept(); });
    connect(&m_runner, &GdkRunner::outputReceived, this, [this](const QString &line) {
        m_consoleLines.append(line); if (m_consoleLines.size() > 2000) m_consoleLines.removeFirst(); m_console->appendPlainText(line);
        if (m_editor) m_editor->appendConsoleLine(line);
        for (const auto &instance : InstanceManager::all()) if (instance.id == m_runningInstanceId) {
            QFile log(QDir(instance.directory()).filePath(QStringLiteral("console.log")));
            if (log.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) { log.write(line.toUtf8()); log.write("\n"); }
            break;
        }
    });
    connect(&m_runner, &GdkRunner::finished, this, [this](int code, QProcess::ExitStatus) { m_status->setText(QStringLiteral("Game process exited with code %1.").arg(code)); });
    if (m_account) m_auth.refreshSession();
}

QString MainWindow::selectedId() const { const auto *item = m_instances->currentItem(); return item ? item->data(Qt::UserRole).toString() : QString(); }

void MainWindow::refreshInstances()
{
    m_instances->clear();
    for (const auto &instance : InstanceManager::all()) {
        auto *item = new QListWidgetItem(QStringLiteral("▣\n%1").arg(instance.name), m_instances);
        item->setData(Qt::UserRole, instance.id); item->setTextAlignment(Qt::AlignCenter); item->setToolTip(QStringLiteral("TitleId: %1\n%2 %3").arg(instance.titleId, instance.publisher, instance.version));
    }
}

void MainWindow::updateAccount()
{
    m_accounts->clear();
    if (m_account) {
        m_accounts->addItem(m_account->gamertag.isEmpty() ? QStringLiteral("Xbox Account") : m_account->gamertag);
        m_accounts->addItem(QStringLiteral("Manage Accounts…")); m_accounts->addItem(QStringLiteral("Add Microsoft Account")); m_accounts->addItem(QStringLiteral("Sign Out"));
    } else m_accounts->addItem(QStringLiteral("Add Microsoft Account"));
}

void MainWindow::addInstance()
{
    if (!m_account) {
        QMessageBox::information(this, QStringLiteral("Sign in required"), QStringLiteral("Sign in with Microsoft before opening Xodus Store downloads."));
        return;
    }
    QMessageBox route(this);
    route.setWindowTitle(QStringLiteral("Add Minecraft Bedrock"));
    route.setIcon(QMessageBox::Information);
    route.setText(QStringLiteral("Choose Xodus to authenticate with Microsoft and request the Minecraft for Windows package. Xodus checks Store entitlement; Neutron will not download until you complete its sign-in."));
    route.setInformativeText(QStringLiteral("Xodus is an optional external backend. Install xodus-cli separately. Its current CLI accepts a product ID and downloads the licensed current package; it does not expose a version catalog."));
    auto *xodusButton = route.addButton(QStringLiteral("Download with Xodus"), QMessageBox::AcceptRole);
    auto *importButton = route.addButton(QStringLiteral("Import Existing Folder"), QMessageBox::AcceptRole);
    route.addButton(QMessageBox::Cancel);
    route.exec();
    if (route.clickedButton() == xodusButton) { startXodusInstall(); return; }
    if (route.clickedButton() != importButton) return;
    const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Select imported GDK game folder")); if (folder.isEmpty()) return;
    GameConfig config = GameConfigParser::parse(QDir(folder).filePath(QStringLiteral("MicrosoftGame.config")));
    if (!config.ok()) { QMessageBox::warning(this, QStringLiteral("Game config unavailable"), config.error); return; }
    Instance instance;
    instance.id = QUuid::createUuid().toString(QUuid::WithoutBraces); instance.name = config.name.isEmpty() ? QFileInfo(folder).fileName() : config.name;
    instance.gameDirectory = folder; instance.titleId = config.titleId; instance.executable = config.executable; instance.publisher = config.publisher; instance.version = config.version;
    instance.runner = QStringLiteral("wine");
    InstanceEditDialog dialog(instance, this);
    if (dialog.exec() == QDialog::Accepted) { QString error; if (!InstanceManager::save(dialog.instance(), &error)) QMessageBox::critical(this, QStringLiteral("Save failed"), error); refreshInstances(); }
}

void MainWindow::startXodusInstall()
{
    if (!m_account) { QMessageBox::information(this, QStringLiteral("Sign in required"), QStringLiteral("Sign in to Neutron before using Xodus.")); return; }
    if (m_xodus.state() != QProcess::NotRunning) { QMessageBox::information(this, QStringLiteral("Xodus is busy"), QStringLiteral("An Xodus operation is already running.")); return; }
    const QString executable = QStandardPaths::findExecutable(QStringLiteral("xodus-cli"));
    if (executable.isEmpty()) { QMessageBox::warning(this, QStringLiteral("Xodus not installed"), QStringLiteral("Install the Xodus CLI separately and make xodus-cli available on PATH.")); return; }
    m_console->clear();
    m_xodusOutput.clear();
    m_xodusInstanceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_xodusGameDirectory = QDir(InstanceManager::rootDirectory()).filePath(m_xodusInstanceId + QStringLiteral("/game"));
    if (!QDir().mkpath(m_xodusGameDirectory)) { QMessageBox::warning(this, QStringLiteral("Xodus install failed"), QStringLiteral("Could not create the instance game directory.")); return; }
    m_xodusLoginPending = true;
    m_status->setText(QStringLiteral("Starting Xodus Microsoft sign-in…"));
    m_xodus.setProgram(executable);
    m_xodus.setArguments({QStringLiteral("login")});
    m_xodus.start();
    if (!m_xodus.waitForStarted(3000)) {
        m_xodusLoginPending = false;
        QMessageBox::warning(this, QStringLiteral("Xodus failed to start"), m_xodus.errorString());
    }
}

void MainWindow::startXodusDownload()
{
    if (!m_account) { m_status->setText(QStringLiteral("Signed out; Xodus download stopped.")); return; }
    const QString executable = QStandardPaths::findExecutable(QStringLiteral("xodus-cli"));
    if (executable.isEmpty()) { m_status->setText(QStringLiteral("xodus-cli is no longer available on PATH.")); return; }
    m_xodusDownloadPending = true;
    m_status->setText(QStringLiteral("Xodus is checking the Minecraft Store license and downloading the package…"));
    m_xodus.setProgram(executable);
    m_xodus.setArguments({QStringLiteral("streaming"), QStringLiteral("9NBLGGH2JHXJ"), m_xodusGameDirectory});
    m_xodus.start();
    if (!m_xodus.waitForStarted(3000)) {
        m_xodusDownloadPending = false;
        QMessageBox::warning(this, QStringLiteral("Xodus failed to start"), m_xodus.errorString());
    }
}

void MainWindow::importXodusInstance()
{
    if (!m_account) { QMessageBox::warning(this, QStringLiteral("Sign-in required"), QStringLiteral("Neutron was signed out before the Xodus install completed.")); return; }
    QString configPath;
    QDirIterator it(m_xodusGameDirectory, {QStringLiteral("MicrosoftGame.config")}, QDir::Files, QDirIterator::Subdirectories);
    if (it.hasNext()) configPath = it.next();
    if (configPath.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Xodus output not recognized"), QStringLiteral("Xodus completed, but Neutron could not find MicrosoftGame.config in the instance download folder. Review the Console output."));
        return;
    }
    const QString gameDirectory = QFileInfo(configPath).absolutePath();
    const GameConfig config = GameConfigParser::parse(configPath);
    if (!config.ok()) { QMessageBox::warning(this, QStringLiteral("Invalid game config"), config.error); return; }
    Instance instance;
    instance.id = m_xodusInstanceId;
    instance.name = config.name.isEmpty() ? QStringLiteral("Minecraft Bedrock") : config.name;
    instance.gameDirectory = gameDirectory;
    instance.titleId = config.titleId;
    instance.executable = config.executable;
    instance.publisher = config.publisher;
    instance.version = config.version;
    instance.runner = QStringLiteral("wine");
    QString error;
    if (!InstanceManager::save(instance, &error)) { QMessageBox::critical(this, QStringLiteral("Import failed"), error); return; }
    refreshInstances();
    for (int i = 0; i < m_instances->count(); ++i) if (m_instances->item(i)->data(Qt::UserRole).toString() == instance.id) m_instances->setCurrentRow(i);
    m_status->setText(QStringLiteral("Installed %1. Launch compatibility is experimental.").arg(instance.name));
    QMessageBox::information(this, QStringLiteral("Instance added"), QStringLiteral("Xodus installed and Neutron imported %1 (%2). Select it and press Launch; Wine/GDK compatibility is experimental.").arg(instance.name, instance.version));
}

void MainWindow::editSelected()
{
    const QString id = selectedId();
    for (const auto &instance : InstanceManager::all()) if (instance.id == id) {
        InstanceEditDialog dialog(instance, this);
        m_editor = &dialog;
        if (dialog.exec() == QDialog::Accepted) { QString error; if (!InstanceManager::save(dialog.instance(), &error)) QMessageBox::critical(this, QStringLiteral("Save failed"), error); refreshInstances(); }
        m_editor = nullptr;
        return;
    }
}

void MainWindow::launchSelected()
{
    const QString id = selectedId();
    for (const auto &instance : InstanceManager::all()) if (instance.id == id) {
        QString error;
        if (!m_runner.launch(instance, m_account, &error)) QMessageBox::critical(this, QStringLiteral("Launch failed"), error);
        else { m_runningInstanceId = instance.id; m_status->setText(QStringLiteral("Running %1 — GDK compatibility is experimental.").arg(instance.name)); }
        return;
    }
}
