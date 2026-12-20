# SimpleEditor

Лёгкий редактор кода и Markdown на **C++ / Qt6 Widgets** с единым конфигом в
стиле `hyprland.conf`, встроенным терминалом, подсветкой синтаксиса Markdown и
git-статусами прямо в дереве проекта.

Без Electron, без тяжёлых фреймворков и без лишних панелей: только меню
**File / View / Help**, проводник слева, редактор по центру и настоящий
терминал снизу.

![SimpleEditor — тёмная тема](screenshots/editor.png)

## Возможности

- **Два режима Markdown**
  - `Markdown (ASCII)` — исходный текст с подсветкой Markdown-разметки:
    заголовки, списки, ссылки, цитаты, жирный/курсив/зачёркнутый текст,
    inline-код и блоки кода.
  - `Markdown (Rendered)` — красивый рендер в духе GitHub: заголовки, списки,
    таблицы, цитаты, блоки кода, ссылки, горизонтальные линии.
- **Настраиваемый рендер** — базовый размер текста, межстрочный интервал,
  ширина колонки, отступы и отдельные масштабы `H1`–`H3`, чтобы заголовки не
  были непропорционально огромными. Можно добавлять свой CSS.
- **Git-интеграция в проводнике (как в VS Code)** — файлы подсвечиваются по
  состоянию: изменён, добавлен в индекс, закоммичен локально, не отслеживается,
  конфликт. Запушенные и чистые файлы не подсвечиваются. Обновление идёт в фоне.
- **Создание файлов и папок** — через меню `File`, горячие клавиши или
  правый клик в проводнике.
- **Проводник в одну колонку** — значок папки + имя или имя файла с
  расширением, без лишних колонок Size/Type. Панель можно двигать и
  растягивать.
- **Встроенный терминал снизу** — настоящий PTY и эмуляция терминала через
  `QTermWidget`: цвета, стрелки, `Ctrl+C`, `vim`, `htop`, `top`. Терминал
  находится внутри окна, а не в отдельном окне. Можно двигать и растягивать.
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

| Git-статусы в проводнике | Подсветка Markdown в режиме написания |
|:---:|:---:|
| ![Git-статусы](screenshots/git-status.png) | ![Подсветка Markdown](screenshots/highlight.png) |

Светлая тема:

![SimpleEditor — светлая тема](screenshots/light.png)

## Установка

### Void Linux — готовый пакет

```bash
# из корня репозитория
./package.sh

sudo xbps-install -R "$PWD/dist" simpleeditor
```

Пакет сам подтянет зависимости `qtermwidget-qt6`, `qt6-widgets`, `qt6-gui`,
`qt6-core`, `qt6-dbus`. Для git-подсветки нужен установленный `git`
(если его нет: `sudo xbps-install git`).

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
- `File → Open File`, `Open Folder`, `Save`, `Close File`, `Close Folder`,
  `Quit`.
- `View → Markdown (ASCII)` (`Ctrl+1`) — режим написания с подсветкой
  Markdown-разметки.
- `View → Markdown (Rendered)` (`Ctrl+2`) — красивый рендер.
- `View → Explorer` / `Terminal` — показать или скрыть панели.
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
| `Ctrl+1` | Markdown (ASCII) |
| `Ctrl+2` | Markdown (Rendered) |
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
ui-radius = 6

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
| `explorer-root` | домашняя папка | стартовая папка дерева проекта |
| `git-status` | `true` | подсветка git-статусов в проводнике |
| `git-refresh-ms` | `3000` | период фонового обновления git, мс (мин. 500) |
| `ui-theme` | `dark` | тема интерфейса: `dark`, `light`, `auto` |
| `ui-font` | системный (`sans-serif`) | шрифт интерфейса |
| `ui-font-size` | `13` | размер шрифта интерфейса, px |
| `ui-radius` | `6` | скругление углов элементов |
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
`view-raw`, `view-render`, `reload-config`, `open-config`, `help`,
`back-to-editor`, `quit`.

### Свой QSS

Скопируйте встроенную тему `/usr/share/simpleeditor/style.qss` (или
`data/style.qss` из исходников) в свой файл и укажите его в конфиге:

```ini
ui-qss-file = /home/user/.config/simpleeditor/my.qss
```

В файле можно использовать токены `@bg@`, `@fg@`, `@panel@`, `@panel_alt@`,
`@border@`, `@accent@`, `@accent_fg@`, `@selection@`, `@muted@`, `@radius@`,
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
│   ├── style.qss            # встроенная QSS-тема
│   ├── resources.qrc
│   ├── simpleeditor.desktop
│   └── simpleeditor.svg
├── src/
│   ├── main.cpp
│   ├── mainwindow.h / .cpp  # окно, меню, панели, рендер
│   ├── config.h / .cpp      # парсер editor.conf
│   ├── help.h / .cpp        # встроенная документация (F1)
│   ├── markdownhighlighter.h / .cpp  # подсветка Markdown
│   └── gitfilesystemmodel.h / .cpp   # git-статусы в проводнике
├── screenshots/             # скриншоты для README
├── README.md
└── LICENSE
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
