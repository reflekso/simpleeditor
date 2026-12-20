#ifndef MARKDOWNHIGHLIGHTER_H
#define MARKDOWNHIGHLIGHTER_H

#include <QColor>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

struct MarkdownHighlightColors {
    QColor heading;
    QColor code;
    QColor link;
    QColor quote;
    QColor list;
    QColor marker;
    QColor codeBackground;
};

class MarkdownHighlighter : public QSyntaxHighlighter {
public:
    explicit MarkdownHighlighter(QTextDocument *parent = nullptr);

    void setColors(const MarkdownHighlightColors &colors);
    void setHighlightingEnabled(bool enabled);
    bool highlightingEnabled() const { return enabled; }

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule {
        QRegularExpression re;
        QTextCharFormat fmt;
        int capture = 0;
    };

    void rebuildFormats();

    QVector<Rule> rules;
    QRegularExpression fenceRe;

    QTextCharFormat headingFmt;
    QTextCharFormat headingMarkerFmt;
    QTextCharFormat quoteFmt;
    QTextCharFormat listFmt;
    QTextCharFormat hrFmt;
    QTextCharFormat italicFmt;
    QTextCharFormat boldFmt;
    QTextCharFormat strikeFmt;
    QTextCharFormat linkTextFmt;
    QTextCharFormat linkUrlFmt;
    QTextCharFormat inlineCodeFmt;
    QTextCharFormat codeBlockFmt;
    QTextCharFormat fenceFmt;

    bool enabled = true;
};

#endif // MARKDOWNHIGHLIGHTER_H
