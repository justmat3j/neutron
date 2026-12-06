#pragma once

#include <QString>

struct GameConfig {
    QString titleId;
    QString name;
    QString version;
    QString publisher;
    QString executable;
    QString error;
    bool ok() const { return error.isEmpty() && !executable.isEmpty(); }
};

class GameConfigParser final {
public:
    static GameConfig parse(const QString &filePath);
};
