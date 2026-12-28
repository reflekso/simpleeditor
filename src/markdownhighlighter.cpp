#include "markdownhighlighter.h"

#include <QFont>

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent) {
    fenceRe = QRegularExpression("^\\s{0,3}(`{3,}|~{3,})");
    rebuildFormats();
}

void MarkdownHighlighter::setColors(const MarkdownHighlightColors &c) {
    headingFmt.setForeground(c.heading);
    headingFmt.setFontWeight(QFont::Bold);

    headingMarkerFmt.setForeground(c.marker);

    quoteFmt.setForeground(c.quote);
    quoteFmt.setFontItalic(true);

    listFmt.setForeground(c.list);

    hrFmt.setForeground(c.marker);

    italicFmt.setFontItalic(true);

    boldFmt.setFontWeight(QFont::Bold);

    strikeFmt.setFontStrikeOut(true);
    strikeFmt.setForeground(c.quote);

    linkTextFmt.setForeground(c.link);
    linkTextFmt.setFontUnderline(true);

    linkUrlFmt.setForeground(c.quote);
    linkUrlFmt.setFontUnderline(true);

    inlineCodeFmt.setForeground(c.code);
    inlineCodeFmt.setBackground(c.codeBackground);

    codeBlockFmt.setForeground(c.code);
    codeBlockFmt.setBackground(c.codeBackground);

    fenceFmt.setForeground(c.marker);
    fenceFmt.setFontItalic(true);

    rebuildFormats();
    rehighlight();
}

void MarkdownHighlighter::setHighlightingEnabled(bool value) {
    if (enabled == value)
        return;
    enabled = value;
    rehighlight();
}

void MarkdownHighlighter::rebuildFormats() {
    rules.clear();

    auto add = [this](const QString &pattern, const QTextCharFormat &fmt,
                      int capture = 0) {
        Rule r;
        r.re = QRegularExpression(pattern);
        r.fmt = fmt;
        r.capture = capture;
        rules.append(r);
    };

    // Whole heading line, then its leading #'s in a dimmer colour.
    add("^#{1,6}\\s+.*$", headingFmt);
    add("^#{1,6}(?=\\s)", headingMarkerFmt);

    // Horizontal rule.
    add("^\\s{0,3}([-*_])(?:\\s*\\1){2,}\\s*$", hrFmt);

    // Blockquote.
    add("^\\s{0,3}>.*$", quoteFmt);

    // List markers: - + * or 1. / 1)
    add("^\\s*(?:[-+*]|\\d+[.)])(?=\\s)", listFmt);

    // Emphasis. Italic first, bold afterwards so bold wins inside mixed spans.
    add("(?<!\\*)\\*(?!\\*)(.+?)(?<!\\*)\\*(?!\\*)", italicFmt, 1);
    add("(?<!_)_(?!_)(.+?)(?<!_)_(?!_)", italicFmt, 1);
    add("(\\*\\*|__)(.+?)\\1", boldFmt, 2);
    add("~~(.+?)~~", strikeFmt, 1);

    // Links and images: visible text and target URL get different colours.
    add("!?\\[([^\\]]+)\\]\\([^)]+\\)", linkTextFmt, 1);
    add("!?\\[[^\\]]+\\]\\(([^)]+)\\)", linkUrlFmt, 1);
    add("\\[\\[[^\\]\\n]+\\]\\]", linkTextFmt);

    // Inline code last, so emphasis inside backticks is overridden.
    add("`[^`]+`", inlineCodeFmt);
}

void MarkdownHighlighter::highlightBlock(const QString &text) {
    if (!enabled) {
        setCurrentBlockState(0);
        return;
    }

    const int previous = previousBlockState();

    if (fenceRe.match(text).hasMatch()) {
        setFormat(0, text.length(), fenceFmt);
        setCurrentBlockState(previous == 1 ? 0 : 1);
        return;
    }

    if (previous == 1) {
        setFormat(0, text.length(), codeBlockFmt);
        setCurrentBlockState(1);
        return;
    }

    setCurrentBlockState(0);

    for (const Rule &rule : rules) {
        auto it = rule.re.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            if (!m.hasMatch())
                continue;
            const int start = m.capturedStart(rule.capture);
            const int length = m.capturedLength(rule.capture);
            if (start >= 0 && length > 0)
                setFormat(start, length, rule.fmt);
        }
    }
}
