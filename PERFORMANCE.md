# TVScraper performance – backup and service reads

Baseline: Codeberg 5807bfb46734ad6ccf70f30ba3ea1443ca5014b3 (1.2.16).
The installed older package 50d0867 produced a 5,446,616 us synchronous
GetScraperVideo call while VDR channel/schedule read locks were held.
Causation inside TVScraper is not yet measured.

The imported code uses an indexed event lookup (idx_event), a shared
prepared statement protected by cLockDB, a FULLMUTEX live connection to
/dev/shm/tvscraper2.db, and an all-pages sqlite3_backup_step(-1) to the
persistent file after scraping. A backup can hold the live connection
mutex and source read lock during disk writes. Use a separate read-only
connection to the same existing RAM file and 128-page steps with a short
yield between steps. Keep the existing SQLite backup transaction and
error handling; transient BUSY/LOCKED gets at most 100 consecutive retries,
then the existing error/rollback path. Startup restore remains one step.
No schema, service ABI, cache directory or external dependency changes.
The final commit may still take time, and concurrent writers may restart
an incremental copy. Do not claim real VDR latency improvement yet.

BACKUP_PERF reports total step time, max step duration and result;
EVENT_LOOKUP_PERF separates application mutex acquisition from query/reset
for slow event lookups (>=50 ms). Correlate with SUITEOSD_SLOW_SERVICE,
backup begin/end and the actual installed package. The SQLite test checks
multi-step completion, concurrent live reads, row count and integrity.
CI and real VDR build/package/latency are distinct. Next: compare actual
cold/warm EPG and backup overlap; if stalls persist, inspect statement
mutex holders, long writes and the remaining recording lookup path.
