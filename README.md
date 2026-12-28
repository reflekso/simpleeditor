# SimpleEditor

Лёгкий редактор кода и Markdown на **C++ / Qt6 Widgets** с единым конфигом в
стиле `hyprland.conf`, встроенным терминалом, подсветкой синтаксиса Markdown,
workspaces, git-статусами прямо в дереве проекта, рендером Mermaid-диаграмм,
просмотром изображений, переходами по ссылкам и графом связей заметок.

[![Release](https://img.shields.io/github/v/release/reflekso/simpleeditor?style=flat-square&color=4c8dff&label=release)](https://github.com/reflekso/simpleeditor/releases/latest)
[![License](https://img.shields.io/github/license/reflekso/simpleeditor?style=flat-square&color=4c8dff)](LICENSE)
[![Qt](https://img.shields.io/badge/Qt-6-41cd52?style=flat-square&logo=qt&logoColor=white)](https://www.qt.io/)
[![Platform](https://img.shields.io/badge/platform-Linux%20%C2%B7%20Wayland%20%C2%B7%20X11-2e333d?style=flat-square)](#)
[![Void Linux](https://img.shields.io/badge/package-.xbps-41cd52?style=flat-square)](https://github.com/reflekso/simpleeditor/releases/latest)

Без Electron, без тяжёлых фреймворков и без лишних панелей: только меню
**File / View / Help**, проводник со списком workspaces слева, редактор по
центру и настоящий терминал снизу. Углы скруглены, а у панелей нет лишних
кнопок закрытия/открепления — только аккуратные заголовки.

> **Новое в 1.3.0:** граф связей заметок (`Ctrl+G`), кликабельные относительные
> ссылки и мягкая раскладка графа с перетаскиванием узлов.

![SimpleEditor — тёмная тема](screenshots/editor.png)

[Возможности](#возможности) · [Скриншоты](#скриншоты) · [Установка](#установка) · [Конфигурация](#конфигурация) · [Релизы](#релизы)

## Возможности

- **Два режима Markdown**
  - `Markdown (ASCII)` — исходный текст с подсветкой Markdown-разметки:
    заголовки, списки, ссылки, цитаты, жирный/курсив/зачёркнутый текст,
    inline-код и блоки кода.
  - `Markdown (Rendered)` — аккуратный рендер в духе GitHub: центрированная
    колонка текста, заголовки H1–H6 (H1/H2 с подчёркиванием), вложенные,
    нумерованные и задачные списки, таблицы с выравниванием и «зеброй», цитаты
    с акцентной полосой, блоки кода с меткой языка, inline-код, ссылки,
    изображения (масштабируются под ширину колонки), горизонтальные линии и
    **Mermaid-диаграммы**.
    Длинные строки в блоках кода прокручиваются горизонтально внутри самого
    блока (Shift+колесо, горизонтальная прокрутка тачпада или перетаскивание
    полосы прокрутки блока) — страница вправо не уезжает.
- **Ссылки и граф заметок** — обычные относительные Markdown-ссылки
  `[текст](other.md)` кликабельны в отрендеренном виде и открывают документ
  в редакторе (работают и на GitHub). `View → Graph View` (`Ctrl+G`)
  показывает интерактивный граф связей между Markdown-файлами workspace:
  подписи узлов берутся из первого заголовка H1 файла (если его нет — из
  имени файла), клик по узлу открывает заметку, узлы можно перетаскивать и
  закреплять в нужном месте, колесо масштабирует, перетаскивание по фону
  двигает граф, двойной клик по пустому месту вписывает его в окно.
  Индексация идёт в фоне порциями и хранит только пути, имена и связи, без
  загрузки содержимого файлов в память.
- **Настраиваемый рендер** — базовый размер текста, межстрочный интервал,
  ширина колонки, отступы и отдельные масштабы `H1`–`H3`, чтобы заголовки не
  были непропорционально огромными. Можно добавлять свой CSS.
- **Mermaid-диаграммы** — блоки ` ```mermaid ` рендерятся прямо в документе:
  flowchart, sequence, class, state, ER, pie, gantt и другие типы. Рендер
  делает встроенный `mmdr` (MIT), без Node.js, браузера и интернета.
- **Просмотр изображений** — PNG, JPEG, GIF, WebP, TIFF, BMP, ICO и SVG
  открываются в отдельной странице просмотра, а не как бинарный текст.
  Изображение вписывается в окно, масштабируется `Ctrl`+колесом,
  перетаскивается мышью; двойной клик переключает «вписать / 100%».
- **Git-интеграция в проводнике (как в VS Code)** — файлы подсвечиваются по
  состоянию: изменён, добавлен в индекс, закоммичен локально, не отслеживается,
  конфликт. Запушенные и чистые файлы не подсвечиваются. Обновление идёт в фоне.
- **Workspaces** — несколько рабочих папок-проектов с переключением через
  список в заголовке проводника (`Ctrl+PgDown` / `Ctrl+PgUp`) или меню
  `File → Workspaces`. Можно добавлять папки (`+`), переименовывать и удалять
  их. Последний открытый workspace восстанавливается при следующем запуске.
- **Создание файлов и папок** — через меню `File`, горячие клавиши или
  правый клик в проводнике.
- **Проводник в одну колонку** — значок папки + имя или имя файла с
  расширением, без лишних колонок Size/Type. Панель можно перетаскивать за
  заголовок и растягивать; кнопок закрытия/открепления у заголовков нет.
- **Встроенный терминал снизу** — настоящий PTY и эмуляция терминала через
  `QTermWidget`: цвета, стрелки, `Ctrl+C`, `vim`, `htop`, `top`. Терминал
  находится внутри окна, а не в отдельном окне. Можно двигать и растягивать;
  заголовок сдержанный — `TERMINAL`, без кнопок справа.
- **Тёмная и светлая темы (QSS)** — меню, панели, дерево, статусбар, кнопки,
  скроллбары и область документа. Темы `dark`, `light`, `auto`, свой QSS-файл
  и точечные переопределения цветов.
- **Единый конфиг `editor.conf`** — внешний вид, шрифты, цвета, поведение,
  git-подсветка и горячие клавиши в одном файле. `F5` применяет изменения без
  перезапуска.
- **Подробная встроенная справка** — `Help → Documentation` (`F1`), открывается
  страницей внутри окна; `Esc` возвращает в редактор.
- **Пакет для Void Linux** — `./package.sh` собирает готовый `.xbps`.

## Скриншоты

**Граф связей заметок** — узлы подписаны первым заголовком `H1`, рёбра строятся
по относительным Markdown-ссылкам:

![SimpleEditor — граф связей заметок](screenshots/graph.png)

| Светлая тема и граф | Кликабельные ссылки в рендере |
|:---:|:---:|
| ![SimpleEditor — светлая тема](screenshots/light.png) | ![SimpleEditor — ссылки между заметками](screenshots/links.png) |

Рендер Markdown — таблицы, списки задач, вложенные списки, цитаты и блоки кода:

![SimpleEditor — рендер Markdown](screenshots/render.png)

Mermaid-диаграммы прямо в документе:

![SimpleEditor — Mermaid](screenshots/mermaid.png)

| Git-статусы в проводнике | Подсветка Markdown в режиме написания |
|:---:|:---:|
| ![Git-статусы](screenshots/git-status.png) | ![Подсветка Markdown](screenshots/highlight.png) |

## Установка

### Void Linux — готовый пакет

Готовый `.xbps` для x86_64 прикладывается к каждому
[GitHub Release](https://github.com/reflekso/simpleeditor/releases/latest)
вместе с `SHA256SUMS`. Собрать пакет локально из исходников:

```bash
# из корня репозитория
./package.sh

sudo xbps-install -R "$PWD/dist" simpleeditor
```

Пакет сам подтянет зависимости `qtermwidget-qt6`, `qt6-widgets`, `qt6-gui`,
`qt6-core`, `qt6-dbus`, `qt6-svg` и `qt6-imageformats`. Для git-подсветки
нужен установленный `git` (если его нет: `sudo xbps-install git`).

Запуск:

```bash
simpleeditor
simpleeditor sample.md
simpleeditor --help
```

При первом запуске создаётся `~/.config/simpleeditor/editor.conf`.

### Сборка из исходников

#### Void Linux

```bash
sudo xbps-install -S qt6-base-devel qtermwidget-qt6-devel gcc cmake make
./build.sh
```

Готовый бинарник: `build/simpleeditor`. При желании шаблон конфига копируется
рядом: `cp editor.conf build/editor.conf`.

#### Другие дистрибутивы (Linux)

Нужны Qt 6 (Widgets, Core, Gui), CMake ≥ 3.16, компилятор C++17 и
`qtermwidget-qt6` с заголовками:

- Debian / Ubuntu: `qt6-base-dev`, `qtermwidget6-dev` (имя пакета зависит от
  версии дистрибутива) или сборка QTermWidget 6 из исходников;
- Arch Linux: `qt6-base`, `qtermwidget`;
- Fedora: `qt6-qtbase-devel`, `qtermwidget-devel`.

Затем:

```bash
cmake -B build -S .
cmake --build build -j"$(nproc)"
cp editor.conf build/editor.conf
./build/simpleeditor
```

Если QTermWidget 6 установлен в нестандартный префикс, укажите
`CMAKE_PREFIX_PATH`. В `CMakeLists.txt` также есть fallback на локальный
распакованный префикс `.qterm-prefix` (удобно для офлайн-сборки).
Готовый `mmdr` 0.3.1 для Linux x86_64 уже лежит в `vendor/mmdr/`; на другой
архитектуре соберите/установите `mmdr` отдельно и укажите путь переменной
`SIMPLEEDITOR_MMDR`.

### Зависимости

Обязательные:

- C++17-компилятор, CMake ≥ 3.16;
- Qt 6: `Widgets`, `Core`, `Gui`;
- QTermWidget 6 (`qtermwidget-qt6`).

Опционально:

- `git` в `PATH` — для подсветки статусов в проводнике (`git-status = false`
  отключает интеграцию).

## Как пользоваться

### Меню и режимы

Верхнее меню содержит только **File**, **View** и **Help**. На панели нет
лишних кнопок.

- `File → New File` / `New Folder` — создать файл или папку в выбранной папке
  проводника. Если выбран файл, новый объект появится рядом с ним. Работает и
  по правому клику в дереве проекта.
- `File → Open File`, `Open Folder as Workspace…`, `Save`, `Close File`,
  `Close Folder`, `Quit`.
- `File → Workspaces` — подменю со списком активных рабочих папок, добавлением
  папки как workspace, переименованием, удалением и переключением
  (`Next Workspace` / `Previous Workspace`).
- `View → Markdown (ASCII)` (`Ctrl+1`) — режим написания с подсветкой
  Markdown-разметки.
- `View → Markdown (Rendered)` (`Ctrl+2`) — красивый рендер.
- `View → Graph View` (`Ctrl+G`) — граф связей заметок текущего workspace.
- `View → Explorer` / `Terminal` — показать или скрыть панели. У самих панелей
  нет кнопок закрытия и открепления; заголовок проводника служит
  переключателем workspaces, заголовок терминала — ручкой перетаскивания.
- `Help → Documentation` (`F1`), `Open Config File`, `Reload Config` (`F5`),
  `Back to Editor` (`Esc`), `About`.

### Git-статусы в проводнике

Если открытая папка лежит внутри git-репозитория, имена файлов в проводнике
подсвечиваются по состоянию:

| Цвет | Состояние | Что значит |
|------|-----------|------------|
| Жёлтый | `M` | Файл изменён в рабочей копии, изменения ещё не в индексе. |
| Бирюзовый | `S` / `A` / `R` | Изменения добавлены в индекс (`git add`) и готовы к коммиту. |
| Синий | `C` | Есть локальные коммиты с этим файлом, но ветка ещё не запушена. |
| Зелёный | `U` | Неотслеживаемый новый файл (`??`). |
| Красный | `D` / `!` | Удаление или конфликт слияния (конфликт ещё и жирным). |
| Без подсветки | — | Файл чистый или уже запушен — всё актуально. |

Дополнительно:

- Наведите курсор на файл — в подсказке будет точное состояние (`Git: ...`).
- Статус читается асинхронно, интерфейс не подвисает. Период обновления —
  `git-refresh-ms` (по умолчанию 3000 мс).
- Если upstream-ветка не настроена, SimpleEditor не считает файл запушенным,
  пока HEAD не содержится ни в одной удалённой ветке; для локального
  репозитория без remote синим отмечаются файлы последнего коммита.
- Отключить подсветку: `git-status = false` в конфиге.
- Цвета автоматически подбираются под выбранную тему (`dark`/`light`).

### Горячие клавиши по умолчанию

| Комбинация | Действие |
|------------|----------|
| `Ctrl+N` | Создать файл |
| `Ctrl+Shift+N` | Создать папку |
| `Ctrl+O` | Открыть файл |
| `Ctrl+Shift+O` | Открыть папку |
| `Ctrl+S` | Сохранить файл |
| `Ctrl+W` | Закрыть файл |
| `Ctrl+Shift+W` | Закрыть папку |
| `Ctrl+Q` | Выход |
| `Ctrl+Shift+E` | Показать/скрыть проводник |
| `Ctrl+Shift+T` | Показать/скрыть встроенный терминал |
| `Ctrl+PgDown` | Следующий workspace |
| `Ctrl+PgUp` | Предыдущий workspace |
| `Ctrl+1` | Markdown (ASCII) |
| `Ctrl+2` | Markdown (Rendered) |
| `Ctrl+G` | Граф заметок |
| `F5` | Перечитать конфиг |
| `F1` | Справка |
| `Esc` | Вернуться из справки в редактор |

Любую комбинацию можно переназначить в `editor.conf`:

```ini
bind = Ctrl+Alt+N, new-file
bind = Ctrl+Shift+E, toggle-explorer
bind = Ctrl+1, view-raw
```

Одно действие может иметь несколько строк `bind` — все они сработают.
Строки `bind` из конфига заменяют встроенные комбинации для этого действия.

### Workspaces

Проводник умеет открывать несколько папок-проектов одновременно (по одной
активной за раз). Переключатель находится в заголовке проводника:

- **выпадающий список** — выбор активного workspace;
- **`+`** — открыть папку как новый workspace (`File → Open Folder as Workspace…`,
  `Ctrl+Shift+O`);
- **`…`** — меню: переименовать, удалить, следующий/предыдущий workspace.

Список рабочих папок и индекс последнего активного workspace сохраняются в
`workspaces.json` рядом с активным `editor.conf` (обычно
`~/.config/simpleeditor/workspaces.json`). При следующем запуске
восстанавливается последний использованный workspace; если его папка была
удалена, выбирается первый существующий. Если файла ещё нет, создаётся один
workspace из `explorer-root` (или домашней папки).

При переключении обновляются дерево проекта, рабочая папка фонового git-опроса
и стартовая папка терминала; открытые файлы остаются доступны.

### Встроенный терминал

Терминал встроен в нижнюю dock-панель. Это не внешняя программа в отдельном
окне, а полноценный виджет `QTermWidget` с настоящим PTY: поддерживаются цвета,
стрелки, `Ctrl+C`, `vim`, `htop`, `top` и другие интерактивные программы.
Стартовая папка терминала — папка открытого файла или корень проводника.

Под Wayland встроить окно `alacritty`/`kitty` в чужое приложение нельзя —
Wayland не предоставляет такого механизма, поэтому используется собственный
терминальный виджет.

## Конфигурация

Единый файл конфигурации ищется в таком порядке:

1. `$SIMPLEEDITOR_CONFIG` (если задан и существует);
2. `~/.config/simpleeditor/editor.conf` — основной пользовательский файл;
3. `editor.conf` рядом с бинарником (portable);
4. `/usr/share/simpleeditor/editor.conf` — системный шаблон из пакета.

Если пользовательского файла нет, он создаётся автоматически из шаблона.
`Help → Reload Config` (`F5`) применяет изменения без перезапуска.

### Формат

```ini
# ключ = значение
font = Consolas
font-size = 12
background = #1b1e24
foreground = #d7dae0
default-view = render

ui-theme = dark
ui-font-size = 13
ui-radius = 10

terminal-shell =
terminal-font = monospace
terminal-font-size = 11

explorer-root =
git-status = true
git-refresh-ms = 3000

markdown-font = sans-serif
markdown-font-size = 15
markdown-h1-scale = 1.75
markdown-highlight = true

# bind = <комбинация>, <действие>
bind = Ctrl+N, new-file
bind = Ctrl+Shift+N, new-folder
bind = Ctrl+1, view-raw
bind = Ctrl+2, view-render
bind = F1, help
```

Комментарии — строки, начинающиеся с `#`. Логические значения понимают
`true/false`, `yes/no`, `on/off`, `1/0`. Ключи не чувствительны к регистру.
Полный прокомментированный шаблон со всеми ключами — в [`editor.conf`](editor.conf)
и в самой программе: `Help → Documentation` (`F1`).

### Все настройки

| Ключ | По умолчанию | Описание |
|------|--------------|----------|
| `font` | `Consolas` | шрифт редактора (исходный текст) |
| `font-size` | `12` | размер шрифта редактора, px |
| `background` | `#1b1e24` | фон редактора |
| `foreground` | `#d7dae0` | цвет текста редактора |
| `tab-width` | `4` | ширина табуляции |
| `word-wrap` | `false` | перенос длинных строк |
| `default-view` | `render` | стартовый режим: `render` или `raw` |
| `terminal-shell` | `$SHELL` | оболочка встроенного терминала |
| `terminal-font` | `monospace` | шрифт терминала |
| `terminal-font-size` | `11` | размер шрифта терминала |
| `terminal-background` | `#1e1e1e` | фон терминала (без готовой схемы) |
| `terminal-foreground` | `#d0d0d0` | цвет текста терминала |
| `terminal-color-scheme` | (пусто) | имя схемы QTermWidget или путь к `.colorscheme` |
| `terminal-history` | `5000` | размер истории терминала, строк |
| `window-width` | `1000` | ширина окна при запуске |
| `window-height` | `700` | высота окна при запуске |
| `show-explorer` | `true` | показывать проводник при старте |
| `show-terminal` | `true` | показывать терминал при старте |
| `explorer-root` | домашняя папка | стартовая папка дерева / первый workspace |
| `git-status` | `true` | подсветка git-статусов в проводнике |
| `git-refresh-ms` | `3000` | период фонового обновления git, мс (мин. 500) |
| `ui-theme` | `dark` | тема интерфейса: `dark`, `light`, `auto` |
| `ui-font` | системный (`sans-serif`) | шрифт интерфейса |
| `ui-font-size` | `13` | размер шрифта интерфейса, px |
| `ui-radius` | `10` | скругление углов кнопок, меню, панелей и заголовков |
| `ui-qss-file` | (пусто) | свой QSS-файл вместо встроенной темы |
| `ui-background`, `ui-foreground`, `ui-panel`, `ui-border`, `ui-accent` | из темы | переопределение цветов темы |
| `markdown-font` | `sans-serif` | шрифт рендера Markdown |
| `markdown-font-size` | `15` | базовый размер текста рендера, px |
| `markdown-line-height` | `1.65` | межстрочный интервал |
| `markdown-max-width` | `820` | максимальная ширина колонки, px |
| `markdown-padding` | `28` | внутренние отступы страницы, px |
| `markdown-h1-scale` | `1.75` | размер H1 относительно текста |
| `markdown-h2-scale` | `1.40` | размер H2 относительно текста |
| `markdown-h3-scale` | `1.18` | размер H3 относительно текста |
| `markdown-background`, `markdown-foreground`, `markdown-link` | из темы | цвета документа |
| `markdown-highlight` | `true` | подсветка Markdown в режиме написания |
| `markdown-highlight-heading` | из темы | цвет заголовков |
| `markdown-highlight-link` | из темы | цвет ссылок |
| `markdown-highlight-code` | из темы | цвет кода |
| `markdown-highlight-quote` | из темы | цвет цитат и зачёркнутого текста |
| `markdown-highlight-list` | из темы | цвет маркеров списков |
| `markdown-css-file` | (пусто) | дополнительный CSS-файл для рендера |

### Действия для биндов

`new-file`, `new-folder`, `open-file`, `open-folder`, `save-file`,
`close-file`, `close-folder`, `toggle-explorer`, `toggle-terminal`,
`workspace-rename`, `workspace-remove`, `workspace-next`, `workspace-prev`,
`view-raw`, `view-render`, `graph`, `reload-config`, `open-config`, `help`,
`back-to-editor`, `quit`.

### Свой QSS

Скопируйте встроенную тему `/usr/share/simpleeditor/style.qss` (или
`data/style.qss` из исходников) в свой файл и укажите его в конфиге:

```ini
ui-qss-file = /home/user/.config/simpleeditor/my.qss
```

В файле можно использовать токены `@bg@`, `@fg@`, `@panel@`, `@panel_alt@`,
`@border@`, `@accent@`, `@accent_fg@`, `@selection@`, `@muted@`, `@radius@`,
`@radius_menu_item@`, `@radius_combo_item@`,
`@ui_font@`, `@ui_font_size@`, `@editor_bg@`, `@editor_fg@`, `@editor_font@`,
`@editor_font_size@`, `@md_bg@`, `@md_fg@` — они подставляются из активной
темы и конфига. Относительный путь ищется рядом с `editor.conf`.

## Пакет для Void Linux

```bash
./package.sh
```

Скрипт собирает `.xbps` и локальный индекс репозитория в `dist/`.
Установка:

```bash
sudo xbps-install -R "$PWD/dist" simpleeditor
```

Пакет устанавливает:

- `/usr/bin/simpleeditor`
- `/usr/lib/simpleeditor/mmdr` — рендерер Mermaid-диаграмм
- `/usr/share/simpleeditor/editor.conf` — шаблон конфига
- `/usr/share/simpleeditor/style.qss` — исходник темы
- `/usr/share/doc/simpleeditor/README.md`
- `/usr/share/applications/simpleeditor.desktop`
- `/usr/share/icons/hicolor/scalable/apps/simpleeditor.svg`

## Структура проекта

```text
.
├── CMakeLists.txt
├── build.sh                 # сборка бинарника
├── package.sh               # сборка .xbps для Void Linux
├── editor.conf              # единый конфиг (шаблон)
├── sample.md                # пример Markdown
├── data/
│   ├── style.qss            # встроенная QSS-тема (скруглённый UI)
│   ├── chevron-down.svg     # стрелка выпадающего списка workspaces
│   ├── resources.qrc
│   ├── simpleeditor.desktop
│   └── simpleeditor.svg
├── src/
│   ├── main.cpp
│   ├── mainwindow.h / .cpp  # окно, меню, панели, workspaces
│   ├── markdownrenderer.h / .cpp     # рендер Markdown в HTML/CSS
│   ├── markdownview.h / .cpp         # QTextBrowser: блоки кода и Mermaid
│   ├── mermaidrenderer.h / .cpp      # запуск mmdr и загрузка PNG
│   ├── imageview.h / .cpp            # просмотр изображений
│   ├── graphview.h / .cpp            # интерактивный граф заметок
│   ├── vaultindex.h / .cpp           # фоновый индекс ссылок workspace
│   ├── config.h / .cpp      # парсер editor.conf
│   ├── help.h / .cpp        # встроенная документация (F1)
│   ├── markdownhighlighter.h / .cpp  # подсветка Markdown
│   └── gitfilesystemmodel.h / .cpp   # git-статусы в проводнике
├── vendor/mmdr/             # встроенный рендерер Mermaid (MIT)
├── screenshots/             # скриншоты для README (включая graph.png и links.png)
├── CHANGELOG.md
├── README.md
└── LICENSE
```

## Релизы

Актуальная версия приложения и пакета — **1.3.0**. История изменений —
в [`CHANGELOG.md`](CHANGELOG.md).

Релизы на GitHub создаются автоматически: workflow
`.github/workflows/release.yml` запускается на push тега вида `v*`
(например `v1.3.0`):

1. создаёт GitHub Release с описанием из раздела `CHANGELOG.md`;
2. собирает `.xbps` для Void Linux в чистом контейнере `voidlinux/voidlinux`;
3. прикрепляет пакет и `SHA256SUMS` к релизу.

Локально достаточно:

```bash
git tag -a v1.3.0 -m "SimpleEditor 1.3.0"
git push origin main --tags
```

## Примечания

- Проект сознательно небольшой: Qt6 Widgets + QTermWidget, без Electron и
  тяжёлых зависимостей.
- Встроить окно `alacritty`/`kitty` под Wayland нельзя, поэтому терминал —
  собственный виджет с настоящим PTY.
- Подсветка языков программирования внутри блоков кода не делается: есть
  подсветка Markdown-разметки и качественный Markdown-рендер.
- Поддерживаются Wayland и X11. Задан стабильный `app_id` `simpleeditor`,
  поэтому иконка, закрепление и переключение окон работают корректно.

## Лицензия

MIT — см. [LICENSE](LICENSE).

Mermaid-диаграммы рендерятся встроенным
[`mmdr`](https://github.com/1jehuang/mermaid-rs-renderer) (MIT); текст лицензии —
в [`vendor/mmdr/LICENSE`](vendor/mmdr/LICENSE).
