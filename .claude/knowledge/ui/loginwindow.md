# LoginWindow Knowledge

## Files

- `ui/dp_app_loginwindow.ui`
- `ui/dp_app_loginwindow.h`
- `ui/dp_app_loginwindow.cpp`

## Class

`LoginWindow : public QDialog`

## Purpose

Authentication gate. Validates username/password before granting access to HomeWindow.

## UI Layout

QDialog (320×190) — QVBoxLayout:
- QFormLayout: `cmbUsername` (QComboBox) + `edtPassword` (QLineEdit, echoMode=Password)
- `lblError` — hidden by default; red stylesheet; shown on failed auth
- QHBoxLayout: spacer + `btnLogin` (default=true) + `btnExit`

## Signals

| Signal | Emitted When |
|--------|-------------|
| `sigLoginSucceeded(const QString &username)` | Credentials validated; carries the authenticated username |

## Slots

| Slot | Trigger |
|------|---------|
| `onLoginClicked()` | btnLogin clicked or edtPassword returnPressed |
| `onExitClicked()` | btnExit clicked → `QApplication::quit()` |

## Credentials

Hardcoded in anonymous namespace (`s_credentials[]`):
- `admin` / `admin`
- `user` / `user`

`validateCredentials()` uses `QLatin1String` comparison (no heap allocation).

## Dependencies

- Qt6 Widgets (QDialog, QPushButton, QLineEdit, QComboBox, QLabel)
- `ui_dp_app_loginwindow.h` (AUTOUIC generated)

## Thread

UI thread only.
