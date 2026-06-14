/**
 * @file dp_app_discretein.h
 * @brief Discrete Input Configuration tab — master-detail editor for config_discrete_in table.
 */

#ifndef DP_APP_DISCRETEIN_H
#define DP_APP_DISCRETEIN_H

#include <QWidget>
#include <QModelIndex>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class DiscreteInPage; }
QT_END_NAMESPACE

class QSqlTableModel;

/**
 * @class DiscreteInPage
 * @brief Master-detail editor for the config_discrete_in database table.
 */
class DiscreteInPage : public QWidget
{
    Q_OBJECT

public:
    explicit DiscreteInPage(const QString &username, QWidget *parent = nullptr);
    ~DiscreteInPage();

    /** @brief Reload the table model from the open database. */
    void refreshFromDatabase();

    /** @brief Releases the SQL model; safe to call before ConfigDatabase::close(). */
    void detachDatabase();

signals:
    /** @brief Emitted when the user selects a different database file. */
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

    Ui::DiscreteInPage *m_ui;
    QSqlTableModel     *m_model;
    int                 m_currentRow;
    QString             m_username;
};

#endif /* DP_APP_DISCRETEIN_H */
