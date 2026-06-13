# AboutPage Knowledge

## Files

- `ui/dp_app_aboutpage.ui`
- `ui/dp_app_aboutpage.h`
- `ui/dp_app_aboutpage.cpp`

## Class

`AboutPage : public QWidget`

## Purpose

Displays static product/build information and a live CRC32 self-checksum of the running executable. Rendered as a centred box with two visual sections divided by a horizontal line.

## UI Layout

```
QWidget (AboutPage)
└── QVBoxLayout outerLayout (margin=24, spacing=12)
    ├── lblTitle  QLabel ("About", font-size:18px bold, AlignCenter)
    ├── QHBoxLayout boxRow (spacing=0)
    │   ├── boxSpacerLeft  (horizontal, expanding)
    │   ├── boxFrame  QFrame (StyledPanel/Plain, maxWidth=560)
    │   │   └── QVBoxLayout boxLayout (margin=16, spacing=8)
    │   │       ├── lblSectionProduct  QLabel (bold) — "Product & Application Information"
    │   │       ├── QFormLayout formProduct (hSpacing=24, vSpacing=4) — 8 rows:
    │   │       │     Product ID, Product Version, FPGA Type ID,
    │   │       │     FPGA Firmware Version, App Version, App CRC32,
    │   │       │     Build Date, Build Time
    │   │       ├── lineSeparator  QFrame (HLine/Sunken)
    │   │       ├── lblSectionCompany  QLabel (bold) — "Copyrights & Company Information"
    │   │       └── QFormLayout formCompany (hSpacing=24, vSpacing=4) — 4 rows:
    │   │             Company Name, Company Address, Copyright, Year of Publish
    │   └── boxSpacerRight (horizontal, expanding)
    └── verticalSpacer (vertical, expanding)
```

## Data Widget Names

All referenced by `dp_app_aboutpage.cpp` — must not be renamed:

**Product & Application** (formProduct):
`lblProductId`, `lblProductVersion`, `lblFpgaTypeId`, `lblFpgaFirmwareVersion`,
`lblAppVersion`, `lblAppCRC32`, `lblBuildDate`, `lblBuildTime`

**Company & Copyright** (formCompany):
`lblCompanyName`, `lblCompanyAddress`, `lblCopyright`, `lblYearOfPublish`

## CRC32 Self-Check

`computeFileCRC32(QCoreApplication::applicationFilePath().toStdString().c_str(), crc)`

Formatted as `0xXXXXXXXX` (8 hex digits, uppercase). Falls back to `"N/A"` on error.

CRC32: IEEE 802.3, polynomial 0xEDB88320, bitwise. See `common/Checksum.cpp`.

## Static Constants (in `.cpp`)

`APP_COMPANY_NAME`, `APP_COMPANY_ADDRESS`, `APP_COPYRIGHT`, `APP_PRODUCT_ID`,
`APP_PRODUCT_VERSION`, `APP_FPGA_TYPE_ID`, `APP_FPGA_FW_VERSION`, `APP_VERSION`

Year extracted from `__DATE__` via `extractYear()`.

## Dependencies

- Qt6 Widgets (QWidget, QLabel, QFrame)
- `ui_dp_app_aboutpage.h` (AUTOUIC)
- `common/Checksum.h` (computeFileCRC32)
- `QCoreApplication::applicationFilePath()`

## Thread

UI thread only. CRC32 computed once in constructor.
