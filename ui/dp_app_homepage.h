/**
 * @file dp_app_homepage.h
 * @brief Main operational home screen with dock widget layout.
 *
 * Embedded in HomeWindow as stkPages[1].  Hosts a bottom QToolBar and
 * five QDockWidgets populated from the active ConfigDatabase:
 *
 *   dockDiscreteIn   — Discrete input status (config_discrete_in).     Left top.
 *   dockAnalogOut    — DAC enable/disable and fetch (config_dac).       Left middle.
 *   dockSysConfig    — DAC set-value control (config_dac).              Bottom left.
 *   dockParamDisplay — ADC values + 4-state interlock button (config_adc). Right (large).
 *   dockDiscreteOut  — Discrete output control (config_discrete_out).   Bottom right.
 *
 * Default layout:
 *   +------------------------------------------------------+
 *   | Discrete Inputs      | Parameter Display             |
 *   +----------------------+                               |
 *   | Analog Outputs       |                               |
 *   +----------------------+-------------------------------+
 *   | System Configuration | Discrete Outputs              |
 *   +------------------------------------------------------+
 *   | [Reset] [Read] [Start Acq] [Stop] [Reset Layout]  [LEDs] |
 *   +------------------------------------------------------+
 *
 * Interlock button — 4 states driven by health packet bitmasks:
 *   No Bypass + No Interlock → Green  + "Interlock"
 *   No Bypass + Interlock    → Red    + <error value>
 *   Bypass    + No Interlock → Yellow + "Bypass"
 *   Bypass    + Interlock    → Purple + <error value>
 *
 * DI/DO status cells show LED pixmaps (green/grey) driven from the
 * discreteInStatus / discreteOutStatus fields of each health packet.
 *
 * Role policy:
 *   USER  — view-only; write/control operations invoke AuthDialog.
 *   ADMIN — full control; no additional authentication required.
 *
 * Acquisition:
 *   AcquisitionThread polls readHealth() at 10 ms intervals and emits
 *   sigHealthDataReceived with 7 quint16 fields.
 */

#ifndef DP_APP_HOMEPAGE_H
#define DP_APP_HOMEPAGE_H

#include "common/Types.h"
#include "common/HealthPacket.h"

#include <QMainWindow>
#include <QString>
#include <QVector>
#include <QByteArray>

class ProductWrapper;
class AcquisitionThread;
class QToolBar;
class QDockWidget;
class QTableWidget;
class QPushButton;
class QLabel;

/**
 * @class HomePage
 * @brief Operational home screen; QMainWindow embedded in QStackedWidget.
 */
class HomePage : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the home page and populates dock tables if ConfigDatabase is open.
     * @param username  Authenticated username from login; "admin" grants full control.
     * @param wrapper   Product wrapper for all hardware operations; must outlive this.
     * @param parent    Parent widget (HomeWindow).
     */
    explicit HomePage(const QString &username, ProductWrapper *wrapper,
                      QWidget *parent = nullptr);

    /** @brief Destructor — stops acquisition thread safely before destroying. */
    ~HomePage();

protected:
    /** @brief Re-populates docks from ConfigDatabase when the page becomes visible. */
    void showEvent(QShowEvent *event) override;

private slots:
    /** @brief Hardware + UI reset (admin-gated). */
    void onBtnResetClicked();

    /** @brief Reads all configured registers and refreshes dock table values. */
    void onBtnReadClicked();

    /** @brief Starts AcquisitionThread. */
    void onBtnStartAcqClicked();

    /** @brief Stops AcquisitionThread. */
    void onBtnStopAcqClicked();

    /**
     * @brief Updates dock controls from the parsed health packet.
     *
     * Converts raw ADC counts to engineering values via voltage→EU expression chain.
     * Uses interlock_status_bit and bypass_bit from config_adc to drive 4-state
     * interlock buttons.  Uses status_bit from config_discrete_in/out to update LEDs.
     *
     * @param packet  Fully parsed health packet from the AcquisitionThread.
     */
    void onHealthDataReceived(HealthPacket packet);

    /** @brief Logs a health read error from the acquisition thread. */
    void onAcquisitionError(S32BIT errorCode);

    /** @brief Restores the default dock widget arrangement. */
    void onResetLayoutClicked();

private:
    /* ------------------------------------------------------------------ */
    /* Dock builders                                                        */
    /* ------------------------------------------------------------------ */

    QDockWidget *buildDockDiscreteIn();
    QDockWidget *buildDockSysConfig();
    QDockWidget *buildDockParamDisplay();
    QDockWidget *buildDockDiscreteOut();
    QDockWidget *buildDockAnalogOut();

    /* ------------------------------------------------------------------ */
    /* Layout helpers                                                       */
    /* ------------------------------------------------------------------ */

    /** @brief Removes all docks and re-adds them in the default arrangement. */
    void applyDefaultDockLayout();

    /* ------------------------------------------------------------------ */
    /* Data population                                                      */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Clears all parameter caches and dock tables, then refills from ConfigDatabase.
     */
    void populateDocks();

    /* ------------------------------------------------------------------ */
    /* Interlock button helpers                                             */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads each ADC parameter's interlock and bypass registers and
     *        updates the corresponding Parameter Display button (2-state read path,
     *        called from onBtnReadClicked and populateDocks).
     */
    void refreshInterlockButtons();

    /**
     * @brief Applies 4-state interlock colours driven by health-packet bitmasks.
     *
     * When a channel transitions from not-active to active, reads the errAddr
     * register once and caches the value in m_cachedErrValues for display.
     *
     * @param intlkStatus  Bitmask from health packet: bit N = channel N active.
     * @param bypassStatus Bitmask from health packet: bit N = channel N bypassed.
     */
    void applyInterlockStates(quint16 intlkStatus, quint16 bypassStatus);

    /* ------------------------------------------------------------------ */
    /* LED status helpers                                                   */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Updates DI status LED labels in m_tblDiscreteIn from health bitmask.
     * @param dinStatus Bitmask from health packet: bit N = DI channel N active.
     */
    void applyDinStatus(quint16 dinStatus);

    /**
     * @brief Updates DO status LED labels in m_tblDiscreteOut from health bitmask.
     * @param doutStatus Bitmask from health packet: bit N = DO channel N active.
     */
    void applyDoutStatus(quint16 doutStatus);

    /** @brief Updates the two toolbar LED status indicators (config port + acquisition). */
    void refreshStatusLeds();

    /* ------------------------------------------------------------------ */
    /* Role and authentication helpers                                      */
    /* ------------------------------------------------------------------ */

    /** @brief Returns true if the current user has admin-level privilege. */
    bool isAdmin() const;

    /**
     * @brief Shows AuthDialog for actionDescription; returns true if authenticated.
     */
    bool requireAuth(const QString &actionDescription);

    /* ------------------------------------------------------------------ */
    /* Per-row action executors                                             */
    /* ------------------------------------------------------------------ */

    void execSysConfigFetch(int row);
    void execSysConfigWrite(int row);
    void execOutputOn(int row);
    void execOutputOff(int row);
    void execDacEnable(int row);
    void execDacDisable(int row);
    void execDacFetch(int row);
    void openInterlockDialog(int row);

    /* ------------------------------------------------------------------ */
    /* Parameter cache structs                                              */
    /* ------------------------------------------------------------------ */

    struct AdcParam {
        QString name;
        QString unit;
        QString euExpression; /**< Expression for voltage→EU conversion (variable x = voltage). */
        U16BIT  obsAddr;
        U16BIT  errAddr;
        U16BIT  intlkAddr;
        U8BIT   intlkBit;     /**< 1-indexed bit in interlockStatus bitmask (health packet). */
        U16BIT  bypassAddr;
        U8BIT   bypassBit;    /**< 1-indexed bit in bypassStatus bitmask (health packet).    */
        U16BIT  resetAddr;
        U8BIT   resetBit;
        double  minimum;
        double  maximum;
    };

    struct DacParam {
        QString name;
        QString unit;
        U16BIT  setAddr;
        U16BIT  enAddr;
        U8BIT   enBit;
        double  minimum;
        double  maximum;
    };

    struct DoutParam {
        QString name;
        U16BIT  enAddr;
        U8BIT   enBit;
        U16BIT  statusAddr;
        U8BIT   statusBit;
    };

    struct DinParam {
        QString name;
        U16BIT  statusAddr;
        U8BIT   statusBit;
    };

    /* ------------------------------------------------------------------ */
    /* Member data                                                          */
    /* ------------------------------------------------------------------ */

    QString             m_username;
    ProductWrapper     *m_wrapper;
    AcquisitionThread  *m_acqThread;
    bool                m_populated;

    /* Tool bar buttons */
    QPushButton        *m_btnReset;
    QPushButton        *m_btnRead;
    QPushButton        *m_btnStartAcq;
    QPushButton        *m_btnStopAcq;

    /* Toolbar status LED labels */
    QLabel             *m_ledConfigPort; /**< Green/Red LED for config port status. */
    QLabel             *m_ledAcqStatus;  /**< Green/Grey LED for acquisition status. */

    /* Toolbar read-operation indicators */
    QLabel             *m_lblReadStatus; /**< Transient "Reading..." shown during Read. */
    QLabel             *m_lblReadTime;   /**< "Read@XXXmS" shown after Read completes. */

    /* Dock widget pointers (retained for layout reset) */
    QDockWidget        *m_dockDiscreteIn;
    QDockWidget        *m_dockAnalogOut;
    QDockWidget        *m_dockParamDisplay;
    QDockWidget        *m_dockSysConfig;
    QDockWidget        *m_dockDiscreteOut;

    /* Dock table widgets */
    QTableWidget       *m_tblDiscreteIn;
    QTableWidget       *m_tblSysConfig;
    QTableWidget       *m_tblParamDisplay;
    QTableWidget       *m_tblDiscreteOut;
    QTableWidget       *m_tblAnalogOut;

    /** @brief Interlock buttons parallel to m_adcParams. */
    QVector<QPushButton *> m_interlockButtons;

    /** @brief Cached error register values, updated on interlock activation. */
    QVector<quint16>    m_cachedErrValues;

    /** @brief Previous interlock status bitmask for edge detection. */
    quint16             m_prevIntlkStatus;

    /* Parameter caches */
    QVector<AdcParam>   m_adcParams;
    QVector<DacParam>   m_dacParams;
    QVector<DoutParam>  m_doutParams;
    QVector<DinParam>   m_dinParams;

    QByteArray          m_defaultDockState;
};

#endif /* DP_APP_HOMEPAGE_H */
