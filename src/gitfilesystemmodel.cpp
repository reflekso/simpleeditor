#include "gitfilesystemmodel.h"

#include <QDir>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFont>
#include <QProcess>
#include <QSharedPointer>
#include <QStandardPaths>

GitFileSystemModel::GitFileSystemModel(QObject *parent)
    : QFileSystemModel(parent) {
    setIconProvider(new QFileIconProvider);

    refreshTimer = new QTimer(this);
    refreshTimer->setInterval(3000);
    connect(refreshTimer, &QTimer::timeout, this, &GitFileSystemModel::refresh);

    setThemeDark(true);
}

void GitFileSystemModel::setThemeDark(bool dark) {
    darkTheme = dark;
    if (dark) {
        colUntracked = QColor("#98c379");
        colModified  = QColor("#e5c07b");
        colStaged    = QColor("#56b6c2");
        colCommitted = QColor("#61afef");
        colDeleted   = QColor("#e06c75");
        colConflicted = QColor("#ff5555");
    } else {
        colUntracked = QColor("#1a7f37");
        colModified  = QColor("#9a6700");
        colStaged    = QColor("#0e7490");
        colCommitted = QColor("#0969da");
        colDeleted   = QColor("#cf222e");
        colConflicted = QColor("#cf222e");
    }
    emit gitStatusUpdated();
}

void GitFileSystemModel::setRefreshInterval(int ms) {
    if (refreshTimer)
        refreshTimer->setInterval(qMax(500, ms));
}

QColor GitFileSystemModel::colorFor(GitState state) const {
    switch (state) {
    case GitState::Untracked: return colUntracked;
    case GitState::Modified: return colModified;
    case GitState::Staged: return colStaged;
    case GitState::Deleted: return colDeleted;
    case GitState::Conflicted: return colConflicted;
    case GitState::CommittedUnpushed: return colCommitted;
    case GitState::None: break;
    }
    return QColor();
}

void GitFileSystemModel::setRepository(const QString &directory) {
    ++generation;
    busy = false;
    gitEntries.clear();
    repoRoot.clear();

    if (refreshTimer)
        refreshTimer->stop();

    const QString dir = QDir::cleanPath(directory);
    const QString git = QStandardPaths::findExecutable("git");
    if (dir.isEmpty() || !QFileInfo(dir).isDir() || git.isEmpty()) {
        emit gitStatusUpdated();
        return;
    }

    // Resolve the actual repository root once; this is a fast local call.
    QProcess probe;
    probe.setWorkingDirectory(dir);
    probe.start(git, {"-C", dir, "rev-parse", "--show-toplevel"});
    if (!probe.waitForFinished(1500) || probe.exitStatus() != QProcess::NormalExit ||
        probe.exitCode() != 0) {
        emit gitStatusUpdated();
        return;
    }
    const QString root = QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
    if (root.isEmpty()) {
        emit gitStatusUpdated();
        return;
    }

    repoRoot = QDir::cleanPath(root);
    if (refreshTimer)
        refreshTimer->start();
    emit gitStatusUpdated();
    refresh();
}

void GitFileSystemModel::refresh() {
    if (repoRoot.isEmpty() || busy)
        return;
    busy = true;

    const quint64 gen = generation;
    const QString root = repoRoot;

    runGit(root, {"status", "--porcelain=v1", "-z", "-uall"},
           [this, gen, root](int code, const QByteArray &out) {
        if (gen != generation)
            return;
        const QHash<QString, GitEntry> work =
            (code == 0) ? parseStatus(out, root) : QHash<QString, GitEntry>();

        // Determine files that are committed locally but not yet pushed.
        runGit(root, {"rev-parse", "--abbrev-ref", "--symbolic-full-name",
                      "@{upstream}"},
               [this, gen, root, work](int ucode, const QByteArray &uout) {
            if (gen != generation)
                return;
            const QString upstream = QString::fromUtf8(uout).trimmed();

            if (ucode == 0 && !upstream.isEmpty()) {
                runGit(root, {"diff", "--name-only", "-z",
                              upstream + "...HEAD"},
                       [this, gen, root, work](int dcode, const QByteArray &dout) {
                    if (gen != generation)
                        return;
                    finishRefresh(work, dcode == 0 ? parsePaths(dout, root)
                                                   : QSet<QString>());
                });
                return;
            }

            // No configured upstream: if some remote branch already contains
            // HEAD, treat the branch as pushed. Otherwise fall back to the
            // files touched by the latest local commit.
            runGit(root, {"branch", "-r", "--contains", "HEAD"},
                   [this, gen, root, work](int bcode, const QByteArray &bout) {
                if (gen != generation)
                    return;
                const bool pushed =
                    bcode == 0 && !QString::fromUtf8(bout).trimmed().isEmpty();
                if (pushed) {
                    finishRefresh(work, QSet<QString>());
                    return;
                }
                runGit(root, {"diff-tree", "--no-commit-id", "--name-only",
                              "-r", "--root", "-z", "HEAD"},
                       [this, gen, root, work](int hcode, const QByteArray &hout) {
                    if (gen != generation)
                        return;
                    finishRefresh(work, hcode == 0 ? parsePaths(hout, root)
                                                   : QSet<QString>());
                });
            });
        });
    });
}

void GitFileSystemModel::runGit(
    const QString &root, const QStringList &args,
    const std::function<void(int, const QByteArray &)> &callback) {
    const QString git = QStandardPaths::findExecutable("git");
    if (git.isEmpty()) {
        callback(-1, QByteArray());
        return;
    }

    QProcess *p = new QProcess(this);
    p->setWorkingDirectory(root);
    auto done = QSharedPointer<bool>::create(false);

    auto finish = [p, callback, done](int code, const QByteArray &out) {
        if (*done)
            return;
        *done = true;
        p->deleteLater();
        callback(code, out);
    };

    connect(p, &QProcess::finished, this,
            [p, finish](int code, QProcess::ExitStatus status) {
        const QByteArray out = p->readAllStandardOutput();
        finish(status == QProcess::NormalExit ? code : -1, out);
    });
    connect(p, &QProcess::errorOccurred, this,
            [finish](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart)
            finish(-1, QByteArray());
    });

    p->start(git, QStringList{"-C", root} + args);
}

void GitFileSystemModel::finishRefresh(
    const QHash<QString, GitEntry> &work, const QSet<QString> &committed) {
    QHash<QString, GitEntry> entries = work;
    for (const QString &path : committed) {
        if (entries.contains(path))
            continue;
        GitEntry e;
        e.state = GitState::CommittedUnpushed;
        e.detail = "committed locally, not pushed";
        e.shortLabel = "C";
        entries.insert(path, e);
    }
    gitEntries = entries;
    busy = false;
    emit gitStatusUpdated();
}

QHash<QString, GitFileSystemModel::GitEntry>
GitFileSystemModel::parseStatus(const QByteArray &out, const QString &root) {
    QHash<QString, GitEntry> result;
    if (out.isEmpty() || root.isEmpty())
        return result;

    const QList<QByteArray> fields = out.split('\0');
    for (int i = 0; i < fields.size(); ++i) {
        const QByteArray &rec = fields[i];
        if (rec.size() < 4)
            continue;

        const char x = rec.at(0);
        const char y = rec.at(1);
        QString rel = QString::fromUtf8(rec.mid(3));

        // Rename/copy entries carry the original path as an extra field.
        if (x == 'R' || x == 'C' || y == 'R' || y == 'C')
            ++i;

        if (rel.isEmpty())
            continue;

        // Ignored files are intentionally not shown as changes.
        if (x == '!' && y == '!')
            continue;

        GitEntry e;
        QStringList notes;

        const bool conflict = (x == 'U' || y == 'U' ||
                               (x == 'A' && y == 'A') ||
                               (x == 'D' && y == 'D'));
        if (conflict) {
            e.state = GitState::Conflicted;
            e.detail = "merge conflict";
            e.shortLabel = "!";
        } else if (x == '?' && y == '?') {
            e.state = GitState::Untracked;
            e.detail = "untracked";
            e.shortLabel = "U";
        } else {
            const bool indexChange = (x != ' ' && x != '?');
            const bool workChange = (y != ' ' && y != '?');

            if (x == 'D' || y == 'D') {
                e.state = GitState::Deleted;
                e.detail = (x == 'D') ? "deletion staged" : "deleted";
                e.shortLabel = "D";
            } else if (workChange) {
                e.state = GitState::Modified;
                if (indexChange)
                    notes << "staged changes";
                if (y == 'M') notes << "modified";
                else if (y == 'T') notes << "type changed";
                else if (y == 'A') notes << "new file";
                else if (y == 'D') notes << "deleted";
                else notes << "changed in working tree";
                e.detail = notes.join(", ");
                e.shortLabel = "M";
            } else if (indexChange) {
                e.state = GitState::Staged;
                if (x == 'A') { e.detail = "staged new file"; e.shortLabel = "A"; }
                else if (x == 'R') { e.detail = "staged rename"; e.shortLabel = "R"; }
                else if (x == 'C') { e.detail = "staged copy"; e.shortLabel = "C"; }
                else if (x == 'T') { e.detail = "staged type change"; e.shortLabel = "T"; }
                else { e.detail = "staged modification"; e.shortLabel = "S"; }
            } else {
                continue;
            }
        }

        e.detail = "Git: " + e.detail;
        const QString abs = QDir::cleanPath(QDir(root).absoluteFilePath(rel));
        result.insert(abs, e);
    }
    return result;
}

QSet<QString> GitFileSystemModel::parsePaths(const QByteArray &out,
                                              const QString &root) {
    QSet<QString> result;
    if (out.isEmpty() || root.isEmpty())
        return result;

    const QList<QByteArray> fields = out.split('\0');
    for (const QByteArray &field : fields) {
        if (field.isEmpty())
            continue;
        const QString rel = QString::fromUtf8(field);
        result.insert(QDir::cleanPath(QDir(root).absoluteFilePath(rel)));
    }
    return result;
}

QVariant GitFileSystemModel::data(const QModelIndex &index, int role) const {
    if (index.isValid() && index.column() == 0 &&
        !gitEntries.isEmpty() && !repoRoot.isEmpty()) {
        const QString path = QDir::cleanPath(filePath(index));
        const auto it = gitEntries.constFind(path);
        if (it != gitEntries.constEnd()) {
            if (role == Qt::ForegroundRole) {
                const QColor c = colorFor(it->state);
                if (c.isValid())
                    return c;
            } else if (role == Qt::ToolTipRole) {
                return path + "\n" + it->detail;
            } else if (role == Qt::FontRole &&
                       it->state == GitState::Conflicted) {
                QVariant base = QFileSystemModel::data(index, role);
                QFont f = base.canConvert<QFont>() ? base.value<QFont>()
                                                   : QFont();
                f.setBold(true);
                return f;
            }
        }
    }
    return QFileSystemModel::data(index, role);
}
