#ifndef CONFIG_H
#define CONFIG_H

#include <QHash>
#include <QString>
#include <QStringList>
#include <QList>

struct Bind {
    QString keys;
    QString action;
};

class Config {
public:
    Config();

    bool load();
    QString filePath() const { return path; }

    QString getString(const QString &key, const QString &def = QString()) const;
    int getInt(const QString &key, int def = 0) const;
    double getDouble(const QString &key, double def = 0.0) const;
    bool getBool(const QString &key, bool def = false) const;

    QList<Bind> binds() const { return bindList; }

private:
    QString findSourceConfig() const;
    QString userConfigPath() const;
    bool parseFile(const QString &file);

    QHash<QString, QString> values;
    QList<Bind> bindList;
    QString path;
};

#endif // CONFIG_H
