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

## Field observation: 2026-12-14, yaVDR resolute / VDR 2.8.4

The original 50d0867 package produced a 5,446.616 ms service stall.
The perf1 package (5807bfb plus f95a1d8) was built with the existing yaVDR
Debian packaging and installed at 13:41:24. Its startup succeeded.
The journal through 21:28:06 covers 7 h 46 min 42 s, across two VDR processes.
SuiteOSD 0.9.68-dev was unchanged during the first phase; 0.9.69-dev was
installed around 16:59 (PID 767263 -> 787676). Do not attribute the entire
second phase to TVScraper alone.

| Backup completion | SuiteOSD | Step time (ms) | Max step (us) | Steps | Busy retries | Step rc |
|---|---|---:|---:|---:|---:|---:|
| 14:01:35 | 0.9.68 | 7236 | 988745 | 424 | 0 | 101 |
| 14:06:48 | 0.9.68 | 5742 | 1175494 | 424 | 0 | 101 |
| 16:02:09 | 0.9.68 | 6666 | 863069 | 424 | 0 | 101 |
| 16:27:26 | 0.9.68 | 7136 | 1122071 | 424 | 0 | 101 |
| 16:57:47 | 0.9.68 | 6116 | 873761 | 424 | 0 | 101 |
| 17:20:06 | 0.9.69 | 6741 | 1073131 | 424 | 0 | 101 |
| 21:15:36 | 0.9.69 | 7354 | 977798 | 424 | 0 | 101 |

Seven SQLITE_DONE step results, 2968 steps, zero reported busy retries.
Both files were 212 MiB (rounded by ls). Earlier logs explicitly confirmed
finish rc=0 for the first two backups; the later filtered journal contains
step results rather than finish results. No matching TVScraper errors and
no critical SUITEOSD_SLOW entries were reported in the supplied interval.
Largest logged SuiteOSD tvscraper service call: 58.173 ms (first phase).
19 event lookups logged at >=50 ms, max 147.975 ms, all application mutex
waits reported as 0 us; these are thresholded samples, not all calls.
The old-vs-new logged service maxima are observational, not a paired
benchmark. The original stall's overlap with a backup was not established.
Final backup step can still take >1 s. The separate connection is intended
to avoid transferring that latency to service readers, not accelerate disk IO.

## Upstream review

The candidate in contrib/upstream/0001-sqlite-backup.patch is a standalone
source-only patch against 5807bfb. It deliberately omits diagnostic logging,
the helper header, GitHub workflow, and local development documents.
It keeps the same 128-page / 1 ms / 100 consecutive retries (10 ms each)
behavior, plus propagation of backup-init errors. 128 pages is a starting
trade-off (512 KiB at 4 KiB/page); these are measured trial parameters,
not proven optimal. Continued source writes can restart the copy, so the
consecutive retry budget is not a total time limit.
The exact clean variant is a review candidate, not the installed perf1
binary. The standalone tests exercise the installed helper's behavior,
including a source write between steps, abort rollback, and busy exhaustion.
Before sending upstream: check the latest Codeberg HEAD, validate the
clean patch build and compare under controlled concurrent activity.
No upstream submission yet.

## Separate diagnostic overlay

For local field testing, apply contrib/upstream/0002-local-diagnostics.patch
only after 0001-sqlite-backup.patch. This optional overlay restores the
BACKUP_PERF and EVENT_LOOKUP_PERF instrumentation directly in tvscraperdb.c;
no helper header. It is not part of the upstream proposal. Build the clean
variant first, then the instrumented variant from the same source. The
existing perf1 field measurements remain attributed to f95a1d8. The new
variants require a separate package build and runtime verification.
