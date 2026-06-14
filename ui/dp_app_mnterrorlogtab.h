/**
 * @file dp_app_mnterrorlogtab.h
 * @brief Maintenance panel — Error Log browser tab.
 *
 * Lists error log files in the current day's reports directory.
 * Selecting a file loads it into a table view, sorted newest-entry first.
 * The user can browse to alternate directories with the Browse button.
 */

#ifndef DP_APP_MNTERRORLOGTAB_H
#define DP_APP_MNTERRORLOGTAB_H

#include <QWidget>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class MntErrorLogTab; }
QT_END_NAMESPACE

/**
 * @class MntErrorLogTab
 * @brief Error Log browser for the Maintenance panel.
 */
class MntErrorLogTab : public QWidget
{
    Q_OBJECT

public:
    /** @brief Constructs the tab and loads the current day's error log directory. */
    explicit MntErrorLogTab(QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~MntErrorLogTab();

private slots:
    /** @brief Opens a directory chooser and rebuilds the file list. */
    void onBrowseErrorClicked();

    /** @brief Loads the selected log file into tblErrorLog, sorted newest first. */
    void onErrorFileSelected(int index);

private:
    /** @brief Populates lstErrorFiles from the given directory. */
    void buildFileList(const QString &dir);

    Ui::MntErrorLogTab *m_ui;
    QString             m_currentDir; /**< Currently browsed directory. */
};

#endif /* DP_APP_MNTERRORLOGTAB_H */
