#pragma once

#include <QList>
#include <QString>

struct Instance {
    QString id;
    QString name;
    QString gameDirectory;
    QString titleId;
    QString executable;
    QString publisher;
    QString version;
    QString runner;
    bool offline = false;
    QString directory() const;
    QString prefixDirectory() const;
};

class InstanceManager final {
public:
    static QString rootDirectory();
    static QList<Instance> all();
    static bool save(const Instance &instance, QString *error = nullptr);
    static bool remove(const QString &id, QString *error = nullptr);
};
