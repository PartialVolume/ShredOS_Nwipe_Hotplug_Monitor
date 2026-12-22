#pragma once

#include <QDateTime>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <vector>

struct WipeRecord {
    int id = 0;
    QString completedAt;    // ISO 8601 UTC: "YYYY-MM-DD HH:MM:SS"
    QString startTime;      // ISO 8601 UTC: "YYYY-MM-DD HH:MM:SS" (from PDF body)
    QString serverName;
    QString serverUuid;
    QString serverSerial;
    QString diskMake;
    QString diskModel;
    QString diskSerial;
    QString capacity;
    QString status;         // "SUCCESS", "FAILED", or "UNKNOWN"
    QString sysPdfRelPath;  // e.g. "2026/Dec/15/nwipe_system_report_....pdf"
    QString diskPdfRelPath; // e.g. "2026/Dec/15/nwipe_report_....pdf"
};

struct WipeSearchFilter {
    QString serverUuidOrSerial;
    QString diskMake;
    QString diskModel;
    QString diskSerial;
    QString status;         // Empty = all, or "ERASED" / "FAILED" / "ABORTED" / "UNKNOWN"
    QDate fromDate;         // Invalid = no lower bound (inclusive: >= YYYY-MM-DD 00:00:00)
    QDate toDate;           // Invalid = no upper bound (inclusive: <= YYYY-MM-DD 23:59:59)
};

struct BatchImportResult {
    int imported = 0;
    int skippedDuplicates = 0;
    int failed = 0;
    QStringList errors;
};

class DatabaseManager {
public:
    DatabaseManager() = default;
    ~DatabaseManager();

    bool openDatabase(const QString& dbFilePath, QString* errorOut = nullptr);
    void closeDatabase();
    bool isOpen() const;

    QString databasePath() const { return m_dbPath; }
    int totalRecordCount() const;
    int countByStatus(const QString& status) const;

    // Inserts a record, skipping duplicates on PDF relative path.
    // Returns true if inserted, false if skipped or error.
    bool insertRecord(const WipeRecord& record, bool* wasDuplicate = nullptr, QString* errorOut = nullptr);

    // Search records in reverse-chronological order (newest first).
    std::vector<WipeRecord> searchRecords(const WipeSearchFilter& filter, int limit = 500) const;

    // Parses a single nwipe disk or system PDF (filename + body text via poppler-qt6).
    static WipeRecord parsePdfFile(const QString& pdfFilePath);

    // Copies (or moves) a PDF into <pdfRoot>/YYYY/MMM/DD/<original_filename> and inserts it.
    bool importSinglePdf(
        const QString& sourcePdfPath,
        const QString& pdfArchiveRoot,
        bool moveFile,
        bool* wasDuplicate = nullptr,
        QString* errorOut = nullptr
    );

    // Helper: extracts plain text from a PDF using poppler-qt6.
    static QString extractPdfText(const QString& pdfFilePath, QString* errorOut = nullptr);

    // Helper: builds "YYYY/MMM/DD/<filename>" from a timestamp string.
    static QString buildRelativeArchivePath(const QDateTime& timestampUtc, const QString& fileName);

    // Extracts plain text from a single 0-based page using poppler-qt6.
    static QString extractPdfPageText(const QString& pdfFilePath, int pageIndex, QString* errorOut = nullptr);

    // Links a newly imported system report to matching disk rows (or vice versa).
    void linkSystemReportToDiskRecords(const QString& sysPdfRelPath, const QString& sysPdfFullPath);
    void linkDiskReportToExistingSystemReports(const WipeRecord& diskRec, const QString& pdfArchiveRoot);

private:
    bool ensureSchema(QString* errorOut);

    QString m_connectionName;
    QString m_dbPath;
};
