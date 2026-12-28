#include "graphview.h"
#include "vaultindex.h"

#include <QFontMetricsF>
#include <QHideEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QSet>
#include <QShowEvent>
#include <QTimer>
#include <QWheelEvent>
#include <cfloat>
#include <cmath>

namespace {

constexpr qreal kGoldenAngle = 2.399963229728653;
// Softer, airier layout than a classic Fruchterman-Reingold graph: links have
// a longer rest length and a gentler spring, so connected notes are not glued
// tightly together and leaf nodes can drift apart.
constexpr qreal kIdealEdge = 175.0;
constexpr qreal kSpringDivisor = 1.9;
constexpr qreal kMaxSpring = 95.0;
constexpr qreal kGravity = 0.017;
constexpr qreal kTheta = 0.7;
constexpr qreal kTempDecay = 0.97;

QColor withAlpha(QColor c, int alpha) {
    c.setAlpha(alpha);
    return c;
}

int quadrantOf(float bx, float by, const QPointF &p) {
    int q = 0;
    if (p.x() > bx)
        q |= 1;
    if (p.y() > by)
        q |= 2;
    return q;
}

} // namespace

GraphView::GraphView(VaultIndex *index, QWidget *parent)
    : QWidget(parent), m_index(index) {
    setObjectName("graphView");
    setMinimumSize(240, 180);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_labelFont = font();
    m_labelFont.setPixelSize(11);

    m_timer = new QTimer(this);
    m_timer->setInterval(16);
    connect(m_timer, &QTimer::timeout, this, &GraphView::stepLayout);

    if (m_index) {
        connect(m_index, &VaultIndex::aboutToReset, this,
                &GraphView::onIndexReset);
        connect(m_index, &VaultIndex::changed, this,
                &GraphView::onIndexChanged);
        connect(m_index, &VaultIndex::finished, this,
                &GraphView::onIndexFinished);
        m_currentNode = m_index->nodeForPath(m_currentFile);
        syncNodes();
    }
}

void GraphView::setTheme(const QColor &background, const QColor &foreground,
                         const QColor &muted, const QColor &accent,
                         const QColor &border, const QColor &panel) {
    m_bg = background;
    m_fg = foreground;
    m_muted = muted;
    m_accent = accent;
    m_border = border;
    m_panel = panel;
    update();
}

void GraphView::setCurrentFile(const QString &path) {
    m_currentFile = path;
    m_currentNode = m_index ? m_index->nodeForPath(path) : -1;
    update();
}

void GraphView::showGraph() {
    m_currentNode = m_index ? m_index->nodeForPath(m_currentFile) : -1;
    if (!m_userTransform)
        m_fitPending = true;
    startTimerIfNeeded();
    update();
}

void GraphView::onIndexReset() {
    m_savedPos.clear();
    if (!m_index)
        return;
    const auto &nodes = m_index->nodes();
    const int n = qMin(nodes.size(), m_pos.size());
    m_savedPos.reserve(n);
    for (int i = 0; i < n; ++i)
        m_savedPos.insert(nodes.at(i).path, m_pos.at(i));
    m_pos.clear();
    m_force.clear();
    m_pinned.clear();
    m_knownEdges = 0;
    m_currentNode = -1;
    m_hoverNode = -1;
    m_restorePositions = true;
    m_timer->stop();
    update();
}

void GraphView::onIndexChanged() {
    if (!m_index)
        return;
    const int n = m_index->nodeCount();

    if (m_restorePositions) {
        if (n == 0) {
            // The new scan has not found any notes yet; keep the saved layout
            // until the directory pass produces nodes.
            m_pos.clear();
            m_force.clear();
            m_knownEdges = 0;
            m_currentNode = -1;
            if (!m_index->isScanning()) {
                m_savedPos.clear();
                m_restorePositions = false;
            }
            update();
            return;
        }
        m_pos.resize(n);
        m_force.fill(QPointF(0.0, 0.0), n);
        const auto &nodes = m_index->nodes();
        for (int i = 0; i < n; ++i) {
            const auto it = m_savedPos.constFind(nodes.at(i).path);
            m_pos[i] = (it != m_savedPos.constEnd())
                           ? it.value()
                           : initialPosition(i, n);
        }
        m_savedPos.clear();
        m_restorePositions = false;
        m_knownEdges = m_index->edgeCount();
        m_currentNode = m_index->nodeForPath(m_currentFile);
        if (!m_userTransform)
            m_fitPending = true;
        restartSimulation(qBound(100, 200 + n / 4, 260), 75.0);
    } else if (n != m_pos.size()) {
        const int old = m_pos.size();
        m_pos.resize(n);
        m_force.resize(n);
        for (int i = old; i < n; ++i) {
            m_pos[i] = initialPosition(i, n);
            m_force[i] = QPointF(0.0, 0.0);
        }
        m_currentNode = m_index->nodeForPath(m_currentFile);
        restartSimulation(qMax(40, 120 - n / 10), 45.0);
        if (!m_userTransform)
            m_fitPending = true;
    }

    if (m_index->edgeCount() != m_knownEdges) {
        m_knownEdges = m_index->edgeCount();
        if (n > 0) {
            restartSimulation(qMax(m_iterationsLeft, 45), 20.0);
            if (!m_userTransform && !m_index->isScanning())
                m_fitPending = true;
        }
    }
    syncPinned();
    m_currentNode = m_index->nodeForPath(m_currentFile);
    update();
}

void GraphView::onIndexFinished() {
    m_currentNode = m_index ? m_index->nodeForPath(m_currentFile) : -1;
    if (!m_userTransform)
        m_fitPending = true;
    if (m_iterationsLeft > 0)
        startTimerIfNeeded();
    update();
}

void GraphView::syncNodes() {
    if (!m_index)
        return;
    const int n = m_index->nodeCount();
    if (n != m_pos.size()) {
        m_pos.resize(n);
        m_force.resize(n);
        for (int i = 0; i < n; ++i) {
            m_pos[i] = initialPosition(i, n);
            m_force[i] = QPointF(0.0, 0.0);
        }
    }
    m_knownEdges = m_index->edgeCount();
    syncPinned();
}

void GraphView::syncPinned() {
    const int n = m_pos.size();
    m_pinned.resize(n);
    if (!m_index || m_index->nodeCount() < n) {
        m_pinned.fill(false, n);
        return;
    }
    const auto &nodes = m_index->nodes();
    for (int i = 0; i < n; ++i)
        m_pinned[i] = m_pinnedPaths.contains(nodes.at(i).path);
}

QPointF GraphView::initialPosition(int id, int total) const {
    if (total <= 1)
        return QPointF(0.0, 0.0);
    const qreal radius = 46.0 * std::sqrt(qreal(id + 1));
    const qreal angle = kGoldenAngle * id;
    return QPointF(radius * std::cos(angle), radius * std::sin(angle));
}

void GraphView::restartSimulation(int iterations, double temperature) {
    m_iterationsLeft = qMax(m_iterationsLeft, iterations);
    m_temperature = qMax(m_temperature, temperature);
    startTimerIfNeeded();
}

void GraphView::startTimerIfNeeded() {
    if (m_iterationsLeft > 0 && isVisible() && m_pos.size() > 0 &&
        !m_timer->isActive())
        m_timer->start();
}

void GraphView::stepLayout() {
    if (m_iterationsLeft <= 0 || m_pos.size() < 2) {
        m_timer->stop();
        return;
    }
    const int perTick = m_pos.size() <= 120 ? 3 : 1;
    for (int i = 0; i < perTick && m_iterationsLeft > 0; ++i) {
        stepSimulation();
        --m_iterationsLeft;
        if (m_temperature < 0.3) {
            m_iterationsLeft = 0;
            break;
        }
    }
    if (m_iterationsLeft <= 0) {
        m_timer->stop();
        if (!m_userTransform)
            m_fitPending = true;
    }
    update();
}

void GraphView::buildQuad() {
    m_quad.clear();
    const int n = m_pos.size();
    if (n == 0)
        return;

    float minX = FLT_MAX, minY = FLT_MAX, maxX = -FLT_MAX, maxY = -FLT_MAX;
    for (const QPointF &p : m_pos) {
        minX = qMin(minX, float(p.x()));
        minY = qMin(minY, float(p.y()));
        maxX = qMax(maxX, float(p.x()));
        maxY = qMax(maxY, float(p.y()));
    }
    const float half = 0.5f * qMax(maxX - minX, maxY - minY) + 1.0f;
    Quad root;
    root.bx = 0.5f * (minX + maxX);
    root.by = 0.5f * (minY + maxY);
    root.half = half;
    m_quad.reserve(qMax(16, n * 6));
    m_quad.append(root);
    for (int i = 0; i < n; ++i)
        insertPoint(0, i, 0);
}

bool GraphView::hasChildren(int qi) const {
    const Quad &q = m_quad.at(qi);
    return q.child[0] >= 0 || q.child[1] >= 0 || q.child[2] >= 0 ||
           q.child[3] >= 0;
}

int GraphView::createChild(int parent, int quadrant, float bx, float by,
                           float half) {
    const float childHalf = half * 0.5f;
    Quad q;
    q.bx = bx + ((quadrant & 1) ? childHalf : -childHalf);
    q.by = by + ((quadrant & 2) ? childHalf : -childHalf);
    q.half = childHalf;
    const int idx = m_quad.size();
    m_quad.append(q);
    m_quad[parent].child[quadrant] = idx;
    return idx;
}

void GraphView::insertPoint(int qi, int pt, int depth) {
    const QPointF p = m_pos.at(pt);
    {
        Quad &q = m_quad[qi];
        q.mass += 1.0f;
        q.mx += (float(p.x()) - q.mx) / q.mass;
        q.my += (float(p.y()) - q.my) / q.mass;
    }

    if (!hasChildren(qi)) {
        Quad &q = m_quad[qi];
        if (q.point < 0) {
            if (q.mass <= 1.0f)
                q.point = pt;
            return; // coincident points stay aggregated in this leaf
        }
        if (q.half <= 0.02f || depth >= 20) {
            q.point = -1;
            return;
        }
        const int old = q.point;
        const float bx = q.bx;
        const float by = q.by;
        const float half = q.half;
        q.point = -1;
        const int cOld = quadrantOf(bx, by, m_pos.at(old));
        const int childOld = createChild(qi, cOld, bx, by, half);
        insertPoint(childOld, old, depth + 1);
    }

    const float bx = m_quad[qi].bx;
    const float by = m_quad[qi].by;
    const float half = m_quad[qi].half;
    const int c = quadrantOf(bx, by, p);
    int child = m_quad[qi].child[c];
    if (child < 0)
        child = createChild(qi, c, bx, by, half);
    insertPoint(child, pt, depth + 1);
}

void GraphView::accumulateRepulsion(int qi, int pt, float k2,
                                    QPointF &force) const {
    const Quad &q = m_quad.at(qi);
    const bool leaf = !hasChildren(qi);
    if (leaf && q.point == pt)
        return;

    const QPointF p = m_pos.at(pt);
    const float dx = float(p.x()) - q.mx;
    const float dy = float(p.y()) - q.my;
    const float dist2 = dx * dx + dy * dy;
    const float theta2 = float(kTheta * kTheta);
    if (leaf || (dist2 > 1e-6f &&
                 (2.0f * q.half) * (2.0f * q.half) < theta2 * dist2)) {
        if (dist2 < 1e-4f)
            return;
        const float dist = std::sqrt(dist2);
        float f = k2 * q.mass / dist;
        if (f > 4000.0f)
            f = 4000.0f;
        force.rx() += (dx / dist) * f;
        force.ry() += (dy / dist) * f;
        return;
    }
    for (int c = 0; c < 4; ++c) {
        const int child = q.child[c];
        if (child >= 0)
            accumulateRepulsion(child, pt, k2, force);
    }
}

void GraphView::stepSimulation() {
    const int n = m_pos.size();
    if (n < 2 || !m_index)
        return;

    buildQuad();
    m_force.fill(QPointF(0.0, 0.0), n);
    const qreal k2 = kIdealEdge * kIdealEdge;

    for (int i = 0; i < n; ++i) {
        QPointF f(0.0, 0.0);
        accumulateRepulsion(0, i, float(k2), f);
        m_force[i] += f;
    }

    const auto &edges = m_index->edges();
    for (const auto &edge : edges) {
        const int a = edge.first;
        const int b = edge.second;
        QPointF d = m_pos.at(b) - m_pos.at(a);
        qreal dist = std::hypot(d.x(), d.y());
        if (dist < 1e-3) {
            // Coincident linked nodes: deterministic nudge to break symmetry.
            d = QPointF(0.01 * ((a + 1) % 7 - 3), 0.01 * ((b + 1) % 5 - 2));
            dist = std::hypot(d.x(), d.y());
            if (dist < 1e-6)
                continue;
        }
        qreal mag = qMin(dist * dist / (kIdealEdge * kSpringDivisor),
                         kMaxSpring);
        const QPointF f = d / dist * mag;
        m_force[a] += f;
        m_force[b] -= f;
    }

    for (int i = 0; i < n; ++i) {
        const QPointF p = m_pos.at(i);
        m_force[i] -= p * kGravity;
    }

    const qreal temp = m_temperature;
    for (int i = 0; i < n; ++i) {
        if (i < m_pinned.size() && m_pinned.at(i))
            continue;
        const QPointF d = m_force.at(i);
        const qreal len = std::hypot(d.x(), d.y());
        if (len > 1e-6) {
            const qreal step = qMin(len, temp);
            m_pos[i] += d / len * step;
        }
    }
    m_temperature *= kTempDecay;
}

void GraphView::fitView() {
    const int n = m_pos.size();
    if (n == 0)
        return;
    qreal minX = m_pos.at(0).x(), maxX = minX;
    qreal minY = m_pos.at(0).y(), maxY = minY;
    for (int i = 1; i < n; ++i) {
        minX = qMin(minX, m_pos.at(i).x());
        maxX = qMax(maxX, m_pos.at(i).x());
        minY = qMin(minY, m_pos.at(i).y());
        maxY = qMax(maxY, m_pos.at(i).y());
    }
    const qreal bw = qMax(1.0, maxX - minX);
    const qreal bh = qMax(1.0, maxY - minY);
    const qreal marginX = 64.0;
    const qreal marginTop = 64.0;
    const qreal marginBottom = 56.0;
    const qreal availW = qMax(40.0, width() - 2.0 * marginX);
    const qreal availH = qMax(40.0, height() - marginTop - marginBottom);
    qreal s = qMin(availW / bw, availH / bh);
    s = qBound(0.05, s, 2.2);
    m_scale = s;
    const QPointF center((minX + maxX) * 0.5, (minY + maxY) * 0.5);
    m_offset = QPointF(width() * 0.5,
                       height() * 0.5 + (marginTop - marginBottom) * 0.5) -
               center * s;
    m_worldBounds = QRectF(QPointF(minX, minY), QPointF(maxX, maxY));
}

QPointF GraphView::worldToScreen(const QPointF &p) const {
    return p * m_scale + m_offset;
}

QPointF GraphView::screenToWorld(const QPointF &p) const {
    if (m_scale <= 0.0)
        return p;
    return (p - m_offset) / m_scale;
}

qreal GraphView::nodeRadius(int id, qreal scale) const {
    const int deg = m_index ? m_index->neighbors(id).size() : 0;
    const qreal base = 4.0 + qMin(6.0, std::sqrt(qreal(deg)) * 1.4);
    return qBound(3.2, base * qBound(0.55, scale, 1.35), 12.0);
}

int GraphView::nodeAtScreen(const QPointF &pos) const {
    if (!m_index)
        return -1;
    int best = -1;
    qreal bestDist2 = 1e30;
    const int n = qMin(m_index->nodeCount(), m_pos.size());
    for (int i = 0; i < n; ++i) {
        const QPointF s = worldToScreen(m_pos.at(i));
        if (s.x() < pos.x() - 18.0 || s.x() > pos.x() + 18.0 ||
            s.y() < pos.y() - 18.0 || s.y() > pos.y() + 18.0)
            continue;
        const qreal r = nodeRadius(i, m_scale) + 4.0;
        const qreal dx = s.x() - pos.x();
        const qreal dy = s.y() - pos.y();
        const qreal d2 = dx * dx + dy * dy;
        if (d2 <= r * r && d2 < bestDist2) {
            bestDist2 = d2;
            best = i;
        }
    }
    return best;
}

void GraphView::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), m_bg);

    const int n = m_index ? m_index->nodeCount() : 0;
    if (n == 0 || m_pos.isEmpty()) {
        p.setPen(m_muted);
        QFont f = font();
        f.setPixelSize(14);
        p.setFont(f);
        const QString msg = (m_index && m_index->isScanning())
                                ? QStringLiteral("Scanning workspace…")
                                : QStringLiteral(
                                      "No Markdown notes in this workspace");
        p.drawText(rect().adjusted(20, 20, -20, -20),
                   Qt::AlignCenter | Qt::TextWordWrap, msg);
        return;
    }

    if (!m_userTransform || m_fitPending) {
        fitView();
        m_fitPending = false;
    }

    const int focus = (m_hoverNode >= 0 && m_hoverNode < n)
                          ? m_hoverNode
                          : ((m_currentNode >= 0 && m_currentNode < n)
                                 ? m_currentNode
                                 : -1);
    QSet<int> neighbourSet;
    if (focus >= 0) {
        const auto &adj = m_index->neighbors(focus);
        neighbourSet.reserve(adj.size() + 1);
        neighbourSet.insert(focus);
        for (int id : adj)
            neighbourSet.insert(id);
    }

    const QRect viewRect = rect().adjusted(-24, -24, 24, 24);
    const auto &edges = m_index->edges();
    for (const auto &edge : edges) {
        const int a = edge.first;
        const int b = edge.second;
        const QPointF sa = worldToScreen(m_pos.at(a));
        const QPointF sb = worldToScreen(m_pos.at(b));
        const QRectF segBounds = QRectF(sa, sb).normalized();
        if (!segBounds.intersects(viewRect))
            continue;
        const bool hoverLink = focus >= 0 &&
                               (a == focus || b == focus) &&
                               focus == m_hoverNode;
        const bool currentLink = focus >= 0 &&
                                 (a == focus || b == focus);
        QColor col = m_border;
        qreal width = 1.0;
        if (hoverLink) {
            col = withAlpha(m_accent, 230);
            width = 1.8;
        } else if (currentLink) {
            col = withAlpha(m_accent, 150);
            width = 1.4;
        } else if (m_hoverNode >= 0) {
            col = withAlpha(m_border, 150);
        }
        p.setPen(QPen(col, width));
        p.drawLine(sa, sb);
    }

    const auto &nodes = m_index->nodes();
    p.setFont(m_labelFont);
    const QFontMetricsF fm(m_labelFont);
    const bool showAllLabels = n <= 70 || m_scale >= 0.55;

    for (int i = 0; i < n; ++i) {
        const QPointF s = worldToScreen(m_pos.at(i));
        const qreal r = nodeRadius(i, m_scale);
        if (s.x() + r < viewRect.left() || s.x() - r > viewRect.right() ||
            s.y() + r < viewRect.top() || s.y() - r > viewRect.bottom()) {
            // Keep labels for an explicitly hovered/current node near edges.
            if (i != m_hoverNode && i != m_currentNode)
                continue;
        }

        const bool isCurrent = i == m_currentNode;
        const bool isHover = i == m_hoverNode;
        const bool isNeighbour = neighbourSet.contains(i);
        const int deg = m_index->neighbors(i).size();

        if (isCurrent || isHover) {
            p.setPen(Qt::NoPen);
            p.setBrush(withAlpha(m_accent, isHover ? 55 : 38));
            p.drawEllipse(s, r + 4.5, r + 4.5);
        }

        QColor fill = m_muted;
        if (deg == 0)
            fill = withAlpha(m_muted, 110);
        if (isNeighbour)
            fill = withAlpha(m_accent, 210);
        if (isHover)
            fill = m_fg;
        if (isCurrent)
            fill = m_accent;

        p.setPen(QPen(withAlpha(m_bg, 210), 1.5));
        p.setBrush(fill);
        p.drawEllipse(s, r, r);

        const bool labelVisible =
            showAllLabels || isCurrent || isHover || isNeighbour;
        if (labelVisible) {
            const QString name = fm.elidedText(nodes.at(i).name,
                                               Qt::ElideRight, 170);
            const qreal w = fm.horizontalAdvance(name);
            const QPointF anchor(s.x() - w * 0.5,
                                 s.y() + r + 4.0 + fm.ascent());
            QColor textCol = m_muted;
            if (isCurrent || isHover || isNeighbour)
                textCol = m_fg;
            p.setPen(textCol);
            p.drawText(anchor, name);
        }
    }

    p.setPen(m_muted);
    QFont hudFont = font();
    hudFont.setPixelSize(12);
    p.setFont(hudFont);
    const QString stats = QStringLiteral("%1 notes · %2 links%3")
                              .arg(n)
                              .arg(edges.size())
                              .arg(m_index->isScanning()
                                       ? QStringLiteral(" · indexing…")
                                       : QString());
    p.drawText(QRect(16, 12, width() - 32, 22), Qt::AlignLeft | Qt::AlignVCenter,
               stats);
    p.drawText(QRect(16, height() - 30, width() - 32, 20),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Click a note to open · drag a node to move it · drag background to pan · scroll to zoom · double-click to fit"));
}

void GraphView::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (!m_userTransform)
        m_fitPending = true;
    update();
}

void GraphView::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_pressPos = event->position();
        m_lastMouse = event->position();
        m_dragMoved = false;
        m_pressNode = nodeAtScreen(event->position());
        m_panning = (m_pressNode < 0);
        if (m_pressNode >= 0 && m_pressNode < m_pos.size())
            m_dragOffset = m_pos.at(m_pressNode) -
                           screenToWorld(event->position());
        if (m_panning)
            setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void GraphView::mouseMoveEvent(QMouseEvent *event) {
    if (event->buttons() & Qt::LeftButton) {
        const QPointF delta = event->position() - m_lastMouse;
        if (!m_dragMoved &&
            (event->position() - m_pressPos).manhattanLength() > 3.0)
            m_dragMoved = true;
        if (m_panning && m_dragMoved) {
            m_offset += delta;
            m_userTransform = true;
            m_lastMouse = event->position();
            update();
        } else if (m_pressNode >= 0 && m_dragMoved &&
                   m_pressNode < m_pos.size()) {
            const int node = m_pressNode;
            m_pos[node] =
                screenToWorld(event->position()) + m_dragOffset;
            if (node < m_pinned.size() && !m_pinned.at(node)) {
                m_pinned[node] = true;
                if (m_index && node < m_index->nodeCount())
                    m_pinnedPaths.insert(
                        m_index->nodes().at(node).path);
                // Let neighbours yield gently while the node is pinned.
                restartSimulation(50, 11.0);
            }
            m_hoverNode = node;
            m_userTransform = true;
            m_lastMouse = event->position();
            setCursor(Qt::ClosedHandCursor);
            update();
        }
        return;
    }

    const int hover = nodeAtScreen(event->position());
    if (hover != m_hoverNode) {
        m_hoverNode = hover;
        setCursor(hover >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void GraphView::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        if (m_pressNode >= 0 && !m_dragMoved) {
            const int node = nodeAtScreen(event->position());
            if (node == m_pressNode && m_index &&
                node < m_index->nodeCount()) {
                emit fileActivated(m_index->nodes().at(node).path);
            }
        }
        if (m_pressNode >= 0 && m_dragMoved)
            restartSimulation(45, 12.0);
        m_pressNode = -1;
        m_panning = false;
        m_dragMoved = false;
        const int hover = nodeAtScreen(event->position());
        m_hoverNode = hover;
        setCursor(hover >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void GraphView::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton &&
        nodeAtScreen(event->position()) < 0) {
        m_userTransform = false;
        m_fitPending = true;
        update();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void GraphView::wheelEvent(QWheelEvent *event) {
    const int delta = event->angleDelta().y();
    if (delta == 0) {
        QWidget::wheelEvent(event);
        return;
    }
    const QPointF pos = event->position();
    const QPointF world = screenToWorld(pos);
    const qreal factor = std::pow(1.0015, delta);
    m_scale = qBound(0.05, m_scale * factor, 5.0);
    m_offset = pos - world * m_scale;
    m_userTransform = true;
    update();
    event->accept();
}

void GraphView::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (!m_userTransform)
        m_fitPending = true;
    startTimerIfNeeded();
    update();
}

void GraphView::hideEvent(QHideEvent *event) {
    QWidget::hideEvent(event);
    m_timer->stop();
}

void GraphView::leaveEvent(QEvent *event) {
    QWidget::leaveEvent(event);
    if (m_hoverNode >= 0) {
        m_hoverNode = -1;
        update();
    }
    unsetCursor();
}
