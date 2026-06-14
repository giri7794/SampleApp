/**
 * @file dp_app_discreteout.h
 * @brief Discrete Output Configuration tab — master-detail editor for config_discrete_out table.
 */

#ifndef DP_APP_DISCRETEOUT_H
#define DP_APP_DISCRETEOUT_H

#include <QWidget>
#include <QModelIndex>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class DiscreteOutPage; }
QT_END_NAMESPACE

class QSqlTableModel;

/**
 * @class DiscreteOutPage
 * @brief Master-detail editor for the config_discrete_out database table.
 */
class DiscreteOutPage : public QWidget
{
    Q_OBJECT

public:
    explicit DiscreteOutPage(const QString &username, QWidget *parent = nullptr);
    ~DiscreteOutPage();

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

    Ui::DiscreteOutPage *m_ui;
    QSqlTableModel      *m_model;
    int                  m_currentRow;
    QString              m_username;
};

#endif /* DP_APP_DISCRETEOUT_H */
