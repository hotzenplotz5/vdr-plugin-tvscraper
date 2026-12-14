#include "../backup_steps.h"
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <unistd.h>

static void exec(sqlite3 *db, const char *sql) {
    char *error = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        std::cerr << (error ? error : "SQLite error") << '\n';
        sqlite3_free(error);
        std::abort();
    }
}
static int count(sqlite3 *db) {
    sqlite3_stmt *stmt = nullptr;
    assert(sqlite3_prepare_v2(db, "SELECT count(*) FROM events", -1, &stmt, nullptr) == SQLITE_OK);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    int n = sqlite3_column_int(stmt, 0);
    assert(sqlite3_finalize(stmt) == SQLITE_OK);
    return n;
}
int main() {
    char dir[] = "/tmp/tvscraper-backup-test-XXXXXX";
    assert(mkdtemp(dir));
    const std::string sourcePath = std::string(dir) + "/source.db";
    const std::string targetPath = std::string(dir) + "/target.db";
    sqlite3 *live = nullptr, *source = nullptr, *target = nullptr;
    assert(sqlite3_open_v2(sourcePath.c_str(), &live, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) == SQLITE_OK);
    exec(live, "CREATE TABLE events(id INTEGER PRIMARY KEY, payload BLOB);"
               "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<8192)"
               "INSERT INTO events SELECT i, zeroblob(4096) FROM n;");
    assert(tvscraper::OpenBackupSource(sourcePath.c_str(), &source) == SQLITE_OK);
    assert(source != live && sqlite3_db_readonly(source, "main") == 1);
    assert(sqlite3_open(targetPath.c_str(), &target) == SQLITE_OK);
    sqlite3_backup *backup = sqlite3_backup_init(target, "main", source, "main");
    assert(backup);
    std::atomic<bool> running{true}, ready{false};
    std::atomic<unsigned> reads{0};
    std::thread reader([&]{
        ready = true;
        while (running) {
            assert(count(live) == 8192);
            ++reads;
        }
    });
    while (!ready) std::this_thread::yield();
    const unsigned before = reads;
    tvscraper::BackupStats stats;
    const int rc = tvscraper::StepBackup(backup, true, stats);
    const unsigned concurrentReads = reads - before;
    running = false;
    reader.join();
    assert(rc == SQLITE_DONE && stats.steps > 1 && concurrentReads > 0);
    assert(sqlite3_backup_finish(backup) == SQLITE_OK);
    assert(count(target) == 8192);

    // Force a write from a different connection between backup steps.
    // SQLite must restart the copy as needed and include the committed row.
    backup = sqlite3_backup_init(target, "main", source, "main");
    assert(backup);
    assert(sqlite3_backup_step(backup, 128) == SQLITE_OK);
    exec(live, "INSERT INTO events VALUES(8193, zeroblob(4096));");
    tvscraper::BackupStats writeStats;
    assert(tvscraper::StepBackup(backup, true, writeStats) == SQLITE_DONE);
    assert(sqlite3_backup_finish(backup) == SQLITE_OK);
    assert(count(target) == 8193);
    std::cout << "BACKUP_SOURCE_WRITE PASS\n";

    // Aborting a partially copied backup must leave the previous
    // persistent database intact, not publish a partial replacement.
    exec(live, "INSERT INTO events VALUES(8194, zeroblob(4096));");
    backup = sqlite3_backup_init(target, "main", source, "main");
    assert(backup);
    assert(sqlite3_backup_step(backup, 128) == SQLITE_OK);
    assert(sqlite3_backup_finish(backup) == SQLITE_OK);
    assert(count(target) == 8193);
    std::cout << "BACKUP_ABORT_ROLLBACK PASS\n";

    // A competing exclusive source transaction must exhaust the bounded
    // retry budget rather than silently report a completed backup.
    backup = sqlite3_backup_init(target, "main", source, "main");
    assert(backup);
    exec(live, "BEGIN EXCLUSIVE;");
    tvscraper::BackupStats busyStats;
    const int busyRc = tvscraper::StepBackup(backup, true, busyStats);
    assert(busyRc == SQLITE_BUSY || busyRc == SQLITE_LOCKED);
    assert(busyStats.busyRetries == 100);
    assert(busyStats.steps == 101);
    const int finishRc = sqlite3_backup_finish(backup);
    assert(finishRc == SQLITE_OK || finishRc == busyRc);
    exec(live, "ROLLBACK;");
    assert(count(target) == 8193);
    std::cout << "BACKUP_BUSY_ROLLBACK PASS\n";

    sqlite3_stmt *integrity = nullptr;
    assert(sqlite3_prepare_v2(target, "PRAGMA integrity_check", -1, &integrity, nullptr) == SQLITE_OK);
    assert(sqlite3_step(integrity) == SQLITE_ROW);
    assert(std::string(reinterpret_cast<const char*>(sqlite3_column_text(integrity,0))) == "ok");
    assert(sqlite3_finalize(integrity) == SQLITE_OK);
    assert(sqlite3_close(source) == SQLITE_OK);
    assert(sqlite3_close(target) == SQLITE_OK);
    assert(sqlite3_close(live) == SQLITE_OK);
    assert(unlink(sourcePath.c_str()) == 0);
    assert(unlink(targetPath.c_str()) == 0);
    assert(rmdir(dir) == 0);
    std::cout << "BACKUP_CONCURRENT_READ PASS steps=" << stats.steps
              << " reads=" << concurrentReads << " max_step_us=" << stats.maxStepUs << '\n';
}
