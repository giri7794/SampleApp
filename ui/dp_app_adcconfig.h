/**
 * @file dp_app_adcconfig.h
 * @brief ADC Configuration tab — master-detail editor for config_adc table.
 */

#ifndef DP_APP_ADCCONFIG_H
#define DP_APP_ADCCONFIG_H

#include <QWidget>
#include <QModelIndex>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class AdcConfigPage; }
QT_END_NAMESPACE

class QSqlTableModel;

/**
 * @class AdcConfigPage
 * @brief Master-detail editor for the config_adc database table.
 *
 * Left panel: QTableView showing parameter_id, sequence_no, parameter_name.
 * Right panel: scrollable property editor for the selected record.
 * Buttons: Add / Delete / Duplicate / Save / Load.
 */
class AdcConfigPage : public QWidget
{
    Q_OBJECT

public:
    explicit AdcConfigPage(const QString &username, QWidget *parent = nullptr);
    ~AdcConfigPage();

    /** @brief (Re)creates the model from the currently open database connection. */
    void refreshFromDatabase();

    /** @brief Releases the SQL model; safe to call before ConfigDatabase::close(). */
    void detachDatabase();

signals:
    /** @brief Emitted when the user requests a Load; AdminPage handles the file switch. */
    void sigLoadRequested(const QString &filePath);

private slots:
    void onSelectionChanged(const QModelIndex &current, const QModelIndex &previous);
    void onAddClicked();
    void onDeleteClicked();
    void onDuplicateClicked();
    void onSaveClicked();
    void onLoadClicked();

private:
    void setupHexValidators();
    void populateEditor(int row);
    void clearEditor();
    bool validateRecord();
    void setFieldError(QWidget *widget, bool hasError);

    Ui::AdcConfigPage *m_ui;
    QSqlTableModel    *m_model;
    int                m_currentRow;
    QString            m_username;
};

#endif /* DP_APP_ADCCONFIG_H */
