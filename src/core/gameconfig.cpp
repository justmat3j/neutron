#include "gameconfig.h"

#include <QFile>
#include <QXmlStreamReader>

GameConfig GameConfigParser::parse(const QString &filePath)
{
    GameConfig result;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        result.error = QStringLiteral("Cannot open MicrosoftGame.config: %1").arg(file.errorString());
        return result;
    }
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString();
            if (tag == QStringLiteral("Identity")) {
                result.name = xml.attributes().value(QStringLiteral("Name")).toString();
                result.version = xml.attributes().value(QStringLiteral("Version")).toString();
                result.publisher = xml.attributes().value(QStringLiteral("Publisher")).toString();
            }
            if (tag == QStringLiteral("TitleId")) result.titleId = xml.readElementText().trimmed();
            if (tag == QStringLiteral("Executable")) result.executable = xml.readElementText().trimmed();
        }
    }
    if (xml.hasError()) result.error = QStringLiteral("MicrosoftGame.config XML error: %1").arg(xml.errorString());
    else if (result.executable.isEmpty()) result.error = QStringLiteral("MicrosoftGame.config does not declare an Executable.");
    return result;
}
