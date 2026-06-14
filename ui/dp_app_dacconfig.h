/**
 * @file dp_app_dacconfig.h
 * @brief DAC Configuration tab — master-detail editor for config_dac table.
 */

#ifndef DP_APP_DACCONFIG_H
#define DP_APP_DACCONFIG_H

#include <QWidget>
#include <QModelIndex>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class DacConfigPage; }
QT_END_NAMESPACE

class QSqlTableModel;

/**
 * @class DacConfigPage
 * @brief Master-detail editor for the config_dac database table.
 */
class DacConfigPage : public QWidget
{
    Q_OBJECT

public:
    explicit DacConfigPage(const QString &username, QWidget *parent = nullptr);
    ~DacConfigPage();

    void refreshFromDatabase();

    /** @brief Releases the SQL model; safe to call before ConfigDatabase::close(). */
    void detachDatabase();

signals:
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

    Ui::DacConfigPage *m_ui;
    QSqlTableModel    *m_model;
    int                m_currentRow;
    QString            m_username;
};

#endif /* DP_APP_DACCONFIG_H */
