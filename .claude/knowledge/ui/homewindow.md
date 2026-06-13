# HomeWindow Knowledge

## Files

- `ui/dp_app_homewindow.ui`
- `ui/dp_app_homewindow.h`
- `ui/dp_app_homewindow.cpp`

## Class

`HomeWindow : public QMainWindow`

## Constructor Signature

`explicit HomeWindow(const QString &username, QWidget *parent = nullptr)`

Username drives role-based nav visibility and footer label (shown uppercase).

## Purpose

Main application shell after successful login. Provides:
- **Header bar** — hamburger menu toggle + static product name ("dp_app"), center-aligned
- **Sidebar** — QListWidget with icon+text entries; Administrator entry visible only to admin; collapsible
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
        │       ├── lblPageHeader  QLabel (bold 13pt, AlignCenter, text="dp_app", STATIC)
        │       └── headerBalancer fixed spacer (44 px — balances btnMenu for true centering)
        ├── wgtBody    QWidget  [stretch]
        │   └── QHBoxLayout (margin=0, spacing=0)
        │       ├── lstNavigation  QListWidget [160 px default fixed width]
        │       └── stkPages       QStackedWidget
        │           ├── pageAdministrator  QWidget [index 0, placeholder]
        │           ├── pageHome           QWidget [index 1, placeholder]
        │           ├── pageConfiguration  QWidget [index 2, placeholder]
        │           └── pageMaintenance    QWidget [index 3, placeholder]
        └── wgtFooter  QWidget  [32 px fixed height]
            └── QHBoxLayout
                ├── lblDate        QLabel
                ├── lblTime        QLabel
                ├── lblElapsedTime QLabel
                ├── [stretch]
                └── lblLoginUser   QLabel
```

## Pages (stkPages)

| Index | Widget | Source | Nav label |
|-------|--------|--------|-----------|
| 0 | pageAdministrator | `.ui` placeholder | Administrator (admin only) |
| 1 | pageHome | `.ui` placeholder | Home |
| 2 | pageConfiguration | `.ui` placeholder | Configuration |
| 3 | pageMaintenance | `.ui` placeholder | Maintenance |
| 4 | AboutPage | added in constructor | About |

Default page: index 4 (About).

## Navigation Table (NAV_ENTRIES, in `dp_app_homewindow.cpp`)

Defined in anonymous namespace. Drives `setupNavigation()`.

| NAV_ENTRIES[i] | Label | Icon | pageIndex | adminOnly |
|----------------|-------|------|-----------|-----------|
| 0 | Administrator | SP_ComputerIcon | 0 | true |
| 1 | Home | SP_DesktopIcon | 1 | false |
| 2 | Configuration | SP_FileDialogDetailedView | 2 | false |
| 3 | Maintenance | SP_MessageBoxWarning | 3 | false |
| 4 | About | SP_MessageBoxInformation | 4 | false |

## Role-Based Navigation

`setupNavigation()` checks `m_username.compare("admin", Qt::CaseInsensitive)`.
- Admin sees: Administrator, Home, Configuration, Maintenance, About (5 entries)
- Non-admin sees: Home, Configuration, Maintenance, About (4 entries)

## Nav Indirection Maps

`m_navPageMap[row]`  → stkPages index for that nav row
`m_navEntryMap[row]` → NAV_ENTRIES[] index for that nav row
`m_navCount`         → number of active entries in lstNavigation

These arrays decouple nav list row from stkPages index, enabling the admin-conditional skip.

## Page Header

`lblPageHeader` is **static** — always shows "dp_app". It is set once in the `.ui` file and never updated by code. `onPageChanged()` does NOT update it.

## Sidebar States

| State | Width | Item text |
|-------|-------|-----------|
| Expanded (default) | 160 px | label text (from `NAV_ENTRIES[m_navEntryMap[i]].label`) |
| Folded | 48 px | text cleared (icon only) |

## Signals / Slots

| Slot | Trigger |
|------|---------|
| `onMenuClicked()` | btnMenu.clicked() |
| `onPageChanged(int)` | lstNavigation.currentRowChanged(int) — connected after default row |
| `onTimerTick()` | QTimer::timeout (1 s) + immediate call in constructor |

## Timer / Elapsed Time

`m_elapsedSeconds` initialised to -1. First `onTimerTick()` increments to 0 → displays "Elapsed: 00:00:00".

## Dependencies

- Qt6 Widgets (QMainWindow, QListWidget, QStackedWidget, QPushButton, QLabel, QTimer, QDateTime, QStyle)
- `ui_dp_app_homewindow.h` (AUTOUIC)
- `dp_app_aboutpage.h` (AboutPage)

## Thread

UI thread only.
