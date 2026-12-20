#ifndef HELP_H
#define HELP_H

#include <QString>

struct HelpColors {
    QString background;
    QString foreground;
    QString panel;
    QString border;
    QString code;
    QString accent;
};

QString helpHtml(const HelpColors &colors);

#endif // HELP_H
