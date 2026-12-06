#include "gdkrunner.h"

#include <QDir>
#include <QFileInfo>

GdkRunner::GdkRunner(QObject *parent) : QObject(parent), m_process(this)
{
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyRead, this, [this] {
        const QString text = QString::fromLocal8Bit(m_process.readAll());
        for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) emit outputReceived(line);
    });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, &GdkRunner::finished);
}

bool GdkRunner::launch(const Instance &instance, const std::optional<AccountSession> &account, QString *error)
{
    if (running()) { if (error) *error = QStringLiteral("An instance is already running."); return false; }
    const QFileInfo gameDir(instance.gameDirectory);
    if (!gameDir.isDir()) { if (error) *error = QStringLiteral("The configured game directory does not exist."); return false; }
    const QString relativeExe = QDir::cleanPath(instance.executable);
    if (relativeExe.startsWith(QStringLiteral("..")) || QFileInfo(relativeExe).isAbsolute()) {
        if (error) *error = QStringLiteral("The game executable must be a relative path inside the imported game directory.");
        return false;
    }
    const QString executable = QDir(instance.gameDirectory).filePath(relativeExe);
    if (!QFileInfo(executable).isFile()) { if (error) *error = QStringLiteral("The configured game executable was not found."); return false; }
    if (instance.runner.trimmed().isEmpty()) { if (error) *error = QStringLiteral("Choose a Wine or Proton executable in the instance settings."); return false; }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("WINEPREFIX"), instance.prefixDirectory());
    if (account) {
        env.insert(QStringLiteral("NEUTRON_XBOX_GAMERTAG"), account->gamertag);
        env.insert(QStringLiteral("NEUTRON_XBOX_XUID"), account->xuid);
        env.insert(QStringLiteral("NEUTRON_XBOX_UHS"), account->userHash);
        env.insert(QStringLiteral("NEUTRON_XBOX_XSTS"), account->xstsToken);
    }
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(instance.gameDirectory);
    m_process.setProgram(instance.runner);
    m_process.setArguments({executable});
    m_process.start();
    if (!m_process.waitForStarted(5000)) { if (error) *error = QStringLiteral("Could not start %1: %2").arg(instance.runner, m_process.errorString()); return false; }
    return true;
}

void GdkRunner::terminate() { if (running()) m_process.terminate(); }
bool GdkRunner::running() const { return m_process.state() != QProcess::NotRunning; }
