#include "markdownrenderer.h"

#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QList>
#include <QUrl>
#include <QRegularExpression>
#include <QStringList>
#include <QVector>
#include <cmath>

namespace {

QString hex(const QColor &c) {
    return c.isValid() ? c.name(QColor::HexRgb) : QString("#000000");
}

QColor mixColor(const QColor &a, const QColor &b, qreal t) {
    const qreal u = 1.0 - t;
    return QColor(qRound(a.red() * u + b.red() * t),
                  qRound(a.green() * u + b.green() * t),
                  qRound(a.blue() * u + b.blue() * t));
}

QString escapeHtml(QString text) {
    text.replace('&', "&amp;");
    text.replace('<', "&lt;");
    text.replace('>', "&gt;");
    return text;
}

QString escapeAttr(QString text) {
    text.replace('&', "&amp;");
    text.replace('"', "&quot;");
    text.replace('<', "&lt;");
    text.replace('>', "&gt;");
    return text;
}

int indentWidth(const QString &line) {
    int n = 0;
    for (const QChar ch : line) {
        if (ch == ' ')
            ++n;
        else if (ch == '\t')
            n += 4 - (n % 4);
        else
            break;
    }
    return n;
}

QString expandTabs(const QString &line) {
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
    return out;
}

QString stripQuoteMarker(const QString &line) {
    int pos = 0;
    while (pos < line.size() && pos < 3 && line[pos] == ' ')
        ++pos;
    if (pos >= line.size() || line[pos] != '>')
        return line;
    ++pos;
    if (pos < line.size() && line[pos] == ' ')
        ++pos;
    return line.mid(pos);
}

// ---------------------------------------------------------------- inline ----

class InlineRenderer {
public:
    explicit InlineRenderer(const MarkdownRenderOptions &opt) : o(opt) {}

    QString render(const QString &raw, bool allowLinks = true) {
        if (raw.isEmpty())
            return QString();

        QString w = raw;
        QStringList tokens;

        auto addToken = [&tokens](const QString &html) {
            const int index = tokens.size();
            tokens << html;
            return QString(QChar(0xE000)) + QString::number(index) +
                   QString(QChar(0xE001));
        };

        const QString mono = "'DejaVu Sans Mono', 'Liberation Mono', Consolas, monospace";
        const QString codeBg = hex(o.codeBackground);
        const QString muted = hex(o.muted);
        const QString accent = hex(o.accent);
        const QString fg = hex(o.foreground);

        // Backslash escapes.
        {
            QRegularExpression re("\\\\([\\\\`*_{}\\[\\]()#+\\-.!~>])");
            QRegularExpressionMatch m;
            while ((m = re.match(w)).hasMatch()) {
                const QString repl = addToken(escapeHtml(m.captured(1)));
                w.replace(m.capturedStart(), m.capturedLength(), repl);
            }
        }

        // Inline code spans (`code`).
        {
            QRegularExpression re("`([^`\\n]+)`");
            QRegularExpressionMatch m;
            while ((m = re.match(w)).hasMatch()) {
                QString code = m.captured(1);
                if (code.size() >= 2 && code.startsWith(' ') &&
                    code.endsWith(' ') && code.trimmed().size() > 0) {
                    code = code.mid(1, code.size() - 2);
                }
                const QString html =
                    "<span style=\"font-family: " + mono +
                    "; background-color: " + codeBg + "; color: " + fg +
                    ";\">&#160;" + escapeHtml(code) + "&#160;</span>";
                w.replace(m.capturedStart(), m.capturedLength(), addToken(html));
            }
        }

        // Angle-bracket autolinks: <https://example.com>
        {
            QRegularExpression re("<((?:https?|ftp)://[^\\s>]+|mailto:[^\\s>]+)>");
            QRegularExpressionMatch m;
            while ((m = re.match(w)).hasMatch()) {
                const QString url = m.captured(1);
                const QString html =
                    "<a href=\"" + escapeAttr(url) + "\" style=\"color: " +
                    accent + "; text-decoration: none;\">" + escapeHtml(url) +
                    "</a>";
                w.replace(m.capturedStart(), m.capturedLength(), addToken(html));
            }
        }

        if (allowLinks) {
            // Images: ![alt](src "title")
            QRegularExpression imgRe(
                "!\\[([^\\]]*)\\]\\(\\s*([^\\s\\)]+)(?:\\s+[\"']([^\"']*)[\"'])?\\s*\\)");
            QRegularExpressionMatch m;
            while ((m = imgRe.match(w)).hasMatch()) {
                const QString alt = m.captured(1);
                const QString src = m.captured(2);
                QString html = "<img src=\"" + escapeAttr(src) + "\" alt=\"" +
                               escapeAttr(alt) + "\"";
                // Scale local images down so they fit the text column.
                QString localPath;
                if (src.startsWith("file://")) {
                    localPath = QUrl(src).toLocalFile();
                } else if (!QRegularExpression("^[a-zA-Z][a-zA-Z0-9+.-]*:")
                                .match(src).hasMatch() &&
                           !o.baseDir.isEmpty()) {
                    localPath = QDir(o.baseDir).filePath(src);
                }
                if (!localPath.isEmpty() && QFileInfo::exists(localPath)) {
                    QImageReader reader(localPath);
                    const QSize sz = reader.size();
                    const int maxW = qMax(120, o.maxWidth - 2 * o.padding);
                    if (sz.isValid() && sz.width() > maxW) {
                        const int h = qRound(sz.height() * double(maxW) / sz.width());
                        html += " width=\"" + QString::number(maxW) +
                                "\" height=\"" + QString::number(h) + "\"";
                    }
                }
                html += " />";
                w.replace(m.capturedStart(), m.capturedLength(), addToken(html));
            }

            // Wiki links: [[Note]], [[Note|Alias]], [[Note#Heading|Alias]]
            {
                QRegularExpression wikiRe("\\[\\[([^\\[\\]\\n]+?)\\]\\]");
                QRegularExpressionMatch wm;
                while ((wm = wikiRe.match(w)).hasMatch()) {
                    const QString inner = wm.captured(1);
                    QString target = inner;
                    QString alias;
                    const int pipe = target.indexOf('|');
                    if (pipe >= 0) {
                        alias = target.mid(pipe + 1).trimmed();
                        target = target.left(pipe).trimmed();
                    }
                    QString targetPath = target;
                    QString anchor;
                    const int hash = targetPath.indexOf('#');
                    if (hash >= 0) {
                        anchor = targetPath.mid(hash + 1).trimmed();
                        targetPath.truncate(hash);
                    }
                    targetPath = targetPath.trimmed();
                    QString html;
                    if (targetPath.isEmpty()) {
                        html = escapeHtml(inner);
                    } else {
                        const QString display = alias.isEmpty() ? target : alias;
                        QString href = "note:" +
                                       QString::fromLatin1(
                                           QUrl::toPercentEncoding(targetPath));
                        if (!anchor.isEmpty()) {
                            href += "#" + QString::fromLatin1(
                                              QUrl::toPercentEncoding(anchor));
                        }
                        html = "<a href=\"" + escapeAttr(href) +
                               "\" style=\"color: " + accent +
                               "; text-decoration: none;\">" +
                               escapeHtml(display) + "</a>";
                    }
                    w.replace(wm.capturedStart(), wm.capturedLength(),
                              addToken(html));
                }
            }

            // Links: [label](url "title")
            QRegularExpression linkRe(
                "\\[([^\\]]+)\\]\\(\\s*([^\\s\\)]+)(?:\\s+[\"']([^\"']*)[\"'])?\\s*\\)");
            while ((m = linkRe.match(w)).hasMatch()) {
                const QString label = m.captured(1);
                QString url = m.captured(2);
                const QString title = m.captured(3);
                const QString lower = url.toLower();
                QString html;
                if (lower.startsWith("javascript:") || lower.startsWith("data:")) {
                    html = render(label, false);
                } else {
                    html = "<a href=\"" + escapeAttr(url) + "\"";
                    if (!title.isEmpty())
                        html += " title=\"" + escapeAttr(title) + "\"";
                    html += " style=\"color: " + accent +
                            "; text-decoration: none;\">" +
                            render(label, false) + "</a>";
                }
                w.replace(m.capturedStart(), m.capturedLength(), addToken(html));
            }
        }

        // Escape the remaining plain text.
        w = escapeHtml(w);

        // Bare URLs.
        if (allowLinks) {
            QRegularExpression bareRe("(https?://[^\\s<>\"']+)");
            QRegularExpressionMatch m;
            while ((m = bareRe.match(w)).hasMatch()) {
                QString url = m.captured(1);
                QString trailing;
                while (!url.isEmpty()) {
                    const QChar c = url.at(url.size() - 1);
                    if (c == '.' || c == ',' || c == ';' || c == ':' ||
                        c == '!' || c == '?') {
                        trailing.prepend(c);
                        url.chop(1);
                    } else if (c == ')' && url.count('(') < url.count(')')) {
                        trailing.prepend(c);
                        url.chop(1);
                    } else {
                        break;
                    }
                }
                if (url.isEmpty())
                    break;
                const QString html =
                    "<a href=\"" + escapeAttr(url) + "\" style=\"color: " +
                    accent + "; text-decoration: none;\">" + url + "</a>" +
                    trailing;
                const int start = m.capturedStart();
                const int len = m.capturedLength();
                w.replace(start, len, addToken(html));
            }
        }

        // Emphasis.
        auto replaceAll = [&w](const QString &pattern, const QString &repl) {
            QRegularExpression re(pattern);
            w.replace(re, repl);
        };
        replaceAll("\\*\\*\\*([^*\\n]+)\\*\\*\\*", "<b><i>\\1</i></b>");
        replaceAll("\\*\\*([^*\\n]+)\\*\\*", "<b>\\1</b>");
        replaceAll("__([^_\\n]+)__", "<b>\\1</b>");
        replaceAll("~~([^~\\n]+)~~",
                   "<span style=\"color: " + muted +
                       "; text-decoration: line-through;\">\\1</span>");
        replaceAll("(?<![\\w])_([^_\\n]+)_(?![\\w])", "<i>\\1</i>");
        replaceAll("\\*([^*\\n]+)\\*", "<i>\\1</i>");

        // Restore tokens.
        const QRegularExpression tokenRe(
            QString(QChar(0xE000)) + "(\\d+)" + QString(QChar(0xE001)));
        for (int guard = 0; guard < 16; ++guard) {
            bool changed = false;
            QRegularExpressionMatch m;
            while ((m = tokenRe.match(w)).hasMatch()) {
                const int idx = m.captured(1).toInt();
                if (idx < 0 || idx >= tokens.size())
                    break;
                w.replace(m.capturedStart(), m.capturedLength(), tokens.at(idx));
                changed = true;
            }
            if (!changed)
                break;
        }
        return w;
    }

private:
    const MarkdownRenderOptions &o;
};

// ---------------------------------------------------------------- blocks ----

class BlockRenderer {
public:
    BlockRenderer(const MarkdownRenderOptions &opt,
                  const QStringList &sourceLines,
                  MarkdownRenderBlocks *renderBlocks)
        : o(opt), inlineR(opt), lines(sourceLines), blocks(renderBlocks) {}

    QString render() {
        QString out;
        int i = 0;
        const int n = lines.size();

        auto flushPara = [&]() {
            if (paraLines.isEmpty())
                return;
            out += "<p>" + renderParagraphLines(paraLines) + "</p>\n";
            paraLines.clear();
        };

        auto flushList = [&]() {
            closeAllLists(out);
        };

        auto flushAll = [&]() {
            flushPara();
            flushList();
        };

        while (i < n) {
            const QString &line = lines[i];
            const QString trimmed = line.trimmed();

            if (trimmed.isEmpty()) {
                flushPara();
                if (!lstack.isEmpty()) {
                    int j = i + 1;
                    while (j < n && lines[j].trimmed().isEmpty())
                        ++j;
                    bool nextIsList = false;
                    if (j < n) {
                        QString dummy;
                        nextIsList = isListMarker(lines[j], nullptr, nullptr);
                    }
                    const bool nextIndented =
                        j < n && indentWidth(lines[j]) >= lstack.last().indent + 2;
                    if (!nextIsList && !nextIndented)
                        flushList();
                }
                ++i;
                continue;
            }

            // Fenced code blocks.
            {
                int fenceLen = 0;
                QChar fenceChar;
                if (isFenceStart(line, &fenceChar, &fenceLen)) {
                    flushAll();
                    QString info = trimmed.mid(fenceLen).trimmed();
                    const QString lang = info.section(QRegularExpression("\\s+"), 0, 0);
                    QStringList code;
                    ++i;
                    while (i < n) {
                        const QString t = lines[i].trimmed();
                        if (isFenceEnd(t, fenceChar, fenceLen)) {
                            ++i;
                            break;
                        }
                        code << expandTabs(lines[i]);
                        ++i;
                    }
                    out += renderCodeBlock(code, lang);
                    continue;
                }
            }

            // Setext headings (must be checked before a plain paragraph line).
            if (!paraLines.isEmpty() && isSetextUnderline(line)) {
                const int level = trimmed.startsWith('=') ? 1 : 2;
                const QString title = renderParagraphLines(paraLines);
                paraLines.clear();
                flushList();
                out += renderHeading(level, title);
                ++i;
                continue;
            }

            // ATX headings.
            {
                static const QRegularExpression hRe(
                    "^\\s{0,3}(#{1,6})(?:\\s+(.*?))?\\s*$");
                const QRegularExpressionMatch m = hRe.match(line);
                if (m.hasMatch()) {
                    flushAll();
                    const int level = m.captured(1).size();
                    QString text = m.captured(2);
                    text.replace(QRegularExpression("\\s+#+\\s*$"), "");
                    out += renderHeading(level, inlineR.render(text));
                    ++i;
                    continue;
                }
            }

            // Blockquote.
            if (trimmed.startsWith('>')) {
                flushPara();
                flushList();
                QStringList qlines;
                while (i < n) {
                    const QString &l = lines[i];
                    const QString lt = l.trimmed();
                    if (lt.startsWith('>')) {
                        qlines << stripQuoteMarker(l);
                        ++i;
                    } else if (!lt.isEmpty()) {
                        // Lazy continuation of the quote.
                        qlines << lt;
                        ++i;
                    } else {
                        break;
                    }
                }
                out += renderBlockquote(qlines);
                continue;
            }

            // List items.
            {
                int indent = 0;
                bool ordered = false;
                int number = 0;
                QString content;
                if (isListMarker(line, &indent, nullptr, &ordered, &number,
                                 &content)) {
                    flushPara();
                    addListItem(out, indent, ordered, number, content);
                    ++i;
                    continue;
                }
            }

            // Horizontal rule.
            if (isHr(line)) {
                flushAll();
                out += renderHr();
                ++i;
                continue;
            }

            // Tables.
            if (i + 1 < n && line.contains('|') && isTableSeparator(lines[i + 1])) {
                flushAll();
                QVector<QStringList> rows;
                rows << splitTableRow(line);
                const QStringList sepCells = splitTableRow(lines[i + 1]);
                QVector<int> aligns;
                for (const QString &c : sepCells)
                    aligns << alignmentOf(c);
                i += 2;
                while (i < n && !lines[i].trimmed().isEmpty() &&
                       lines[i].contains('|')) {
                    rows << splitTableRow(lines[i]);
                    ++i;
                }
                out += renderTable(rows, aligns);
                continue;
            }

            // Continuation line of the current list item.
            if (!lstack.isEmpty()) {
                const int ind = indentWidth(line);
                const bool startsBlock =
                    isFenceStart(line, nullptr, nullptr) || isHr(line) ||
                    trimmed.startsWith('>') ||
                    QRegularExpression("^\\s{0,3}#{1,6}\\s+").match(line).hasMatch();
                if (!startsBlock &&
                    (ind >= lstack.last().indent + 2 || ind == 0)) {
                    out += "<br>" + inlineR.render(trimmed);
                    ++i;
                    continue;
                }
                flushList();
            }

            // Indented code block (4 spaces).
            if (indentWidth(line) >= 4) {
                flushAll();
                QStringList code;
                while (i < n) {
                    if (lines[i].trimmed().isEmpty()) {
                        code << QString();
                        ++i;
                    } else if (indentWidth(lines[i]) >= 4) {
                        code << expandTabs(lines[i]).mid(4);
                        ++i;
                    } else {
                        break;
                    }
                }
                while (!code.isEmpty() && code.last().trimmed().isEmpty())
                    code.removeLast();
                out += renderCodeBlock(code, QString());
                continue;
            }

            // Paragraph line.
            flushList();
            paraLines << line;
            ++i;
        }

        flushPara();
        flushList();
        return out;
    }

private:
    struct ListFrame {
        QString type;
        int indent = 0;
        bool liOpen = false;
        bool taskList = false;
    };

    static bool isTaskContent(const QString &content) {
        return QRegularExpression("^\\[[ xX]\\]\\s+").match(content).hasMatch();
    }

    static bool isFenceStart(const QString &line, QChar *fenceChar, int *fenceLen) {
        const QString t = line.trimmed();
        if (t.size() < 3)
            return false;
        const QChar c = t.at(0);
        if (c != '`' && c != '~')
            return false;
        int count = 0;
        while (count < t.size() && t.at(count) == c)
            ++count;
        if (count < 3)
            return false;
        if (c == '`' && t.mid(count).contains('`'))
            return false;
        if (fenceChar) *fenceChar = c;
        if (fenceLen) *fenceLen = count;
        return true;
    }

    static bool isFenceEnd(const QString &trimmed, QChar fenceChar, int fenceLen) {
        if (trimmed.size() < fenceLen)
            return false;
        int count = 0;
        while (count < trimmed.size() && trimmed.at(count) == fenceChar)
            ++count;
        return count >= fenceLen && trimmed.mid(count).trimmed().isEmpty();
    }

    static bool isSetextUnderline(const QString &line) {
        const QString t = line.trimmed();
        if (t.size() < 2)
            return false;
        QChar c = t.at(0);
        if (c != '=' && c != '-')
            return false;
        for (const QChar ch : t) {
            if (ch != c)
                return false;
        }
        return true;
    }

    static bool isHr(const QString &line) {
        QString compact;
        for (const QChar ch : line) {
            if (ch == ' ' || ch == '\t')
                continue;
            compact += ch;
        }
        if (compact.size() < 3)
            return false;
        const QChar c = compact.at(0);
        if (c != '-' && c != '*' && c != '_')
            return false;
        for (const QChar ch : compact) {
            if (ch != c)
                return false;
        }
        return true;
    }

    static bool isListMarker(const QString &line, int *indentOut,
                             QString *typeOut, bool *orderedOut = nullptr,
                             int *numberOut = nullptr,
                             QString *contentOut = nullptr) {
        static const QRegularExpression re(
            "^(\\s*)([-*+]|(\\d{1,9})[.)])\\s+(.*)$");
        const QRegularExpressionMatch m = re.match(line);
        if (!m.hasMatch())
            return false;
        const int indent = indentWidth(m.captured(1));
        const QString marker = m.captured(2);
        const bool ordered = marker.at(0).isDigit();
        if (indentOut) *indentOut = indent;
        if (typeOut) *typeOut = ordered ? "ol" : "ul";
        if (orderedOut) *orderedOut = ordered;
        if (numberOut) *numberOut = ordered ? m.captured(3).toInt() : 1;
        if (contentOut) *contentOut = m.captured(4);
        return true;
    }

    static bool isTableSeparator(const QString &line) {
        if (!line.contains('|'))
            return false;
        const QStringList cells = splitTableRow(line);
        if (cells.isEmpty())
            return false;
        for (const QString &c : cells) {
            if (!QRegularExpression("^:?-+:?$").match(c.trimmed()).hasMatch())
                return false;
        }
        return true;
    }

    static QStringList splitTableRow(const QString &line) {
        QString t = line.trimmed();
        if (t.startsWith('|'))
            t.remove(0, 1);
        if (t.endsWith('|') && !t.endsWith("\\|"))
            t.chop(1);
        QStringList cells;
        QString cur;
        bool esc = false;
        for (const QChar ch : t) {
            if (esc) {
                if (ch == '|')
                    cur += '|';
                else {
                    cur += '\\';
                    cur += ch;
                }
                esc = false;
            } else if (ch == '\\') {
                esc = true;
            } else if (ch == '|') {
                cells << cur.trimmed();
                cur.clear();
            } else {
                cur += ch;
            }
        }
        if (esc)
            cur += '\\';
        cells << cur.trimmed();
        return cells;
    }

    static int alignmentOf(const QString &cell) {
        const QString t = cell.trimmed();
        const bool left = t.startsWith(':');
        const bool right = t.endsWith(':');
        if (left && right) return 1;   // center
        if (right) return 2;           // right
        return 0;                      // left
    }

    QString renderParagraphLines(const QStringList &para) {
        QString html;
        QString chunk;
        auto flush = [&]() {
            if (!chunk.isEmpty()) {
                html += inlineR.render(chunk.trimmed());
                chunk.clear();
            }
        };
        for (const QString &rawLine : para) {
            QString l = rawLine;
            int trailingSpaces = 0;
            while (l.endsWith(' ')) {
                l.chop(1);
                ++trailingSpaces;
            }
            bool hard = trailingSpaces >= 2;
            if (l.endsWith('\\')) {
                l.chop(1);
                hard = true;
            }
            if (!chunk.isEmpty())
                chunk += ' ';
            chunk += l;
            if (hard) {
                flush();
                html += "<br>";
            }
        }
        flush();
        return html;
    }

    QString renderHeading(int level, const QString &inlineHtml) {
        const QString fg = hex(o.foreground);
        const QString border = hex(o.border);
        const double scale = level == 1 ? o.h1Scale
                          : level == 2 ? o.h2Scale
                          : level == 3 ? o.h3Scale
                          : level == 4 ? 1.05
                          : level == 5 ? 0.96 : 0.90;
        const int px = qMax(12, qRound(o.fontSize * scale));
        const int top = level == 1 ? 14 : level == 2 ? 18 : 14;
        const int bottom = level <= 2 ? 2 : 5;
        QString html = "<p style=\"margin-top: " + QString::number(top) +
               "px; margin-bottom: " + QString::number(bottom) +
               "px; line-height: 1.25;\">"
               "<span style=\"font-size: " + QString::number(px) +
               "px; font-weight: 600; color: " + (level >= 5 ? hex(o.muted) : fg) +
               ";\">" + inlineHtml + "</span></p>\n";
        if (level <= 2) {
            html += "<hr style=\"border: 0; height: 1px; background-color: " +
                    border + "; margin-top: 2px; margin-bottom: 14px;\" />\n";
        }
        return html;
    }

    QString renderHr() {
        return "<hr style=\"border: 0; height: 1px; background-color: " +
               hex(o.border) + "; margin-top: 18px; margin-bottom: 18px;\" />\n";
    }

    QString renderCodeBlock(const QStringList &codeLines, const QString &lang) {
        if (blocks) {
            const QString code = codeLines.join('\n');
            if (lang.compare(QStringLiteral("mermaid"),
                             Qt::CaseInsensitive) == 0) {
                const int id = blocks->mermaidBlocks.size();
                blocks->mermaidBlocks.append({code});
                const QString marker = QString(QChar(0xE200)) +
                                       QString::number(id) +
                                       QString(QChar(0xE201));
                return "<p style=\"margin-top: 6px; margin-bottom: 16px; "
                       "line-height: 100%;\">" + marker + "</p>\n";
            }
            const int id = blocks->codeBlocks.size();
            blocks->codeBlocks.append({code, lang});
            // Private-use markers are swapped for a CodeBlockObject after
            // QTextDocument has parsed the HTML (see MarkdownView).
            const QString marker = QString(QChar(0xE100)) +
                                   QString::number(id) +
                                   QString(QChar(0xE101));
            return "<p style=\"margin-top: 4px; margin-bottom: 16px; "
                   "line-height: 100%;\">" + marker + "</p>\n";
        }

        const QString mono =
            "'DejaVu Sans Mono', 'Liberation Mono', Consolas, monospace";
        const int codePx = qMax(11, o.fontSize - 2);
        const QString border = hex(o.border);
        const QString codeBg = hex(o.codeBackground);
        const QString panel = hex(o.panel);
        const QString muted = hex(o.muted);
        const QString fg = hex(o.foreground);

        QString html =
            "<table width=\"100%\" cellspacing=\"1\" cellpadding=\"0\" bgcolor=\"" +
            border + "\" style=\"margin-top: 4px; margin-bottom: 16px;\">";
        if (!lang.isEmpty()) {
            html += "<tr><td bgcolor=\"" + panel +
                    "\" style=\"padding: 5px 12px;\">"
                    "<span style=\"font-family: " + mono +
                    "; font-size: 11px; color: " + muted + ";\">" +
                    escapeHtml(lang) + "</span></td></tr>";
        }
        html += "<tr><td bgcolor=\"" + codeBg +
                "\" style=\"padding: 12px 14px;\">"
                "<pre style=\"margin: 0; font-family: " + mono +
                "; font-size: " + QString::number(codePx) + "px; color: " + fg +
                "; line-height: 1.5;\">" + escapeHtml(codeLines.join('\n')) +
                "</pre></td></tr></table>\n";
        return html;
    }

    QString renderBlockquote(const QStringList &quoteLines) {
        const QString accent = hex(o.accent);
        const QString panel = hex(o.panel);
        const QString muted = hex(o.muted);

        QStringList parts;
        QStringList curLines;
        auto flushPart = [&]() {
            if (curLines.isEmpty())
                return;
            parts << inlineR.render(curLines.join(' '));
            curLines.clear();
        };
        for (const QString &l : quoteLines) {
            const QString t = l.trimmed();
            if (t.isEmpty())
                flushPart();
            else
                curLines << t;
        }
        flushPart();
        if (parts.isEmpty())
            parts << "&#160;";

        QString inner;
        for (int i = 0; i < parts.size(); ++i) {
            if (i > 0)
                inner += "<br><br>";
            inner += parts.at(i);
        }

        return "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" "
               "style=\"margin-top: 4px; margin-bottom: 14px;\"><tr>"
               "<td width=\"4\" bgcolor=\"" + accent + "\"></td>"
               "<td bgcolor=\"" + panel + "\" style=\"padding: 9px 14px; color: " +
               muted + "; line-height: " +
               QString::number(o.lineHeight, 'f', 2) + ";\">" + inner +
               "</td></tr></table>\n";
    }

    QString renderTable(const QVector<QStringList> &rows,
                        const QVector<int> &aligns) {
        if (rows.isEmpty())
            return QString();
        int cols = 0;
        for (const QStringList &r : rows)
            cols = qMax(cols, r.size());
        if (cols == 0)
            return QString();

        const QString fg = hex(o.foreground);
        const QString border = hex(o.border);
        const QString panel = hex(o.panel);
        const bool dark = o.background.lightness() < 128;
        const QString alt = hex(mixColor(o.background, panel, dark ? 0.35 : 0.60));

        auto alignAttr = [&aligns](int col) {
            const int a = col < aligns.size() ? aligns.at(col) : 0;
            return a == 1 ? QString("center") : a == 2 ? QString("right")
                                                       : QString("left");
        };

        QString html =
            "<table width=\"100%\" cellspacing=\"1\" cellpadding=\"8\" bgcolor=\"" +
            border + "\" style=\"margin-top: 4px; margin-bottom: 16px;\">\n";

        // Header row.
        html += "<tr bgcolor=\"" + panel + "\">";
        for (int c = 0; c < cols; ++c) {
            const QString cell = c < rows.at(0).size() ? rows.at(0).at(c) : QString();
            html += "<th align=\"" + alignAttr(c) + "\" bgcolor=\"" + panel +
                    "\" style=\"color: " + fg + "; font-weight: 600; line-height: " +
                    QString::number(o.lineHeight, 'f', 2) + ";\">" +
                    inlineR.render(cell) + "</th>";
        }
        html += "</tr>\n";

        for (int r = 1; r < rows.size(); ++r) {
            const QString rowBg = (r % 2 == 0) ? alt : hex(o.background);
            html += "<tr bgcolor=\"" + rowBg + "\">";
            for (int c = 0; c < cols; ++c) {
                const QString cell =
                    c < rows.at(r).size() ? rows.at(r).at(c) : QString();
                html += "<td align=\"" + alignAttr(c) + "\" bgcolor=\"" + rowBg +
                        "\" style=\"color: " + fg + "; line-height: " +
                        QString::number(o.lineHeight, 'f', 2) + ";\">" +
                        inlineR.render(cell) + "</td>";
            }
            html += "</tr>\n";
        }
        html += "</table>\n";
        return html;
    }

    void openList(QString &out, bool ordered, int startNumber, int indent,
                  bool taskList = false) {
        ListFrame f;
        f.type = ordered ? "ol" : "ul";
        f.indent = indent;
        f.liOpen = false;
        f.taskList = !ordered && taskList;
        lstack << f;
        if (ordered && startNumber != 1)
            out += "<ol start=\"" + QString::number(startNumber) + "\">\n";
        else if (!ordered && taskList)
            out += "<ul style=\"list-style-type: none;\">\n";
        else
            out += "<" + f.type + ">\n";
    }

    void closeTopList(QString &out) {
        if (lstack.isEmpty())
            return;
        ListFrame f = lstack.takeLast();
        if (f.liOpen)
            out += "</li>\n";
        out += "</" + f.type + ">\n";
    }

    void closeAllLists(QString &out) {
        while (!lstack.isEmpty())
            closeTopList(out);
    }

    void addListItem(QString &out, int indent, bool ordered, int number,
                     QString content) {
        const bool task = !ordered && isTaskContent(content);

        if (lstack.isEmpty()) {
            openList(out, ordered, number, indent, task);
            out += "<li>" + renderListItemContent(content);
            lstack.last().liOpen = true;
            return;
        }

        if (indent > lstack.last().indent + 1) {
            openList(out, ordered, number, indent, task);
            out += "<li>" + renderListItemContent(content);
            lstack.last().liOpen = true;
            return;
        }

        while (lstack.size() > 1 && indent < lstack.last().indent)
            closeTopList(out);

        if (indent < lstack.last().indent)
            indent = lstack.last().indent;

        const bool currentOrdered = (lstack.last().type == "ol");
        if (ordered != currentOrdered || task != lstack.last().taskList) {
            closeTopList(out);
            openList(out, ordered, number, indent, task);
            out += "<li>" + renderListItemContent(content);
            lstack.last().liOpen = true;
            return;
        }

        if (lstack.last().liOpen)
            out += "</li>\n";
        out += "<li>" + renderListItemContent(content);
        lstack.last().liOpen = true;
    }

    QString renderListItemContent(QString content) {
        static const QRegularExpression taskRe("^\\[([ xX])\\]\\s+(.*)$");
        const QRegularExpressionMatch m = taskRe.match(content);
        if (m.hasMatch()) {
            const bool checked = m.captured(1).trimmed().toLower() == "x";
            const QString glyph =
                checked ? "<span style=\"color: " + hex(o.accent) +
                              "; font-weight: 600;\">&#9745;</span>&nbsp; "
                        : "<span style=\"color: " + hex(o.muted) +
                              ";\">&#9744;</span>&nbsp; ";
            return glyph + inlineR.render(m.captured(2));
        }
        return inlineR.render(content);
    }

    const MarkdownRenderOptions &o;
    InlineRenderer inlineR;
    const QStringList &lines;
    MarkdownRenderBlocks *blocks = nullptr;
    QStringList paraLines;
    QVector<ListFrame> lstack;
};

} // namespace

QString MarkdownRenderer::toHtml(const QString &markdown,
                                 const MarkdownRenderOptions &o,
                                 MarkdownRenderBlocks *blocks) {
    QString text = markdown;
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    const QStringList lines = text.split('\n');

    BlockRenderer renderer(o, lines, blocks);
    const QString body = renderer.render();

    const QString bg = hex(o.background);
    const QString fg = hex(o.foreground);
    const QString border = hex(o.border);
    const QString panel = hex(o.panel);
    const QString code = hex(o.codeBackground);
    const QString accent = hex(o.accent);
    const QString muted = hex(o.muted);

    int codePx = qMax(11, o.fontSize - 2);

    QString css;
    css += "html, body { background-color: " + bg + "; color: " + fg +
           "; margin: 0; padding: 0; }";
    const QString lh = QString::number(o.lineHeight, 'f', 2);
    css += "body { font-family: '" + o.fontFamily +
           "', 'Segoe UI', 'Noto Sans', 'DejaVu Sans', sans-serif;";
    css += " font-size: " + QString::number(o.fontSize) + "px; }";
    css += "p { margin-top: 0px; margin-bottom: 14px; line-height: " + lh + "; }";
    css += "ul, ol { margin-top: 0px; margin-bottom: 6px; }";
    css += "li { margin-top: 0px; margin-bottom: 0px; line-height: 1.25; }";
    css += "h1, h2, h3, h4, h5, h6 { margin-top: 14px; margin-bottom: 8px; }";
    css += "a { color: " + accent + "; text-decoration: none; }";
    css += "code { font-family: 'DejaVu Sans Mono', Consolas, monospace; }";
    css += "pre { margin: 0px; }";
    css += "table { margin-top: 2px; margin-bottom: 12px; }";
    css += "th { font-weight: 600; }";
    css += "img { margin: 4px 0px; }";
    css += o.extraCss;

    return "<html><head><meta charset=\"utf-8\"><style>" + css +
           "</style></head><body style=\"background-color: " + bg +
           "; margin: 0px; padding: 0px;\">" + body + "</body></html>";
}
