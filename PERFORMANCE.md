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

## Field observation: 2026-12-16, perf2+diag

The supplied journal for 2026-12-14 23:20:48 through 2026-12-16 16:32:31
contains 72 SQLITE_DONE step results, 31769 steps, zero backup-step busy
retries, mean step-loop duration 7309 ms, max 29466 ms, max individual
step 3604.248 ms. Several VDR processes/boots are represented. The latest
persistent copy passed SQLite 3.46.1 integrity_check. This is not a
verification of each historical backup's finish rc. There were 159 logged
slow event lookups, four >=1 s, max application mutex wait 3729.706 ms.
Actual recordings2 runtime updates failed with SQLITE_BUSY during several
backup windows; backup-step retry counts do not measure writer failures.
The persistent database lives on a Kingston SATA SSD (/dev/sda2, ext4),
not NVMe; the source is tmpfs. Database size approximately 212 MiB.

## Alternative RAM snapshot: local yaVDR benchmark, 2026-12-16

The user ran tests/backup_benchmark.cpp at c2048bc on the actual yaVDR
hardware, SQLite 3.46.1, rollback journal, 221822976-byte synthetic DB.
15 of 16 trials completed; the final A trial was interrupted. Each B/C/D
strategy ran four trials, with nominal write intervals 100 and 10 ms and
reversed strategy order. A ran three. DONE plus finish=0 means success.
D (and two B trials) stopped at the test-only incremental deadline,
not a production timeout. A passing integrity check after abort verifies
the previous copy, not a new successful backup.

| Strategy | Success | Failed writes | Max read latency (ms) |
|---|---:|---:|---:|
| A original | 3/3 | 0 | 6020.74 |
| B separate incremental | 2/4 | 25 | 1002.13 |
| C private RAM snapshot | 4/4 | 0 | 645.252 |
| D altered writer retry policy | 0/4 | 1 | 1.23917 |

C snapshot times 633.205–645.414 ms, no write retries, integrity ok and no
mismatched pairs in all four trials. In C's longest trial disk copy alone
took 15150.1 ms while max read latency was 632.459 ms. These are synthetic
measurements on the actual hardware, not production plugin latency.
The reader/writer workload is closed-loop, so operation counts differ
under blocking. The result supports testing C in the real plugin.

## perf3+diag candidate: private RAM snapshot

Apply contrib/upstream/0003-ram-snapshot-diag.patch ALONE against the
original 5807bfb source, NOT on top of 0001/0002 or the perf1 fork code.
The older patches remain unchanged for comparison. No runtime source on
the fork's master branch is switched by adding this standalone candidate.

The existing cLockDB protects page-size selection and a single-step
SQLite backup from the live FULLMUTEX connection to a fresh private
:memory: database. Release the application lock before opening/writing the
persistent destination; keep the existing SQLite backup transaction and
startup restore. A snapshot error returns failure without touching the
persistent backup; no silent fallback to the slow live-to-disk path.
Additional memory is roughly the DB size plus SQLite allocation overhead;
under low memory the snapshot may fail or system memory pressure may
increase. No memory-dependent automatic strategy or schema/API changes.
Worker calls already run sequentially in the existing worker. No new
thread, service, package dependency, or configuration option.

SNAPSHOT_PERF logs lock acquisition interval (includes opening the empty
snapshot), copy time under the application lock, pages, page size and
final snapshot rc. BACKUP_PERF logs the disk phase, step rc; existing
access-finished rc logs final status. EVENT_LOOKUP_PERF remains. Regression
CI applies the exact patch to the imported baseline and compiles its
BackupToDisc/LoadOrSaveDb methods with a small SQLite test fixture. It
checks differing page sizes, post-snapshot writes, destination lock failure,
source transaction failure, previous-copy preservation, and integrity.
This is not a full VDR package build. Next: build/install perf3+diag using
existing Debian packaging, retain perf2+diag rollback, observe actual
recording/EPG/OSD activity, errors, memory and backup latency. No upstream
submission before real-system confirmation.

## Field observation: 2026-12-17, perf3+diag

The user built and installed the yaVDR binary package
1.2.16+git20261211-11-5807bfb-0yavdr0~resolute+perf3+diag from
the standalone 0003 patch (fork revision f66bd1a). Observation window
2026-12-16 16:54:27 through 2026-12-17 17:42:32 (24 h 48 min 5 s),
across four VDR PIDs (10920, 21369, 1645, 22575), not continuous uptime.
ExtEPG was installed during the window but not configured with a channelmap.
The supplied logs report:

- 35 snapshots, all rc=0; 54215 pages of 4096 bytes (211.78 MiB).
  Copy time min/mean/median/max 353.964/549.251/627.500/877.249 ms.
  Snapshot acquisition interval max 250 us.
- 35 disk backup steps with SQLITE_DONE and matching final access rc=0;
  mean 6287.114 ms, min 4835 ms, max 23253 ms. One further access-finished
  message at startup is not counted as a backup.
- No SQLite errors in the filtered TVScraper log. Two read-only persistent
  integrity checks returned ok (SQLite 3.46.1), morning and evening.
- 61 thresholded event lookup logs, max application mutex wait 628.847 ms,
  max query/reset 122.188 ms, max combined 628.998 ms; zero >= 1 s.
  Six samples with >50 ms mutex wait coincide with snapshot completions.
  This is compatible with the intended short snapshot lock, not proof of
  absence of all blocking. Compared with perf2+diag's observed maximum
  3729.706 ms, the max mutex wait is 83.1% lower. Different workload and
  observation periods; not a controlled production A/B test.
- Three listed SuiteOSD warnings: native_menu_open 67.575 ms,
  hero_channel_switch 73.159 ms, snapshot_epg_acquire 728.272 ms.
  No logged TVScraper-specific multi-second OSD service stalls in this
  excerpt. The EPG lock is not attributed to TVScraper.
- Final system available RAM 4.6 GiB, swap 24 KiB, VDR RSS 573936 KiB.
  Peak extra snapshot allocation was not sampled; no memory claim beyond
  the logical database size and point-in-time observations.

The planned >24-hour observation and latest integrity check passed.
Keep the instrumented package for further field observation; no need to
reinstall it for upstream review. The clean standalone candidate
contrib/upstream/0004-ram-snapshot.patch is derived from 0003 by removing
local timing/logging and reverting the instrumented event lookup to
the baseline; functional snapshot and error handling are retained.
Apply 0004 ALONE against 5807bfb, not after 0001, 0002 or 0003.
CI exercises the exact extracted backup methods for both variants.
The clean variant is a review candidate, not the field-tested binary;
full clean package build and current Codeberg compatibility are separate
checks. No upstream submission is made by this documentation change.

## Comparison with upstream ef99b6f, 2026-12-17

Upstream ef99b6fea77b1fc21055d23a763748948e594698 retains the shared
live SQLite connection and adds the 128-page / 1 ms / 100 consecutive
busy retries loop. It is not the previous separate-connection perf2.
The user compared a synthetic model E of this behavior against C, the
private RAM snapshot with the application lock held for the RAM copy.
Two reversed-order rounds, nominal writer intervals 100 and 10 ms,
test-only incremental deadline 60 s, SQLite 3.46.1, rollback journal,
221822976-byte synthetic database, on actual yaVDR hardware.
Both variants completed 4/4 (DONE + finish=0), with zero reader/writer
failures, zero backup/writer retries, integrity ok, 48000 rows and zero
mismatched pairs in each run.

| Round / writer interval | E max read ms | C max read ms | E max write ms | C max write ms |
|---|---:|---:|---:|---:|
| 1 / 100 ms | 1034.08 | 641.030 | 972.311 | 641.604 |
| 1 / 10 ms | 994.445 | 658.778 | 991.357 | 655.487 |
| 2 / 100 ms | 3984.41 | 643.857 | 3927.74 | 643.780 |
| 2 / 10 ms | 1294.86 | 638.459 | 1292.02 | 635.965 |

E P95 read 19.4886–80.5357 ms; C 0.126275–0.197648 ms. E max step
995.393–3985.58 ms (424 steps per backup); C RAM copy 640.290–659.213 ms.
The disk phase is not a controlled fixed workload. This benchmark
models the upstream algorithm; it is not a full ef99b6f plugin run.

## Optional RAM snapshot on upstream ef99b6f

contrib/upstream/0005-optional-ram-snapshot.patch applies ALONE to
ef99b6f, NOT to master or atop the earlier patches. It preserves
the upstream incremental backup as the default. Native plugin setup
stores BackupRamMode (0/1), BackupRamMaxMiB (default 512) and
BackupRamReserveMiB (default 512). Enabled means use the snapshot only
when the logical SQLite DB size fits the configured maximum and twice
that size plus the reserve fits Linux MemAvailable. The two-state
switch avoids redundant on/auto modes and unsafe forced allocation.
The memory estimate is not a hard cap and does not check cgroup quotas.
Missing memory info, insufficient budget or a snapshot SQLITE_NOMEM
before disk writes fall back to upstream incremental backup. Other
snapshot and disk failures are returned. The config lock is released
before taking the database lock, and the database lock is released
before disk I/O. The private snapshot uses a one-step disk backup.
No new services, schema or external dependencies; no VDR-Suite needed.
The patch also propagates backup-init and close errors. Startup restore
and disk-only/read-only behavior remain unchanged.

CI applies the exact patch to the imported ef99b6f commit and exercises
the extracted memory policy, configuration-value parser and backup
methods with SQLite. The real VDR menu, full plugin build and field
observation of this new optional variant are separate from CI.
The currently installed perf3+diag and the mirrored upstream/master
branch are not changed. No upstream submission yet.

### Local full plugin build, 2026-12-17

The user applied 0005 from fork revision a0f6e62 to the exact upstream
ef99b6f archive in /home/yavdr/tvscraper-optional.pgOh2L/source.
Both git apply --check and git apply succeeded. As unprivileged user
yavdr, make -j2 libvdr-tvscraper.so compiled and linked the complete
main plugin against VDR 2.8.4, libcurl 8.18.0 and SQLite 3.46.1
(C++17, -O3, -Wall). The supplied build output contains no compiler
warnings or errors. msgfmt -c compiled po/de_DE.po successfully.
The resulting shared library is 12 MiB (rounded ls output).
CI run 50144584651 passed the exact extracted backup-method regression
and RAM policy checks. This local build is additional evidence, not a
Debian package build or real runtime/menu test of 0005. Nothing was
installed: perf3+diag remained installed and VDR active. The earlier
35 successful field backups apply to perf3+diag, not to 0005.
