/**
 * @file dp_app_mntactionlogtab.h
 * @brief Maintenance panel — Action Log browser tab.
 *
 * Lists action log files in the current day's reports directory.
 * Selecting a file loads it into a table view, sorted newest-entry first.
 * The user can browse to alternate directories with the Browse button.
 */

#ifndef DP_APP_MNTACTIONLOGTAB_H
#define DP_APP_MNTACTIONLOGTAB_H

#include <QWidget>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class MntActionLogTab; }
QT_END_NAMESPACE

/**
 * @class MntActionLogTab
 * @brief Action Log browser for the Maintenance panel.
 */
class MntActionLogTab : public QWidget
{
    Q_OBJECT

public:
    /** @brief Constructs the tab and loads the current day's action log directory. */
    explicit MntActionLogTab(QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~MntActionLogTab();

private slots:
    /** @brief Opens a directory chooser and rebuilds the file list. */
    void onBrowseActionClicked();

    /** @brief Loads the selected log file into tblActionLog, sorted newest first. */
    void onActionFileSelected(int index);

private:
    /** @brief Populates lstActionFiles from the given directory. */
    void buildFileList(const QString &dir);

    Ui::MntActionLogTab *m_ui;
    QString              m_currentDir; /**< Currently browsed directory. */
};

#endif /* DP_APP_MNTACTIONLOGTAB_H */
