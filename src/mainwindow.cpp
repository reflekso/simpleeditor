#include "mainwindow.h"
#include "help.h"
#include "markdownhighlighter.h"
#include "gitfilesystemmodel.h"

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
#include <qtermwidget.h>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    cfg.load();
    loadConfig();

    // ---- Central editor / rendered view ----
    rawEdit = new QPlainTextEdit(this);
    rawEdit->setObjectName("editor");
    rawEdit->setPlainText(
        "# Welcome to SimpleEditor\n\n"
        "Edit this text in **Markdown (ASCII)** mode, then switch to\n"
        "**Markdown (Rendered)** to see it nicely formatted.\n\n"
        "```cpp\nint main() { return 0; }\n```\n");

    renderView = new QTextBrowser(this);
    renderView->setObjectName("markdownView");
    renderView->setOpenExternalLinks(true);
    helpView = new QTextBrowser(this);
    helpView->setObjectName("helpView");
    helpView->setOpenExternalLinks(true);
    stack = new QStackedWidget(this);
    stack->addWidget(rawEdit);
    stack->addWidget(renderView);
    stack->addWidget(helpView);
    setCentralWidget(stack);

    // ---- Explorer dock (left) ----
    explorerDock = new QDockWidget("Explorer", this);
    explorerDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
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
    terminalDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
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

    // ---- Apply config ----
    applyConfig();
    applyBinds();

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
    uiRadius = cfg.getInt("ui-radius", 6);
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
    add("open-folder", "Open Folder", &MainWindow::openFolder);
    add("save-file", "Save", &MainWindow::saveFile);
    add("close-file", "Close File", &MainWindow::closeFile);
    add("close-folder", "Close Folder", &MainWindow::closeFolder);
    add("toggle-explorer", "Explorer", &MainWindow::toggleExplorer);
    add("toggle-terminal", "Terminal", &MainWindow::toggleTerminal);
    add("view-raw", "Markdown (ASCII)", &MainWindow::setRawMode);
    add("view-render", "Markdown (Rendered)", &MainWindow::setRenderMode);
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
    def("view-raw", "Ctrl+1");
    def("view-render", "Ctrl+2");
    def("reload-config", "F5");
    def("help", "F1");
    def("back-to-editor", "Esc");

    // User binds override the defaults per action.
    QHash<QString, QList<QKeySequence>> userBinds;
    const QList<Bind> list = cfg.binds();
    for (const Bind &b : list) {
        QKeySequence seq(b.keys);
        if (!seq.isEmpty())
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
    QFile f(path);
    if (!f.open(QFile::ReadOnly | QFile::Text)) {
        showStatus("Cannot open: " + path);
        return;
    }
    QTextStream in(&f);
    rawEdit->setPlainText(in.readAll());
    f.close();

    currentFile = path;
    setWindowTitle(QFileInfo(path).fileName() + " — SimpleEditor");
    setRenderMode();
    showStatus("Opened: " + path);
}

void MainWindow::saveFile() {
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
    showStatus("Saved: " + currentFile);
}

void MainWindow::closeFile() {
    currentFile.clear();
    rawEdit->clear();
    renderView->clear();
    setWindowTitle("SimpleEditor");
    showStatus("File closed");
}

void MainWindow::openFolder() {
    QString dir = QFileDialog::getExistingDirectory(this, "Open Folder", explorerRoot);
    if (dir.isEmpty())
        return;
    explorerRoot = dir;
    dirModel->setRootPath(dir);
    dirTree->setRootIndex(dirModel->index(dir));
    if (gitStatusEnabled)
        dirModel->setRepository(dir);
    else
        dirModel->setRepository(QString());
    explorerDock->setVisible(true);
    if (terminal && terminalStarted &&
        terminal->getForegroundProcessId() == terminal->getShellPID())
        terminal->changeDir(dir);
    showStatus("Folder opened: " + dir);
}

void MainWindow::closeFolder() {
    explorerDock->setVisible(false);
    dirModel->setRepository(QString());
    showStatus("Folder closed");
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
    cfg.load();
    loadConfig();
    applyConfig();
    applyBinds();

    dirModel->setRootPath(explorerRoot);
    dirTree->setRootIndex(dirModel->index(explorerRoot));
    if (gitStatusEnabled)
        dirModel->setRepository(explorerRoot);
    else
        dirModel->setRepository(QString());

    if (defaultView == "raw")
        setRawMode();
    else
        setRenderMode();

    showStatus("Config reloaded: " + cfg.filePath());
}

void MainWindow::showAbout() {
    QMessageBox::about(this, "About SimpleEditor",
                       "<h3>SimpleEditor</h3>"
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

QString MainWindow::markdownToHtml(const QString &md) const {
    auto escape = [](QString t) {
        t.replace("&", "&amp;");
        t.replace("<", "&lt;");
        t.replace(">", "&gt;");
        return t;
    };
    auto inlineFmt = [](QString t) {
        t.replace(QRegularExpression("`([^`]+)`"), "<code>\\1</code>");
        t.replace(QRegularExpression("\\*\\*([^*]+)\\*\\*"), "<b>\\1</b>");
        t.replace(QRegularExpression("__([^_]+)__"), "<b>\\1</b>");
        t.replace(QRegularExpression("~~([^~]+)~~"), "<s>\\1</s>");
        t.replace(QRegularExpression("\\*([^*]+)\\*"), "<i>\\1</i>");
        t.replace(QRegularExpression("_([^_]+)_"), "<i>\\1</i>");
        t.replace(QRegularExpression("\\[([^\\]]+)\\]\\(([^)]+)\\)"),
                  "<a href=\"\\2\">\\1</a>");
        return t;
    };

    QStringList lines = md.split('\n');
    QString out;
    bool inCode = false;
    QString codeBuf;
    QStringList para, listBuf, quoteBuf;
    QString listType;

    auto flushPara = [&]() {
        if (!para.isEmpty()) {
            out += "<p>" + para.join("<br>") + "</p>\n";
            para.clear();
        }
    };
    auto flushList = [&]() {
        if (!listBuf.isEmpty()) {
            out += "<" + listType + ">\n";
            for (const QString &item : listBuf)
                out += "<li>" + item + "</li>\n";
            out += "</" + listType + ">\n";
            listBuf.clear();
            listType.clear();
        }
    };
    auto flushQuote = [&]() {
        if (!quoteBuf.isEmpty()) {
            out += "<blockquote>" + quoteBuf.join("<br>") + "</blockquote>\n";
            quoteBuf.clear();
        }
    };
    auto flushAll = [&]() { flushPara(); flushList(); flushQuote(); };

    auto isTableSep = [](const QString &l) {
        QString t = l.trimmed();
        if (!t.contains('|')) return false;
        t.remove('|').remove('-').remove(':').remove(' ');
        return t.isEmpty() && l.contains('-');
    };
    auto splitRow = [](const QString &l) {
        QString t = l.trimmed();
        if (t.startsWith('|')) t = t.mid(1);
        if (t.endsWith('|')) t.chop(1);
        QStringList cells = t.split('|');
        for (QString &c : cells) c = c.trimmed();
        return cells;
    };

    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines[i];

        if (line.trimmed().startsWith("```")) {
            if (!inCode) {
                flushAll();
                inCode = true;
                codeBuf.clear();
            } else {
                out += "<pre><code>" + escape(codeBuf) + "</code></pre>\n";
                inCode = false;
            }
            continue;
        }
        if (inCode) {
            codeBuf += line + "\n";
            continue;
        }

        if (line.trimmed().isEmpty()) {
            flushAll();
            continue;
        }

        // Table
        if (line.contains('|') && i + 1 < lines.size() && isTableSep(lines[i + 1])) {
            flushAll();
            QStringList header = splitRow(line);
            out += "<table>\n<thead><tr>";
            for (const QString &c : header)
                out += "<th>" + inlineFmt(escape(c)) + "</th>";
            out += "</tr></thead>\n<tbody>\n";
            i += 2;
            while (i < lines.size() && lines[i].contains('|') &&
                   !lines[i].trimmed().isEmpty()) {
                QStringList row = splitRow(lines[i]);
                out += "<tr>";
                for (const QString &c : row)
                    out += "<td>" + inlineFmt(escape(c)) + "</td>";
                out += "</tr>\n";
                ++i;
            }
            out += "</tbody></table>\n";
            --i;
            continue;
        }

        // Heading
        QRegularExpression reH("^(#{1,6})\\s+(.*)$");
        QRegularExpressionMatch m = reH.match(line);
        if (m.hasMatch()) {
            flushAll();
            int lvl = m.captured(1).length();
            out += QString("<h%1>%2</h%1>\n")
                       .arg(lvl)
                       .arg(inlineFmt(escape(m.captured(2))));
            continue;
        }

        // Horizontal rule
        if (QRegularExpression("^(---+|\\*\\*\\*+|___+)$")
                .match(line.trimmed()).hasMatch()) {
            flushAll();
            out += "<hr/>\n";
            continue;
        }

        // Blockquote
        if (line.startsWith(">")) {
            flushPara();
            flushList();
            QString q = line.mid(1);
            if (q.startsWith(' ')) q = q.mid(1);
            quoteBuf << inlineFmt(escape(q));
            continue;
        }

        // Unordered list
        m = QRegularExpression("^\\s*[-*+]\\s+(.*)$").match(line);
        if (m.hasMatch()) {
            flushPara();
            flushQuote();
            if (listType != "ul") { flushList(); listType = "ul"; }
            listBuf << inlineFmt(escape(m.captured(1)));
            continue;
        }

        // Ordered list
        m = QRegularExpression("^\\s*\\d+[.)]\\s+(.*)$").match(line);
        if (m.hasMatch()) {
            flushPara();
            flushQuote();
            if (listType != "ol") { flushList(); listType = "ol"; }
            listBuf << inlineFmt(escape(m.captured(1)));
            continue;
        }

        // Paragraph
        flushList();
        flushQuote();
        para << inlineFmt(escape(line));
    }

    flushAll();
    if (inCode)
        out += "<pre><code>" + escape(codeBuf) + "</code></pre>\n";
    return out;
}

QString MainWindow::buildMarkdownHtml(const QString &md) const {
    QString body = markdownToHtml(md);

    QString extraCss;
    if (!markdownCssFile.isEmpty()) {
        QFile cssFile(markdownCssFile);
        if (!cssFile.open(QFile::ReadOnly | QFile::Text)) {
            QString base = QFileInfo(cfg.filePath()).absolutePath();
            cssFile.setFileName(QDir(base).filePath(markdownCssFile));
            if (!cssFile.open(QFile::ReadOnly | QFile::Text))
                cssFile.close();
        }
        if (cssFile.isOpen()) {
            extraCss = QString::fromUtf8(cssFile.readAll());
            cssFile.close();
        }
    }

    const QString bg = mdBg.name();
    const QString fg = mdFg.name();
    const QString panel = mdPanel.name();
    const QString border = mdBorder.name();
    const QString code = mdCode.name();
    const QString accent = mdAccent.name();
    const QString muted = (mdBg.lightness() < 128 ? mdFg.darker(135)
                                                   : mdFg.lighter(155)).name();

    auto px = [](double em) {
        return QString::number(em, 'f', 2) + "em";
    };

    QString css;
    css += "html, body { background: " + bg + "; }";
    css += "body { font-family: '" + markdownFontFamily +
           "', 'Segoe UI', Helvetica, Arial, sans-serif;";
    css += " font-size: " + QString::number(markdownFontSize) + "px;";
    css += " line-height: " + QString::number(markdownLineHeight, 'f', 2) + ";";
    css += " color: " + fg + "; background: " + bg + ";";
    css += " max-width: " + QString::number(markdownMaxWidth) + "px;";
    css += " margin: 0 auto; padding: " + QString::number(markdownPadding) + "px; }";
    css += "h1, h2, h3, h4, h5, h6 { font-weight: 600; line-height: 1.3;"
           " margin: 1.6em 0 .6em; }";
    css += "h1 { font-size: " + px(markdownH1Scale) + "; border-bottom: 1px solid "
           + border + "; padding-bottom: .3em; }";
    css += "h2 { font-size: " + px(markdownH2Scale) + "; border-bottom: 1px solid "
           + border + "; padding-bottom: .3em; }";
    css += "h3 { font-size: " + px(markdownH3Scale) + "; }";
    css += "h4 { font-size: 1em; } h5 { font-size: .92em; } h6 { font-size: .88em;"
           " color: " + muted + "; }";
    css += "h1:first-child, h2:first-child, h3:first-child { margin-top: 0; }";
    css += "p { margin: 0 0 1em; }";
    css += "a { color: " + accent + "; text-decoration: none; }"
           " a:hover { text-decoration: underline; }";
    css += "code { background: " + code + "; padding: .18em .4em;"
           " border-radius: 4px; font-family: 'SFMono-Regular', Consolas,"
           " 'Liberation Mono', Menlo, monospace; font-size: 88%; }";
    css += "pre { background: " + code + "; padding: 14px 16px; border-radius: 6px;"
           " border: 1px solid " + border + "; overflow: auto; }";
    css += "pre code { background: transparent; padding: 0; font-size: 100%; }";
    css += "blockquote { margin: 0 0 1em; padding: .2em 1em; color: " + muted +
           "; border-left: .25em solid " + border + "; }";
    css += "hr { height: .2em; padding: 0; margin: 26px 0; background: " + border +
           "; border: 0; }";
    css += "table { border-collapse: collapse; margin: 0 0 1em; }";
    css += "th, td { border: 1px solid " + border + "; padding: 6px 13px; }";
    css += "th { font-weight: 600; background: " + panel + "; }";
    css += "tr:nth-child(2n) { background: " + panel + "; }";
    css += "ul, ol { margin: 0 0 1em; padding-left: 2em; } li { margin: .25em 0; }";
    css += "s { color: " + muted + "; }";
    css += extraCss;

    return "<html><head><meta charset=\"utf-8\"><style>" + css +
           "</style></head><body>" + body + "</body></html>";
}

void MainWindow::renderMarkdown() {
    renderView->setHtml(buildMarkdownHtml(rawEdit->toPlainText()));
}

