#include "config.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QDebug>

Config::Config() {}

QString Config::userConfigPath() const {
    return QDir::homePath() + "/.config/simpleeditor/editor.conf";
}

QString Config::findSourceConfig() const {
    // 1. Explicit path from the environment.
    QString env = qEnvironmentVariable("SIMPLEEDITOR_CONFIG");
    if (!env.isEmpty() && QFile::exists(env))
        return env;

    // 2. Config placed next to the executable (portable install).
    QString appDir = QCoreApplication::applicationDirPath() + "/editor.conf";
    if (QFile::exists(appDir))
        return appDir;

    // 3. System-wide default shipped by the package.
    QString system = "/usr/share/simpleeditor/editor.conf";
    if (QFile::exists(system))
        return system;

    return QString();
}

bool Config::load() {
    values.clear();
    bindList.clear();
    path.clear();

    QString env = qEnvironmentVariable("SIMPLEEDITOR_CONFIG");
    if (!env.isEmpty() && QFile::exists(env)) {
        path = env;
        return parseFile(path);
    }

    QString user = userConfigPath();
    if (QFile::exists(user)) {
        path = user;
        return parseFile(path);
    }

    // No user config yet: seed it from the shipped default so the user
    // gets a fully commented, editable file on first launch.
    QString source = findSourceConfig();
    if (!source.isEmpty() && source != user) {
        QDir().mkpath(QFileInfo(user).absolutePath());
        if (QFile::copy(source, user)) {
            path = user;
            return parseFile(path);
        }
        // Could not copy (read-only home, etc.) -> use the source directly.
        path = source;
        return parseFile(path);
    }

    // Nothing found: rely on built-in defaults.
    return true;
}

bool Config::parseFile(const QString &file) {
    QFile f(file);
    if (!f.open(QFile::ReadOnly | QFile::Text))
        return false;

    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;

        int eq = line.indexOf('=');
        if (eq < 0)
            continue;

        QString key = line.left(eq).trimmed().toLower();
        QString val = line.mid(eq + 1).trimmed();

        if (key == "bind") {
            int comma = val.indexOf(',');
            if (comma < 0)
                continue;
            Bind b;
            b.keys = val.left(comma).trimmed();
            b.action = val.mid(comma + 1).trimmed().toLower();
            if (!b.keys.isEmpty() && !b.action.isEmpty())
                bindList.append(b);
        } else if (!key.isEmpty()) {
            values[key] = val;
        }
    }
    return true;
}

QString Config::getString(const QString &key, const QString &def) const {
    return values.value(key, def);
}

int Config::getInt(const QString &key, int def) const {
    if (!values.contains(key))
        return def;
    bool ok = false;
    int v = values.value(key).toInt(&ok);
    return ok ? v : def;
}

double Config::getDouble(const QString &key, double def) const {
    if (!values.contains(key))
        return def;
    bool ok = false;
    double v = values.value(key).toDouble(&ok);
    return ok ? v : def;
}

bool Config::getBool(const QString &key, bool def) const {
    if (!values.contains(key))
        return def;
    QString v = values.value(key).trimmed().toLower();
    if (v == "true" || v == "yes" || v == "on" || v == "1")
        return true;
    if (v == "false" || v == "no" || v == "off" || v == "0")
        return false;
    return def;
}
