#include "mainwindow.h"
#include "help.h"
#include "markdownhighlighter.h"
#include "markdownrenderer.h"
#include "markdownview.h"
#include "imageview.h"
#include "gitfilesystemmodel.h"
#include "graphview.h"
#include "vaultindex.h"

#include <QApplication>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTextCursor>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStatusBar>
#include <QRegularExpression>
#include <QDir>
#include <QFont>
#include <QCoreApplication>
#include <QKeySequence>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QModelIndex>
#include <QDialog>
#include <QLabel>
#include <QFile>
#include <QTextStream>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QTimer>
#include <QStandardPaths>
#include <QScreen>
#include <QColor>
#include <QFileIconProvider>
#include <QImageReader>
#include <QComboBox>
#include <QToolButton>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QEvent>
#include <QTextDocument>
#include <QTextFrame>
#include <QUrl>
#include <qtermwidget.h>

namespace {

bool hasImageSuffix(const QString &path) {
    static const QStringList suffixes{
        "png",  "jpg",  "jpeg", "jpe", "gif",  "bmp", "webp",
        "tif",  "tiff", "ico",  "svg", "svgz", "jp2", "j2k",
        "mng",  "tga",  "wbmp", "icns", "pbm", "pgm", "ppm",
        "xbm",  "xpm",  "avif", "heic"};
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

bool isImageFile(const QString &path) {
    if (!QFileInfo(path).isFile())
        return false;
    if (!hasImageSuffix(path))
        return false;
    QImageReader reader(path);
    return reader.canRead();
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    cfg.load();
    loadConfig();
    loadWorkspaces();

    // ---- Central editor / rendered view ----
    rawEdit = new QPlainTextEdit(this);
    rawEdit->setObjectName("editor");
    rawEdit->setPlainText(
        "# Welcome to SimpleEditor\n\n"
        "Edit this text in **Markdown (ASCII)** mode, then switch to\n"
        "**Markdown (Rendered)** to see it nicely formatted.\n\n"
        "```cpp\nint main() { return 0; }\n```\n");

    renderView = new MarkdownView(this);
    renderView->setObjectName("markdownView");
    renderView->viewport()->installEventFilter(this);
    helpView = new QTextBrowser(this);
    helpView->setObjectName("helpView");
    helpView->setOpenExternalLinks(true);
    imageView = new ImageView(this);
    vaultIndex = new VaultIndex(this);
    graphView = new GraphView(vaultIndex, this);
    stack = new QStackedWidget(this);
    stack->addWidget(rawEdit);
    stack->addWidget(renderView);
    stack->addWidget(helpView);
    stack->addWidget(imageView);
    stack->addWidget(graphView);
    setCentralWidget(stack);

    connect(graphView, &GraphView::fileActivated, this,
            [this](const QString &path) { openPath(path); });
    connect(renderView, &QTextBrowser::anchorClicked, this,
            &MainWindow::openLink);

    graphRefreshTimer = new QTimer(this);
    graphRefreshTimer->setSingleShot(true);
    graphRefreshTimer->setInterval(450);
    connect(graphRefreshTimer, &QTimer::timeout, this, [this]() {
        if (vaultIndex)
            vaultIndex->rebuild();
    });
    connect(vaultIndex, &VaultIndex::finished, this, [this]() {
        if (stack && stack->currentWidget() == graphView) {
            showStatus(QStringLiteral("Graph: %1 notes, %2 links")
                           .arg(vaultIndex->nodeCount())
                           .arg(vaultIndex->edgeCount()));
        }
    });
    vaultIndex->setRoot(explorerRoot);

    // ---- Explorer dock (left) ----
    explorerDock = new QDockWidget("Explorer", this);
    explorerDock->setObjectName("explorerDock");
    explorerDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    explorerDock->setFeatures(QDockWidget::DockWidgetMovable);

    // Custom rounded header with the workspace switcher; no close/float buttons.
    explorerHeader = new QWidget(explorerDock);
    explorerHeader->setObjectName("dockHeader");
    {
        auto *lay = new QHBoxLayout(explorerHeader);
        lay->setContentsMargins(8, 6, 8, 6);
        lay->setSpacing(4);

        workspaceCombo = new QComboBox(explorerHeader);
        workspaceCombo->setObjectName("workspaceCombo");
        workspaceCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        workspaceCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        workspaceCombo->setMinimumContentsLength(10);

        workspaceAddButton = new QToolButton(explorerHeader);
        workspaceAddButton->setObjectName("dockButton");
        workspaceAddButton->setText("+");
        workspaceAddButton->setToolTip("Open folder as workspace (Ctrl+Shift+O)");
        workspaceAddButton->setCursor(Qt::PointingHandCursor);

        workspaceMenuButton = new QToolButton(explorerHeader);
        workspaceMenuButton->setObjectName("dockButton");
        workspaceMenuButton->setText(QString::fromUtf8("\u2026"));
        workspaceMenuButton->setToolTip("Workspace actions");
        workspaceMenuButton->setCursor(Qt::PointingHandCursor);

        lay->addWidget(workspaceCombo, 1);
        lay->addWidget(workspaceAddButton);
        lay->addWidget(workspaceMenuButton);
    }
    explorerDock->setTitleBarWidget(explorerHeader);
    explorerHeader->setToolTip("Switch workspace");

    dirModel = new GitFileSystemModel(this);
    dirModel->setRootPath(explorerRoot);
    dirTree = new QTreeView(explorerDock);
    dirTree->setModel(dirModel);
    dirTree->setAnimated(false);
    dirTree->setSortingEnabled(true);
    // One column only: folder icon + name, or file name with extension.
    dirTree->setHeaderHidden(true);
    dirTree->setUniformRowHeights(true);
    dirTree->setRootIsDecorated(true);
    dirTree->setIndentation(16);
    dirTree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    dirTree->setSelectionMode(QAbstractItemView::SingleSelection);
    dirTree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (int c = 1; c < dirModel->columnCount(); ++c)
        dirTree->setColumnHidden(c, true);
    explorerDock->setWidget(dirTree);
    addDockWidget(Qt::LeftDockWidgetArea, explorerDock);
    explorerDock->setVisible(showExplorerOnStart);
    dirTree->setRootIndex(dirModel->index(explorerRoot));
    connect(dirModel, &GitFileSystemModel::gitStatusUpdated, this,
            [this]() {
                if (dirTree)
                    dirTree->viewport()->update();
            });
    if (gitStatusEnabled)
        dirModel->setRepository(explorerRoot);

    // ---- Terminal dock (bottom, embedded terminal widget) ----
    terminalDock = new QDockWidget("Terminal", this);
    terminalDock->setObjectName("terminalDock");
    terminalDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    terminalDock->setFeatures(QDockWidget::DockWidgetMovable);
    terminalHeader = new QWidget(terminalDock);
    terminalHeader->setObjectName("dockHeader");
    {
        auto *lay = new QHBoxLayout(terminalHeader);
        lay->setContentsMargins(12, 6, 10, 7);
        lay->setSpacing(6);
        auto *title = new QLabel("TERMINAL", terminalHeader);
        title->setObjectName("dockTitle");
        lay->addWidget(title);
        lay->addStretch(1);
    }
    terminalDock->setTitleBarWidget(terminalHeader);
    terminal = new QTermWidget(0, this);
    terminal->setTerminalSizeHint(false);
    terminal->setScrollBarPosition(QTermWidgetInterface::ScrollBarRight);
    terminalDock->setWidget(terminal);
    addDockWidget(Qt::BottomDockWidgetArea, terminalDock);
    terminalDock->setVisible(false);

    // ---- Actions ----
    setupActions();

    // ---- Menus ----
    QMenu *fileMenu = menuBar()->addMenu("File");
    fileMenu->addAction(actions["new-file"]);
    fileMenu->addAction(actions["new-folder"]);
    fileMenu->addSeparator();
    fileMenu->addAction(actions["open-file"]);
    fileMenu->addAction(actions["open-folder"]);
    workspacesMenu = fileMenu->addMenu("Workspaces");
    fileMenu->addAction(actions["save-file"]);
    fileMenu->addSeparator();
    fileMenu->addAction(actions["close-file"]);
    fileMenu->addAction(actions["close-folder"]);
    fileMenu->addSeparator();
    fileMenu->addAction(actions["quit"]);

    QMenu *viewMenu = menuBar()->addMenu("View");
    viewMenu->addAction(actions["view-raw"]);
    viewMenu->addAction(actions["view-render"]);
    viewMenu->addSeparator();
    viewMenu->addAction(actions["graph"]);
    viewMenu->addSeparator();
    viewMenu->addAction(actions["toggle-explorer"]);
    viewMenu->addAction(actions["toggle-terminal"]);

    QMenu *helpMenu = menuBar()->addMenu("Help");
    helpMenu->addAction(actions["help"]);
    helpMenu->addAction(actions["open-config"]);
    helpMenu->addAction(actions["reload-config"]);
    helpMenu->addSeparator();
    helpMenu->addAction(actions["back-to-editor"]);
    helpMenu->addSeparator();
    helpMenu->addAction(actions["about"]);

    // Double-click a file in the tree to open it.
    connect(dirTree, &QTreeView::doubleClicked, this, [this](const QModelIndex &idx) {
        QString path = dirModel->filePath(idx);
        if (QFileInfo(path).isFile())
            openPath(path);
    });

    // Right-click: create files/folders in the selected directory.
    dirTree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(dirTree, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &pos) {
        const QModelIndex idx = dirTree->indexAt(pos);
        if (idx.isValid())
            dirTree->setCurrentIndex(idx);

        QMenu menu(this);
        QAction *newFileAction = menu.addAction("New File");
        QAction *newFolderAction = menu.addAction("New Folder");
        menu.addSeparator();
        QAction *open = menu.addAction("Open");
        open->setEnabled(idx.isValid() &&
                         QFileInfo(dirModel->filePath(idx)).isFile());
        QAction *chosen = menu.exec(dirTree->viewport()->mapToGlobal(pos));
        if (chosen == newFileAction)
            newFile();
        else if (chosen == newFolderAction)
            newFolder();
        else if (chosen == open && idx.isValid())
            openPath(dirModel->filePath(idx));
    });

    connect(workspaceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
                if (!updatingWorkspaceUi && idx >= 0)
                    switchWorkspace(idx);
            });
    connect(workspaceAddButton, &QToolButton::clicked, this, &MainWindow::openFolder);
    connect(workspaceMenuButton, &QToolButton::clicked, this,
            &MainWindow::showWorkspaceMenu);

    // ---- Apply config ----
    applyConfig();
    applyBinds();
    refreshWorkspaceUi();

    if (showTerminalOnStart)
        QTimer::singleShot(250, this, &MainWindow::toggleTerminal);

    if (defaultView == "raw")
        setRawMode();
    else
        setRenderMode();

    resize(windowWidth, windowHeight);
}

MainWindow::~MainWindow() {
    // QTermWidget terminates its shell process when the widget is destroyed.
}

void MainWindow::loadConfig() {
    fontFamily = cfg.getString("font", "Consolas");
    fontSize = cfg.getInt("font-size", 12);
    bgColor = cfg.getString("background", "#ffffff");
    fgColor = cfg.getString("foreground", "#000000");
    tabWidth = cfg.getInt("tab-width", 4);
    wordWrap = cfg.getBool("word-wrap", false);
    defaultView = cfg.getString("default-view", "render").trimmed().toLower();

    terminalShell = cfg.getString("terminal-shell", QString()).trimmed();
    if (terminalShell.isEmpty())
        terminalShell = qEnvironmentVariable("SHELL");
    if (terminalShell.isEmpty())
        terminalShell = "/bin/sh";
    terminalFontFamily = cfg.getString("terminal-font", "monospace");
    terminalFontSize = cfg.getInt("terminal-font-size", 11);
    termBg = cfg.getString("terminal-background", "#1e1e1e");
    termFg = cfg.getString("terminal-foreground", "#d0d0d0");
    terminalColorScheme = cfg.getString("terminal-color-scheme", QString()).trimmed();
    terminalHistory = cfg.getInt("terminal-history", 5000);

    windowWidth = cfg.getInt("window-width", 1000);
    windowHeight = cfg.getInt("window-height", 700);
    showExplorerOnStart = cfg.getBool("show-explorer", true);
    showTerminalOnStart = cfg.getBool("show-terminal", false);
    explorerRoot = cfg.getString("explorer-root", QDir::homePath());
    if (explorerRoot.isEmpty() || explorerRoot == ".")
        explorerRoot = QDir::homePath();
    gitStatusEnabled = cfg.getBool("git-status", true);
    gitRefreshInterval = cfg.getInt("git-refresh-ms", 3000);
    if (gitRefreshInterval < 500)
        gitRefreshInterval = 500;

    // ---- UI theme ----
    uiThemeSetting = cfg.getString("ui-theme", QString()).trimmed().toLower();
    uiQssFile = cfg.getString("ui-qss-file", QString()).trimmed();
    uiFontFamily = cfg.getString("ui-font", QString()).trimmed();
    if (uiFontFamily.isEmpty())
        uiFontFamily = "sans-serif";
    uiFontSize = cfg.getInt("ui-font-size", 13);
    if (uiFontSize < 8)
        uiFontSize = 8;
    uiRadius = cfg.getInt("ui-radius", 10);
    if (uiRadius < 0)
        uiRadius = 0;
    uiBgSetting = cfg.getString("ui-background", QString()).trimmed();
    uiFgSetting = cfg.getString("ui-foreground", QString()).trimmed();
    uiPanelSetting = cfg.getString("ui-panel", QString()).trimmed();
    uiBorderSetting = cfg.getString("ui-border", QString()).trimmed();
    uiAccentSetting = cfg.getString("ui-accent", QString()).trimmed();

    // ---- Markdown renderer ----
    markdownFontFamily = cfg.getString("markdown-font", "sans-serif");
    markdownFontSize = cfg.getInt("markdown-font-size", 15);
    if (markdownFontSize < 8)
        markdownFontSize = 8;
    markdownMaxWidth = cfg.getInt("markdown-max-width", 820);
    if (markdownMaxWidth < 320)
        markdownMaxWidth = 320;
    markdownCssFile = cfg.getString("markdown-css-file", QString()).trimmed();
    markdownLineHeight = cfg.getDouble("markdown-line-height", 1.65);
    if (markdownLineHeight < 1.0 || markdownLineHeight > 3.0)
        markdownLineHeight = 1.65;
    markdownPadding = cfg.getInt("markdown-padding", 28);
    if (markdownPadding < 0)
        markdownPadding = 0;
    markdownH1Scale = cfg.getDouble("markdown-h1-scale", 1.75);
    markdownH2Scale = cfg.getDouble("markdown-h2-scale", 1.4);
    markdownH3Scale = cfg.getDouble("markdown-h3-scale", 1.18);
    markdownBgSetting = cfg.getString("markdown-background", QString()).trimmed();
    markdownFgSetting = cfg.getString("markdown-foreground", QString()).trimmed();
    markdownLinkSetting = cfg.getString("markdown-link", QString()).trimmed();
    markdownHighlight = cfg.getBool("markdown-highlight", true);
}

void MainWindow::applyConfig() {
    resolveTheme();
    applyUiStyle();

    QFont editorFont(fontFamily, fontSize);
    rawEdit->setFont(editorFont);

    if (!markdownHighlighter)
        markdownHighlighter = new MarkdownHighlighter(rawEdit->document());
    MarkdownHighlightColors hc;
    hc.heading = hlHeading;
    hc.code = hlCode;
    hc.link = hlLink;
    hc.quote = hlQuote;
    hc.list = hlList;
    hc.marker = hlMarker;
    hc.codeBackground = mdCode;
    markdownHighlighter->setHighlightingEnabled(markdownHighlight);
    markdownHighlighter->setColors(hc);

    rawEdit->setTabStopDistance(rawEdit->fontMetrics().horizontalAdvance(' ') * tabWidth);
    rawEdit->setLineWrapMode(wordWrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);

    if (imageView)
        imageView->setBackgroundColor(mdBg);
    if (graphView) {
        const QColor mdMuted =
            mdBg.lightness() < 128 ? mdFg.darker(135) : mdFg.lighter(155);
        graphView->setTheme(mdBg, mdFg, mdMuted, mdAccent, mdBorder, mdPanel);
    }

    if (terminal) {
        terminal->setTerminalFont(QFont(terminalFontFamily, terminalFontSize));
        terminal->setHistorySize(terminalHistory);
        applyTerminalTheme();
    }
}

void MainWindow::resolveTheme() {
    QString theme = uiThemeSetting;
    bool dark;
    if (theme == "light") {
        dark = false;
    } else if (theme == "auto") {
        dark = QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
    } else if (theme == "dark") {
        dark = true;
    } else if (theme.isEmpty()) {
        // No explicit theme (e.g. a config written before themes existed):
        // derive it from the editor background so old light configs stay light.
        dark = QColor(bgColor).lightness() < 128;
    } else {
        // Unknown value: fall back to the dark palette.
        dark = true;
    }
    uiTheme = dark ? "dark" : "light";

    if (dark) {
        uiBg       = QColor("#16181d");
        uiFg       = QColor("#d7dae0");
        uiPanel    = QColor("#1c1f26");
        uiPanelAlt = QColor("#232733");
        uiBorder   = QColor("#2e333d");
        uiAccent   = QColor("#4c8dff");
        uiMuted    = QColor("#8b93a1");
    } else {
        uiBg       = QColor("#f4f6f8");
        uiFg       = QColor("#1f2328");
        uiPanel    = QColor("#ffffff");
        uiPanelAlt = QColor("#eef1f4");
        uiBorder   = QColor("#d7dce1");
        uiAccent   = QColor("#2f6feb");
        uiMuted    = QColor("#6b7280");
    }

    auto applyColor = [](QColor &dst, const QString &value) {
        if (value.isEmpty())
            return;
        QColor c(value);
        if (c.isValid())
            dst = c;
    };
    applyColor(uiBg, uiBgSetting);
    applyColor(uiFg, uiFgSetting);
    applyColor(uiPanel, uiPanelSetting);
    applyColor(uiBorder, uiBorderSetting);
    applyColor(uiAccent, uiAccentSetting);

    // Derived colours.
    uiPanelAlt = dark ? uiPanel.lighter(114) : uiPanel.darker(104);
    uiSelection = QColor(uiAccent);
    uiSelection.setAlphaF(dark ? 0.30 : 0.18);
    uiAccentFg = (uiAccent.lightness() > 150) ? QColor("#111318") : QColor("#ffffff");

    // Markdown document palette: theme by default, editor colours as the
    // fallback, individual keys may override.
    auto validOr = [](const QString &value, const QColor &fallback) {
        QColor c(value);
        return c.isValid() ? c : fallback;
    };
    mdBg     = validOr(markdownBgSetting, QColor(bgColor));
    mdFg     = validOr(markdownFgSetting, QColor(fgColor));
    mdBorder = dark ? uiBorder : QColor("#d0d7de");
    mdPanel  = dark ? mdBg.lighter(112) : mdBg.darker(104);
    mdCode   = dark ? mdBg.lighter(118) : QColor("#f6f8fa");
    mdAccent = validOr(markdownLinkSetting, uiAccent);

    // Raw Markdown syntax highlighting. Individual colours may be overridden;
    // otherwise they are derived from the active theme so the editor stays
    // readable in both light and dark mode.
    auto hlColor = [this, &validOr](const char *key, const QColor &fallback) {
        return validOr(cfg.getString(key, QString()).trimmed(), fallback);
    };
    hlHeading = hlColor("markdown-highlight-heading",
                        dark ? uiAccent.lighter(118) : uiAccent.darker(110));
    hlLink    = hlColor("markdown-highlight-link", hlHeading);
    hlCode    = hlColor("markdown-highlight-code",
                        dark ? QColor("#e5c07b") : QColor("#a0430a"));
    hlQuote   = hlColor("markdown-highlight-quote", uiMuted);
    hlList    = hlColor("markdown-highlight-list", hlHeading);
    hlMarker  = uiMuted;

    if (dirModel) {
        dirModel->setThemeDark(dark);
        dirModel->setRefreshInterval(gitRefreshInterval);
        if (!gitStatusEnabled)
            dirModel->setRepository(QString());
        else if (dirModel->repositoryRoot().isEmpty())
            dirModel->setRepository(explorerRoot);
    }
}

QString MainWindow::uiStyleSheet() const {
    QString qss;
    const QString custom = uiQssFile;
    if (!custom.isEmpty()) {
        QFile f(custom);
        if (!f.open(QFile::ReadOnly | QFile::Text)) {
            // Relative paths are resolved next to the active config file.
            QString base = QFileInfo(cfg.filePath()).absolutePath();
            QFile alt(QDir(base).filePath(custom));
            if (alt.open(QFile::ReadOnly | QFile::Text)) {
                qss = QString::fromUtf8(alt.readAll());
            }
        } else {
            qss = QString::fromUtf8(f.readAll());
        }
    }
    if (qss.isEmpty()) {
        QFile f(":/style.qss");
        if (f.open(QFile::ReadOnly | QFile::Text))
            qss = QString::fromUtf8(f.readAll());
    }

    auto color = [](const QColor &c) {
        if (c.alphaF() < 0.999)
            return QString("rgba(%1,%2,%3,%4)")
                .arg(c.red()).arg(c.green()).arg(c.blue())
                .arg(QString::number(c.alphaF(), 'f', 2));
        return c.name();
    };

    qss.replace("@bg@", color(uiBg));
    qss.replace("@fg@", color(uiFg));
    qss.replace("@panel@", color(uiPanel));
    qss.replace("@panel_alt@", color(uiPanelAlt));
    qss.replace("@border@", color(uiBorder));
    qss.replace("@accent@", color(uiAccent));
    qss.replace("@accent_fg@", color(uiAccentFg));
    qss.replace("@selection@", color(uiSelection));
    qss.replace("@muted@", color(uiMuted));
    qss.replace("@radius@", QString::number(uiRadius));
    // Inner radii concentric with the padded containers that use them:
    // menu padding is 6px, combo popup padding is 4px.
    qss.replace("@radius_menu_item@", QString::number(qMax(0, uiRadius - 6)));
    qss.replace("@radius_combo_item@", QString::number(qMax(0, uiRadius - 4)));
    qss.replace("@ui_font@", uiFontFamily);
    qss.replace("@ui_font_size@", QString::number(uiFontSize));
    qss.replace("@editor_bg@", QColor(bgColor).name());
    qss.replace("@editor_fg@", QColor(fgColor).name());
    qss.replace("@editor_font@", fontFamily);
    qss.replace("@editor_font_size@", QString::number(fontSize));
    qss.replace("@md_bg@", color(mdBg));
    qss.replace("@md_fg@", color(mdFg));
    return qss;
}

void MainWindow::applyUiStyle() {
    qApp->setStyleSheet(uiStyleSheet());
    QPalette pal = qApp->palette();
    pal.setColor(QPalette::Window, uiBg);
    pal.setColor(QPalette::WindowText, uiFg);
    pal.setColor(QPalette::Base, uiPanel);
    pal.setColor(QPalette::Text, uiFg);
    pal.setColor(QPalette::Button, uiPanel);
    pal.setColor(QPalette::ButtonText, uiFg);
    pal.setColor(QPalette::Highlight, uiAccent);
    pal.setColor(QPalette::HighlightedText, uiAccentFg);
    pal.setColor(QPalette::ToolTipBase, uiPanel);
    pal.setColor(QPalette::ToolTipText, uiFg);
    qApp->setPalette(pal);
}

void MainWindow::setupActions() {
    auto add = [this](const QString &name, const QString &text,
                      void (MainWindow::*slot)()) {
        QAction *a = new QAction(text, this);
        connect(a, &QAction::triggered, this, slot);
        actions.insert(name, a);
    };

    add("new-file", "New File", &MainWindow::newFile);
    add("new-folder", "New Folder", &MainWindow::newFolder);
    add("open-file", "Open File", &MainWindow::openFile);
    add("open-folder", "Open Folder as Workspace...", &MainWindow::openFolder);
    add("workspace-rename", "Rename Workspace...", &MainWindow::renameWorkspace);
    add("workspace-remove", "Remove Workspace", &MainWindow::removeWorkspace);
    add("workspace-next", "Next Workspace", &MainWindow::nextWorkspace);
    add("workspace-prev", "Previous Workspace", &MainWindow::previousWorkspace);
    add("save-file", "Save", &MainWindow::saveFile);
    add("close-file", "Close File", &MainWindow::closeFile);
    add("close-folder", "Close Folder", &MainWindow::closeFolder);
    add("toggle-explorer", "Explorer", &MainWindow::toggleExplorer);
    add("toggle-terminal", "Terminal", &MainWindow::toggleTerminal);
    add("view-raw", "Markdown (ASCII)", &MainWindow::setRawMode);
    add("view-render", "Markdown (Rendered)", &MainWindow::setRenderMode);
    add("graph", "Graph View", &MainWindow::showGraph);
    add("reload-config", "Reload Config", &MainWindow::reloadConfig);
    add("open-config", "Open Config File", &MainWindow::openConfigFile);
    add("help", "Documentation", &MainWindow::showHelp);
    add("back-to-editor", "Back to Editor", &MainWindow::backToEditor);
    add("about", "About", &MainWindow::showAbout);

    QAction *quit = new QAction("Quit", this);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    actions.insert("quit", quit);

    actions["view-raw"]->setCheckable(true);
    actions["view-render"]->setCheckable(true);
}

void MainWindow::applyBinds() {
    // Built-in defaults, used when the config does not bind an action.
    QHash<QString, QList<QKeySequence>> bindMap;
    auto def = [&bindMap](const QString &action, const QString &keys) {
        bindMap[action] << QKeySequence(keys);
    };
    def("new-file", "Ctrl+N");
    def("new-folder", "Ctrl+Shift+N");
    def("open-file", "Ctrl+O");
    def("open-folder", "Ctrl+Shift+O");
    def("save-file", "Ctrl+S");
    def("close-file", "Ctrl+W");
    def("close-folder", "Ctrl+Shift+W");
    def("quit", "Ctrl+Q");
    def("toggle-explorer", "Ctrl+Shift+E");
    def("toggle-terminal", "Ctrl+Shift+T");
    def("workspace-next", "Ctrl+PgDown");
    def("workspace-prev", "Ctrl+PgUp");
    def("view-raw", "Ctrl+1");
    def("view-render", "Ctrl+2");
    def("graph", "Ctrl+G");
    def("reload-config", "F5");
    def("help", "F1");
    def("back-to-editor", "Esc");

    // User binds override the defaults per action.
    QHash<QString, QList<QKeySequence>> userBinds;
    const QList<Bind> list = cfg.binds();
    for (const Bind &b : list) {
        // Accept both Qt's native "PgDown/PgUp" and the common
        // "PageDown/PageUp" spelling in config files.
        QString keys = b.keys;
        keys.replace("Page_Down", "PgDown", Qt::CaseInsensitive);
        keys.replace("Page_Up", "PgUp", Qt::CaseInsensitive);
        keys.replace("PageDown", "PgDown", Qt::CaseInsensitive);
        keys.replace("PageUp", "PgUp", Qt::CaseInsensitive);
        QKeySequence seq(keys);
        if (!seq.isEmpty() && seq[0].key() != Qt::Key_unknown)
            userBinds[b.action] << seq;
    }
    for (auto it = userBinds.constBegin(); it != userBinds.constEnd(); ++it)
        bindMap[it.key()] = it.value();

    for (auto it = bindMap.constBegin(); it != bindMap.constEnd(); ++it) {
        if (actions.contains(it.key()))
            actions[it.key()]->setShortcuts(it.value());
    }
}

void MainWindow::openFile() {
    QString file = QFileDialog::getOpenFileName(this, "Open File",
                                                 QDir::homePath(), "All Files (*)");
    if (!file.isEmpty())
        openPath(file);
}

QString MainWindow::selectedDirectory() const {
    if (!dirTree || !dirModel)
        return explorerRoot;
    const QModelIndex idx = dirTree->currentIndex();
    if (!idx.isValid())
        return explorerRoot;
    const QString path = dirModel->filePath(idx);
    const QFileInfo info(path);
    if (info.isDir())
        return info.absoluteFilePath();
    if (info.isFile())
        return info.absolutePath();
    return explorerRoot;
}

void MainWindow::createFileIn(const QString &dir) {
    bool ok = false;
    QString name = QInputDialog::getText(this, "New File", "File name:",
                                         QLineEdit::Normal, QString(), &ok);
    name = name.trimmed();
    if (!ok || name.isEmpty())
        return;
    if (name.contains('/') || name.contains('\\')) {
        showStatus("File name must not contain path separators");
        return;
    }

    const QString path = QDir(dir).filePath(name);
    if (QFileInfo::exists(path)) {
        showStatus("Already exists: " + path);
        return;
    }
    QFile f(path);
    if (!f.open(QFile::WriteOnly | QFile::Text)) {
        showStatus("Cannot create: " + path);
        return;
    }
    f.close();
    showStatus("Created: " + path);
    if (dirModel)
        dirModel->refresh();
    scheduleGraphRefresh();
    QTimer::singleShot(200, this, [this, path]() {
        const QModelIndex idx = dirModel->index(path);
        if (idx.isValid()) {
            dirTree->setCurrentIndex(idx);
            dirTree->scrollTo(idx);
        }
    });
}

void MainWindow::createFolderIn(const QString &dir) {
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Folder", "Folder name:",
                                         QLineEdit::Normal, QString(), &ok);
    name = name.trimmed();
    if (!ok || name.isEmpty())
        return;
    if (name.contains('/') || name.contains('\\')) {
        showStatus("Folder name must not contain path separators");
        return;
    }

    const QString path = QDir(dir).filePath(name);
    if (QFileInfo::exists(path)) {
        showStatus("Already exists: " + path);
        return;
    }
    if (!QDir().mkpath(path)) {
        showStatus("Cannot create: " + path);
        return;
    }
    showStatus("Created: " + path);
    if (dirModel)
        dirModel->refresh();
    scheduleGraphRefresh();
    QTimer::singleShot(200, this, [this, path]() {
        const QModelIndex idx = dirModel->index(path);
        if (idx.isValid()) {
            dirTree->setCurrentIndex(idx);
            dirTree->scrollTo(idx);
        }
    });
}

void MainWindow::newFile() {
    createFileIn(selectedDirectory());
}

void MainWindow::newFolder() {
    createFolderIn(selectedDirectory());
}

void MainWindow::openPath(const QString &path) {
    if (isImageFile(path) || hasImageSuffix(path)) {
        openImage(path);
        return;
    }

    QFile f(path);
    if (!f.open(QFile::ReadOnly | QFile::Text)) {
        showStatus("Cannot open: " + path);
        return;
    }
    QTextStream in(&f);
    rawEdit->setPlainText(in.readAll());
    f.close();

    currentFile = path;
    currentFileIsImage = false;
    if (actions.contains("save-file"))
        actions["save-file"]->setEnabled(true);
    setWindowTitle(QFileInfo(path).fileName() + " — SimpleEditor");
    if (graphView) {
        const QString absPath = QFileInfo(path).absoluteFilePath();
        graphView->setCurrentFile(absPath);
        if (vaultIndex && VaultIndex::isMarkdownPath(path) &&
            !vaultIndex->root().isEmpty() &&
            vaultIndex->nodeForPath(absPath) < 0) {
            const QString rel = QDir(vaultIndex->root()).relativeFilePath(absPath);
            if (!rel.startsWith(".."))
                scheduleGraphRefresh();
        }
    }
    setRenderMode();
    showStatus("Opened: " + path);
}

bool MainWindow::openImage(const QString &path) {
    QString error;
    if (!imageView->loadImage(path, &error)) {
        showStatus(error);
        return false;
    }
    currentFile = path;
    currentFileIsImage = true;
    if (graphView)
        graphView->setCurrentFile(QFileInfo(path).absoluteFilePath());
    if (actions.contains("save-file"))
        actions["save-file"]->setEnabled(false);
    if (actions.contains("view-raw"))
        actions["view-raw"]->setChecked(false);
    if (actions.contains("view-render"))
        actions["view-render"]->setChecked(false);
    setWindowTitle(QFileInfo(path).fileName() + " — SimpleEditor");
    stack->setCurrentWidget(imageView);
    const QSize size = imageView->imageSize();
    showStatus(QString("Image: %1 — %2×%3")
                   .arg(path)
                   .arg(size.width())
                   .arg(size.height()));
    return true;
}

void MainWindow::saveFile() {
    if (currentFileIsImage) {
        showStatus("Image preview is read-only");
        return;
    }
    if (currentFile.isEmpty()) {
        QString file = QFileDialog::getSaveFileName(this, "Save File",
                                                     QDir::homePath(), "All Files (*)");
        if (file.isEmpty())
            return;
        currentFile = file;
    }
    QFile f(currentFile);
    if (!f.open(QFile::WriteOnly | QFile::Text)) {
        showStatus("Cannot save: " + currentFile);
        return;
    }
    QTextStream out(&f);
    out << rawEdit->toPlainText();
    f.close();
    if (dirModel)
        dirModel->refresh();
    scheduleGraphRefresh();
    showStatus("Saved: " + currentFile);
}

void MainWindow::closeFile() {
    currentFile.clear();
    currentFileIsImage = false;
    if (graphView)
        graphView->setCurrentFile(QString());
    rawEdit->clear();
    renderView->clear();
    imageView->clear();
    if (actions.contains("save-file"))
        actions["save-file"]->setEnabled(true);
    if (stack->currentWidget() == imageView)
        stack->setCurrentWidget(rawEdit);
    setWindowTitle("SimpleEditor");
    showStatus("File closed");
}

void MainWindow::openFolder() {
    QString start = explorerRoot;
    if (!QFileInfo(start).isDir())
        start = QDir::homePath();
    const QString dir = QFileDialog::getExistingDirectory(
        this, "Open Folder as Workspace", start);
    if (dir.isEmpty())
        return;
    addWorkspace(dir);
}

void MainWindow::closeFolder() {
    explorerDock->setVisible(false);
    dirModel->setRepository(QString());
    showStatus("Explorer hidden");
}

void MainWindow::toggleExplorer() {
    bool willShow = !explorerDock->isVisible();
    explorerDock->setVisible(willShow);
    if (willShow) {
        dirModel->setRootPath(explorerRoot);
        dirTree->setRootIndex(dirModel->index(explorerRoot));
        if (gitStatusEnabled)
            dirModel->setRepository(explorerRoot);
    }
}

// ------------------------------------------------------------ workspaces ----

QString MainWindow::workspaceStatePath() const {
    QString base;
    if (!cfg.filePath().isEmpty())
        base = QFileInfo(cfg.filePath()).absolutePath();
    if (base.isEmpty())
        base = QDir::homePath() + "/.config/simpleeditor";
    return QDir(base).filePath("workspaces.json");
}

void MainWindow::loadWorkspaces() {
    workspaces.clear();
    activeWorkspace = -1;

    QFile f(workspaceStatePath());
    if (f.open(QIODevice::ReadOnly)) {
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject root = doc.object();
            const QJsonArray arr = root.value("workspaces").toArray();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                QString path = o.value("path").toString().trimmed();
                if (path.isEmpty())
                    continue;
                path = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
                QString name = o.value("name").toString().trimmed();
                if (name.isEmpty()) {
                    name = QFileInfo(path).fileName();
                    if (name.isEmpty())
                        name = path;
                }
                workspaces.append({name, path});
            }
            activeWorkspace = root.value("active").toInt(-1);
        }
    }

    if (workspaces.isEmpty()) {
        QString path = explorerRoot;
        if (path.isEmpty())
            path = QDir::homePath();
        path = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
        QString name = (path == QDir::homePath())
                           ? QString("Home")
                           : QFileInfo(path).fileName();
        if (name.isEmpty())
            name = path;
        workspaces.append({name, path});
        activeWorkspace = 0;
        saveWorkspaces();
    } else if (activeWorkspace < 0 || activeWorkspace >= workspaces.size()) {
        activeWorkspace = 0;
    }

    // If the remembered workspace no longer exists, prefer one that does.
    if (!QFileInfo(workspaces.at(activeWorkspace).path).isDir()) {
        for (int i = 0; i < workspaces.size(); ++i) {
            if (QFileInfo(workspaces.at(i).path).isDir()) {
                activeWorkspace = i;
                break;
            }
        }
    }
    explorerRoot = workspaces.at(activeWorkspace).path;
}

void MainWindow::saveWorkspaces() const {
    QJsonArray arr;
    for (const Workspace &ws : workspaces) {
        QJsonObject o;
        o.insert("name", ws.name);
        o.insert("path", ws.path);
        arr.append(o);
    }
    QJsonObject root;
    root.insert("active", activeWorkspace);
    root.insert("workspaces", arr);

    const QString file = workspaceStatePath();
    QDir().mkpath(QFileInfo(file).absolutePath());
    QSaveFile f(file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.commit();
    }
}

int MainWindow::indexOfWorkspacePath(const QString &path) const {
    const QString clean = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    for (int i = 0; i < workspaces.size(); ++i) {
        if (workspaces.at(i).path == clean)
            return i;
    }
    return -1;
}

QString MainWindow::uniqueWorkspaceName(const QString &base,
                                        int ignoreIndex) const {
    QString root = base.trimmed();
    if (root.isEmpty())
        root = "Workspace";
    QString candidate = root;
    int n = 2;
    for (;;) {
        bool taken = false;
        for (int i = 0; i < workspaces.size(); ++i) {
            if (i != ignoreIndex && workspaces.at(i).name == candidate) {
                taken = true;
                break;
            }
        }
        if (!taken)
            return candidate;
        candidate = QString("%1 (%2)").arg(root).arg(n++);
    }
}

int MainWindow::addWorkspace(const QString &directory) {
    QString path = directory.trimmed();
    if (path.isEmpty())
        return -1;
    path = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    if (!QFileInfo(path).isDir()) {
        showStatus("Folder not found: " + path);
        return -1;
    }

    const int existing = indexOfWorkspacePath(path);
    if (existing >= 0) {
        switchWorkspace(existing);
        return existing;
    }

    QString baseName = QFileInfo(path).fileName();
    if (baseName.isEmpty())
        baseName = path;
    workspaces.append({uniqueWorkspaceName(baseName), path});
    const int idx = workspaces.size() - 1;
    refreshWorkspaceUi();
    switchWorkspace(idx);
    return idx;
}

void MainWindow::switchWorkspace(int index, bool persist) {
    if (index < 0 || index >= workspaces.size())
        return;

    activeWorkspace = index;
    const Workspace ws = workspaces.at(index);
    explorerRoot = ws.path;
    const bool exists = QFileInfo(ws.path).isDir();

    updatingWorkspaceUi = true;
    if (workspaceCombo) {
        if (index < workspaceCombo->count())
            workspaceCombo->setCurrentIndex(index);
        workspaceCombo->setToolTip(ws.name + "\n" + ws.path);
    }
    updatingWorkspaceUi = false;

    if (graphRefreshTimer)
        graphRefreshTimer->stop();
    if (vaultIndex)
        vaultIndex->setRoot(ws.path);

    if (dirModel) {
        dirModel->setRootPath(ws.path);
        if (dirTree)
            dirTree->setRootIndex(dirModel->index(ws.path));
        if (gitStatusEnabled)
            dirModel->setRepository(ws.path);
        else
            dirModel->setRepository(QString());
        if (explorerDock)
            explorerDock->setVisible(true);
    }
    applyWorkspaceToTerminal();
    rebuildWorkspaceMenus();
    if (persist)
        saveWorkspaces();

    if (!exists)
        showStatus("Workspace folder not found: " + ws.path);
    else
        showStatus("Workspace: " + ws.name + " — " + ws.path);
}

void MainWindow::applyWorkspaceToTerminal() {
    if (!terminal || !terminalStarted)
        return;
    if (terminal->getShellPID() > 0 &&
        terminal->getForegroundProcessId() == terminal->getShellPID()) {
        if (QFileInfo(explorerRoot).isDir())
            terminal->changeDir(explorerRoot);
    }
}

void MainWindow::refreshWorkspaceUi() {
    if (!workspaceCombo)
        return;
    updatingWorkspaceUi = true;
    workspaceCombo->clear();
    for (int i = 0; i < workspaces.size(); ++i) {
        const Workspace &ws = workspaces.at(i);
        workspaceCombo->addItem(ws.name, ws.path);
        workspaceCombo->setItemData(i, ws.path, Qt::ToolTipRole);
    }
    if (activeWorkspace >= 0 && activeWorkspace < workspaces.size()) {
        workspaceCombo->setCurrentIndex(activeWorkspace);
        const Workspace &ws = workspaces.at(activeWorkspace);
        workspaceCombo->setToolTip(ws.name + "\n" + ws.path);
    }
    updatingWorkspaceUi = false;
    rebuildWorkspaceMenus();
}

void MainWindow::rebuildWorkspaceMenus() {
    if (!workspacesMenu)
        return;
    workspacesMenu->clear();
    for (int i = 0; i < workspaces.size(); ++i) {
        const Workspace &ws = workspaces.at(i);
        QAction *a = workspacesMenu->addAction(ws.name);
        a->setCheckable(true);
        a->setChecked(i == activeWorkspace);
        a->setToolTip(ws.path);
        connect(a, &QAction::triggered, this, [this, i]() {
            switchWorkspace(i);
        });
    }
    workspacesMenu->addSeparator();
    if (actions.contains("open-folder"))
        workspacesMenu->addAction(actions["open-folder"]);
    if (actions.contains("workspace-rename"))
        workspacesMenu->addAction(actions["workspace-rename"]);
    if (actions.contains("workspace-remove"))
        workspacesMenu->addAction(actions["workspace-remove"]);
    workspacesMenu->addSeparator();
    if (actions.contains("workspace-next"))
        workspacesMenu->addAction(actions["workspace-next"]);
    if (actions.contains("workspace-prev"))
        workspacesMenu->addAction(actions["workspace-prev"]);
}

void MainWindow::showWorkspaceMenu() {
    if (!workspaceMenuButton)
        return;
    QMenu menu(this);
    for (int i = 0; i < workspaces.size(); ++i) {
        const Workspace &ws = workspaces.at(i);
        QAction *a = menu.addAction(ws.name);
        a->setCheckable(true);
        a->setChecked(i == activeWorkspace);
        a->setToolTip(ws.path);
        connect(a, &QAction::triggered, this, [this, i]() {
            switchWorkspace(i);
        });
    }
    menu.addSeparator();
    if (actions.contains("open-folder"))
        menu.addAction(actions["open-folder"]);
    if (actions.contains("workspace-rename"))
        menu.addAction(actions["workspace-rename"]);
    if (actions.contains("workspace-remove"))
        menu.addAction(actions["workspace-remove"]);
    menu.addSeparator();
    if (actions.contains("workspace-next"))
        menu.addAction(actions["workspace-next"]);
    if (actions.contains("workspace-prev"))
        menu.addAction(actions["workspace-prev"]);
    menu.exec(workspaceMenuButton->mapToGlobal(
        QPoint(0, workspaceMenuButton->height() + 2)));
}

void MainWindow::renameWorkspace() {
    if (activeWorkspace < 0 || activeWorkspace >= workspaces.size())
        return;
    bool ok = false;
    QString name = QInputDialog::getText(
        this, "Rename Workspace", "Workspace name:", QLineEdit::Normal,
        workspaces.at(activeWorkspace).name, &ok);
    name = name.trimmed();
    if (!ok || name.isEmpty())
        return;
    if (name == workspaces.at(activeWorkspace).name)
        return;
    workspaces[activeWorkspace].name = uniqueWorkspaceName(name, activeWorkspace);
    saveWorkspaces();
    refreshWorkspaceUi();
    showStatus("Workspace renamed: " + workspaces.at(activeWorkspace).name);
}

void MainWindow::nextWorkspace() {
    if (workspaces.size() < 2)
        return;
    switchWorkspace((activeWorkspace + 1) % workspaces.size());
}

void MainWindow::previousWorkspace() {
    if (workspaces.size() < 2)
        return;
    switchWorkspace((activeWorkspace - 1 + workspaces.size()) % workspaces.size());
}

void MainWindow::removeWorkspace() {
    if (activeWorkspace < 0 || activeWorkspace >= workspaces.size())
        return;
    const QString removed = workspaces.at(activeWorkspace).name;
    workspaces.removeAt(activeWorkspace);
    if (workspaces.isEmpty()) {
        workspaces.append({"Home", QDir::homePath()});
        activeWorkspace = 0;
    } else {
        activeWorkspace = qMin(activeWorkspace, workspaces.size() - 1);
    }
    refreshWorkspaceUi();
    switchWorkspace(activeWorkspace, true);
    showStatus("Workspace removed: " + removed);
}

void MainWindow::toggleTerminal() {
    bool willShow = !terminalDock->isVisible();
    terminalDock->setVisible(willShow);
    if (willShow) {
        ensureTerminalStarted();
        terminal->setFocus();
        showStatus("Terminal");
    } else {
        showStatus("Terminal hidden");
    }
}

void MainWindow::setRawMode() {
    if (actions.contains("view-raw")) actions["view-raw"]->setChecked(true);
    if (actions.contains("view-render")) actions["view-render"]->setChecked(false);
    stack->setCurrentIndex(0);
    rawEdit->setFocus();
}

void MainWindow::setRenderMode() {
    renderMarkdown();
    if (actions.contains("view-raw")) actions["view-raw"]->setChecked(false);
    if (actions.contains("view-render")) actions["view-render"]->setChecked(true);
    stack->setCurrentIndex(1);
}

void MainWindow::showHelp() {
    // Shown as a page inside the main window. A separate dialog is unreliable
    // under Wayland: compositors place top-level dialogs relative to the parent,
    // which may be tiled near a screen edge and push the dialog half off-screen.
    HelpColors hc;
    hc.background = mdBg.name();
    hc.foreground = mdFg.name();
    hc.panel = mdPanel.name();
    hc.border = mdBorder.name();
    hc.code = mdCode.name();
    hc.accent = mdAccent.name();
    helpView->setHtml(helpHtml(hc));
    helpView->moveCursor(QTextCursor::Start);
    stack->setCurrentWidget(helpView);
    if (actions.contains("view-raw")) actions["view-raw"]->setChecked(false);
    if (actions.contains("view-render")) actions["view-render"]->setChecked(false);
    showStatus("Documentation — press Esc or Ctrl+1/Ctrl+2 to return to the editor");
}

void MainWindow::backToEditor() {
    if (currentFileIsImage && imageView->hasImage()) {
        stack->setCurrentWidget(imageView);
        if (actions.contains("view-raw"))
            actions["view-raw"]->setChecked(false);
        if (actions.contains("view-render"))
            actions["view-render"]->setChecked(false);
        showStatus("Image: " + currentFile);
        return;
    }
    setRenderMode();
}

void MainWindow::openConfigFile() {
    if (cfg.filePath().isEmpty()) {
        QMessageBox::information(this, "Config",
                                 "No config file found. A default one will be created "
                                 "on the next launch if possible.");
        return;
    }
    openPath(cfg.filePath());
}

void MainWindow::reloadConfig() {
    const QString activeRoot =
        (activeWorkspace >= 0 && activeWorkspace < workspaces.size())
            ? workspaces.at(activeWorkspace).path
            : explorerRoot;
    cfg.load();
    loadConfig();
    if (!activeRoot.isEmpty())
        explorerRoot = activeRoot;
    applyConfig();
    applyBinds();
    refreshWorkspaceUi();

    dirModel->setRootPath(explorerRoot);
    dirTree->setRootIndex(dirModel->index(explorerRoot));
    if (gitStatusEnabled)
        dirModel->setRepository(explorerRoot);
    else
        dirModel->setRepository(QString());

    if (imageView)
        imageView->setBackgroundColor(mdBg);
    if (graphView && stack->currentWidget() == graphView) {
        // Keep the graph page open across config reloads.
    } else if (currentFileIsImage && imageView->hasImage()) {
        if (stack->currentWidget() == helpView)
            stack->setCurrentWidget(helpView);
        else
            stack->setCurrentWidget(imageView);
    } else if (defaultView == "raw") {
        setRawMode();
    } else {
        setRenderMode();
    }

    showStatus("Config reloaded: " + cfg.filePath());
}

void MainWindow::showAbout() {
    QMessageBox::about(this, "About SimpleEditor",
                       "<h3>SimpleEditor " + QApplication::applicationVersion() + "</h3>"
                       "<p>A lightweight, fully configurable Qt6 Markdown/code editor.</p>"
                       "<p>Configuration: <code>" + cfg.filePath() + "</code></p>");
}

void MainWindow::showStatus(const QString &msg) {
    statusBar()->showMessage(msg, 4000);
}

void MainWindow::ensureTerminalStarted() {
    if (!terminal || terminalStarted)
        return;

    terminal->setShellProgram(terminalShell);
    terminal->setWorkingDirectory(terminalWorkingDirectory());
    terminal->setArgs(QStringList());

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("TERM", "xterm-256color");
    env.insert("COLORTERM", "truecolor");
    terminal->setEnvironment(env.toStringList());

    terminal->startShellProgram();
    terminalStarted = true;
}

void MainWindow::applyTerminalTheme() {
    if (!terminal)
        return;

    if (!terminalColorScheme.isEmpty()) {
        // Built-in scheme name or a path to a .colorscheme file.
        terminal->setColorScheme(terminalColorScheme);
    } else {
        QColor bg(termBg);
        QColor fg(termFg);
        if (!bg.isValid()) bg = QColor("#1e1e1e");
        if (!fg.isValid()) fg = QColor("#d0d0d0");

        const QString path = terminalSchemePath();
        QFile file(path);
        if (file.open(QFile::WriteOnly | QFile::Truncate | QFile::Text)) {
            auto rgb = [](const QColor &c) {
                return QString("%1,%2,%3").arg(c.red()).arg(c.green()).arg(c.blue());
            };
            // Standard Tango-like 16-colour palette.
            static const char *palette[16] = {
                "#2e3436", "#cc0000", "#4e9a06", "#c4a000",
                "#3465a4", "#75507b", "#06989a", "#d3d7cf",
                "#555753", "#ef2929", "#8ae234", "#fce94f",
                "#729fcf", "#ad7fa8", "#34e2e2", "#eeeeec"
            };
            QTextStream out(&file);
            out << "[Background]\nColor=" << rgb(bg) << "\n\n";
            out << "[BackgroundIntense]\nColor=" << rgb(bg) << "\n\n";
            out << "[BackgroundFaint]\nColor=" << rgb(bg) << "\n\n";
            out << "[Foreground]\nColor=" << rgb(fg) << "\n\n";
            out << "[ForegroundIntense]\nBold=true\nColor=" << rgb(fg) << "\n\n";
            out << "[ForegroundFaint]\nColor=" << rgb(fg) << "\n\n";
            for (int i = 0; i < 16; ++i) {
                QColor c(palette[i]);
                out << "[Color" << i << "]\nColor=" << rgb(c) << "\n\n";
                out << "[Color" << i << "Intense]\nBold=true\nColor="
                    << rgb(c.lighter(125)) << "\n\n";
                out << "[Color" << i << "Faint]\nColor="
                    << rgb(c.darker(130)) << "\n\n";
            }
            out << "[General]\nDescription=SimpleEditor\nOpacity=1\n";
            file.close();
        }
        terminal->setColorScheme(path);
    }
    terminal->setTerminalOpacity(1.0);
}

QString MainWindow::terminalSchemePath() const {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + "/.cache/simpleeditor";
    QDir().mkpath(dir);
    return dir + "/terminal.colorscheme";
}

QString MainWindow::terminalWorkingDirectory() const {
    if (!currentFile.isEmpty())
        return QFileInfo(currentFile).absolutePath();
    if (QFileInfo(explorerRoot).isDir())
        return explorerRoot;
    return QDir::homePath();
}

void MainWindow::renderMarkdown() {
    MarkdownRenderOptions o;
    o.fontFamily = markdownFontFamily;
    o.fontSize = markdownFontSize;
    o.lineHeight = markdownLineHeight;
    o.maxWidth = markdownMaxWidth;
    o.padding = markdownPadding;
    o.h1Scale = markdownH1Scale;
    o.h2Scale = markdownH2Scale;
    o.h3Scale = markdownH3Scale;

    o.background = mdBg;
    o.foreground = mdFg;
    o.panel = mdPanel;
    o.border = mdBorder;
    o.codeBackground = mdCode;
    o.accent = mdAccent;
    o.muted = mdBg.lightness() < 128 ? mdFg.darker(135) : mdFg.lighter(155);

    if (!markdownCssFile.isEmpty()) {
        QFile cssFile(markdownCssFile);
        if (!cssFile.open(QFile::ReadOnly | QFile::Text)) {
            const QString base = QFileInfo(cfg.filePath()).absolutePath();
            cssFile.setFileName(QDir(base).filePath(markdownCssFile));
            if (!cssFile.open(QFile::ReadOnly | QFile::Text))
                cssFile.close();
        }
        if (cssFile.isOpen()) {
            o.extraCss = QString::fromUtf8(cssFile.readAll());
            cssFile.close();
        }
    }

    QString baseDir;
    if (!currentFile.isEmpty())
        baseDir = QFileInfo(currentFile).absolutePath();
    else if (QFileInfo(explorerRoot).isDir())
        baseDir = explorerRoot;
    o.baseDir = baseDir;

    MarkdownRenderBlocks blocks;
    const QString html =
        MarkdownRenderer::toHtml(rawEdit->toPlainText(), o, &blocks);

    CodeBlockStyle codeStyle;
    codeStyle.background = mdCode;
    codeStyle.panel = mdPanel;
    codeStyle.border = mdBorder;
    codeStyle.foreground = mdFg;
    codeStyle.muted = o.muted;
    codeStyle.accent = mdAccent;
    codeStyle.codePixelSize = qMax(11, markdownFontSize - 2);
    codeStyle.maxContentWidth = qMax(120, markdownMaxWidth - 2 * markdownPadding);
    renderView->setCodeBlockStyle(codeStyle);

    MermaidStyle mermaidStyle;
    mermaidStyle.background = mdBg;
    mermaidStyle.panel = mdPanel;
    mermaidStyle.border = mdBorder;
    mermaidStyle.foreground = mdFg;
    mermaidStyle.accent = mdAccent;
    mermaidStyle.muted = o.muted;
    mermaidStyle.fontFamily = markdownFontFamily;
    mermaidStyle.fontSize = markdownFontSize;
    mermaidStyle.maxContentWidth =
        qMax(120, markdownMaxWidth - 2 * markdownPadding);
    renderView->setMermaidStyle(mermaidStyle);

    QUrl baseUrl;
    if (!baseDir.isEmpty()) {
        QString dir = baseDir;
        if (!dir.endsWith('/'))
            dir += '/';
        baseUrl = QUrl::fromLocalFile(dir);
    }

    renderView->setRenderedHtml(html, baseUrl, blocks);
    applyRenderMargins();
}

void MainWindow::applyRenderMargins() {
    if (!renderView || !renderView->document())
        return;
    QTextDocument *doc = renderView->document();
    doc->setDocumentMargin(0);

    const int viewportWidth = renderView->viewport()->width();
    const int side = qMax(markdownPadding,
                          (viewportWidth - markdownMaxWidth) / 2 + markdownPadding);
    QTextFrameFormat fmt = doc->rootFrame()->frameFormat();
    fmt.setLeftMargin(side);
    fmt.setRightMargin(side);
    fmt.setTopMargin(markdownPadding);
    fmt.setBottomMargin(markdownPadding);
    doc->rootFrame()->setFrameFormat(fmt);
}

void MainWindow::scheduleGraphRefresh() {
    if (graphRefreshTimer)
        graphRefreshTimer->start();
}

void MainWindow::showGraph() {
    if (!graphView || !vaultIndex)
        return;
    const QString root = QDir::cleanPath(explorerRoot);
    if (QFileInfo(explorerRoot).isDir() && vaultIndex->root() != root)
        vaultIndex->setRoot(explorerRoot);
    graphView->setCurrentFile(currentFile.isEmpty()
                                  ? QString()
                                  : QFileInfo(currentFile).absoluteFilePath());
    stack->setCurrentWidget(graphView);
    graphView->showGraph();
    graphView->setFocus();
    if (actions.contains("view-raw"))
        actions["view-raw"]->setChecked(false);
    if (actions.contains("view-render"))
        actions["view-render"]->setChecked(false);
    showStatus("Graph view — click a note to open");
}

void MainWindow::openLink(const QUrl &url) {
    if (!url.isValid())
        return;
    const QString scheme = url.scheme().toLower();

    if (scheme == "note") {
        QString target = QUrl::fromPercentEncoding(url.path().toUtf8());
        if (target.isEmpty())
            target = QUrl::fromPercentEncoding(
                url.toString(QUrl::RemoveScheme | QUrl::RemoveFragment)
                    .toUtf8());
        QString path;
        if (vaultIndex) {
            path = vaultIndex->resolveNotePath(target, currentFile);
            if (path.isEmpty())
                path = vaultIndex->findByStem(
                    QFileInfo(target).completeBaseName());
        }
        if (!path.isEmpty())
            openPath(path);
        else
            showStatus("Note not found: " + target);
        return;
    }

    if (scheme == "file" || scheme.isEmpty()) {
        QString local = scheme == "file" ? url.toLocalFile() : url.path();
        if (local.isEmpty())
            return;
        if (scheme.isEmpty() && !currentFile.isEmpty()) {
            local = QDir(QFileInfo(currentFile).absolutePath())
                        .filePath(local);
        }
        const QFileInfo fi(local);
        if (fi.exists()) {
            if (fi.isFile())
                openPath(fi.absoluteFilePath());
            else
                showStatus("Not a file: " + local);
            return;
        }
        if (vaultIndex) {
            QString resolved = vaultIndex->resolveNotePath(local, currentFile);
            if (resolved.isEmpty() && QFileInfo(local).isAbsolute() &&
                !currentFile.isEmpty()) {
                const QString rel = QDir(QFileInfo(currentFile).absolutePath())
                                        .relativeFilePath(local);
                if (!rel.startsWith(".."))
                    resolved = vaultIndex->resolveNotePath(rel, currentFile);
            }
            if (resolved.isEmpty())
                resolved = vaultIndex->findByStem(
                    QFileInfo(local).completeBaseName());
            if (!resolved.isEmpty()) {
                openPath(resolved);
                return;
            }
        }
        showStatus("File not found: " + local);
        return;
    }

    if (scheme == "http" || scheme == "https" || scheme == "mailto" ||
        scheme == "ftp") {
        QDesktopServices::openUrl(url);
        return;
    }
    showStatus("Unsupported link: " + url.toString());
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
    if (renderView && watched == renderView->viewport() &&
        event->type() == QEvent::Resize) {
        applyRenderMargins();
    }
    return QMainWindow::eventFilter(watched, event);
}
