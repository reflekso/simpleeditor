#ifndef GITFILESYSTEMMODEL_H
#define GITFILESYSTEMMODEL_H

#include <QColor>
#include <QFileSystemModel>
#include <QHash>
#include <QSet>
#include <QString>
#include <QTimer>
#include <functional>

class QProcess;

class GitFileSystemModel : public QFileSystemModel {
    Q_OBJECT

public:
    enum class GitState {
        None,
        Untracked,
        Modified,
        Staged,
        Deleted,
        Conflicted,
        CommittedUnpushed
    };

    explicit GitFileSystemModel(QObject *parent = nullptr);

    // Point the model at a working tree (or any subdirectory of a repo).
    // Passing an empty string stops git integration.
    void setRepository(const QString &directory);
    void refresh();
    void setThemeDark(bool dark);
    void setRefreshInterval(int ms);
    QString repositoryRoot() const { return repoRoot; }

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

signals:
    void gitStatusUpdated();

private:
    struct GitEntry {
        GitState state = GitState::None;
        QString detail;
        QString shortLabel;
    };

    void runGit(const QString &root, const QStringList &args,
                const std::function<void(int, const QByteArray &)> &callback);
    void finishRefresh(const QHash<QString, GitEntry> &work,
                       const QSet<QString> &committed);
    static QHash<QString, GitEntry> parseStatus(const QByteArray &out,
                                                const QString &root);
    static QSet<QString> parsePaths(const QByteArray &out, const QString &root);
    QColor colorFor(GitState state) const;

    QHash<QString, GitEntry> gitEntries;
    QString repoRoot;
    QTimer *refreshTimer = nullptr;
    quint64 generation = 0;
    bool busy = false;
    bool darkTheme = true;

    QColor colUntracked;
    QColor colModified;
    QColor colStaged;
    QColor colCommitted;
    QColor colDeleted;
    QColor colConflicted;
};

#endif // GITFILESYSTEMMODEL_H
