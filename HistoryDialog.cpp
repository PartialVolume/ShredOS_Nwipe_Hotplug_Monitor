#include "HistoryDialog.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

namespace {

    enum ColumnIndex {
        ColTimestamp = 0,
        ColDiskMake,
        ColDiskModel,
        ColDiskSerial,
        ColCapacity,
        ColStatus,
        ColSysPdf,
        ColDiskPdf,
        ColServerName,
        ColServerUuidSerial,
        ColCount
    };

QString extractPdfDisplayTimestamp(const QString& relPath) {
    const QString fileName = QFileInfo(relPath).fileName();
    static const QRegularExpression rxTimestamp(
        QStringLiteral(R"((\d{4}-\d{2}-\d{2})-(\d{2})-(\d{2})-(\d{2}))")
    );
    const QRegularExpressionMatch match = rxTimestamp.match(fileName);
    if (match.hasMatch()) {
        return QStringLiteral("%1 %2:%3:%4").arg(
            match.captured(1),
            match.captured(2),
            match.captured(3),
            match.captured(4)
        );
    }
    return fileName; // Fallback if filename has no matching timestamp
}

} // namespace

HistoryDialog::HistoryDialog(
    DatabaseManager* dbManager,
    const QString& pdfArchiveRoot,
    QWidget* parent
)
    : QDialog(parent),
      m_db(dbManager),
      m_pdfArchiveRoot(pdfArchiveRoot) {
    setWindowTitle(tr("Nwipe History & PDF Archives"));
    resize(1180, 680);
    setMinimumSize(860, 480);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(10);

    // Search & filter bar
    // Search & filter bar
    auto* filterGroup = new QGroupBox(tr("Search & Filter"), this);
    auto* filterOuterLayout = new QVBoxLayout(filterGroup);
    filterOuterLayout->setSpacing(6);

    auto* filterRow1 = new QHBoxLayout();
    filterRow1->setSpacing(8);

    m_srvFilterEdit = new QLineEdit(filterGroup);
    m_srvFilterEdit->setPlaceholderText(tr("Server UUID / Serial"));

    m_makeFilterEdit = new QLineEdit(filterGroup);
    m_makeFilterEdit->setPlaceholderText(tr("Disk Make"));

    m_modelFilterEdit = new QLineEdit(filterGroup);
    m_modelFilterEdit->setPlaceholderText(tr("Disk Model"));

    m_serialFilterEdit = new QLineEdit(filterGroup);
    m_serialFilterEdit->setPlaceholderText(tr("Disk Serial No."));

    m_statusCombo = new QComboBox(filterGroup);
    m_statusCombo->addItems({tr("All"), tr("ERASED"), tr("FAILED"), tr("ABORTED"), tr("UNKNOWN")});

    auto* clearBtn = new QPushButton(tr("Clear"), filterGroup);

    filterRow1->addWidget(m_srvFilterEdit, 2);
    filterRow1->addWidget(m_makeFilterEdit, 1);
    filterRow1->addWidget(m_modelFilterEdit, 1);
    filterRow1->addWidget(m_serialFilterEdit, 1);
    filterRow1->addWidget(new QLabel(tr("Status:"), filterGroup));
    filterRow1->addWidget(m_statusCombo);
    filterRow1->addWidget(clearBtn);

    auto* filterRow2 = new QHBoxLayout();
    filterRow2->setSpacing(8);

    m_dateFilterCheck = new QCheckBox(tr("Filter by Date Range:"), filterGroup);
    m_dateFilterCheck->setChecked(false);

    m_fromDateEdit = new QDateEdit(QDate::currentDate().addMonths(-1), filterGroup);
    m_fromDateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_fromDateEdit->setCalendarPopup(true);
    m_fromDateEdit->setEnabled(false);

    m_toDateEdit = new QDateEdit(QDate::currentDate(), filterGroup);
    m_toDateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_toDateEdit->setCalendarPopup(true);
    m_toDateEdit->setEnabled(false);

    filterRow2->addWidget(m_dateFilterCheck);
    filterRow2->addWidget(new QLabel(tr("From:"), filterGroup));
    filterRow2->addWidget(m_fromDateEdit);
    filterRow2->addWidget(new QLabel(tr("To:"), filterGroup));
    filterRow2->addWidget(m_toDateEdit);
    filterRow2->addStretch(1);

    filterOuterLayout->addLayout(filterRow1);
    filterOuterLayout->addLayout(filterRow2);

    mainLayout->addWidget(filterGroup);

    // Summary & Batch Import row
    auto* actionRow = new QHBoxLayout();
    actionRow->setSpacing(10);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setTextFormat(Qt::RichText);
    m_summaryLabel->setStyleSheet("color: #1e293b; font-weight: bold;");

    m_moveFilesCheck = new QCheckBox(tr("Move PDFs instead of copy"), this);
    m_moveFilesCheck->setChecked(false);

    m_importFilesBtn = new QPushButton(tr("Batch Import PDFs..."), this);
    m_importFolderBtn = new QPushButton(tr("Import Folder..."), this);

    m_importProgress = new QProgressBar(this);
    m_importProgress->setMaximumWidth(180);
    m_importProgress->setVisible(false);

    actionRow->addWidget(m_summaryLabel, 1);
    actionRow->addWidget(m_moveFilesCheck);
    actionRow->addWidget(m_importProgress);
    actionRow->addWidget(m_importFilesBtn);
    actionRow->addWidget(m_importFolderBtn);

    mainLayout->addLayout(actionRow);

    // Results table (chronological, newest first)
    m_table = new QTableWidget(this);
    m_table->setColumnCount(ColCount);
    m_table->setHorizontalHeaderLabels({
        tr("Timestamp (UTC)"),
        tr("Disk Make"),
        tr("Disk Model"),
        tr("Disk Serial"),
        tr("Size"),
        tr("Status"),
        tr("System Audit PDF"),
        tr("Disk Wipe PDF"),
        tr("Server"),
        tr("Server UUID / Serial")
    });
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_table->setStyleSheet(
        "QTableWidget {"
        "  background-color: #111827;"
        "  alternate-background-color: #1f2937;"
        "  color: #e5e7eb;"
        "  gridline-color: #374151;"
        "  border: 1px solid #374151;"
        "}"
        "QHeaderView::section {"
        "  background-color: #1e293b;"
        "  color: #f3f4f6;"
        "  padding: 4px 6px;"
        "  border: 1px solid #374151;"
        "  font-weight: bold;"
        "}"
    );
    mainLayout->addWidget(m_table, 1);

    // Hint + Close button
    auto* bottomRow = new QHBoxLayout();
    auto* hintLabel = new QLabel(tr("Tip: Double-click a PDF cell to open the report in your default PDF viewer."), this);
    hintLabel->setStyleSheet("color: #9ca3af; font-size: 11px;");
    auto* closeBtn = new QPushButton(tr("Close"), this);
    closeBtn->setDefault(true);
    bottomRow->addWidget(hintLabel, 1);
    bottomRow->addWidget(closeBtn);
    mainLayout->addLayout(bottomRow);

    // Signals
    connect(m_srvFilterEdit, &QLineEdit::textChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_makeFilterEdit, &QLineEdit::textChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_modelFilterEdit, &QLineEdit::textChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_serialFilterEdit, &QLineEdit::textChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_statusCombo, &QComboBox::currentTextChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_dateFilterCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_fromDateEdit->setEnabled(checked);
        m_toDateEdit->setEnabled(checked);
        onSearchChanged();
    });
    connect(m_fromDateEdit, &QDateEdit::dateChanged, this, &HistoryDialog::onSearchChanged);
    connect(m_toDateEdit, &QDateEdit::dateChanged, this, &HistoryDialog::onSearchChanged);
    connect(clearBtn, &QPushButton::clicked, this, &HistoryDialog::onClearFilters);
    connect(m_importFilesBtn, &QPushButton::clicked, this, &HistoryDialog::onBatchImportFiles);
    connect(m_importFolderBtn, &QPushButton::clicked, this, &HistoryDialog::onBatchImportFolder);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &HistoryDialog::onCellDoubleClicked);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    updateSummaryLabel();
    refreshTable();

    m_table->resizeColumnsToContents();
}

void HistoryDialog::onSearchChanged() {
    refreshTable();
}

void HistoryDialog::onClearFilters() {
    m_srvFilterEdit->clear();
    m_makeFilterEdit->clear();
    m_modelFilterEdit->clear();
    m_serialFilterEdit->clear();
    m_statusCombo->setCurrentIndex(0);
    m_dateFilterCheck->setChecked(false);
    m_fromDateEdit->setDate(QDate::currentDate().addMonths(-1));
    m_toDateEdit->setDate(QDate::currentDate());
}

void HistoryDialog::onCellDoubleClicked(int row, int column) {
    if (column == ColSysPdf || column == ColDiskPdf) {
        openPdfAtRowColumn(row, column);
    }
}

void HistoryDialog::openPdfAtRowColumn(int row, int column) {
    if (row < 0 || row >= static_cast<int>(m_currentRows.size())) {
        return;
    }

    const WipeRecord& rec = m_currentRows[static_cast<size_t>(row)];
    const QString relPath = (column == ColSysPdf) ? rec.sysPdfRelPath : rec.diskPdfRelPath;
    if (relPath.trimmed().isEmpty()) {
        return;
    }

    if (m_pdfArchiveRoot.trimmed().isEmpty()) {
        QMessageBox::warning(
            this,
            tr("PDF Archive Directory Not Set"),
            tr("Please set the PDF Storage Directory in File -> Preferences first.")
        );
        return;
    }

    const QString fullPath = QDir(m_pdfArchiveRoot).filePath(relPath);
    if (!QFileInfo::exists(fullPath)) {
        QMessageBox::warning(
            this,
            tr("PDF Not Found"),
            tr("Could not find the PDF file:\n%1").arg(fullPath)
        );
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(fullPath));
}

void HistoryDialog::onBatchImportFiles() {
    const QStringList files = QFileDialog::getOpenFileNames(
        this,
        tr("Select Nwipe PDF Reports to Import"),
        QString(),
        tr("PDF Files (*.pdf);;All Files (*)")
    );
    if (!files.isEmpty()) {
        runBatchImport(files);
    }
}

void HistoryDialog::onBatchImportFolder() {
    const QString dirPath = QFileDialog::getExistingDirectory(
        this,
        tr("Select Folder Containing Nwipe PDF Reports")
    );
    if (dirPath.isEmpty()) {
        return;
    }

    QStringList pdfFiles;
    QDirIterator it(dirPath, {QStringLiteral("*.pdf")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        pdfFiles << it.next();
    }

    if (pdfFiles.isEmpty()) {
        QMessageBox::information(this, tr("No PDFs Found"), tr("No .pdf files were found in the selected folder."));
        return;
    }

    runBatchImport(pdfFiles);
}

void HistoryDialog::runBatchImport(const QStringList& pdfPaths) {
    if (!m_db || !m_db->isOpen()) {
        QMessageBox::warning(this, tr("Database Closed"), tr("Please configure and open a database in File -> Preferences first."));
        return;
    }
    if (m_pdfArchiveRoot.trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("PDF Archive Not Set"), tr("Please configure the PDF Storage Directory in File -> Preferences first."));
        return;
    }

    // --> PUT IT HERE (before the progress bar and loop):
    QStringList sortedPaths = pdfPaths;
    std::sort(sortedPaths.begin(), sortedPaths.end(), [](const QString& a, const QString& b) {
        const bool aSys = QFileInfo(a).fileName().contains("system_report", Qt::CaseInsensitive);
        const bool bSys = QFileInfo(b).fileName().contains("system_report", Qt::CaseInsensitive);
        if (aSys != bSys) return !aSys; // Disk reports first
        return a < b;
    });

    const bool moveFiles = m_moveFilesCheck->isChecked();
    m_importFilesBtn->setEnabled(false);
    m_importFolderBtn->setEnabled(false);
    m_importProgress->setRange(0, sortedPaths.size());
    m_importProgress->setValue(0);
    m_importProgress->setVisible(true);

    BatchImportResult result;
    // --> USE sortedPaths HERE instead of pdfPaths:
    for (int i = 0; i < sortedPaths.size(); ++i) {
        bool wasDup = false;
        QString err;
        if (m_db->importSinglePdf(sortedPaths[i], m_pdfArchiveRoot, moveFiles, &wasDup, &err)) {
            ++result.imported;
        } else if (wasDup) {
            ++result.skippedDuplicates;
        } else {
            ++result.failed;
            if (!err.isEmpty()) {
                result.errors << QString("%1: %2").arg(QFileInfo(sortedPaths[i]).fileName(), err);
            }
        }

        m_importProgress->setValue(i + 1);
        if (i % 10 == 0) {
            QApplication::processEvents();
        }
    }

    m_importProgress->setVisible(false);
    m_importFilesBtn->setEnabled(true);
    m_importFolderBtn->setEnabled(true);

    updateSummaryLabel();
    refreshTable();

    QString summary = tr("Batch import complete:\n\n"
    "Imported: %1\n"
    "Skipped (duplicates): %2\n"
    "Failed: %3")
    .arg(result.imported)
    .arg(result.skippedDuplicates)
    .arg(result.failed);

    if (!result.errors.isEmpty()) {
        summary += tr("\n\nFirst error(s):\n") + result.errors.mid(0, 5).join('\n');
    }

    QMessageBox::information(this, tr("Batch Import Summary"), summary);
}

void HistoryDialog::updateSummaryLabel() {
    if (!m_db || !m_db->isOpen()) {
        m_summaryLabel->setText(tr("Database: Not connected"));
        return;
    }

    const int total = m_db->totalRecordCount();
    const int erased = m_db->countByStatus(QStringLiteral("ERASED"));
    const int fail = m_db->countByStatus(QStringLiteral("FAILED"));
    const int aborted = m_db->countByStatus(QStringLiteral("ABORTED"));

    m_summaryLabel->setText(
        tr("<b>Total Records: %1</b>  |  "
        "<span style='color:#15803d; font-weight:bold;'>Erased: %2</span>  |  "
        "<span style='color:#b91c1c; font-weight:bold;'>Failed: %3</span>  |  "
        "<span style='color:#b91c1c; font-weight:bold;'>Aborted: %4</span>")
        .arg(total)
        .arg(erased)
        .arg(fail)
        .arg(aborted)
    );
}

void HistoryDialog::refreshTable() {
    m_table->setRowCount(0);
    m_currentRows.clear();

    if (!m_db || !m_db->isOpen()) {
        return;
    }

    WipeSearchFilter filter;
    filter.serverUuidOrSerial = m_srvFilterEdit->text();
    filter.diskMake = m_makeFilterEdit->text();
    filter.diskModel = m_modelFilterEdit->text();
    filter.diskSerial = m_serialFilterEdit->text();
    filter.status = m_statusCombo->currentText();
    if (m_dateFilterCheck->isChecked()) {
        filter.fromDate = m_fromDateEdit->date();
        filter.toDate = m_toDateEdit->date();
    }

    m_currentRows = m_db->searchRecords(filter, 500);
    m_table->setRowCount(static_cast<int>(m_currentRows.size()));

    for (size_t i = 0; i < m_currentRows.size(); ++i) {
        const WipeRecord& r = m_currentRows[i];
        const int row = static_cast<int>(i);

        QString srvId;
        if (!r.serverUuid.isEmpty() && !r.serverSerial.isEmpty()) {
            srvId = QString("UUID: %1 | SN: %2").arg(r.serverUuid, r.serverSerial);
        } else if (!r.serverUuid.isEmpty()) {
            srvId = r.serverUuid;
        } else {
            srvId = r.serverSerial;
        }

        m_table->setItem(row, ColTimestamp, new QTableWidgetItem(r.completedAt));
        m_table->setItem(row, ColServerName, new QTableWidgetItem(r.serverName));
        m_table->setItem(row, ColServerUuidSerial, new QTableWidgetItem(srvId));
        m_table->setItem(row, ColDiskMake, new QTableWidgetItem(r.diskMake));
        m_table->setItem(row, ColDiskModel, new QTableWidgetItem(r.diskModel));
        m_table->setItem(row, ColDiskSerial, new QTableWidgetItem(r.diskSerial));
        m_table->setItem(row, ColCapacity, new QTableWidgetItem(r.capacity));

        auto* statusItem = new QTableWidgetItem(r.status);
        if (r.status == "ERASED") {
            statusItem->setForeground(QColor("#4ade80")); // green
        } else if (r.status == "FAILED" || r.status == "ABORTED") {
            statusItem->setForeground(QColor("#f87171")); // red
        } else {
            statusItem->setForeground(QColor("#fbbf24")); // amber for UNKNOWN
        }
        m_table->setItem(row, ColStatus, statusItem);

        auto* sysItem = new QTableWidgetItem(
            r.sysPdfRelPath.isEmpty() ? QString() : extractPdfDisplayTimestamp(r.sysPdfRelPath)
        );
        if (!r.sysPdfRelPath.isEmpty()) {
            sysItem->setForeground(QColor("#60a5fa"));
            sysItem->setToolTip(tr("Double-click to open %1").arg(r.sysPdfRelPath));
        }
        m_table->setItem(row, ColSysPdf, sysItem);

        auto* diskItem = new QTableWidgetItem(
            r.diskPdfRelPath.isEmpty() ? QString() : extractPdfDisplayTimestamp(r.diskPdfRelPath)
        );
        if (!r.diskPdfRelPath.isEmpty()) {
            diskItem->setForeground(QColor("#60a5fa"));
            diskItem->setToolTip(tr("Double-click to open %1").arg(r.diskPdfRelPath));
        }
        m_table->setItem(row, ColDiskPdf, diskItem);
    }
}
