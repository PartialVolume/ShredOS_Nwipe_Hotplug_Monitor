#pragma once

#include "DatabaseManager.h"

#include <QDialog>
#include <QString>
#include <vector>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;

class HistoryDialog : public QDialog {
    Q_OBJECT

public:
    explicit HistoryDialog(
        DatabaseManager* dbManager,
        const QString& pdfArchiveRoot,
        QWidget* parent = nullptr
    );

private slots:
    void onSearchChanged();
    void onClearFilters();
    void onCellDoubleClicked(int row, int column);
    void onBatchImportFiles();
    void onBatchImportFolder();

private:
    void refreshTable();
    void updateSummaryLabel();
    void runBatchImport(const QStringList& pdfPaths);
    void openPdfAtRowColumn(int row, int column);

    DatabaseManager* m_db = nullptr;
    QString m_pdfArchiveRoot;
    std::vector<WipeRecord> m_currentRows;

    // Search filters
    QLineEdit* m_srvFilterEdit = nullptr;
    QLineEdit* m_makeFilterEdit = nullptr;
    QLineEdit* m_modelFilterEdit = nullptr;
    QLineEdit* m_serialFilterEdit = nullptr;
    QComboBox* m_statusCombo = nullptr;
    QCheckBox* m_dateFilterCheck = nullptr;
    QDateEdit* m_fromDateEdit = nullptr;
    QDateEdit* m_toDateEdit = nullptr;

    // Stats & import controls
    QLabel* m_summaryLabel = nullptr;
    QCheckBox* m_moveFilesCheck = nullptr;
    QPushButton* m_importFilesBtn = nullptr;
    QPushButton* m_importFolderBtn = nullptr;
    QProgressBar* m_importProgress = nullptr;

    // Results table
    QTableWidget* m_table = nullptr;
};
