#ifndef VAULTINDEX_H
#define VAULTINDEX_H

#include <QElapsedTimer>
#include <QHash>
#include <QMultiHash>
#include <QObject>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

// Lightweight index of Markdown notes and wiki/Markdown links in a workspace.
// File contents are read one file at a time and discarded immediately; only
// paths, display names, integer edges and adjacency lists stay in memory.
class VaultIndex : public QObject {
    Q_OBJECT

public:
    struct Node {
        QString path;
        QString name;
    };

    explicit VaultIndex(QObject *parent = nullptr);

    void setRoot(const QString &root);
    void rebuild();
    QString root() const { return m_root; }

    const QVector<Node> &nodes() const { return m_nodes; }
    const QVector<QPair<int, int>> &edges() const { return m_edges; }
    const QVector<int> &neighbors(int id) const;
    int nodeCount() const { return m_nodes.size(); }
    int edgeCount() const { return m_edges.size(); }
    bool isScanning() const { return m_scanning; }

    int nodeForPath(const QString &path) const;
    QString resolveNotePath(const QString &rawTarget,
                            const QString &fromPath) const;
    QString findByStem(const QString &stem) const;
    QString displayPath(const QString &path) const;

    static bool isMarkdownPath(const QString &path);

signals:
    void aboutToReset();
    void changed();
    void scanProgress(int processed, int total);
    void finished();

private slots:
    void processBatch();

private:
    enum class Stage { Idle, Directories, Links };

    void resetData();
    void addNode(const QString &path);
    void addEdge(int a, int b);
    void parseFile(int id);
    int resolveTargetId(const QString &target, const QString &fromPath) const;

    QString m_root;
    QVector<Node> m_nodes;
    QVector<QPair<int, int>> m_edges;
    QVector<QVector<int>> m_adj;
    QHash<QString, int> m_pathToId;
    QMultiHash<QString, int> m_stemToIds;
    QSet<quint64> m_edgeKeys;

    QStringList m_dirs;
    int m_nextFile = 0;
    Stage m_stage = Stage::Idle;
    bool m_scanning = false;
    QTimer m_timer;
    QVector<int> m_emptyAdj;
};

#endif // VAULTINDEX_H
