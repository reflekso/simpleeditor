#include "markdownview.h"

#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextLayout>
#include <QWheelEvent>
#include <QtMath>

namespace {

constexpr qreal kHPad = 14.0;
constexpr qreal kTopPad = 12.0;
constexpr qreal kBottomPad = 12.0;
constexpr qreal kHeaderH = 28.0;
constexpr qreal kTrackH = 6.0;
constexpr qreal kTrackGap = 4.0;
constexpr qreal kThumbMin = 28.0;
constexpr qreal kCornerRadius = 8.0;
constexpr qreal kWheelStep = 72.0;

QColor withAlpha(QColor c, int alpha) {
    c.setAlpha(alpha);
    return c;
}

} // namespace

// --------------------------------------------------------- CodeBlockObject --

CodeBlockObject::CodeBlockObject(QObject *parent) : QObject(parent) {
    m_style = CodeBlockStyle();
    rebuildMetrics();
}

void CodeBlockObject::setStyle(const CodeBlockStyle &style) {
    m_style = style;
    rebuildMetrics();
}

void CodeBlockObject::setBlocks(const QVector<MarkdownCodeBlock> &blocks) {
    m_blocks = blocks;
    m_offsets.clear();
    m_rects.clear();
    rebuildMetrics();
}

void CodeBlockObject::rebuildMetrics() {
    m_codeFont = QFont();
    m_codeFont.setFamilies({QStringLiteral("DejaVu Sans Mono"),
                            QStringLiteral("Liberation Mono"),
                            QStringLiteral("Consolas"),
                            QStringLiteral("monospace")});
    m_codeFont.setStyleHint(QFont::Monospace);
    m_codeFont.setFixedPitch(true);
    m_codeFont.setPixelSize(qMax(8, m_style.codePixelSize));
    m_langFont = m_codeFont;
    m_langFont.setPixelSize(11);

    m_lines.clear();
    m_maxWidths.clear();
    m_lines.reserve(m_blocks.size());
    m_maxWidths.reserve(m_blocks.size());
    const QFontMetricsF fm(m_codeFont);
    for (const MarkdownCodeBlock &block : m_blocks) {
        const QStringList lines = expandedLines(block.code);
        m_lines << lines;
        qreal maxW = 0.0;
        for (const QString &line : lines)
            maxW = qMax(maxW, fm.horizontalAdvance(line));
        m_maxWidths << maxW;
    }
}

QStringList CodeBlockObject::expandedLines(const QString &code) const {
    QStringList lines = code.split('\n');
    if (lines.isEmpty())
        lines << QString();
    for (QString &line : lines) {
        if (line.contains('\t')) {
            QString out;
            int col = 0;
            for (const QChar ch : line) {
                if (ch == '\t') {
                    const int spaces = 4 - (col % 4);
                    out += QString(spaces, ' ');
                    col += spaces;
                } else {
                    out += ch;
                    ++col;
                }
            }
            line = out;
        }
        line.remove('\r');
    }
    return lines;
}

CodeBlockObject::Geometry CodeBlockObject::metricsFor(const QRectF &rect,
                                                      int id) const {
    Geometry g;
    if (id < 0 || id >= m_blocks.size() || id >= m_lines.size())
        return g;

    const MarkdownCodeBlock &block = m_blocks.at(id);
    const int lineCount = qMax(1, int(m_lines.at(id).size()));
    g.headerH = block.lang.isEmpty() ? 0.0 : kHeaderH;
    g.topPad = kTopPad;
    g.bottomPad = kBottomPad;
    g.lineH = qMax(12.0, m_style.codePixelSize * 1.5);
    g.contentH = lineCount * g.lineH;
    g.availableW = qMax(30.0, rect.width() - 2.0 * kHPad);
    g.totalW = m_maxWidths.value(id, 0.0);
    g.overflow = g.totalW > g.availableW + 0.5;
    g.maxOffset = g.overflow ? g.totalW - g.availableW : 0.0;
    g.trackH = kTrackH;
    const qreal scrollExtra = g.overflow ? (kTrackGap + kTrackH) : 0.0;
    g.height = g.headerH + g.topPad + g.contentH + scrollExtra + g.bottomPad;

    const qreal contentTop = rect.top() + g.headerH + g.topPad;
    g.contentRect = QRectF(rect.left() + kHPad, contentTop, g.availableW,
                           g.contentH);
    g.trackRect = QRectF(g.contentRect.left(), g.contentRect.bottom() + kTrackGap,
                         g.availableW, g.overflow ? g.trackH : 0.0);
    return g;
}

QSizeF CodeBlockObject::intrinsicSize(QTextDocument *doc, int posInDocument,
                                      const QTextFormat &format) {
    Q_UNUSED(posInDocument);
    const int id = format.property(PropId).toInt();
    if (id < 0 || id >= m_blocks.size())
        return QSizeF(0, 0);

    qreal columnW = qMax(120, m_style.maxContentWidth);
    if (doc && doc->textWidth() > 0) {
        const QTextFrameFormat ff = doc->rootFrame()->frameFormat();
        const qreal w = doc->textWidth() - ff.leftMargin() - ff.rightMargin();
        if (w > 40.0)
            columnW = w;
    }
    const Geometry g = metricsFor(QRectF(0, 0, columnW, 0), id);
    return QSizeF(columnW, qCeil(g.height));
}

QRectF CodeBlockObject::thumbRect(const QRectF &rect, int id) const {
    const Geometry g = metricsFor(rect, id);
    if (!g.overflow || g.trackRect.width() <= 0.0)
        return QRectF();
    const qreal trackW = g.trackRect.width();
    const qreal ratio = g.totalW > 0.0 ? g.availableW / g.totalW : 1.0;
    const qreal thumbW =
        qMin(trackW, qMax(kThumbMin, trackW * ratio));
    const qreal travel = trackW - thumbW;
    const qreal pos = g.maxOffset > 0.0 ? offset(id) / g.maxOffset : 0.0;
    return QRectF(g.trackRect.left() + qBound(0.0, pos, 1.0) * travel,
                  g.trackRect.top(), thumbW, g.trackH);
}

void CodeBlockObject::setOffset(int id, qreal value, const QRectF &rect) {
    const Geometry g = metricsFor(rect, id);
    if (!g.overflow) {
        m_offsets.remove(id);
        return;
    }
    value = qBound(0.0, value, g.maxOffset);
    if (qAbs(value) < 0.01)
        m_offsets.remove(id);
    else
        m_offsets.insert(id, value);
}

int CodeBlockObject::blockAt(const QPointF &docPos, QRectF *rectOut) const {
    for (auto it = m_rects.constBegin(); it != m_rects.constEnd(); ++it) {
        if (it.value().contains(docPos)) {
            if (rectOut)
                *rectOut = it.value();
            return it.key();
        }
    }
    return -1;
}

void CodeBlockObject::drawObject(QPainter *painter, const QRectF &rect,
                                 QTextDocument *doc, int posInDocument,
                                 const QTextFormat &format) {
    Q_UNUSED(doc);
    Q_UNUSED(posInDocument);
    const int id = format.property(PropId).toInt();
    if (id < 0 || id >= m_blocks.size())
        return;

    m_rects.insert(id, rect);

    const MarkdownCodeBlock &block = m_blocks.at(id);
    const Geometry g = metricsFor(rect, id);
    const QStringList &lines = m_lines.at(id);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF outer = rect.adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath clipPath;
    clipPath.addRoundedRect(outer, kCornerRadius, kCornerRadius);

    // Block background.
    painter->fillPath(clipPath, m_style.background);

    // Language header.
    if (g.headerH > 0.0) {
        painter->save();
        painter->setClipPath(clipPath);
        const QRectF header(rect.left(), rect.top(), rect.width(), g.headerH);
        painter->fillRect(header, m_style.panel);
        painter->setPen(QPen(m_style.border, 1.0));
        const qreal sepY = header.bottom() - 0.5;
        painter->drawLine(QPointF(rect.left(), sepY),
                          QPointF(rect.right(), sepY));
        painter->setFont(m_langFont);
        painter->setPen(m_style.muted);
        const QFontMetricsF lfm(m_langFont);
        const qreal baseline =
            header.top() + (header.height() - lfm.height()) / 2.0 + lfm.ascent();
        painter->drawText(QPointF(rect.left() + kHPad, baseline), block.lang);
        painter->restore();
    }

    // Code lines clipped to the block viewport.
    painter->save();
    painter->setClipRect(g.contentRect);
    painter->setFont(m_codeFont);
    painter->setPen(m_style.foreground);
    const QFontMetricsF fm(m_codeFont);
    const qreal baseline0 =
        g.contentRect.top() + (g.lineH - fm.height()) / 2.0 + fm.ascent();
    const qreal x = g.contentRect.left() - offset(id);
    for (int i = 0; i < lines.size(); ++i)
        painter->drawText(QPointF(x, baseline0 + i * g.lineH), lines.at(i));
    painter->restore();

    // Horizontal scrollbar (only when the block overflows).
    if (g.overflow) {
        const QRectF thumb = thumbRect(rect, id);
        painter->setPen(Qt::NoPen);
        painter->setBrush(withAlpha(m_style.muted, 60));
        painter->drawRoundedRect(g.trackRect, g.trackH / 2.0, g.trackH / 2.0);
        painter->setBrush(withAlpha(m_style.muted, 175));
        painter->drawRoundedRect(thumb, g.trackH / 2.0, g.trackH / 2.0);
    }

    // Border.
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(m_style.border, 1.0));
    painter->drawPath(clipPath);
    painter->restore();
}

// ------------------------------------------------------------ MarkdownView --

MarkdownView::MarkdownView(QWidget *parent) : QTextBrowser(parent) {
    setFrameShape(QFrame::NoFrame);
    setOpenExternalLinks(true);
    setLineWrapMode(QTextEdit::WidgetWidth);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_codeObject = new CodeBlockObject(this);
    document()->documentLayout()->registerHandler(CodeBlockObject::ObjectType,
                                                  m_codeObject);
}

void MarkdownView::setCodeBlockStyle(const CodeBlockStyle &style) {
    m_codeObject->setStyle(style);
}

void MarkdownView::setRenderedHtml(const QString &html, const QUrl &baseUrl,
                                   const QVector<MarkdownCodeBlock> &blocks) {
    m_codeObject->setBlocks(blocks);
    document()->setBaseUrl(baseUrl);
    setHtml(html);
    replaceCodeMarkers();
}

void MarkdownView::replaceCodeMarkers() {
    QTextDocument *doc = document();
    if (!doc || !m_codeObject)
        return;

    struct Marker {
        int pos;
        int len;
        int id;
    };
    QVector<Marker> markers;
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        const QString text = block.text();
        if (text.size() < 3 || text.at(0) != QChar(0xE100) ||
            text.at(text.size() - 1) != QChar(0xE101))
            continue;
        bool ok = false;
        const int id = text.mid(1, text.size() - 2).toInt(&ok);
        if (ok && id >= 0 && id < m_codeObject->blocks().size())
            markers.append({int(block.position()), int(text.size()), id});
    }

    for (int i = markers.size() - 1; i >= 0; --i) {
        const Marker &m = markers.at(i);
        QTextCursor cursor(doc);
        cursor.setPosition(m.pos);
        cursor.setPosition(m.pos + m.len, QTextCursor::KeepAnchor);
        QTextCharFormat cf;
        cf.setObjectType(CodeBlockObject::ObjectType);
        cf.setProperty(CodeBlockObject::PropId, m.id);
        cursor.insertText(QString(QChar::ObjectReplacementCharacter), cf);
    }
}

QPointF MarkdownView::toDocumentPos(const QPointF &viewportPos) const {
    return QPointF(viewportPos.x() + horizontalScrollBar()->value(),
                   viewportPos.y() + verticalScrollBar()->value());
}

int MarkdownView::codeBlockAtViewportPos(const QPointF &viewportPos,
                                         QRectF *rectOut) const {
    if (!m_codeObject)
        return -1;
    return m_codeObject->blockAt(toDocumentPos(viewportPos), rectOut);
}

void MarkdownView::wheelEvent(QWheelEvent *event) {
    QRectF rect;
    const int id = codeBlockAtViewportPos(event->position(), &rect);
    if (id < 0) {
        QTextBrowser::wheelEvent(event);
        return;
    }

    const CodeBlockObject::Geometry g = m_codeObject->metricsFor(rect, id);
    qreal dx = 0.0;
    if (!event->pixelDelta().isNull()) {
        if (event->pixelDelta().x() != 0)
            dx = event->pixelDelta().x();
        else if (event->modifiers() & Qt::ShiftModifier)
            dx = -event->pixelDelta().y();
    } else if (event->angleDelta().x() != 0) {
        dx = event->angleDelta().x() / 120.0 * kWheelStep;
    } else if ((event->modifiers() & Qt::ShiftModifier) &&
               event->angleDelta().y() != 0) {
        // Wheel down (negative y) scrolls the code block to the right.
        dx = -event->angleDelta().y() / 120.0 * kWheelStep;
    }

    if (qFuzzyIsNull(dx) || !g.overflow) {
        QTextBrowser::wheelEvent(event);
        return;
    }

    m_codeObject->setOffset(id, m_codeObject->offset(id) + dx, rect);
    viewport()->update();
    event->accept();
}

void MarkdownView::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && m_codeObject) {
        QRectF rect;
        const int id = codeBlockAtViewportPos(event->position(), &rect);
        if (id >= 0) {
            const CodeBlockObject::Geometry g =
                m_codeObject->metricsFor(rect, id);
            if (g.overflow) {
                const QPointF docPos = toDocumentPos(event->position());
                const QRectF hitZone = g.trackRect.adjusted(-2.0, -6.0, 2.0, 6.0);
                if (hitZone.contains(docPos)) {
                    const QRectF thumb = m_codeObject->thumbRect(rect, id);
                    const bool onThumb =
                        !thumb.isEmpty() && docPos.x() >= thumb.left() &&
                        docPos.x() <= thumb.right() &&
                        docPos.y() >= thumb.top() - 6.0 &&
                        docPos.y() <= thumb.bottom() + 6.0;
                    m_dragGrabDx = onThumb ? docPos.x() - thumb.left()
                                           : thumb.width() / 2.0;
                    m_dragId = id;
                    m_dragRect = rect;
                    if (!onThumb)
                        updateDragOffset(docPos.x());
                    viewport()->update();
                    event->accept();
                    return;
                }
            }
        }
    }
    QTextBrowser::mousePressEvent(event);
}

void MarkdownView::mouseMoveEvent(QMouseEvent *event) {
    if (m_dragId >= 0) {
        updateDragOffset(toDocumentPos(event->position()).x());
        event->accept();
        return;
    }
    QTextBrowser::mouseMoveEvent(event);
}

void MarkdownView::mouseReleaseEvent(QMouseEvent *event) {
    if (m_dragId >= 0 && event->button() == Qt::LeftButton) {
        m_dragId = -1;
        event->accept();
        return;
    }
    QTextBrowser::mouseReleaseEvent(event);
}

void MarkdownView::updateDragOffset(qreal docX) {
    if (m_dragId < 0 || !m_codeObject)
        return;
    const QRectF rect = m_dragRect;
    const CodeBlockObject::Geometry g = m_codeObject->metricsFor(rect, m_dragId);
    const QRectF thumb = m_codeObject->thumbRect(rect, m_dragId);
    if (thumb.isEmpty())
        return;
    const qreal trackW = g.trackRect.width();
    const qreal travel = trackW - thumb.width();
    if (travel <= 0.0 || g.maxOffset <= 0.0)
        return;
    const qreal thumbLeft = qBound(g.trackRect.left(), docX - m_dragGrabDx,
                                   g.trackRect.left() + travel);
    const qreal ratio = (thumbLeft - g.trackRect.left()) / travel;
    m_codeObject->setOffset(m_dragId, ratio * g.maxOffset, rect);
    viewport()->update();
}
