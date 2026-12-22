#include "PreferencesDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

PreferencesDialog::PreferencesDialog(
    bool flashSwapServers,
    const QString& databasePath,
    const QString& pdfArchiveDir,
    QWidget* parent
)
    : QDialog(parent) {
    setWindowTitle(tr("Preferences"));
    setModal(true);
    resize(560, 260);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(14);

    // Existing display preference
    auto* displayGroup = new QGroupBox(tr("Display"), this);
    auto* displayLayout = new QVBoxLayout(displayGroup);
    m_flashRadio = new QRadioButton(tr("Flash 'red' servers that need drives swapped"), displayGroup);
    m_flashRadio->setChecked(flashSwapServers);
    displayLayout->addWidget(m_flashRadio);
    layout->addWidget(displayGroup);

    // Database & PDF Storage section
    auto* storageGroup = new QGroupBox(tr("Database & PDF Archive Storage"), this);
    auto* formLayout = new QFormLayout(storageGroup);
    formLayout->setSpacing(10);

    // Database file row
    auto* dbRow = new QHBoxLayout();
    m_dbPathEdit = new QLineEdit(databasePath, storageGroup);
    m_dbPathEdit->setPlaceholderText(tr("Path to nwipe_history.db"));
    auto* dbBrowseBtn = new QPushButton(tr("Browse..."), storageGroup);
    dbRow->addWidget(m_dbPathEdit, 1);
    dbRow->addWidget(dbBrowseBtn);
    formLayout->addRow(tr("Database Location:"), dbRow);

    // PDF archive root directory row
    auto* pdfRow = new QHBoxLayout();
    m_pdfDirEdit = new QLineEdit(pdfArchiveDir, storageGroup);
    m_pdfDirEdit->setPlaceholderText(tr("Root folder for YYYY/MMM/DD PDF archive"));
    auto* pdfBrowseBtn = new QPushButton(tr("Browse..."), storageGroup);
    pdfRow->addWidget(m_pdfDirEdit, 1);
    pdfRow->addWidget(pdfBrowseBtn);
    formLayout->addRow(tr("PDF Storage Directory:"), pdfRow);

    auto* noteLabel = new QLabel(
        tr("PDFs are stored under Year (YYYY) / Month (MMM) / Day (DD) inside the PDF Storage Directory."),
        storageGroup
    );
    noteLabel->setStyleSheet("color: #9ca3af; font-size: 11px;");
    noteLabel->setWordWrap(true);
    formLayout->addRow(QString(), noteLabel);

    layout->addWidget(storageGroup);

    // OK / Cancel buttons
    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        Qt::Horizontal,
        this
    );
    connect(dbBrowseBtn, &QPushButton::clicked, this, &PreferencesDialog::onBrowseDatabase);
    connect(pdfBrowseBtn, &QPushButton::clicked, this, &PreferencesDialog::onBrowsePdfDirectory);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

bool PreferencesDialog::flashSwapServers() const {
    return m_flashRadio && m_flashRadio->isChecked();
}

QString PreferencesDialog::databasePath() const {
    return m_dbPathEdit ? m_dbPathEdit->text().trimmed() : QString();
}

QString PreferencesDialog::pdfArchiveDir() const {
    return m_pdfDirEdit ? m_pdfDirEdit->text().trimmed() : QString();
}

void PreferencesDialog::onBrowseDatabase() {
    const QString current = m_dbPathEdit->text().trimmed();
    const QString startDir = current.isEmpty() ? QString() : QFileInfo(current).absolutePath();
    const QString chosen = QFileDialog::getSaveFileName(
        this,
        tr("Select or Create SQLite Database"),
        current.isEmpty() ? QStringLiteral("nwipe_history.db") : current,
        tr("SQLite Database (*.db *.sqlite);;All Files (*)")
    );
    if (!chosen.isEmpty()) {
        m_dbPathEdit->setText(chosen);
    }
}

void PreferencesDialog::onBrowsePdfDirectory() {
    const QString chosen = QFileDialog::getExistingDirectory(
        this,
        tr("Select PDF Archive Root Directory"),
        m_pdfDirEdit->text().trimmed()
    );
    if (!chosen.isEmpty()) {
        m_pdfDirEdit->setText(chosen);
    }
}