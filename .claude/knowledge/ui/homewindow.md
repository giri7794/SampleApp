# HomeWindow Knowledge

## Files

- `ui/dp_app_homewindow.ui`
- `ui/dp_app_homewindow.h`
- `ui/dp_app_homewindow.cpp`

## Class

`HomeWindow : public QMainWindow`

## Constructor Signature

`explicit HomeWindow(const QString &username, QWidget *parent = nullptr)`

Username is displayed in the footer as uppercase.

## Purpose

Main application shell after successful login. Provides:
- **Header bar** — hamburger menu toggle + dynamic page title
- **Sidebar** — QListWidget with icon+text navigation entries; collapsible
- **Content area** — QStackedWidget with one page per nav entry
- **Footer bar** — live date / time / elapsed time (left) + logged-in user (right)

## Layout (`.ui` file)

```
QMainWindow
└── centralwidget QWidget
    └── QVBoxLayout (margin=0, spacing=0)
        ├── wgtHeader  QWidget  [48 px fixed height]
        │   └── QHBoxLayout
        │       ├── btnMenu        QPushButton (flat, checkable)
        │       ├── lblPageHeader  QLabel (bold 13pt)
        │       └── [stretch]
        ├── wgtBody    QWidget  [stretch]
        │   └── QHBoxLayout (margin=0, spacing=0)
        │       ├── lstNavigation  QListWidget [160 px fixed width]
        │       └── stkPages       QStackedWidget
        │           ├── pageConfiguration  QWidget [index 0, placeholder]
        │           ├── pageDisplay        QWidget [index 1, placeholder]
        │           └── pageDebug          QWidget [index 2, placeholder]
        └── wgtFooter  QWidget  [32 px fixed height]
            └── QHBoxLayout
                ├── lblDate        QLabel
                ├── lblTime        QLabel
                ├── lblElapsedTime QLabel
                ├── [stretch]
                └── lblLoginUser   QLabel
```

## Pages (stkPages)

| Index | Widget | Source |
|-------|--------|--------|
| 0 | pageConfiguration | `.ui` placeholder |
| 1 | pageDisplay | `.ui` placeholder |
| 2 | pageDebug | `.ui` placeholder |
| 3 | AboutPage | added in constructor |

Default page: index 3 (About).

## Navigation Table (NAV_ENTRIES)

Defined in anonymous namespace in `.cpp`. Drives both `setupNavigation()` and the page-title mapping.

| Row | Label | Qt Standard Icon | Page Title |
|-----|-------|-----------------|-----------|
| 0 | Configuration | SP_FileDialogDetailedView | Configuration |
| 1 | Display | SP_DesktopIcon | Display |
| 2 | Debug | SP_MessageBoxWarning | Debug |
| 3 | About | SP_MessageBoxInformation | dp_app |

## Sidebar States

| State | Width | Item text |
|-------|-------|-----------|
| Expanded (default) | 160 px | label text shown |
| Folded | 48 px | text cleared (icon only) |

Toggle driven by `btnMenu` (checkable). `onMenuClicked()` calls `setFixedWidth()` and iterates items to clear/restore text.

## Signals / Slots

| Slot | Trigger |
|------|---------|
| `onMenuClicked()` | btnMenu.clicked() |
| `onPageChanged(int)` | lstNavigation.currentRowChanged(int) — connected after default row is set |
| `onTimerTick()` | QTimer::timeout (1 s) + immediate call in constructor |

## Timer / Elapsed Time

`m_elapsedSeconds` initialised to -1. First `onTimerTick()` increments to 0 → displays "Elapsed: 00:00:00". Subsequent timer ticks count up correctly.

Footer date format: `yyyy-MM-dd`. Time format: `HH:mm:ss`. Elapsed: `Elapsed: HH:mm:ss`.

## Dependencies

- Qt6 Widgets (QMainWindow, QListWidget, QStackedWidget, QPushButton, QLabel, QTimer, QDateTime)
- `ui_dp_app_homewindow.h` (AUTOUIC generated)
- `dp_app_aboutpage.h` (AboutPage)

## Thread

UI thread only.
