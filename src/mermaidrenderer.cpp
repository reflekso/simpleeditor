#include "mermaidrenderer.h"

#include <QCache>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>

namespace {

constexpr int kMmdrTimeoutMs = 8000;
constexpr int kMaxRasterWidth = 4096;

QString styleKey(const MermaidStyle &style) {
    return QStringList{
               style.background.name(QColor::HexRgb),
               style.panel.name(QColor::HexRgb),
               style.border.name(QColor::HexRgb),
               style.foreground.name(QColor::HexRgb),
               style.accent.name(QColor::HexRgb),
               style.muted.name(QColor::HexRgb),
               style.fontFamily}
        .join('|');
}

QString cacheDir() {
    QString dir =
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath() + "/simpleeditor";
    dir += "/mermaid";
    QDir().mkpath(dir);
    return dir;
}

QString themeJsonPath(const MermaidStyle &style) {
    const QByteArray hash =
        QCryptographicHash::hash(styleKey(style).toUtf8(),
                                 QCryptographicHash::Sha1)
            .toHex();
    return cacheDir() + "/theme-" + QString::fromLatin1(hash) + ".json";
}

QString concreteFontFamily(const QString &requested) {
    const QStringList families = QFontDatabase::families();
    auto hasFamily = [&families](const QString &name) {
        for (const QString &family : families) {
            if (family.compare(name, Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    };
    auto firstAvailable = [&hasFamily](const QStringList &candidates,
                                       const QString &fallback) {
        for (const QString &candidate : candidates) {
            if (hasFamily(candidate))
                return candidate;
        }
        return fallback;
    };

    const QString name = requested.trimmed();
    const QString lower = name.toLower();
    if (lower == "monospace" || lower == "mono") {
        return firstAvailable({"DejaVu Sans Mono", "Liberation Mono",
                               "Noto Sans Mono", "JetBrainsMono Nerd Font Mono"},
                              "monospace");
    }
    if (lower == "serif") {
        return firstAvailable({"DejaVu Serif", "Liberation Serif",
                               "Noto Serif"},
                              "serif");
    }
    if (!name.isEmpty() && lower != "sans-serif" && lower != "sans" &&
        lower != "system-ui" && hasFamily(name)) {
        return name;
    }
    return firstAvailable({"DejaVu Sans", "Noto Sans", "Liberation Sans",
                           "JetBrainsMono Nerd Font Mono"},
                          "sans-serif");
}

bool writeThemeFile(const MermaidStyle &style, const QString &path,
                    QString *error) {
    QJsonObject vars;
    vars.insert("background", style.background.name(QColor::HexRgb));
    vars.insert("primaryColor", style.panel.name(QColor::HexRgb));
    vars.insert("primaryTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("primaryBorderColor", style.accent.name(QColor::HexRgb));
    vars.insert("lineColor", style.accent.name(QColor::HexRgb));
    vars.insert("secondaryColor",
                style.panel.lighter(112).name(QColor::HexRgb));
    vars.insert("tertiaryColor",
                style.background.lighter(106).name(QColor::HexRgb));
    vars.insert("noteBkgColor", "#f9e2af");
    vars.insert("noteTextColor", "#1e1e2e");
    vars.insert("noteBorderColor", style.border.name(QColor::HexRgb));
    vars.insert("actorBkg", style.panel.name(QColor::HexRgb));
    vars.insert("actorBorder", style.accent.name(QColor::HexRgb));
    vars.insert("actorTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("actorLineColor", style.border.name(QColor::HexRgb));
    vars.insert("signalColor", style.accent.name(QColor::HexRgb));
    vars.insert("signalTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("labelBoxBkgColor", style.panel.name(QColor::HexRgb));
    vars.insert("labelBoxBorderColor", style.border.name(QColor::HexRgb));
    vars.insert("labelTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("loopTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("activationBkgColor", style.panel.name(QColor::HexRgb));
    vars.insert("activationBorderColor", style.accent.name(QColor::HexRgb));
    vars.insert("textColor", style.foreground.name(QColor::HexRgb));
    vars.insert("mainBkg", style.panel.name(QColor::HexRgb));
    vars.insert("nodeBorder", style.accent.name(QColor::HexRgb));
    vars.insert("clusterBkg", style.background.lighter(106).name(QColor::HexRgb));
    vars.insert("clusterBorder", style.border.name(QColor::HexRgb));
    vars.insert("edgeLabelBackground", style.background.name(QColor::HexRgb));
    vars.insert("titleColor", style.foreground.name(QColor::HexRgb));
    vars.insert("classText", style.foreground.name(QColor::HexRgb));
    vars.insert("stateLabelColor", style.foreground.name(QColor::HexRgb));
    vars.insert("compositeTitleBackgroundColor",
                style.panel.name(QColor::HexRgb));
    vars.insert("compositeBorder", style.border.name(QColor::HexRgb));

    // Pie charts use their own slice palette and text colours.
    const char *pieColors[12] = {
        "#89b4fa", "#cba6f7", "#a6e3a1", "#f9e2af", "#fab387", "#f38ba8",
        "#94e2d5", "#b4befe", "#f5c2e7", "#eba0ac", "#a6adc8", "#74c7ec"};
    for (int i = 0; i < 12; ++i)
        vars.insert(QString("pie%1").arg(i + 1), QString(pieColors[i]));
    vars.insert("pieTitleTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("pieSectionTextColor", "#1e1e2e");
    vars.insert("pieLegendTextColor", style.foreground.name(QColor::HexRgb));
    vars.insert("pieStrokeColor", "#1e1e2e");
    vars.insert("pieOuterStrokeColor", style.border.name(QColor::HexRgb));

    vars.insert("fontFamily", concreteFontFamily(style.fontFamily));
    vars.insert("darkMode", style.background.lightness() < 128);

    QJsonObject root;
    root.insert("theme", "base");
    root.insert("themeVariables", vars);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error)
            *error = "Cannot write Mermaid theme: " + path;
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = "Cannot save Mermaid theme: " + path;
        return false;
    }
    return true;
}

struct ProcessResult {
    bool ok = false;
    QByteArray output;
    QString error;
};

ProcessResult runMmdr(const QString &binary, const QString &source,
                      const QStringList &args) {
    ProcessResult result;
    QProcess process;
    process.setProgram(binary);
    process.setArguments(args);
    process.start();
    if (!process.waitForStarted(1500)) {
        result.error = "Cannot start Mermaid helper";
        return result;
    }
    process.write(source.toUtf8());
    process.closeWriteChannel();
    if (!process.waitForFinished(kMmdrTimeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        result.error = "Mermaid rendering timed out";
        return result;
    }
    result.output = process.readAllStandardOutput();
    if (process.exitStatus() != QProcess::NormalExit ||
        process.exitCode() != 0) {
        QString detail =
            QString::fromUtf8(process.readAllStandardError()).trimmed();
        if (detail.size() > 240)
            detail = detail.left(240) + "…";
        result.error = detail.isEmpty() ? QString("Mermaid rendering failed")
                                        : detail;
        return result;
    }
    result.ok = true;
    return result;
}

bool readNaturalSize(const QString &binary, const QString &source,
                     const QString &themePath, QSizeF *size, QString *error) {
    const ProcessResult run =
        runMmdr(binary, source,
                {"--size", "-i", "-", "-c", themePath, "-t", "base"});
    if (!run.ok) {
        if (error)
            *error = run.error;
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc =
        QJsonDocument::fromJson(run.output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = "Cannot parse Mermaid size metadata";
        return false;
    }
    const QJsonObject obj = doc.object();
    const qreal width = obj.value("width").toDouble();
    const qreal height = obj.value("height").toDouble();
    if (width <= 0.0 || height <= 0.0) {
        if (error)
            *error = "Mermaid returned an invalid diagram size";
        return false;
    }
    *size = QSizeF(width, height);
    return true;
}

QString sizeCachePath(const QString &dir, const QString &key) {
    return dir + "/diagram-" + key + ".size";
}

bool loadCachedSize(const QString &path, QSizeF *size) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    QTextStream in(&file);
    qreal width = 0.0;
    qreal height = 0.0;
    in >> width >> height;
    if (width <= 0.0 || height <= 0.0)
        return false;
    *size = QSizeF(width, height);
    return true;
}

bool saveCachedSize(const QString &path, const QSizeF &size) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    QTextStream out(&file);
    out << size.width() << ' ' << size.height() << '\n';
    return file.commit();
}

MermaidDiagram loadRaster(const QString &path, const QSizeF &naturalSize,
                          const QString &fallbackError) {
    MermaidDiagram result;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (!reader.canRead()) {
        result.error = fallbackError.isEmpty()
                           ? "Cannot read rendered Mermaid image"
                           : fallbackError;
        return result;
    }
    result.image = reader.read();
    result.naturalSize = naturalSize;
    if (result.image.isNull()) {
        result.error = "Cannot read rendered Mermaid image: " +
                       reader.errorString();
        result.naturalSize = QSizeF();
    }
    return result;
}

QCache<QString, MermaidDiagram> &diagramCache() {
    static QCache<QString, MermaidDiagram> cache(96 * 1024 * 1024);
    return cache;
}

} // namespace

QString MermaidRenderer::binaryPath() {
    const QString env = qEnvironmentVariable("SIMPLEEDITOR_MMDR");
    QStringList candidates;
    if (!env.isEmpty())
        candidates << env;

    const QString appDir = QCoreApplication::applicationDirPath();
    candidates << appDir + "/mmdr"
               << appDir + "/../vendor/mmdr/mmdr"
               << appDir + "/../lib/simpleeditor/mmdr"
               << appDir + "/../libexec/simpleeditor/mmdr"
               << "/usr/lib/simpleeditor/mmdr"
               << "/usr/local/lib/simpleeditor/mmdr"
               << "/opt/simpleeditor/mmdr";

    const QString inPath = QStandardPaths::findExecutable("mmdr");
    if (!inPath.isEmpty())
        candidates << inPath;

    for (const QString &candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.exists() && info.isFile() && info.isExecutable())
            return info.absoluteFilePath();
    }
    return QString();
}

bool MermaidRenderer::isAvailable() {
    return !binaryPath().isEmpty();
}

MermaidDiagram MermaidRenderer::render(const QString &source,
                                      const MermaidStyle &style) {
    const QString key =
        QString::fromLatin1(
            QCryptographicHash::hash((styleKey(style) + "\n" + source).toUtf8(),
                                     QCryptographicHash::Sha1)
                .toHex());
    if (const MermaidDiagram *cached = diagramCache().object(key))
        return *cached;

    MermaidDiagram result;
    const QString mmdr = binaryPath();
    if (mmdr.isEmpty()) {
        result.error = "Mermaid helper mmdr not found";
        diagramCache().insert(key, new MermaidDiagram(result), 1);
        return result;
    }

    const QString dir = cacheDir();
    const QString pngPath = dir + "/diagram-" + key + ".png";
    const QString sizePath = sizeCachePath(dir, key);
    const QString themePath = themeJsonPath(style);

    if (!QFileInfo::exists(themePath)) {
        QString error;
        if (!writeThemeFile(style, themePath, &error)) {
            result.error = error;
            diagramCache().insert(key, new MermaidDiagram(result), 1);
            return result;
        }
    }

    QSizeF naturalSize;
    const bool haveCachedSize = loadCachedSize(sizePath, &naturalSize);
    if (QFileInfo::exists(pngPath) && haveCachedSize) {
        result = loadRaster(pngPath, naturalSize, QString());
        if (result.isValid()) {
            diagramCache().insert(key, new MermaidDiagram(result),
                                  qMax(1, int(result.image.sizeInBytes())));
            return result;
        }
        QFile::remove(pngPath);
    }

    QString error;
    if (!haveCachedSize &&
        !readNaturalSize(mmdr, source, themePath, &naturalSize, &error)) {
        result.error = error;
        diagramCache().insert(key, new MermaidDiagram(result), 1);
        return result;
    }

    // Keep both dimensions bounded: a very tall diagram must not allocate
    // a gigantic QImage just because its width is small.
    qreal rasterScale = 2.0;
    if (naturalSize.width() * rasterScale > kMaxRasterWidth)
        rasterScale = kMaxRasterWidth / naturalSize.width();
    if (naturalSize.height() * rasterScale > kMaxRasterWidth)
        rasterScale = kMaxRasterWidth / naturalSize.height();
    rasterScale = qMax<qreal>(0.05, rasterScale);
    const int rasterWidth =
        qMax(1, qRound(naturalSize.width() * rasterScale));
    const int rasterHeight =
        qMax(1, qRound(naturalSize.height() * rasterScale));

    const ProcessResult run =
        runMmdr(mmdr, source,
                {"-i", "-", "-o", pngPath, "-e", "png", "-w",
                 QString::number(rasterWidth), "-H",
                 QString::number(rasterHeight), "-c", themePath, "-t", "base"});
    if (!run.ok) {
        result.error = run.error;
        QFile::remove(pngPath);
        diagramCache().insert(key, new MermaidDiagram(result), 1);
        return result;
    }

    saveCachedSize(sizePath, naturalSize);
    result = loadRaster(pngPath, naturalSize, QString());
    diagramCache().insert(key, new MermaidDiagram(result),
                          result.isValid()
                              ? qMax(1, int(result.image.sizeInBytes()))
                              : 1);
    return result;
}