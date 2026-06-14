/**
 * @file dp_app_mntmanualtab.h
 * @brief Maintenance panel — Manual Operations tab.
 *
 * Provides two independent sub-panels:
 *   Sequential Execution — build and execute a table of register operations.
 *   Register Read/Write  — single register operation with immediate feedback.
 *
 * Both panels write entries to a dated maintenance log file and append them
 * to the live log viewer at the bottom of the tab.
 *
 * Sequence state machine:
 *   Idle   → Running : Go clicked
 *   Running → Paused : Hold clicked
 *   Paused  → Running : Go clicked (resume from current row)
 *   Running → Idle   : Stop clicked or all rows executed
 *   Paused  → Idle   : Stop clicked
 */

#ifndef DP_APP_MNTMANUALTAB_H
#define DP_APP_MNTMANUALTAB_H

#include <QWidget>
#include <QString>
#include <fstream>

QT_BEGIN_NAMESPACE
namespace Ui { class MntManualTab; }
QT_END_NAMESPACE

class ProductWrapper;
class QTimer;

/**
 * @class MntManualTab
 * @brief Manual Operations tab for the Maintenance panel.
 */
class MntManualTab : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the tab.
     * @param username  Authenticated username for log records.
     * @param wrapper   Product wrapper for register access; may be nullptr (R/W logs FAILURE).
     * @param parent    Parent widget.
     */
    explicit MntManualTab(const QString &username,
                          ProductWrapper *wrapper,
                          QWidget *parent = nullptr);

    /** @brief Destructor. Stops timer and closes any open maintenance log file. */
    ~MntManualTab();

private slots:
    /** @brief Enables/disables Write Data field and relabels Execute button. */
    void onRdoReadToggled(bool checked);

    /** @brief Executes a single register read or write. */
    void onBtnExecuteClicked();

    /** @brief Appends a default row to the sequence table. */
    void onBtnAddRowClicked();

    /** @brief Removes the currently selected row from the sequence table. */
    void onBtnDeleteRowClicked();

    /** @brief Imports a semicolon-delimited CSV sequence file. */
    void onBtnImportClicked();

    /** @brief Exports the current sequence table to a semicolon-delimited CSV file. */
    void onBtnExportClicked();

    /** @brief Starts or resumes sequence execution from the current row. */
    void onBtnGoClicked();

    /** @brief Pauses sequence execution, maintaining the current row. */
    void onBtnHoldClicked();

    /** @brief Stops sequence execution and resets cursor to row 0. */
    void onBtnStopClicked();

    /** @brief Executes the current sequence row then schedules the next. */
    void onSequenceTimer();

private:
    /** @brief Sequence execution state. */
    enum class SeqState { Idle, Running, Paused };

    /** @brief Data extracted from one sequence table row. */
    struct RowData {
        QString action;    /**< "READ" or "WRITE"           */
        quint16 regAddr;   /**< Register address            */
        quint16 writeData; /**< Write value (WRITE only)    */
        int     delayMs;   /**< Delay before next row (ms)  */
        int     dataCount; /**< Repeated read count         */
        QString seqName;   /**< Sequence name (max 4 chars) */
    };

    /** @brief Inserts a fully populated row with cell widgets into tblSequence. */
    void addTableRow(const QString &action, const QString &reg,
                     const QString &data,   int delay,
                     int count,             const QString &name);

    /** @brief Reads and validates one row from tblSequence. Returns false on error. */
    bool readTableRow(int row, RowData &out) const;

    /** @brief Updates button enable states to match the given state. */
    void applySeqState(SeqState state);

    /** @brief Appends text to the live log viewer and the open maintenance log file. */
    void appendLog(const QString &entry);

    /** @brief Opens a dated maintenance log file. Returns false on failure. */
    bool openMaintenanceLog(const QString &seqName);

    /** @brief Flushes and closes the maintenance log file if open. */
    void closeMaintenanceLog();

    /** @brief Returns the current time as "hh:mm:ss:zzz". */
    static QString currentTimestamp();

    Ui::MntManualTab *m_ui;
    ProductWrapper   *m_comm;       /**< Product wrapper (may be nullptr). */
    QString           m_username;
    QString           m_productId;  /**< Product identifier from settings.ini. */
    QString           m_reportsDir; /**< Base reports directory.               */

    SeqState m_seqState;   /**< Current execution state.    */
    int      m_seqRow;     /**< Current row index.          */
    QTimer  *m_seqTimer;   /**< Single-shot inter-row timer. */

    std::ofstream m_logFile; /**< Open maintenance log for the current session. */
};

#endif /* DP_APP_MNTMANUALTAB_H */
