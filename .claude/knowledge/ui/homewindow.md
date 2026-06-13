# HomeWindow Knowledge

## Files

- `ui/dp_app_homewindow.ui`
- `ui/dp_app_homewindow.h`
- `ui/dp_app_homewindow.cpp`

## Class

`HomeWindow : public QMainWindow`

## Purpose

Main application shell after successful login. Hosts a `QStackedWidget` that manages multiple pages.

## UI Layout

QMainWindow (800×600):
- centralwidget QWidget → QVBoxLayout (margin=0, spacing=0)
  - `stkPages` QStackedWidget (currentIndex=0)

## Pages (stkPages)

| Index | Widget | Added By |
|-------|--------|----------|
| 0 | `AboutPage` | Constructor |

Future pages are added via `stkPages->addWidget()` and switched with `stkPages->setCurrentIndex()`.

## Ownership

`m_aboutPage` is parented to `HomeWindow`, so Qt deletes it automatically. `m_ui` is deleted in destructor.

## Dependencies

- Qt6 Widgets (QMainWindow, QStackedWidget)
- `ui_dp_app_homewindow.h` (AUTOUIC generated)
- `dp_app_aboutpage.h` (AboutPage)

## Thread

UI thread only.
