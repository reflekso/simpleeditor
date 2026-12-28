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
#include <QUrl>

#include "config.h"

class QTermWidget;
class MarkdownHighlighter;
class MarkdownView;
class ImageView;
class GitFileSystemModel;
class VaultIndex;
class GraphView;
class QTimer;
class QComboBox;
class QToolButton;
class QMenu;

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
    void renameWorkspace();
    void removeWorkspace();
    void nextWorkspace();
    void previousWorkspace();
    void showGraph();
    void openLink(const QUrl &url);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Workspace {
        QString name;
        QString path;
    };

    void loadConfig();
    void applyConfig();
    void setupActions();
    void applyBinds();
    void renderMarkdown();
    void applyRenderMargins();
    void scheduleGraphRefresh();
    bool openImage(const QString &path);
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

    // Workspaces (a named list of project folders; persisted as JSON).
    void loadWorkspaces();
    void saveWorkspaces() const;
    QString workspaceStatePath() const;
    int indexOfWorkspacePath(const QString &path) const;
    QString uniqueWorkspaceName(const QString &base, int ignoreIndex = -1) const;
    void refreshWorkspaceUi();
    void rebuildWorkspaceMenus();
    void showWorkspaceMenu();
    void switchWorkspace(int index, bool persist = true);
    void applyWorkspaceToTerminal();
    int addWorkspace(const QString &directory);

    // widgets
    QStackedWidget *stack;
    QPlainTextEdit *rawEdit;
    MarkdownView *renderView;
    QTextBrowser *helpView;
    ImageView *imageView;
    GraphView *graphView = nullptr;
    VaultIndex *vaultIndex = nullptr;
    QTimer *graphRefreshTimer = nullptr;
    QDockWidget *explorerDock;
    QWidget *explorerHeader;
    QComboBox *workspaceCombo;
    QToolButton *workspaceAddButton;
    QToolButton *workspaceMenuButton;
    QTreeView *dirTree;
    GitFileSystemModel *dirModel;
    QDockWidget *terminalDock;
    QWidget *terminalHeader;
    QMenu *workspacesMenu = nullptr;
    QTermWidget *terminal = nullptr;
    MarkdownHighlighter *markdownHighlighter = nullptr;

    QHash<QString, QAction*> actions;

    // state
    QString currentFile;
    bool currentFileIsImage = false;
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

    QList<Workspace> workspaces;
    int activeWorkspace = -1;
    bool updatingWorkspaceUi = false;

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
