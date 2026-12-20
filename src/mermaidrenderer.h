#ifndef MERMAIDRENDERER_H
#define MERMAIDRENDERER_H

#include <QColor>
#include <QImage>
#include <QSizeF>
#include <QString>

struct MermaidStyle {
    QColor background = QColor("#1e1e2e");
    QColor panel = QColor("#313244");
    QColor border = QColor("#45475a");
    QColor foreground = QColor("#cdd6f4");
    QColor accent = QColor("#89b4fa");
    QColor muted = QColor("#a6adc8");
    QString fontFamily = "sans-serif";
    int fontSize = 13;
    int maxContentWidth = 764;
};

struct MermaidDiagram {
    QImage image;
    QSizeF naturalSize;
    QString error;

    bool isValid() const { return !image.isNull(); }
};

// Renders Mermaid source with the bundled `mmdr` helper (MIT) and loads the
// resulting SVG through Qt's SVG image plugin. Results are cached by source
// and theme, so scrolling/repainting never re-runs the external process.
class MermaidRenderer {
public:
    static QString binaryPath();
    static bool isAvailable();

    static MermaidDiagram render(const QString &source,
                                 const MermaidStyle &style);
};

#endif // MERMAIDRENDERER_H