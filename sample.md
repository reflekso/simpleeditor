# SimpleEditor

A lightweight, configurable **Qt6 code & Markdown editor** with workspaces,
an embedded terminal and GitHub-style rendering.

Edit this file in **Markdown (ASCII)** (`Ctrl+1`) and switch to
**Markdown (Rendered)** (`Ctrl+2`) to see it nicely formatted.

> SimpleEditor is designed to stay small and fast — no Electron, no bloat.
> Only Qt6, QTermWidget and one `editor.conf`.

## Features

- **Workspaces** — switch between project folders from the explorer header
  (`Ctrl+PgDown` / `Ctrl+PgUp`); the last one is restored on start
- **Two Markdown modes** — *raw ASCII* with syntax highlighting and *rendered*
  output in a comfortable centered column
- **Git statuses** right in the project tree
- **Embedded terminal** with a real PTY (`vim`, `htop`, colors)
- **Everything configurable** through `editor.conf`

## Quick start

1. Open a folder as a workspace
2. Create a file with `Ctrl+N`
3. Edit in raw mode
4. Press `Ctrl+2` to preview the result

## Code

```cpp
#include <iostream>

int main() {
    std::cout << "Hello, SimpleEditor!" << std::endl;
    return 0;
}
```

Inline code looks like `ui-radius = 10`, a link like
[Qt documentation](https://doc.qt.io/), and text can be **bold**,
*italic*, ~~strikethrough~~ or ***both***.

## Mermaid

```mermaid
flowchart LR
    A[Markdown] --> B[SimpleEditor] --> C[Diagram]
```

### Lists

- Fast and lightweight
- Single-column explorer
  - Nested items are supported
  - So are ordered lists:

1. First step
2. Second step
   1. Nested step
3. Third step

- [x] Markdown renderer
- [x] Workspaces
- [ ] Your next idea

### Table

| Feature    | Status | Notes                    |
|:-----------|:------:|-------------------------:|
| Markdown   | Done   | Centered column, tables  |
| Terminal   | Done   | Real PTY via QTermWidget |
| Workspaces | Done   | Restored on start        |
| Config     | Done   | Reload with `F5`         |

---

Made with Qt6.
