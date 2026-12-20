#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QTextBrowser>
#include <QStackedWidget>
#include <QDockWidget>
#include <QTreeView>
#include <QString>
#include <QObject>
#include <QAction>
#include <QHash>
#include <QColor>

#include "config.h"

class QTermWidget;
class MarkdownHighlighter;
class GitFileSystemModel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    void openPath(const QString &path);

private slots:
    void openFile();
    void newFile();
    void newFolder();
    void saveFile();
    void closeFile();
    void openFolder();
    void closeFolder();
    void toggleExplorer();
    void toggleTerminal();
    void setRawMode();
    void setRenderMode();
    void showHelp();
    void openConfigFile();
    void reloadConfig();
    void backToEditor();
    void showAbout();

private:
    void loadConfig();
    void applyConfig();
    void setupActions();
    void applyBinds();
    void renderMarkdown();
    QString markdownToHtml(const QString &md) const;
    QString buildMarkdownHtml(const QString &md) const;
    void showStatus(const QString &msg);
    QString selectedDirectory() const;
    void createFileIn(const QString &dir);
    void createFolderIn(const QString &dir);

    void resolveTheme();
    void applyUiStyle();
    QString uiStyleSheet() const;

    void ensureTerminalStarted();
    void applyTerminalTheme();
    QString terminalSchemePath() const;
    QString terminalWorkingDirectory() const;

    // widgets
    QStackedWidget *stack;
    QPlainTextEdit *rawEdit;
    QTextBrowser *renderView;
    QTextBrowser *helpView;
    QDockWidget *explorerDock;
    QTreeView *dirTree;
    GitFileSystemModel *dirModel;
    QDockWidget *terminalDock;
    QTermWidget *terminal = nullptr;
    MarkdownHighlighter *markdownHighlighter = nullptr;

    QHash<QString, QAction*> actions;

    // state
    QString currentFile;
    bool terminalStarted = false;
    Config cfg;

    // config values
    QString fontFamily;
    int fontSize;
    QString bgColor;
    QString fgColor;
    int tabWidth;
    bool wordWrap;
    QString defaultView;

    QString terminalShell;
    QString terminalFontFamily;
    int terminalFontSize;
    QString termBg;
    QString termFg;
    QString terminalColorScheme;
    int terminalHistory;
    bool showTerminalOnStart;

    int windowWidth;
    int windowHeight;
    bool showExplorerOnStart;
    QString explorerRoot;
    bool gitStatusEnabled;
    int gitRefreshInterval;

    QString uiThemeSetting;
    QString uiTheme;
    QString uiQssFile;
    QString uiFontFamily;
    int uiFontSize;
    int uiRadius;
    QString uiBgSetting;
    QString uiFgSetting;
    QString uiPanelSetting;
    QString uiBorderSetting;
    QString uiAccentSetting;
    QColor uiBg;
    QColor uiFg;
    QColor uiPanel;
    QColor uiPanelAlt;
    QColor uiBorder;
    QColor uiAccent;
    QColor uiAccentFg;
    QColor uiSelection;
    QColor uiMuted;

    QString markdownFontFamily;
    int markdownFontSize;
    int markdownMaxWidth;
    QString markdownCssFile;
    double markdownLineHeight;
    int markdownPadding;
    double markdownH1Scale;
    double markdownH2Scale;
    double markdownH3Scale;
    QString markdownBgSetting;
    QString markdownFgSetting;
    QString markdownLinkSetting;
    bool markdownHighlight;
    QColor hlHeading;
    QColor hlCode;
    QColor hlLink;
    QColor hlQuote;
    QColor hlList;
    QColor hlMarker;
    QColor mdBg;
    QColor mdFg;
    QColor mdPanel;
    QColor mdBorder;
    QColor mdCode;
    QColor mdAccent;
};

#endif // MAINWINDOW_H
