#ifndef GRAPHVIEW_H
#define GRAPHVIEW_H

#include <QColor>
#include <QFont>
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>
#include <QWidget>

class VaultIndex;
class QTimer;
class QPainter;
class QMouseEvent;
class QWheelEvent;
class QShowEvent;
class QHideEvent;

// Interactive force-directed graph of Markdown notes and links. Drawn directly
// with QPainter: no QGraphicsScene/QGraphicsItem per node, so a large vault
// costs only two points per node and one line per link.
class GraphView : public QWidget {
    Q_OBJECT

public:
    explicit GraphView(VaultIndex *index, QWidget *parent = nullptr);

    void setTheme(const QColor &background, const QColor &foreground,
                  const QColor &muted, const QColor &accent,
                  const QColor &border, const QColor &panel);
    void setCurrentFile(const QString &path);
    void showGraph();

signals:
    void fileActivated(const QString &path);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void leaveEvent(QEvent *event) override;

private slots:
    void onIndexReset();
    void onIndexChanged();
    void onIndexFinished();
    void stepLayout();

private:
    struct Quad {
        float bx = 0.0f;
        float by = 0.0f;
        float half = 0.0f;
        float mx = 0.0f;
        float my = 0.0f;
        float mass = 0.0f;
        int child[4] = {-1, -1, -1, -1};
        int point = -1;
    };

    void syncNodes();
    void syncPinned();
    QPointF initialPosition(int id, int total) const;
    void restartSimulation(int iterations, double temperature);
    void startTimerIfNeeded();
    void stepSimulation();
    void buildQuad();
    bool hasChildren(int qi) const;
    int createChild(int parent, int quadrant, float bx, float by, float half);
    void insertPoint(int qi, int pt, int depth);
    void accumulateRepulsion(int qi, int pt, float k2, QPointF &force) const;
    void fitView();
    QPointF worldToScreen(const QPointF &p) const;
    QPointF screenToWorld(const QPointF &p) const;
    qreal nodeRadius(int id, qreal scale) const;
    int nodeAtScreen(const QPointF &pos) const;

    VaultIndex *m_index = nullptr;
    QVector<QPointF> m_pos;
    QVector<QPointF> m_force;
    QHash<QString, QPointF> m_savedPos;
    bool m_restorePositions = false;
    int m_knownEdges = 0;

    QTimer *m_timer = nullptr;
    int m_iterationsLeft = 0;
    double m_temperature = 0.0;

    bool m_userTransform = false;
    bool m_fitPending = true;
    qreal m_scale = 1.0;
    QPointF m_offset{0.0, 0.0};

    bool m_panning = false;
    bool m_dragMoved = false;
    int m_pressNode = -1;
    QPointF m_pressPos;
    QPointF m_lastMouse;
    QPointF m_dragOffset;
    QSet<QString> m_pinnedPaths;
    QVector<bool> m_pinned;
    int m_hoverNode = -1;
    int m_currentNode = -1;
    QString m_currentFile;

    QColor m_bg{22, 24, 29};
    QColor m_fg{215, 218, 224};
    QColor m_muted{139, 147, 161};
    QColor m_accent{76, 141, 255};
    QColor m_border{46, 51, 61};
    QColor m_panel{28, 31, 38};
    QFont m_labelFont;

    QVector<Quad> m_quad;
    QRectF m_worldBounds;
};

#endif // GRAPHVIEW_H
