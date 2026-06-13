/**
 * @file dp_app_aboutpage.h
 * @brief About page — application information display.
 *
 * Displays company information, product identifiers, FPGA details,
 * application version, CRC32 self-checksum, and build metadata.
 * The CRC32 is computed at construction time from the running executable.
 */

#ifndef DP_APP_ABOUTPAGE_H
#define DP_APP_ABOUTPAGE_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class AboutPage; }
QT_END_NAMESPACE

/**
 * @class AboutPage
 * @brief Read-only informational page for the Home window.
 *
 * All fields are populated in the constructor. No user interaction
 * is provided — this page is display-only.
 */
class AboutPage : public QWidget
{
    Q_OBJECT

public:
    /** @brief Constructs the page and populates all information fields. */
    explicit AboutPage(QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~AboutPage();

private:
    /** @brief Fills all label fields with static and computed values. */
    void populateFields();

    Ui::AboutPage *m_ui;
};

#endif /* DP_APP_ABOUTPAGE_H */
