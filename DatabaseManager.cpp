#include "DatabaseManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include <memory>

// Poppler-Qt6 header
#include <poppler-qt6.h>

namespace {

QDateTime extractTimestampFromFilename(const QString& fileName) {
    // Matches: 2026-12-15-12-19-28
    static const QRegularExpression rx(R"((\d{4})-(\d{2})-(\d{2})-(\d{2})-(\d{2})-(\d{2}))");
    const QRegularExpressionMatch m = rx.match(fileName);
    if (m.hasMatch()) {
        const QDate date(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        const QTime time(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt());
        if (date.isValid() && time.isValid()) {
            return QDateTime(date, time, QTimeZone::utc());
        }
    }
    return {};
}

QString guessDiskMakeFromModel(const QString& model) {
    const QString up = model.trimmed().toUpper();
    if (up.isEmpty()) return {};
    if (up.startsWith("SEAGATE") || up.startsWith("ST")) return "Seagate";
    if (up.startsWith("WD") || up.startsWith("WDC")) return "Western Digital";
    if (up.startsWith("SAMSUNG") || up.startsWith("MZ-")) return "Samsung";
    if (up.startsWith("TOSHIBA") || up.startsWith("MG0") || up.startsWith("DT0")) return "Toshiba";
    if (up.startsWith("HGST") || up.startsWith("HUS") || up.startsWith("HTS")) return "HGST";
    if (up.startsWith("IBM") || up.startsWith("DDRS")) return "IBM";
    if (up.startsWith("FUJITSU") || up.startsWith("MAP3") || up.startsWith("MAJ3")) return "Fujitsu";
    if (up.startsWith("CT") || up.startsWith("CRUCIAL") || up.startsWith("MT")) return "Crucial";
    if (up.startsWith("INTEL") || up.startsWith("SSDSC")) return "Intel";
    if (up.startsWith("KINGSTON") || up.startsWith("SA400")) return "Kingston";
    if (up.startsWith("HITACHI")) return "Hitachi";
    if (up.startsWith("SANDISK") || up.startsWith("SD")) return "SanDisk";
    if (up.startsWith("MAXTOR")) return "Maxtor";
    if (up.startsWith("SK HYNIX") || up.startsWith("HFS") || up.startsWith("HFM")) return "SK hynix";
    if (up.startsWith("MICRON")) return "Micron";
    if (up.startsWith("KIOXIA")) return "Kioxia";
    if (up.startsWith("LITEON") || up.startsWith("LITE-ON")) return "Lite-On";
    if (up.startsWith("PHISON")) return "Phison";
    if (up.startsWith("PNY")) return "PNY";
    if (up.startsWith("CORSAIR")) return "Corsair";
    if (up.startsWith("ADATA")) return "ADATA";
    if (up.startsWith("SABRENT")) return "Sabrent";
    if (up.startsWith("TEAM")) return "TeamGroup";
    return {};
}

QString captureFirst(const QString& text, const QRegularExpression& rx, int group = 1) {
    const QRegularExpressionMatch m = rx.match(text);
    return m.hasMatch() ? m.captured(group).trimmed() : QString();
}

} // namespace

DatabaseManager::~DatabaseManager() {
    closeDatabase();
}

bool DatabaseManager::openDatabase(const QString& dbFilePath, QString* errorOut) {
    closeDatabase();

    const QFileInfo fi(dbFilePath);
    QDir().mkpath(fi.absolutePath());

    m_connectionName = QString("nwipe_db_%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    m_dbPath = fi.absoluteFilePath();

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    db.setDatabaseName(m_dbPath);

    if (!db.open()) {
        if (errorOut) *errorOut = db.lastError().text();
        closeDatabase();
        return false;
    }

    // Enable WAL mode so background writes never block UI reads
    QSqlQuery pragma(db);
    pragma.exec("PRAGMA journal_mode = WAL;");
    pragma.exec("PRAGMA synchronous = NORMAL;");

    return ensureSchema(errorOut);
}

void DatabaseManager::closeDatabase() {
    if (!m_connectionName.isEmpty()) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
        m_connectionName.clear();
    }
    m_dbPath.clear();
}

bool DatabaseManager::isOpen() const {
    if (m_connectionName.isEmpty()) return false;
    const QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    return db.isValid() && db.isOpen();
}

bool DatabaseManager::ensureSchema(QString* errorOut) {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    const QString createTable = R"(
        CREATE TABLE IF NOT EXISTS wipe_records (
            id                INTEGER PRIMARY KEY AUTOINCREMENT,
            completed_at      TEXT NOT NULL,
            server_name       TEXT,
            server_uuid       TEXT,
            server_serial     TEXT,
            start_time        TEXT,
            disk_make         TEXT,
            disk_model        TEXT,
            disk_serial       TEXT,
            capacity          TEXT,
            status            TEXT NOT NULL DEFAULT 'UNKNOWN',
            sys_pdf_rel_path  TEXT UNIQUE,
            disk_pdf_rel_path TEXT UNIQUE
        );
    )";

    if (!q.exec(createTable)) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }

    const QStringList indexes = {
        "CREATE INDEX IF NOT EXISTS idx_wipe_completed_at ON wipe_records (completed_at DESC);",
        "CREATE INDEX IF NOT EXISTS idx_wipe_server_uuid  ON wipe_records (server_uuid);",
        "CREATE INDEX IF NOT EXISTS idx_wipe_disk_make    ON wipe_records (disk_make);",
        "CREATE INDEX IF NOT EXISTS idx_wipe_disk_model   ON wipe_records (disk_model);",
        "CREATE INDEX IF NOT EXISTS idx_wipe_disk_serial  ON wipe_records (disk_serial);",
        "CREATE INDEX IF NOT EXISTS idx_wipe_status       ON wipe_records (status);"
    };

    for (const QString& sql : indexes) {
        if (!q.exec(sql)) {
            if (errorOut) *errorOut = q.lastError().text();
            return false;
        }
    }

    return true;
}

int DatabaseManager::totalRecordCount() const {
    if (!isOpen()) return 0;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (q.exec("SELECT COUNT(*) FROM wipe_records;") && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

int DatabaseManager::countByStatus(const QString& status) const {
    if (!isOpen()) return 0;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare("SELECT COUNT(*) FROM wipe_records WHERE status = :status;");
    q.bindValue(":status", status);
    if (q.exec() && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

bool DatabaseManager::insertRecord(const WipeRecord& record, bool* wasDuplicate, QString* errorOut) {
    if (wasDuplicate) *wasDuplicate = false;
    if (!isOpen()) {
        if (errorOut) *errorOut = "Database is not open.";
        return false;
    }

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(R"(
        INSERT OR IGNORE INTO wipe_records (
            completed_at, server_name, server_uuid, server_serial, start_time,
            disk_make, disk_model, disk_serial, capacity, status,
            sys_pdf_rel_path, disk_pdf_rel_path
        ) VALUES (
            :completed_at, :server_name, :server_uuid, :server_serial, :start_time,
            :disk_make, :disk_model, :disk_serial, :capacity, :status,
            :sys_pdf_rel_path, :disk_pdf_rel_path
        );
    )");

    auto nullableText = [](const QString& s) -> QVariant {
        return s.trimmed().isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(s.trimmed());
    };

    q.bindValue(":completed_at", record.completedAt);
    q.bindValue(":server_name", record.serverName);
    q.bindValue(":server_uuid", record.serverUuid);
    q.bindValue(":server_serial", record.serverSerial);
    q.bindValue(":start_time", nullableText(record.startTime)); // <-- ADD THIS
    q.bindValue(":disk_make", record.diskMake);
    q.bindValue(":disk_model", record.diskModel);
    q.bindValue(":disk_serial", record.diskSerial);
    q.bindValue(":capacity", record.capacity);
    q.bindValue(":status", record.status.isEmpty() ? "UNKNOWN" : record.status);
    q.bindValue(":sys_pdf_rel_path", nullableText(record.sysPdfRelPath));
    q.bindValue(":disk_pdf_rel_path", nullableText(record.diskPdfRelPath));

    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }

    if (q.numRowsAffected() == 0) {
        if (wasDuplicate) *wasDuplicate = true;
        return false;
    }

    return true;
}

std::vector<WipeRecord> DatabaseManager::searchRecords(const WipeSearchFilter& filter, int limit) const {
    std::vector<WipeRecord> out;
    if (!isOpen()) return out;

    QStringList clauses;
    if (!filter.serverUuidOrSerial.trimmed().isEmpty()) {
        clauses << "(server_uuid LIKE :srv OR server_serial LIKE :srv)";
    }
    if (!filter.diskMake.trimmed().isEmpty()) {
        clauses << "disk_make LIKE :make";
    }
    if (!filter.diskModel.trimmed().isEmpty()) {
        clauses << "disk_model LIKE :model";
    }
    if (!filter.diskSerial.trimmed().isEmpty()) {
        clauses << "disk_serial LIKE :dserial";
    }
    if (!filter.status.trimmed().isEmpty() && filter.status.compare("All", Qt::CaseInsensitive) != 0) {
        clauses << "status = :status";
    }
    if (filter.fromDate.isValid()) {
        clauses << "completed_at >= :from_dt";
    }
    if (filter.toDate.isValid()) {
        clauses << "completed_at <= :to_dt";
    }

    QString sql = R"(
        SELECT id, completed_at, server_name, server_uuid, server_serial,
               disk_make, disk_model, disk_serial, capacity, status,
               sys_pdf_rel_path, disk_pdf_rel_path
        FROM wipe_records
    )";
    if (!clauses.isEmpty()) {
        sql += " WHERE " + clauses.join(" AND ");
    }
    sql += " ORDER BY completed_at DESC, id DESC LIMIT :limit;";

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(sql);

    if (!filter.serverUuidOrSerial.trimmed().isEmpty()) {
        q.bindValue(":srv", "%" + filter.serverUuidOrSerial.trimmed() + "%");
    }
    if (!filter.diskMake.trimmed().isEmpty()) {
        q.bindValue(":make", "%" + filter.diskMake.trimmed() + "%");
    }
    if (!filter.diskModel.trimmed().isEmpty()) {
        q.bindValue(":model", "%" + filter.diskModel.trimmed() + "%");
    }
    if (!filter.diskSerial.trimmed().isEmpty()) {
        q.bindValue(":dserial", "%" + filter.diskSerial.trimmed() + "%");
    }
    if (!filter.status.trimmed().isEmpty() && filter.status.compare("All", Qt::CaseInsensitive) != 0) {
        q.bindValue(":status", filter.status.trimmed().toUpper());
    }
    if (filter.fromDate.isValid()) {
        q.bindValue(":from_dt", filter.fromDate.toString("yyyy-MM-dd") + " 00:00:00");
    }
    if (filter.toDate.isValid()) {
        q.bindValue(":to_dt", filter.toDate.toString("yyyy-MM-dd") + " 23:59:59");
    }
    q.bindValue(":limit", std::max(1, limit));

    if (!q.exec()) {
        return out;
    }

    while (q.next()) {
        WipeRecord r;
        r.id = q.value(0).toInt();
        r.completedAt = q.value(1).toString();
        r.serverName = q.value(2).toString();
        r.serverUuid = q.value(3).toString();
        r.serverSerial = q.value(4).toString();
        r.diskMake = q.value(5).toString();
        r.diskModel = q.value(6).toString();
        r.diskSerial = q.value(7).toString();
        r.capacity = q.value(8).toString();
        r.status = q.value(9).toString();
        r.sysPdfRelPath = q.value(10).toString();
        r.diskPdfRelPath = q.value(11).toString();
        out.push_back(std::move(r));
    }

    return out;
}

QString DatabaseManager::extractPdfText(const QString& pdfFilePath, QString* errorOut) {
    std::unique_ptr<Poppler::Document> doc = Poppler::Document::load(pdfFilePath);
    if (!doc || doc->isLocked()) {
        if (errorOut) *errorOut = "Could not open or decrypt PDF file.";
        return {};
    }

    QString fullText;
    const int pageCount = doc->numPages();
    for (int i = 0; i < pageCount; ++i) {
        std::unique_ptr<Poppler::Page> page = doc->page(i);
        if (page) {
            fullText += page->text(QRectF());
            fullText += '\n';
        }
    }
    return fullText;
}

QString DatabaseManager::buildRelativeArchivePath(const QDateTime& timestampUtc, const QString& fileName) {
    const QDateTime ts = timestampUtc.isValid() ? timestampUtc : QDateTime::currentDateTimeUtc();
    const QString year = ts.toString("yyyy");
    const QString month = QLocale(QLocale::English).toString(ts.date(), "MMM");
    const QString day = ts.toString("dd");
    return QString("%1/%2/%3/%4").arg(year, month, day, fileName);
}

WipeRecord DatabaseManager::parsePdfFile(const QString& pdfFilePath) {
    WipeRecord rec;
    const QFileInfo fi(pdfFilePath);
    const QString fileName = fi.fileName();

    // 1. Timestamp from filename (fallback to file modified time)
    QDateTime ts = extractTimestampFromFilename(fileName);
    if (!ts.isValid()) {
        ts = fi.lastModified().toUTC();
    }
    rec.completedAt = ts.toString("yyyy-MM-dd HH:mm:ss");

    // 2. Determine whether this is a system report or disk report
    const bool isSystemReport = fileName.contains("system_report", Qt::CaseInsensitive);

    if (isSystemReport) {
        static const QRegularExpression rxUuid(R"(host-UUID-([0-9a-fA-F\-]+))");
        static const QRegularExpression rxHostSn(R"(host-SN-([^\.]+))");
        rec.serverUuid = captureFirst(fileName, rxUuid);
        rec.serverSerial = captureFirst(fileName, rxHostSn);
    } else {
        static const QRegularExpression rxModel(R"(_Model_(.+?)_{1,2}Serial_)");
        static const QRegularExpression rxSerial(R"(_{1,2}Serial_(.+?)(?:_device_|\.pdf$))", QRegularExpression::CaseInsensitiveOption);
        rec.diskModel = captureFirst(fileName, rxModel).replace('_', ' ');
        rec.diskSerial = captureFirst(fileName, rxSerial);
    }

   // 3. Extract Page 1 ONLY for disk reports (avoids SMART data false positives on page 9)
    if (!isSystemReport) {
        const QString page1 = extractPdfPageText(pdfFilePath, 0);
        if (!page1.isEmpty()) {
            // Status: check Page 1 only for ABORTED, FAILED, or ERASED
            if (page1.contains(QRegularExpression(R"(\bABORTED\b)", QRegularExpression::CaseInsensitiveOption))) {
                rec.status = "ABORTED";
            } else if (page1.contains(QRegularExpression(R"(\b(FAILED|FAILURE)\b)", QRegularExpression::CaseInsensitiveOption))) {
                rec.status = "FAILED";
            } else if (page1.contains(QRegularExpression(R"(\bERASED\b)", QRegularExpression::CaseInsensitiveOption))) {
                rec.status = "ERASED";
            } else {
                rec.status = "UNKNOWN";
            }

            // Disk capacity: matches "Size(Apparent): 10 TB" or "Size(Real): 10 TB" or "Size: 10 TB"
            static const QRegularExpression rxSize(
                R"(Size(?:\s*\((?:Apparent|Real)\))?\s*:\s*([0-9]+(?:\.[0-9]+)?\s*(?:TB|GB|MB|TiB|GiB|MiB)))",
                QRegularExpression::CaseInsensitiveOption
            );
            rec.capacity = captureFirst(page1, rxSize);

            // Start time: matches "Start time: 2026/11/12 21:48:53"
            static const QRegularExpression rxStart(
                R"(Start\s+time\s*:\s*(\d{4}[/\-]\d{2}[/\-]\d{2}\s+\d{2}:\d{2}:\d{2}))",
                QRegularExpression::CaseInsensitiveOption
            );
            rec.startTime = captureFirst(page1, rxStart).replace('/', '-');

            // Fallback model/serial/make from Page 1
            if (rec.diskModel.isEmpty()) {
                static const QRegularExpression rxBodyModel(R"((?:Disk\s+Model|Make/Model)\s*:\s*([^\r\n]+))", QRegularExpression::CaseInsensitiveOption);
                rec.diskModel = captureFirst(page1, rxBodyModel);
                static const QRegularExpression rxTrailingSerial(R"(\s*(?:Disk\s+S/N|S/N|Serial)\s*:.*$)", QRegularExpression::CaseInsensitiveOption);
                rec.diskModel.remove(rxTrailingSerial);
                rec.diskModel = rec.diskModel.trimmed();
            }
            if (rec.diskSerial.isEmpty() || rec.diskSerial.compare("Unknown", Qt::CaseInsensitive) == 0) {
                static const QRegularExpression rxBodySerial(R"((?:Disk\s+S/N|Serial)\s*:\s*([A-Za-z0-9\-_]+))", QRegularExpression::CaseInsensitiveOption);
                const QString bodySerial = captureFirst(page1, rxBodySerial);
                if (!bodySerial.isEmpty()) {
                    rec.diskSerial = bodySerial;
                }
            }
        } else {
            rec.status = "UNKNOWN";
        }

        if (rec.diskMake.isEmpty() && !rec.diskModel.isEmpty()) {
            rec.diskMake = guessDiskMakeFromModel(rec.diskModel);
        }
    }
    return rec;
}

bool DatabaseManager::importSinglePdf(
    const QString& sourcePdfPath,
    const QString& pdfArchiveRoot,
    bool moveFile,
    bool* wasDuplicate,
    QString* errorOut
) {
    if (wasDuplicate) *wasDuplicate = false;

    const QFileInfo srcInfo(sourcePdfPath);
    if (!srcInfo.exists() || !srcInfo.isFile()) {
        if (errorOut) *errorOut = "Source PDF does not exist: " + sourcePdfPath;
        return false;
    }

    WipeRecord rec = parsePdfFile(sourcePdfPath);
    const QDateTime ts = QDateTime::fromString(rec.completedAt, "yyyy-MM-dd HH:mm:ss");
    const QString relPath = buildRelativeArchivePath(ts, srcInfo.fileName());

    const bool isSystemReport = srcInfo.fileName().contains("system_report", Qt::CaseInsensitive);
    if (isSystemReport) {
        rec.sysPdfRelPath = relPath;
    } else {
        rec.diskPdfRelPath = relPath;
    }

    const QString destFullPath = QDir(pdfArchiveRoot).filePath(relPath);
    QDir().mkpath(QFileInfo(destFullPath).absolutePath());

    if (!QFile::exists(destFullPath)) {
        const bool ok = moveFile ? QFile::rename(sourcePdfPath, destFullPath)
                                 : QFile::copy(sourcePdfPath, destFullPath);
        if (!ok) {
            if (errorOut) *errorOut = "Failed to archive PDF to: " + destFullPath;
            return false;
        }
    }

    if (isSystemReport) {
        linkSystemReportToDiskRecords(relPath, destFullPath);
        return true;
    }

    return insertRecord(rec, wasDuplicate, errorOut);
}

QString DatabaseManager::extractPdfPageText(const QString& pdfFilePath, int pageIndex, QString* errorOut) {
    std::unique_ptr<Poppler::Document> doc = Poppler::Document::load(pdfFilePath);
    if (!doc || doc->isLocked()) {
        if (errorOut) *errorOut = "Could not open or decrypt PDF file.";
        return {};
    }
    if (pageIndex < 0 || pageIndex >= doc->numPages()) {
        return {};
    }
    std::unique_ptr<Poppler::Page> page = doc->page(pageIndex);
    return page ? page->text(QRectF()) : QString();
}

void DatabaseManager::linkSystemReportToDiskRecords(const QString& sysPdfRelPath, const QString& sysPdfFullPath) {
    if (!isOpen()) return;

    const QFileInfo fi(sysPdfFullPath);
    const QString fileName = fi.fileName();

    static const QRegularExpression rxUuid(R"(host-UUID-([0-9a-fA-F\-]+))");
    static const QRegularExpression rxHostSn(R"(host-SN-([^\.]+))");
    const QString serverUuid = captureFirst(fileName, rxUuid);
    const QString serverSerial = captureFirst(fileName, rxHostSn);

    const QString sysText = extractPdfText(sysPdfFullPath);
    if (sysText.isEmpty()) return;

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.exec("SELECT id, disk_model, disk_serial, start_time FROM wipe_records WHERE sys_pdf_rel_path IS NULL OR sys_pdf_rel_path = '';");

    QSqlQuery upd(db);
    upd.prepare(R"(
        UPDATE wipe_records
        SET sys_pdf_rel_path = :sys_path,
            server_uuid      = CASE WHEN :uuid   != '' THEN :uuid   ELSE server_uuid   END,
            server_serial    = CASE WHEN :srv_sn != '' THEN :srv_sn ELSE server_serial END
        WHERE id = :id;
    )");

    while (q.next()) {
        const int id = q.value(0).toInt();
        const QString model = q.value(1).toString().trimmed();
        const QString serial = q.value(2).toString().trimmed();
        const QString startTime = q.value(3).toString().trimmed();

        const bool serialMatch = !serial.isEmpty() && serial.compare("Unknown", Qt::CaseInsensitive) != 0 &&
        sysText.contains(serial, Qt::CaseInsensitive);
        const bool modelMatch  = !model.isEmpty() && sysText.contains(model, Qt::CaseInsensitive);
        const bool startMatch  = !startTime.isEmpty() &&
        (sysText.contains(startTime, Qt::CaseInsensitive) ||
        sysText.contains(QString(startTime).replace('-', '/'), Qt::CaseInsensitive));

        if (serialMatch && (startMatch || modelMatch)) {
            upd.bindValue(":sys_path", sysPdfRelPath);
            upd.bindValue(":uuid", serverUuid);
            upd.bindValue(":srv_sn", serverSerial);
            upd.bindValue(":id", id);
            upd.exec();
        }
    }
}
