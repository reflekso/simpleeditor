#include "vaultindex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

namespace {

constexpr int kMaxFiles = 10000;
constexpr int kMaxDirs = 50000;
constexpr qint64 kMaxFileSize = 2 * 1024 * 1024;

const QStringList &markdownSuffixes() {
    static const QStringList suffixes{"md", "markdown", "mdown", "mkd"};
    return suffixes;
}

bool skipDirectoryName(const QString &name) {
    return name.startsWith('.') || name == "node_modules" ||
           name == "__pycache__" || name == "build" || name == "dist" ||
           name == "target";
}

} // namespace

VaultIndex::VaultIndex(QObject *parent) : QObject(parent) {
    m_timer.setInterval(5);
    connect(&m_timer, &QTimer::timeout, this, &VaultIndex::processBatch);
}

bool VaultIndex::isMarkdownPath(const QString &path) {
    return markdownSuffixes().contains(QFileInfo(path).suffix().toLower());
}

void VaultIndex::setRoot(const QString &root) {
    const QString clean = QDir::cleanPath(root);
    m_root = (clean == ".") ? QString() : clean;
    rebuild();
}

void VaultIndex::rebuild() {
    m_timer.stop();
    m_scanning = false;
    m_stage = Stage::Idle;
    emit aboutToReset();
    resetData();

    if (m_root.isEmpty() || !QFileInfo(m_root).isDir()) {
        emit changed();
        emit finished();
        return;
    }

    m_scanning = true;
    m_stage = Stage::Directories;
    m_dirs.clear();
    m_dirs << m_root;
    m_timer.start();
    emit changed();
}

void VaultIndex::resetData() {
    m_nodes.clear();
    m_edges.clear();
    m_adj.clear();
    m_pathToId.clear();
    m_stemToIds.clear();
    m_edgeKeys.clear();
    m_dirs.clear();
    m_nextFile = 0;
}

void VaultIndex::processBatch() {
    if (!m_scanning) {
        m_timer.stop();
        return;
    }

    QElapsedTimer budget;
    budget.start();

    if (m_stage == Stage::Directories) {
        while (!m_dirs.isEmpty() && budget.elapsed() < 6) {
            const QString dirPath = m_dirs.takeFirst();
            QDir dir(dirPath);
            const QFileInfoList entries = dir.entryInfoList(
                QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot |
                    QDir::NoSymLinks | QDir::Readable,
                QDir::NoSort);
            for (const QFileInfo &fi : entries) {
                const QString name = fi.fileName();
                if (name.startsWith('.'))
                    continue;
                if (fi.isDir()) {
                    if (skipDirectoryName(name))
                        continue;
                    if (m_dirs.size() < kMaxDirs)
                        m_dirs << fi.absoluteFilePath();
                } else if (fi.isFile() && isMarkdownPath(name) &&
                           fi.size() <= kMaxFileSize &&
                           m_nodes.size() < kMaxFiles) {
                    addNode(QDir::cleanPath(fi.absoluteFilePath()));
                }
            }
        }

        if (m_dirs.isEmpty()) {
            if (m_nodes.isEmpty()) {
                m_scanning = false;
                m_stage = Stage::Idle;
                m_timer.stop();
                emit finished();
                return;
            }
            m_stage = Stage::Links;
            m_nextFile = 0;
            emit changed();
            emit scanProgress(0, m_nodes.size());
        }
        return;
    }

    if (m_stage == Stage::Links) {
        const int edgesBefore = m_edges.size();
        bool namesChanged = false;
        int processed = 0;
        while (m_nextFile < m_nodes.size() && budget.elapsed() < 7) {
            namesChanged |= parseFile(m_nextFile);
            ++m_nextFile;
            ++processed;
        }
        if (namesChanged || m_edges.size() != edgesBefore)
            emit changed();
        if (processed > 0)
            emit scanProgress(m_nextFile, m_nodes.size());
        if (m_nextFile >= m_nodes.size()) {
            m_scanning = false;
            m_stage = Stage::Idle;
            m_timer.stop();
            emit changed();
            emit finished();
        }
    }
}

void VaultIndex::addNode(const QString &path) {
    if (m_pathToId.contains(path))
        return;
    Node node;
    node.path = path;
    // Display name defaults to the file stem and is replaced with the first
    // H1 heading once the file is parsed. Stem lookup stays keyed by filename.
    node.name = QFileInfo(path).completeBaseName();
    const int id = m_nodes.size();
    m_nodes.append(node);
    m_pathToId.insert(path, id);
    m_stemToIds.insert(node.name.toLower(), id);
    m_adj.append(QVector<int>());
}

void VaultIndex::addEdge(int a, int b) {
    if (a < 0 || b < 0 || a >= m_nodes.size() || b >= m_nodes.size() || a == b)
        return;
    const int lo = qMin(a, b);
    const int hi = qMax(a, b);
    const quint64 key = (quint64(quint32(lo)) << 32) | quint32(hi);
    if (m_edgeKeys.contains(key))
        return;
    m_edgeKeys.insert(key);
    m_edges.append(qMakePair(a, b));
    m_adj[a].append(b);
    m_adj[b].append(a);
}

bool VaultIndex::parseFile(int id) {
    if (id < 0 || id >= m_nodes.size())
        return false;
    const QString path = m_nodes.at(id).path;
    QFile f(path);
    if (!f.open(QFile::ReadOnly))
        return false;
    const QByteArray data = f.read(kMaxFileSize + 1);
    f.close();
    if (data.isEmpty() || data.size() > kMaxFileSize)
        return false;

    static const QRegularExpression mdLinkRe(
        QStringLiteral("(?<!!)\\[[^\\]\\n]*\\]\\(\\s*<?([^\\s)>]+)>?"
                       "(?:\\s+[\"'][^\"']*[\"'])?\\s*\\)"));
    static const QRegularExpression mdLinkTextRe(
        QStringLiteral("!?\\[([^\\]]*)\\]\\([^)]*\\)"));
    static const QRegularExpression mdFormattingRe(
        QStringLiteral("[*_`~]+"));

    auto simplifyHeading = [](QString heading) {
        heading.replace(mdLinkTextRe, QStringLiteral("\\1"));
        heading.remove(mdFormattingRe);
        return heading.simplified();
    };
    auto atxHeading = [&simplifyHeading](const QString &line) -> QString {
        int i = 0;
        while (i < line.size() && i < 3 && line.at(i) == ' ')
            ++i;
        if (i >= line.size() || line.at(i) != '#')
            return QString();
        if (i + 1 < line.size() && line.at(i + 1) == '#')
            return QString(); // not H1
        int j = i + 1;
        if (j < line.size() && line.at(j) != ' ' && line.at(j) != '\t')
            return QString(); // CommonMark requires whitespace after '#'
        QString content = line.mid(j).trimmed();
        int end = content.size();
        while (end > 0 && content.at(end - 1) == '#')
            --end;
        if (end < content.size() &&
            (end == 0 || content.at(end - 1).isSpace())) {
            content = content.left(end).trimmed();
        }
        return simplifyHeading(content);
    };
    auto isSetextH1 = [](const QString &line) {
        const QString t = line.trimmed();
        if (t.isEmpty())
            return false;
        for (const QChar ch : t) {
            if (ch != '=')
                return false;
        }
        return true;
    };

    const QString text = QString::fromUtf8(data);
    const QStringList lines = text.split('\n');

    // Skip YAML front matter at the top of the file.
    int firstLine = 0;
    if (lines.size() > 1 && lines.at(0).trimmed() == "---") {
        for (int i = 1; i < lines.size(); ++i) {
            const QString t = lines.at(i).trimmed();
            if (t == "---" || t == "...") {
                firstLine = i + 1;
                break;
            }
        }
    }

    bool inFence = false;
    QChar fenceChar;
    int fenceLen = 0;
    QString h1;

    for (int lineIndex = firstLine; lineIndex < lines.size(); ++lineIndex) {
        const QString &line = lines.at(lineIndex);
        const QString trimmed = line.trimmed();
        if (inFence) {
            if (trimmed.size() >= fenceLen) {
                int count = 0;
                while (count < trimmed.size() && trimmed.at(count) == fenceChar)
                    ++count;
                if (count >= fenceLen && trimmed.mid(count).trimmed().isEmpty())
                    inFence = false;
            }
            continue;
        }
        if (trimmed.startsWith("```") || trimmed.startsWith("~~~")) {
            fenceChar = trimmed.at(0);
            fenceLen = 0;
            while (fenceLen < trimmed.size() && trimmed.at(fenceLen) == fenceChar)
                ++fenceLen;
            inFence = true;
            continue;
        }

        if (h1.isEmpty()) {
            h1 = atxHeading(line);
            if (h1.isEmpty() && lineIndex + 1 < lines.size() &&
                !trimmed.isEmpty() && isSetextH1(lines.at(lineIndex + 1))) {
                h1 = simplifyHeading(trimmed);
            }
        }

        // Remove inline code spans so links in `code` are not indexed.
        QString clean;
        clean.reserve(line.size());
        bool inCode = false;
        for (const QChar ch : line) {
            if (ch == '`') {
                inCode = !inCode;
                clean += ' ';
            } else if (!inCode) {
                clean += ch;
            }
        }

        auto addLink = [&](const QString &rawTarget) {
            const QString target = rawTarget.trimmed();
            if (target.isEmpty())
                return;
            const int to = resolveTargetId(target, path);
            if (to >= 0 && to != id)
                addEdge(id, to);
        };

        auto it = mdLinkRe.globalMatch(clean);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            addLink(m.captured(1));
        }
    }

    const QString fallback = QFileInfo(path).completeBaseName();
    const QString newName = h1.isEmpty() ? fallback : h1;
    if (m_nodes.at(id).name != newName) {
        m_nodes[id].name = newName;
        return true;
    }
    return false;
}

int VaultIndex::resolveTargetId(const QString &target,
                                const QString &fromPath) const {
    const QString path = resolveNotePath(target, fromPath);
    if (path.isEmpty())
        return -1;
    return m_pathToId.value(path, -1);
}

const QVector<int> &VaultIndex::neighbors(int id) const {
    if (id < 0 || id >= m_adj.size())
        return m_emptyAdj;
    return m_adj.at(id);
}

int VaultIndex::nodeForPath(const QString &path) const {
    return m_pathToId.value(QDir::cleanPath(path), -1);
}

QString VaultIndex::findByStem(const QString &stem) const {
    const QString key = stem.trimmed().toLower();
    if (key.isEmpty() || !m_stemToIds.contains(key))
        return QString();
    const QList<int> ids = m_stemToIds.values(key);
    if (ids.isEmpty())
        return QString();
    return m_nodes.at(ids.first()).path;
}

QString VaultIndex::resolveNotePath(const QString &rawTarget,
                                    const QString &fromPath) const {
    QString target = rawTarget.trimmed();
    if (target.startsWith('<') && target.endsWith('>'))
        target = target.mid(1, target.size() - 2).trimmed();
    const int hash = target.indexOf('#');
    if (hash >= 0)
        target.truncate(hash);
    const int query = target.indexOf('?');
    if (query >= 0)
        target.truncate(query);
    target.replace('\\', '/');
    target = QUrl::fromPercentEncoding(target.toUtf8()).trimmed();
    if (target.isEmpty())
        return QString();

    static const QRegularExpression schemeRe(
        QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*:"));
    if (schemeRe.match(target).hasMatch())
        return QString();

    const bool rootRelative = target.startsWith('/');
    while (target.startsWith('/'))
        target.remove(0, 1);
    if (target.isEmpty())
        return QString();

    const QString fromDir = fromPath.isEmpty()
                                ? m_root
                                : QFileInfo(fromPath).absolutePath();
    QStringList candidates;
    auto addCandidate = [&candidates](const QString &base, const QString &rel) {
        if (base.isEmpty() || rel.isEmpty())
            return;
        candidates << QDir::cleanPath(QDir(base).filePath(rel));
    };
    if (!rootRelative)
        addCandidate(fromDir, target);
    addCandidate(m_root, target);

    for (const QString &candidate : candidates) {
        auto it = m_pathToId.constFind(candidate);
        if (it != m_pathToId.constEnd())
            return m_nodes.at(it.value()).path;
        if (QFileInfo(candidate).suffix().isEmpty()) {
            for (const QString &ext : markdownSuffixes()) {
                it = m_pathToId.constFind(candidate + "." + ext);
                if (it != m_pathToId.constEnd())
                    return m_nodes.at(it.value()).path;
            }
        }
    }

    QString stemSource = target;
    const int slash = stemSource.lastIndexOf('/');
    if (slash >= 0)
        stemSource = stemSource.mid(slash + 1);
    const QString stem = QFileInfo(stemSource).completeBaseName().toLower();
    if (!stem.isEmpty() && m_stemToIds.contains(stem)) {
        const QList<int> ids = m_stemToIds.values(stem);
        if (ids.size() == 1)
            return m_nodes.at(ids.first()).path;
        const QString normTarget = target.toLower();
        for (int id : ids) {
            const QString rel = displayPath(m_nodes.at(id).path).toLower();
            if (rel == normTarget || rel == normTarget + ".md" ||
                rel.endsWith("/" + normTarget) ||
                rel.endsWith("/" + normTarget + ".md")) {
                return m_nodes.at(id).path;
            }
        }
        return m_nodes.at(ids.first()).path;
    }
    return QString();
}

QString VaultIndex::displayPath(const QString &path) const {
    if (m_root.isEmpty())
        return path;
    return QDir(m_root).relativeFilePath(path);
}
