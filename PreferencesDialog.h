#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QRadioButton;

class PreferencesDialog : public QDialog {
    Q_OBJECT

public:
    explicit PreferencesDialog(
        bool flashSwapServers,
        const QString& databasePath,
        const QString& pdfArchiveDir,
        QWidget* parent = nullptr
    );

    bool flashSwapServers() const;
    QString databasePath() const;
    QString pdfArchiveDir() const;

private slots:
    void onBrowseDatabase();
    void onBrowsePdfDirectory();

private:
    QRadioButton* m_flashRadio = nullptr;
    QLineEdit* m_dbPathEdit = nullptr;
    QLineEdit* m_pdfDirEdit = nullptr;
};