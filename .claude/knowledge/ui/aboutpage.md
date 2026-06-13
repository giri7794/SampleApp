# AboutPage Knowledge

## Files

- `ui/dp_app_aboutpage.ui`
- `ui/dp_app_aboutpage.h`
- `ui/dp_app_aboutpage.cpp`

## Class

`AboutPage : public QWidget`

## Purpose

Displays static product/build information and a live CRC32 self-checksum of the running executable.

## UI Layout

QWidget (600×460) — QVBoxLayout:
- `lblTitle` — bold 18px, centered
- `lineSeparator` QFrame (HLine)
- QFormLayout (13 rows):

| Row | Label Text | Value Widget |
|-----|-----------|-------------|
| 0 | Company Name | `lblCompanyName` |
| 1 | Address | `lblCompanyAddress` |
| 2 | Copyright | `lblCopyright` |
| 3 | Year of Publish | `lblYearOfPublish` |
| 4 | — | separator line |
| 5 | Product ID | `lblProductId` |
| 6 | Product Version | `lblProductVersion` |
| 7 | FPGA Type ID | `lblFpgaTypeId` |
| 8 | FPGA Firmware Version | `lblFpgaFirmwareVersion` |
| 9 | App Version | `lblAppVersion` |
| 10 | App CRC32 | `lblAppCRC32` |
| 11 | Build Date | `lblBuildDate` |
| 12 | Build Time | `lblBuildTime` |

- Vertical spacer at bottom

## CRC32 Self-Check

`computeFileCRC32(QCoreApplication::applicationFilePath().toStdString().c_str(), crc)`

Formatted as `0xXXXXXXXX` (8 hex digits, uppercase). Falls back to `"N/A"` on error.

CRC32 algorithm: IEEE 802.3, polynomial 0xEDB88320, bitwise (no lookup table). See `common/Checksum.cpp`.

## Static Constants (in .cpp)

All product strings defined as `static const char *const` in the translation unit:
`APP_COMPANY_NAME`, `APP_COMPANY_ADDRESS`, `APP_COPYRIGHT`, `APP_PRODUCT_ID`,
`APP_PRODUCT_VERSION`, `APP_FPGA_TYPE_ID`, `APP_FPGA_FW_VERSION`, `APP_VERSION`

Year of publish extracted from `__DATE__` via `extractYear()` (last 4 characters).

## Dependencies

- Qt6 Widgets (QWidget, QLabel)
- `ui_dp_app_aboutpage.h` (AUTOUIC generated)
- `common/Checksum.h` (computeFileCRC32)
- `QCoreApplication::applicationFilePath()`

## Thread

UI thread only. CRC32 computed once in constructor; may block briefly on large executables.
