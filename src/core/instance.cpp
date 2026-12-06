#include "instance.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

QString Instance::directory() const { return QDir(InstanceManager::rootDirectory()).filePath(id); }
QString Instance::prefixDirectory() const { return QDir(directory()).filePath(QStringLiteral("prefix")); }

QString InstanceManager::rootDirectory()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).filePath(QStringLiteral("neutron/instances"));
}

QList<Instance> InstanceManager::all()
{
    QList<Instance> list;
    QDir root(rootDirectory());
    for (const QString &id : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString settingsPath = root.filePath(id + QStringLiteral("/instance.ini"));
        if (!QFileInfo::exists(settingsPath)) continue;
        QSettings cfg(settingsPath, QSettings::IniFormat);
        list.append({id, cfg.value("Instance/name", id).toString(), cfg.value("Game/directory").toString(),
                     cfg.value("Game/titleId").toString(), cfg.value("Game/executable").toString(),
                     cfg.value("Game/publisher").toString(), cfg.value("Game/version").toString(),
                     cfg.value("Runtime/runner", QStringLiteral("wine")).toString(), cfg.value("Account/offline", false).toBool()});
    }
    return list;
}

bool InstanceManager::save(const Instance &instance, QString *error)
{
    static const QRegularExpression safeId(QStringLiteral("^[A-Za-z0-9_-]{1,64}$"));
    if (!safeId.match(instance.id).hasMatch()) {
        if (error) *error = QStringLiteral("Instance ID contains invalid characters.");
        return false;
    }
    QDir root;
    if (!root.mkpath(QDir(rootDirectory()).filePath(instance.id))) {
        if (error) *error = QStringLiteral("Could not create instance directory.");
        return false;
    }
    QSettings cfg(QDir(instance.directory()).filePath(QStringLiteral("instance.ini")), QSettings::IniFormat);
    cfg.setValue("Instance/name", instance.name);
    cfg.setValue("Game/directory", QDir::cleanPath(instance.gameDirectory));
    cfg.setValue("Game/titleId", instance.titleId);
    cfg.setValue("Game/executable", instance.executable);
    cfg.setValue("Game/publisher", instance.publisher);
    cfg.setValue("Game/version", instance.version);
    cfg.setValue("Runtime/runner", instance.runner);
    cfg.setValue("Account/offline", instance.offline);
    cfg.sync();
    if (cfg.status() != QSettings::NoError) {
        if (error) *error = QStringLiteral("Could not write instance.ini.");
        return false;
    }
    QDir().mkpath(instance.prefixDirectory());
    return true;
}

bool InstanceManager::remove(const QString &id, QString *error)
{
    static const QRegularExpression safeId(QStringLiteral("^[A-Za-z0-9_-]{1,64}$"));
    if (!safeId.match(id).hasMatch()) { if (error) *error = QStringLiteral("Invalid instance ID."); return false; }
    QDir dir(QDir(rootDirectory()).filePath(id));
    if (!dir.exists()) return true;
    if (!dir.removeRecursively()) { if (error) *error = QStringLiteral("Could not remove instance data."); return false; }
    return true;
}
