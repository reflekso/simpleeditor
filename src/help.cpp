#include "help.h"

QString helpHtml(const HelpColors &colors) {
    QString html = QString::fromUtf8(R"HTML(
<html><head><meta charset="utf-8">
<style>
body { font-family: sans-serif; font-size: 15px; line-height: 1.65;
       color: @fg@; background: @bg@; margin: 26px; }
h1 { font-size: 25px; border-bottom: 1px solid @border@; padding-bottom: 7px; }
h2 { font-size: 19px; margin-top: 30px; border-bottom: 1px solid @border@;
     padding-bottom: 5px; }
h3 { font-size: 16px; margin-top: 22px; }
a { color: @accent@; }
code, pre { font-family: "SFMono-Regular", Consolas, monospace; background: @code@;
            border-radius: 5px; }
code { padding: 1px 5px; font-size: 90%; }
pre { padding: 13px 15px; border: 1px solid @border@; }
table { border-collapse: collapse; width: 100%; margin: 12px 0 20px; }
th, td { border: 1px solid @border@; padding: 7px 11px; text-align: left;
         vertical-align: top; }
th { background: @panel@; }
.note { background: #fff8c5; color: #24292f; border-left: 4px solid #d4a72c;
        padding: 9px 13px; border-radius: 4px; }
.key { white-space: nowrap; font-weight: 600; }
</style></head><body>

<h1>SimpleEditor — руководство</h1>

<p>SimpleEditor — лёгкий редактор кода и Markdown на Qt6. Всё поведение и внешний
вид описываются в одном файле конфигурации в стиле <b>hyprland.conf</b>: обычные
пары <code>ключ = значение</code> и строки <code>bind = ...</code> для горячих клавиш.
Проводник поддерживает несколько рабочих папок (workspaces), а последний
открытый workspace восстанавливается при следующем запуске.</p>

<h2>1. Файл конфигурации</h2>
<p>Редактор ищет конфиг в таком порядке:</p>
<ol>
  <li>Путь из переменной окружения <code>SIMPLEEDITOR_CONFIG</code>.</li>
  <li><code>~/.config/simpleeditor/editor.conf</code> — основной пользовательский файл.</li>
  <li><code>editor.conf</code> рядом с исполняемым файлом (portable-вариант).</li>
  <li><code>/usr/share/simpleeditor/editor.conf</code> — системный шаблон из пакета.</li>
</ol>
<p>При первом запуске пользовательский файл создаётся автоматически копированием
системного шаблона. Дальше редактируйте именно
<code>~/.config/simpleeditor/editor.conf</code>.</p>

<div class="note">
Меню <b>Help → Open config file</b> открывает ваш конфиг прямо в редакторе.
После правок выберите <b>Help → Reload config</b> (или <b>F5</b>), чтобы применить
их без перезапуска. Шрифты, цвета, бинды и режим применятся сразу.
</div>

<h2>2. Синтаксис</h2>
<pre># комментарий — строка целиком
font = Consolas
font-size = 13
background = #1e1e1e
foreground = #d4d4d4

# бинд: клавиши, действие
bind = Ctrl+Shift+E, toggle-explorer
bind = Ctrl+Shift+T, toggle-terminal
bind = Ctrl+PgDown, workspace-next
bind = Ctrl+PgUp, workspace-prev
bind = Ctrl+1, view-raw
bind = Ctrl+2, view-render
bind = Ctrl+G, graph</pre>

<p>Правила:</p>
<ul>
  <li>Пустые строки и строки, начинающиеся с <code>#</code>, игнорируются.</li>
  <li>Разделитель ключа и значения — первый символ <code>=</code>.</li>
  <li>Ключи не чувствительны к регистру.</li>
  <li>Значения <code>true/false</code>, <code>yes/no</code>, <code>1/0</code>,
      <code>on/off</code> понимаются как логические.</li>
  <li>Если ключ не задан — используется значение по умолчанию.</li>
</ul>

<h2>3. Все настройки</h2>
<table>
<tr><th>Ключ</th><th>По умолчанию</th><th>Описание</th></tr>

<tr><td><code>font</code></td><td>Consolas</td>
<td>Шрифт редактора (исходный текст Markdown).</td></tr>

<tr><td><code>font-size</code></td><td>12</td>
<td>Размер шрифта редактора в пикселях.</td></tr>

<tr><td><code>background</code></td><td>#1b1e24</td>
<td>Цвет фона редактора. Любое имя цвета Qt или <code>#rrggbb</code>.</td></tr>

<tr><td><code>foreground</code></td><td>#d7dae0</td>
<td>Цвет текста редактора.</td></tr>

<tr><td><code>tab-width</code></td><td>4</td>
<td>Ширина табуляции в символах пробела.</td></tr>

<tr><td><code>word-wrap</code></td><td>false</td>
<td>Перенос длинных строк в редакторе.</td></tr>

<tr><td><code>default-view</code></td><td>render</td>
<td>Стартовый режим: <code>render</code> — красивый Markdown,
<code>raw</code> — обычный ASCII-текст.</td></tr>

<tr><td><code>terminal-shell</code></td><td>$SHELL</td>
<td>Оболочка встроенного терминала. Пусто — взять <code>$SHELL</code>,
иначе <code>/bin/sh</code>.</td></tr>

<tr><td><code>terminal-font</code></td><td>monospace</td>
<td>Шрифт встроенного терминала.</td></tr>

<tr><td><code>terminal-font-size</code></td><td>11</td>
<td>Размер шрифта терминала.</td></tr>

<tr><td><code>terminal-background</code></td><td>#1e1e1e</td>
<td>Фон терминала (если не выбрана готовая схема).</td></tr>

<tr><td><code>terminal-foreground</code></td><td>#d0d0d0</td>
<td>Цвет текста терминала (если не выбрана готовая схема).</td></tr>

<tr><td><code>terminal-color-scheme</code></td><td>(пусто)</td>
<td>Имя встроенной схемы QTermWidget (<code>Tango</code>,
<code>DarkPastels</code> и т.п.) или путь к файлу
<code>.colorscheme</code>. Пусто — сгенерировать схему из цветов выше.</td></tr>

<tr><td><code>terminal-history</code></td><td>5000</td>
<td>Размер истории прокрутки терминала в строках.</td></tr>

<tr><td><code>window-width</code></td><td>1000</td>
<td>Ширина окна при запуске.</td></tr>

<tr><td><code>window-height</code></td><td>700</td>
<td>Высота окна при запуске.</td></tr>

<tr><td><code>show-explorer</code></td><td>true</td>
<td>Показывать дерево проекта слева при запуске.</td></tr>

<tr><td><code>show-terminal</code></td><td>true</td>
<td>Показывать терминал снизу при запуске.</td></tr>

<tr><td><code>explorer-root</code></td><td>(домашняя папка)</td>
<td>Начальная папка дерева проекта — первый workspace, если
<code>workspaces.json</code> ещё не создан. Пусто — домашняя папка.</td></tr>

<tr><td><code>git-status</code></td><td>true</td>
<td>Подсветка git-статусов файлов в проводнике. Требуется установленный
<code>git</code> в <code>PATH</code>.</td></tr>

<tr><td><code>git-refresh-ms</code></td><td>3000</td>
<td>Период фонового обновления git-статусов, миллисекунды (минимум 500).</td></tr>

<tr><td><code>ui-theme</code></td><td>dark</td>
<td>Готовая тема интерфейса: <code>dark</code>, <code>light</code> или
<code>auto</code> (следовать системной палитре).</td></tr>

<tr><td><code>ui-font</code></td><td>(системный)</td>
<td>Шрифт меню, панелей, дерева и статусбара. Пусто — <code>sans-serif</code>.</td></tr>

<tr><td><code>ui-font-size</code></td><td>13</td>
<td>Размер шрифта интерфейса в пикселях.</td></tr>

<tr><td><code>ui-radius</code></td><td>10</td>
<td>Скругление углов кнопок, меню, панелей, заголовков доков и выделения
в дереве.</td></tr>

<tr><td><code>ui-qss-file</code></td><td>(пусто)</td>
<td>Свой QSS-файл вместо встроенной темы. Относительный путь ищется рядом с
<code>editor.conf</code>. Доступны токены <code>@bg@</code>,
<code>@fg@</code>, <code>@accent@</code> и другие — полный список в шаблоне
конфига.</td></tr>

<tr><td><code>ui-background</code>,<br><code>ui-foreground</code>,<br>
<code>ui-panel</code>,<br><code>ui-border</code>,<br>
<code>ui-accent</code></td><td>(из темы)</td>
<td>Точечное переопределение цветов темы. Пусто — взять из
<code>ui-theme</code>.</td></tr>

<tr><td><code>markdown-font</code></td><td>sans-serif</td>
<td>Шрифт отрендеренного Markdown. Колонка текста центрируется по ширине
окна с ограничением <code>markdown-max-width</code>.</td></tr>

<tr><td><code>markdown-font-size</code></td><td>15</td>
<td>Базовый размер текста в режиме рендера, px.</td></tr>

<tr><td><code>markdown-line-height</code></td><td>1.65</td>
<td>Межстрочный интервал документа.</td></tr>

<tr><td><code>markdown-max-width</code></td><td>820</td>
<td>Максимальная ширина колонки текста в режиме рендера, px.</td></tr>

<tr><td><code>markdown-padding</code></td><td>28</td>
<td>Внутренние отступы страницы рендера, px.</td></tr>

<tr><td><code>markdown-h1-scale</code></td><td>1.75</td>
<td>Размер H1 относительно базового текста. Уменьшите, если заголовок
кажется слишком крупным.</td></tr>

<tr><td><code>markdown-h2-scale</code></td><td>1.40</td>
<td>Размер H2 относительно базового текста.</td></tr>

<tr><td><code>markdown-h3-scale</code></td><td>1.18</td>
<td>Размер H3 относительно базового текста. H4–H6 имеют фиксированные
размеры (1em, .92em, .88em).</td></tr>

<tr><td><code>markdown-background</code>,<br>
<code>markdown-foreground</code>,<br>
<code>markdown-link</code></td><td>(из темы)</td>
<td>Цвета фона, текста и ссылок документа. Пусто — взять из темы
(фон/текст — из <code>background</code>/<code>foreground</code>).</td></tr>

<tr><td><code>markdown-highlight</code></td><td>true</td>
<td>Подсветка синтаксиса Markdown в режиме написания: заголовки, списки,
цитаты, ссылки, выделение, inline-код и блоки кода.</td></tr>

<tr><td><code>markdown-highlight-heading</code>,<br>
<code>markdown-highlight-link</code>,<br>
<code>markdown-highlight-code</code>,<br>
<code>markdown-highlight-quote</code>,<br>
<code>markdown-highlight-list</code></td><td>(из темы)</td>
<td>Цвета подсветки. Пусто — автоматически подобрать под текущую тему.
Работают и в dark, и в light.</td></tr>

<tr><td><code>markdown-css-file</code></td><td>(пусто)</td>
<td>Путь к CSS-файлу, который добавляется к стилям рендера. Позволяет
полностью переопределить оформление Markdown. Относительный путь ищется
рядом с <code>editor.conf</code>.</td></tr>
</table>

<h2>4. Workspaces</h2>
<p>Проводник умеет работать с несколькими папками-проектами. Переключатель
workspaces находится в заголовке проводника:</p>
<ul>
  <li><b>Выпадающий список</b> — активный workspace; выбор переключает дерево
      проекта и рабочую папку терминала.</li>
  <li><b>+</b> — открыть папку как новый workspace (то же, что
      <b>File → Workspaces → Open Folder as Workspace…</b>).</li>
  <li><b>…</b> — меню действий: переименовать, удалить, следующий/предыдущий
      workspace.</li>
</ul>
<p>Те же действия доступны в меню <b>File → Workspaces</b>. Список рабочих папок
и индекс активной хранятся в <code>workspaces.json</code> рядом с
<code>editor.conf</code> (обычно <code>~/.config/simpleeditor/workspaces.json</code>).
При следующем запуске открывается последний использованный workspace; если
папка была удалена, выбирается первый существующий.</p>
<p>Переключение — <code>Ctrl+PgDown</code> / <code>Ctrl+PgUp</code> или через
список в заголовке проводника (в <code>editor.conf</code> можно писать и
<code>Ctrl+PageDown</code> / <code>Ctrl+PageUp</code> — обе формы понимаются).
Удалить можно любой workspace, кроме последнего.</p>

<h2>5. Действия для биндов</h2>
<p>Слева — имя действия для строки <code>bind</code>, справа — что оно делает.</p>
<table>
<tr><th>Действие</th><th>Описание</th></tr>
<tr><td><code>new-file</code></td><td>Создать файл в выбранной папке проводника.</td></tr>
<tr><td><code>new-folder</code></td><td>Создать папку в выбранной папке проводника.</td></tr>
<tr><td><code>open-file</code></td><td>Открыть файл.</td></tr>
<tr><td><code>open-folder</code></td><td>Открыть папку как новый workspace.</td></tr>
<tr><td><code>workspace-rename</code></td><td>Переименовать активный workspace.</td></tr>
<tr><td><code>workspace-remove</code></td><td>Удалить активный workspace из списка.</td></tr>
<tr><td><code>workspace-next</code></td><td>Переключиться на следующий workspace.</td></tr>
<tr><td><code>workspace-prev</code></td><td>Переключиться на предыдущий workspace.</td></tr>
<tr><td><code>save-file</code></td><td>Сохранить текущий файл.</td></tr>
<tr><td><code>close-file</code></td><td>Закрыть файл (очистить редактор).</td></tr>
<tr><td><code>close-folder</code></td><td>Скрыть дерево проекта.</td></tr>
<tr><td><code>toggle-explorer</code></td><td>Показать/скрыть дерево проекта слева.</td></tr>
<tr><td><code>toggle-terminal</code></td><td>Показать/скрыть встроенный терминал снизу.</td></tr>
<tr><td><code>view-raw</code></td><td>Режим Markdown как обычный ASCII-текст.</td></tr>
<tr><td><code>view-render</code></td><td>Красивый рендер Markdown (как на GitHub).</td></tr>
<tr><td><code>graph</code></td><td>Открыть граф заметок workspace.</td></tr>
<tr><td><code>reload-config</code></td><td>Перечитать конфиг и применить настройки.</td></tr>
<tr><td><code>open-config</code></td><td>Открыть файл конфигурации в редакторе.</td></tr>
<tr><td><code>help</code></td><td>Открыть эту справку (встроенная страница).</td></tr>
<tr><td><code>back-to-editor</code></td><td>Вернуться из справки в редактор.</td></tr>
<tr><td><code>quit</code></td><td>Выйти из программы.</td></tr>
</table>

<h2>6. Бинды по умолчанию</h2>
<pre>bind = Ctrl+N, new-file
bind = Ctrl+Shift+N, new-folder
bind = Ctrl+O, open-file
bind = Ctrl+Shift+O, open-folder
bind = Ctrl+S, save-file
bind = Ctrl+W, close-file
bind = Ctrl+Shift+W, close-folder
bind = Ctrl+Q, quit
bind = Ctrl+Shift+E, toggle-explorer
bind = Ctrl+Shift+T, toggle-terminal
bind = Ctrl+PgDown, workspace-next
bind = Ctrl+PgUp, workspace-prev
bind = Ctrl+1, view-raw
bind = Ctrl+2, view-render
bind = Ctrl+G, graph
bind = F5, reload-config
bind = F1, help
bind = Esc, back-to-editor</pre>
<p>Формат комбинации — как в Qt: <code>Ctrl+Shift+E</code>,
<code>Alt+F4</code>, <code>F1</code>, <code>Ctrl+1</code>. Можно задать
несколько биндов для одного действия — просто повторите строку.</p>

<h2>7. Два режима Markdown</h2>
<ul>
  <li><b>Markdown (raw / ASCII)</b> — обычный текстовый редактор с подсветкой
      синтаксиса Markdown: заголовки, списки, ссылки, цитаты, выделение,
      inline-код и блоки кода. Здесь вы редактируете исходный Markdown.</li>
  <li><b>Markdown (rendered)</b> — аккуратный рендер в духе GitHub: колонка
      текста центрируется по ширине окна, заголовки H1–H6 (H1/H2 с
      подчёркиванием), вложенные и нумерованные списки, списки задач
      <code>- [x]</code>, таблицы с выравниванием колонок и чередованием фона,
      цитаты с акцентной полосой, блоки кода с меткой языка, inline-код,
      ссылки и автоссылки, изображения (локальные масштабируются
      под ширину колонки), горизонтальные линии. Длинные строки в блоках кода
      не растягивают страницу: блок кода прокручивается горизонтально сам
      (Shift+колесо, горизонтальная прокрутка тачпада или полоса прокрутки
      внутри блока). Редактирование выполняется в raw-режиме, затем
      переключитесь обратно (<code>Ctrl+2</code>).</li>
</ul>
<h3>Изображения</h3>
<p>Файлы изображений (PNG, JPEG, GIF, WebP, TIFF, BMP, ICO, SVG и т.п.)
открываются в отдельной странице просмотра, а не как текст. Изображение
вписывается в окно; <code>Ctrl</code>+колесо масштабирует, двойной клик
переключает «вписать / 100%», при увеличении картинку можно перетаскивать
мышью. В этом режиме сохранение отключено — файл только просматривается.</p>
<h3>Ссылки между заметками и граф</h3>
<p>В отрендеренном Markdown работают обычные относительные ссылки
<code>[текст](other.md)</code> и ссылки в стиле Obsidian
<code>[[Заметка]]</code>, <code>[[Заметка|подпись]]</code>,
<code>[[Заметка#Заголовок]]</code>. Если файл не указан с расширением,
он ищется по имени в текущем workspace. Клик открывает документ в редакторе,
внешние ссылки открываются браузером.</p>
<p><b>View → Graph View</b> (<code>Ctrl+G</code>) показывает граф связей между
Markdown-заметками workspace: узлы — файлы, линии — ссылки. Клик по узлу
открывает заметку, узел можно перетащить мышью и закрепить в нужном месте;
колесо масштабирует, перетаскивание по фону двигает граф, двойной клик по
пустому месту вписывает его в окно. Индекс строится в фоне порциями и хранит
только пути, имена и связи, поэтому большие папки не занимают много памяти и
не подвешивают интерфейс.</p>
<h3>Mermaid</h3>
<p>Блок кода с языком <code>mermaid</code> рендерится как диаграмма:
flowchart/graph, sequenceDiagram, classDiagram, stateDiagram, erDiagram,
pie, gantt и другие типы, которые поддерживает встроенный рендерер
<code>mmdr</code>. Рендер работает офлайн, без Node.js и браузера. Если
диаграмма не распознана, показывается сообщение об ошибке — исходный код
всегда доступен в режиме <code>Markdown (ASCII)</code>.</p>

<h2>8. Полный пример конфига</h2>
<pre># внешний вид редактора
font = JetBrains Mono
font-size = 13
background = #1b1e24
foreground = #d7dae0
tab-width = 4
word-wrap = false
default-view = render

# тема интерфейса (QSS)
ui-theme = dark
ui-font =
ui-font-size = 13
ui-radius = 10
ui-qss-file =

# встроенный терминал
terminal-shell =
terminal-font = monospace
terminal-font-size = 11
terminal-background = #1e1e1e
terminal-foreground = #d0d0d0
terminal-color-scheme =
terminal-history = 5000

# окно и панели
window-width = 1200
window-height = 800
show-explorer = true
show-terminal = true
explorer-root = /home/user/projects
git-status = true
git-refresh-ms = 3000

# markdown
markdown-font = Inter
markdown-font-size = 15
markdown-line-height = 1.65
markdown-max-width = 820
markdown-padding = 28
markdown-h1-scale = 1.75
markdown-h2-scale = 1.40
markdown-h3-scale = 1.18
markdown-highlight = true
markdown-highlight-heading =
markdown-highlight-link =
markdown-highlight-code =
markdown-highlight-quote =
markdown-highlight-list =
markdown-css-file =

# бинды
bind = Ctrl+N, new-file
bind = Ctrl+Shift+N, new-folder
bind = Ctrl+O, open-file
bind = Ctrl+S, save-file
bind = Ctrl+Q, quit
bind = Ctrl+Shift+E, toggle-explorer
bind = Ctrl+Shift+T, toggle-terminal
bind = Ctrl+1, view-raw
bind = Ctrl+2, view-render
bind = Ctrl+G, graph
bind = F5, reload-config
bind = F1, help
bind = Esc, back-to-editor</pre>

<h2>9. Пакет для Void Linux</h2>
<p>Пакет собирается в каталоге проекта:</p>
<pre>cd /путь/к/проекту
./package.sh</pre>
<p>Готовый пакет <code>.xbps</code> и локальный репозиторий появятся в
<code>dist/</code>. Установка:</p>
<pre>sudo xbps-install -R /путь/к/проекту/dist simpleeditor</pre>

<h2>10. Встроенный терминал</h2>
<p>Терминал находится <b>внутри окна</b> — это нижняя dock-панель. Он работает
через настоящий PTY и эмуляцию терминала (библиотека QTermWidget), поэтому
поддерживает цвета, стрелки, <code>Ctrl+C</code>, интерактивные программы вроде
<code>vim</code>, <code>htop</code>, <code>top</code> и т.п.</p>
<pre>terminal-shell = /bin/bash
terminal-font = JetBrains Mono
terminal-font-size = 12
terminal-background = #111111
terminal-foreground = #e0e0e0
terminal-history = 5000</pre>
<p>Панель можно перетаскивать и менять её размер, как и проводник: заголовок
панели работает как ручка перетаскивания, а разделитель — для изменения
размера. Кнопок закрытия и открепления у панелей нет, чтобы заголовки были
чище; показать/скрыть панели можно через меню <b>View</b> или клавишами
<code>Ctrl+Shift+T</code> (терминал) и <code>Ctrl+Shift+E</code> (проводник).
Стартовая папка терминала — папка открытого файла или активный workspace.</p>
<p>Встроить окно alacritty/kitty в Qt-приложение под Wayland нельзя: Wayland
не предоставляет механизма встраивания чужих окон. Поэтому используется
собственный настоящий терминал-виджет, а не внешняя программа.</p>

<h2>11. Темы и оформление</h2>
<p>Весь интерфейс оформляется через QSS — аналог CSS для Qt. Встроенная тема
<code>dark</code> задаёт цвета меню, панелей, дерева, статусбара, полос
прокрутки и области документа.</p>
<ul>
  <li><code>ui-theme = dark | light | auto</code> — выбрать готовую палитру.</li>
  <li><code>ui-accent = #4c8dff</code> — акцентный цвет (выделение, наведение,
      нажатия).</li>
  <li><code>ui-qss-file = my.qss</code> — свой файл. Он копируется из
      <code>/usr/share/simpleeditor/style.qss</code> как основа; токены вида
      <code>@bg@</code>, <code>@fg@</code>, <code>@panel@</code>,
      <code>@border@</code>, <code>@accent@</code>, <code>@radius@</code>
      подставляются автоматически.</li>
</ul>
<p>В режиме написания работает подсветка Markdown. Её можно выключить
ключом <code>markdown-highlight = false</code>. Цвета заголовков, ссылок,
кода, цитат и маркеров списков по умолчанию выводятся из темы, но их можно
задать вручную ключами <code>markdown-highlight-*</code>.</p>
<p>Оформление отрендеренного Markdown отвязано от темы: базовый размер задаёт
<code>markdown-font-size</code>, а размеры заголовков — множители
<code>markdown-h1-scale</code>, <code>markdown-h2-scale</code>,
<code>markdown-h3-scale</code>. Поэтому можно независимо сделать текст крупнее,
а заголовки — компактнее. Ширина колонки и отступы регулируются
<code>markdown-max-width</code> и <code>markdown-padding</code>.</p>

<h2>12. Git и создание файлов в проводнике</h2>
<p>Если открытая папка находится внутри git-репозитория (и в системе есть
<code>git</code>), проводник подсвечивает имена файлов по их состоянию —
как в VS Code. Статус читается в фоне, поэтому интерфейс не подвисает;
период обновления задаёт <code>git-refresh-ms</code>.</p>
<table>
<tr><th>Цвет</th><th>Состояние</th></tr>
<tr><td>Жёлтый</td><td>Файл изменён в рабочей копии (ещё не в индексе).</td></tr>
<tr><td>Бирюзовый</td><td>Изменения добавлены в индекс (<code>git add</code>), готовы к коммиту.</td></tr>
<tr><td>Синий</td><td>Есть локальные коммиты с этим файлом, но ветка ещё не запушена
    (впереди upstream).</td></tr>
<tr><td>Зелёный</td><td>Неотслеживаемый новый файл (<code>??</code>).</td></tr>
<tr><td>Красный</td><td>Удаление или конфликт слияния (конфликт выделяется жирным).</td></tr>
<tr><td>Без подсветки</td><td>Файл чистый или уже запушен — всё актуально.</td></tr>
</table>
<p>Если ни один из уровней не нужен, отключите подсветку:
<code>git-status = false</code>. Наведите курсор на файл — в подсказке будет
точное состояние. Git-подсветка работает и в тёмной, и в светлой теме.</p>
<p>Создать файл или папку можно через меню <b>File → New File / New Folder</b>,
горячими клавишами <code>Ctrl+N</code> / <code>Ctrl+Shift+N</code> или правым
кликом по проводнику. Новый объект создаётся в выбранной папке (если выбран
файл — рядом с ним). После создания файл сразу появляется в дереве, а git
подсвечивает его как неотслеживаемый.</p>

<h2>13. Ограничения</h2>
<p>Нет полноценной подсветки языков программирования внутри блоков кода:
подсвечивается сама Markdown-разметка. Акцент сделан на лёгкость и
полноценный Markdown-рендер. Внешний вид и поведение настраиваются одним
конфигом.</p>

<h2>14. Wayland</h2>
<p>Приложение корректно работает под Wayland через Qt6 (плагин
<code>wayland</code>). Задаётся стабильный <code>app_id</code>
(<code>simpleeditor</code>), поэтому окно правильно сопоставляется с
<code>simpleeditor.desktop</code> — работают иконка в панели задач, закрепление
и переключение окон. Иконка приложения встроена в бинарник.</p>

</body></html>
)HTML");
    html.replace("@bg@", colors.background);
    html.replace("@fg@", colors.foreground);
    html.replace("@panel@", colors.panel);
    html.replace("@border@", colors.border);
    html.replace("@code@", colors.code);
    html.replace("@accent@", colors.accent);
    return html;
}
