#ifndef MARKDOWNRENDERER_H
#define MARKDOWNRENDERER_H

#include <QColor>
#include <QString>
#include <QVector>

struct MarkdownRenderOptions {
    QString fontFamily = "sans-serif";
    int fontSize = 15;
    double lineHeight = 1.65;
    int maxWidth = 820;
    int padding = 28;
    double h1Scale = 1.75;
    double h2Scale = 1.40;
    double h3Scale = 1.18;

    QColor background = QColor("#16181d");
    QColor foreground = QColor("#d7dae0");
    QColor panel = QColor("#232733");
    QColor border = QColor("#2e333d");
    QColor codeBackground = QColor("#2b303b");
    QColor accent = QColor("#4c8dff");
    QColor muted = QColor("#8b93a1");

    QString extraCss;
    // Directory used to resolve relative image paths for size inspection.
    QString baseDir;
};

// A fenced or indented code block collected while rendering. The HTML only
// contains a marker paragraph for each block; the view draws the block as a
// custom text object with its own horizontal scroll.
struct MarkdownCodeBlock {
    QString code;
    QString lang;
};

struct MarkdownMermaidBlock {
    QString code;
};

struct MarkdownRenderBlocks {
    QVector<MarkdownCodeBlock> codeBlocks;
    QVector<MarkdownMermaidBlock> mermaidBlocks;
};

class MarkdownRenderer {
public:
    static QString toHtml(const QString &markdown,
                          const MarkdownRenderOptions &options,
                          MarkdownRenderBlocks *blocks = nullptr);
};

#endif // MARKDOWNRENDERER_H
