#ifndef MARKDOWNVIEW_H
#define MARKDOWNVIEW_H

#include <QColor>
#include <QFont>
#include <QHash>
#include <QRectF>
#include <QStringList>
#include <QTextBrowser>
#include <QTextObjectInterface>
#include <QVector>

#include "markdownrenderer.h"
#include "mermaidrenderer.h"

class QMouseEvent;
class QWheelEvent;

struct CodeBlockStyle {
    QColor background = QColor("#2b303b");
    QColor panel = QColor("#232733");
    QColor border = QColor("#2e333d");
    QColor foreground = QColor("#d7dae0");
    QColor muted = QColor("#8b93a1");
    QColor accent = QColor("#4c8dff");
    int codePixelSize = 13;
    int maxContentWidth = 764;
};

// Draws a Markdown code block as an inline QTextDocument object: header with
// the language label, code lines clipped to the block, and a horizontal
// scrollbar that scrolls only the code block (like GitHub), not the page.
class CodeBlockObject : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

public:
    enum {
        ObjectType = QTextFormat::UserObject + 0x5345,
        PropId = QTextFormat::UserProperty + 1
    };

    struct Geometry {
        qreal headerH = 0;
        qreal topPad = 0;
        qreal contentH = 0;
        qreal bottomPad = 0;
        qreal lineH = 0;
        qreal availableW = 0;
        qreal totalW = 0;
        qreal maxOffset = 0;
        bool overflow = false;
        qreal trackH = 0;
        qreal height = 0;
        QRectF contentRect;
        QRectF trackRect;
    };

    explicit CodeBlockObject(QObject *parent = nullptr);

    void setStyle(const CodeBlockStyle &style);
    void setBlocks(const QVector<MarkdownCodeBlock> &blocks);
    const QVector<MarkdownCodeBlock> &blocks() const { return m_blocks; }

    QSizeF intrinsicSize(QTextDocument *doc, int posInDocument,
                         const QTextFormat &format) override;
    void drawObject(QPainter *painter, const QRectF &rect, QTextDocument *doc,
                    int posInDocument, const QTextFormat &format) override;

    Geometry metricsFor(const QRectF &rect, int id) const;
    qreal offset(int id) const { return m_offsets.value(id, 0.0); }
    void setOffset(int id, qreal value, const QRectF &rect);
    QRectF thumbRect(const QRectF &rect, int id) const;
    QRectF rectFor(int id) const { return m_rects.value(id); }
    int blockAt(const QPointF &docPos, QRectF *rectOut = nullptr) const;
    void clearGeometry() { m_rects.clear(); }

private:
    void rebuildMetrics();
    QStringList expandedLines(const QString &code) const;

    CodeBlockStyle m_style;
    QVector<MarkdownCodeBlock> m_blocks;
    QVector<QStringList> m_lines;
    QVector<qreal> m_maxWidths;
    QFont m_codeFont;
    QFont m_langFont;
    QHash<int, qreal> m_offsets;
    QHash<int, QRectF> m_rects;
};

// Draws a Mermaid diagram rendered by MermaidRenderer into the text document.
class MermaidObject : public QObject, public QTextObjectInterface {
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

public:
    enum {
        ObjectType = QTextFormat::UserObject + 0x5346,
        PropId = QTextFormat::UserProperty + 1
    };

    explicit MermaidObject(QObject *parent = nullptr);

    void setStyle(const MermaidStyle &style);
    void setBlocks(const QVector<MarkdownMermaidBlock> &blocks);
    const QVector<MarkdownMermaidBlock> &blocks() const { return m_blocks; }

    QSizeF intrinsicSize(QTextDocument *doc, int posInDocument,
                         const QTextFormat &format) override;
    void drawObject(QPainter *painter, const QRectF &rect, QTextDocument *doc,
                    int posInDocument, const QTextFormat &format) override;
    QRectF rectFor(int id) const { return m_rects.value(id); }

private:
    struct Cached {
        bool loaded = false;
        MermaidDiagram diagram;
    };

    void ensureLoaded(int id) const;

    MermaidStyle m_style;
    QVector<MarkdownMermaidBlock> m_blocks;
    mutable QVector<Cached> m_cache;
    QHash<int, QRectF> m_rects;
};

// QTextBrowser that hosts CodeBlockObject / MermaidObject and handles
// horizontal scrolling inside code blocks (Shift+wheel, trackpad horizontal
// wheel, scrollbar drag).
class MarkdownView : public QTextBrowser {
    Q_OBJECT

public:
    explicit MarkdownView(QWidget *parent = nullptr);

    void setCodeBlockStyle(const CodeBlockStyle &style);
    void setMermaidStyle(const MermaidStyle &style);
    void setRenderedHtml(const QString &html, const QUrl &baseUrl,
                         const MarkdownRenderBlocks &blocks);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QPointF toDocumentPos(const QPointF &viewportPos) const;
    int codeBlockAtViewportPos(const QPointF &viewportPos,
                               QRectF *rectOut = nullptr) const;
    void replaceCodeMarkers();
    void updateDragOffset(qreal docX);

    CodeBlockObject *m_codeObject = nullptr;
    MermaidObject *m_mermaidObject = nullptr;
    int m_dragId = -1;
    qreal m_dragGrabDx = 0.0;
    QRectF m_dragRect;
};

#endif // MARKDOWNVIEW_H
