#ifndef TVSCRAPER_BACKUP_STEPS_H
#define TVSCRAPER_BACKUP_STEPS_H
#include <sqlite3.h>
#include <algorithm>
#include <chrono>

namespace tvscraper {
struct BackupStats {
    unsigned steps = 0, busyRetries = 0;
    long long maxStepUs = 0;
};
inline int OpenBackupSource(const char *path, sqlite3 **source) {
    return sqlite3_open_v2(path, source, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nullptr);
}
// Each step releases the source read lock before yielding. The destination
// remains a single SQLite backup transaction until DONE or finish/rollback.
inline int StepBackup(sqlite3_backup *backup, bool incremental, BackupStats &stats) {
    unsigned consecutiveBusy = 0;
    for (;;) {
        const auto start = std::chrono::steady_clock::now();
        const int rc = sqlite3_backup_step(backup, incremental ? 128 : -1);
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - start).count();
        ++stats.steps;
        stats.maxStepUs = std::max(stats.maxStepUs, static_cast<long long>(us));
        if (!incremental) return rc;
        if (rc == SQLITE_OK) {
            consecutiveBusy = 0;
            sqlite3_sleep(1);
        } else if ((rc == SQLITE_BUSY || rc == SQLITE_LOCKED) && consecutiveBusy < 100) {
            ++consecutiveBusy;
            ++stats.busyRetries;
            sqlite3_sleep(10);
        } else return rc;
    }
}
}
#endif
