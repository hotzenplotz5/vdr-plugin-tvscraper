// Test the exact optional snapshot implementation and config parser extracted
// from patched ef99b6f. VDR config access, app lock and logging are fixtures;
// memory budgeting uses the real /proc/meminfo plus deterministic unit cases.
#include <sqlite3.h>
#include <cassert>
#include <chrono>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>

#include "backup_ram_settings.inc"
struct TestConfig {
    sBackupRamSettings settings;
    sBackupRamSettings GetBackupRamSettings() const { return settings; }
} config;
#include "backup_ram_parse.inc"
struct cTVScraperDB {
    sqlite3 *db = nullptr;
    bool inMem = true;
    std::string dbPathPhys;
    std::recursive_mutex mutex;
    int BackupToDisc(void);
    int LoadOrSaveDb(sqlite3 *, const char *, int, bool incremental = true);
};
struct cLockDB {
    std::lock_guard<std::recursive_mutex> lock;
    explicit cLockDB(cTVScraperDB *db): lock(db->mutex) {}
};
static void sql(sqlite3 *db, const char *s) {
    int rc = sqlite3_exec(db, s, nullptr, nullptr, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << sqlite3_errmsg(db) << '\n';
        std::abort();
    }
}
static sqlite3 *openDb(const std::string &path) {
    sqlite3 *db = nullptr;
    assert(sqlite3_open_v2(path.c_str(), &db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) == SQLITE_OK);
    return db;
}
static std::string scalar(sqlite3 *db, const char *s) {
    sqlite3_stmt *stmt = nullptr;
    assert(sqlite3_prepare_v2(db, s, -1, &stmt, nullptr) == SQLITE_OK);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    std::string value = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    assert(sqlite3_finalize(stmt) == SQLITE_OK);
    return value;
}
static cTVScraperDB *duringDisk = nullptr;
static void esyslog(const char *, ...) {}
static int snapshots = 0, skips = 0, incremental = 0;
static void dsyslog3(const char *, int) { ++incremental; }
static void isyslog(const char *fmt, ...) {
    if (std::strcmp(fmt, "tvscraper: saving RAM snapshot") == 0) ++snapshots;
    if (std::strcmp(fmt, "tvscraper: RAM snapshot skipped (memory or size limit), using incremental backup") == 0) ++skips;
    // At the start of the disk phase, another thread must be able to acquire
    // the application's mutex and commit a write to the original live DB.
    // The persistent snapshot must NOT include this post-snapshot change.
    if (duringDisk && std::strcmp(fmt, "tvscraper: access %s for write") == 0) {
        auto *live = duringDisk;
        duringDisk = nullptr;
        std::thread writer([live] {
            assert(live->mutex.try_lock());
            sql(live->db, "UPDATE events SET runtime=20 WHERE pair_id=1;");
            live->mutex.unlock();
        });
        writer.join();
    }
}
#include "optional_snapshot_impl.inc"

static void testPolicy() {
    constexpr uint64_t MiB = 1024 * 1024;
    sBackupRamSettings s;
    assert(s.mode == 0 && s.maxMiB == 512 && s.reserveMiB == 512);
    assert(!backupRamFits(s, 212 * MiB, 4096 * 1024));
    s.mode = 1;
    assert(backupRamFits(s, 212 * MiB, 936 * 1024));
    assert(!backupRamFits(s, 212 * MiB, 936 * 1024 - 1));
    assert(!backupRamFits(s, 513 * MiB, 8192 * 1024));
    assert(!backupRamFits(s, 212 * MiB, 0));
    assert(!backupRamFits(s, 0, 4096 * 1024));
    std::istringstream ok("MemTotal: 9000000 kB\nMemFree: 1 kB\nMemAvailable: 1234567 kB\n");
    std::istringstream missing("MemFree: 9999999 kB\n");
    std::istringstream bad("MemAvailable: wrong kB\n");
    assert(backupRamAvailableKiB(ok) == 1234567);
    assert(backupRamAvailableKiB(missing) == 0);
    assert(backupRamAvailableKiB(bad) == 0);
    int v = 512;
    assert(parseBackupRamSetting("1024", v, 1, 65536) && v == 1024);
    for (const char *badValue : {"-1", "0", "65537", "123x", "", "9999999999999999999999"}) {
        assert(!parseBackupRamSetting(badValue, v, 1, 65536) && v == 1024);
    }
    assert(parseBackupRamSetting("0", v, 0, 1) && v == 0);
    assert(!parseBackupRamSetting("2", v, 0, 1));
    std::cout << "RAM_POLICY PASS\n";
}

static void verify(const std::string &path, int value, int pageSize) {
    auto *disk = openDb(path);
    assert(scalar(disk, "PRAGMA integrity_check") == "ok");
    assert(scalar(disk, "PRAGMA page_size") == std::to_string(pageSize));
    assert(scalar(disk, "SELECT count(*) FROM events") == "2048");
    assert(scalar(disk, ("SELECT count(*) FROM events WHERE pair_id=1 AND runtime=" +
        std::to_string(value)).c_str()) == "2");
    assert(scalar(disk, "SELECT count(*) FROM (SELECT pair_id FROM events GROUP BY pair_id HAVING count(*)!=2 OR min(runtime)!=max(runtime))") == "0");
    assert(sqlite3_close(disk) == SQLITE_OK);
}
int main() {
    testPolicy();
    char dir[] = "/tmp/tvscraper-optional-snapshot-test-XXXXXX";
    assert(mkdtemp(dir));
    for (int pageSize : {1024, 4096, 8192}) {
        const std::string livePath = std::string(dir) + "/live.db";
        cTVScraperDB live;
        live.dbPathPhys = std::string(dir) + "/disk.db";
        live.db = openDb(livePath);
        sql(live.db, ("PRAGMA page_size=" + std::to_string(pageSize)).c_str());
        sql(live.db, "CREATE TABLE events(id INTEGER PRIMARY KEY,pair_id INTEGER,runtime INTEGER,payload BLOB);"
            "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<2048)"
            "INSERT INTO events SELECT i,(i+1)/2,10,zeroblob(2048) FROM n;");
        config.settings = {};
        snapshots = skips = incremental = 0;
        assert(live.BackupToDisc() == SQLITE_OK);
        verify(live.dbPathPhys, 10, pageSize);
        assert(snapshots == 0 && skips == 0 && incremental == 1);

        // Enabled but maximum logical size too small: incremental fallback.
        config.settings.mode = 1;
        config.settings.maxMiB = 1;
        assert(live.BackupToDisc() == SQLITE_OK);
        assert(snapshots == 0 && skips == 1 && incremental == 2);
        verify(live.dbPathPhys, 10, pageSize);

        config.settings.maxMiB = 512;
        config.settings.reserveMiB = 0;
        duringDisk = &live;
        assert(live.BackupToDisc() == SQLITE_OK);
        assert(duringDisk == nullptr);
        assert(snapshots == 1 && incremental == 2);
        assert(scalar(live.db, "SELECT min(runtime) FROM events WHERE pair_id=1") == "20");
        verify(live.dbPathPhys, 10, pageSize);
        assert(live.BackupToDisc() == SQLITE_OK);
        verify(live.dbPathPhys, 20, pageSize);

        // A live write transaction must not publish an incomplete snapshot.
        sql(live.db, "BEGIN IMMEDIATE; UPDATE events SET runtime=30 WHERE pair_id=1;");
        const int snapshotRc = live.BackupToDisc();
        assert(snapshotRc != SQLITE_OK);
        sql(live.db, "ROLLBACK;");
        verify(live.dbPathPhys, 20, pageSize);

        // An external destination lock must preserve the previous backup.
        sql(live.db, "UPDATE events SET runtime=40 WHERE pair_id=1;");
        sqlite3 *blocker = openDb(live.dbPathPhys);
        sql(blocker, "BEGIN EXCLUSIVE;");
        const int diskRc = live.BackupToDisc();
        assert(diskRc != SQLITE_OK);
        sql(blocker, "ROLLBACK;");
        assert(sqlite3_close(blocker) == SQLITE_OK);
        verify(live.dbPathPhys, 20, pageSize);
        assert(live.BackupToDisc() == SQLITE_OK);
        verify(live.dbPathPhys, 40, pageSize);

        // Switching off again uses upstream incremental path immediately.
        config.settings.mode = 0;
        const int before = incremental;
        assert(live.BackupToDisc() == SQLITE_OK);
        assert(incremental == before + 1);
        live.inMem = false;
        sql(live.db, "UPDATE events SET runtime=50 WHERE pair_id=1;");
        assert(live.BackupToDisc() == SQLITE_OK);
        verify(live.dbPathPhys, 40, pageSize);
        assert(sqlite3_close(live.db) == SQLITE_OK);
        assert(unlink(livePath.c_str()) == 0);
        assert(unlink(live.dbPathPhys.c_str()) == 0);
        std::cout << "OPTIONAL_RAM_SNAPSHOT PASS page_size=" << pageSize << '\n';
    }
    assert(rmdir(dir) == 0);
}
