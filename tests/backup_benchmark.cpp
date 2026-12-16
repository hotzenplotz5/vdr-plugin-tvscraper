// Standalone synthetic benchmark, NOT a VDR integration test.
// Build: g++ -O2 -std=c++17 -pthread backup_benchmark.cpp -lsqlite3 -o bench
// Run: ./bench RAM_TEST_DIR DISK_TEST_DIR 1
//      ./bench RAM_TEST_DIR DISK_TEST_DIR 2
// Use two empty, private, disposable directories, on tmpfs and disk respectively.
// A: original shared FULLMUTEX connection, all pages in one step.
// B: separate read-only source, 128 pages/step, 1 ms yield, 100 consecutive
//    busy retries with 10 ms pause; approximate existing writer retry (1 s
//    under the application mutex). This is a model, not the plugin's code.
// C: single-step snapshot from shared live connection into private :memory:
//    connection, followed by disk backup of snapshot.
// D: B with writer retries outside application mutex, 10 ms, 100 retries.
//    D is an experimental policy, NOT a proposed production patch.
// A/B/C/D each run at nominal 100 and 10 ms intervals between writes;
// one reader and writer share an application mutex. Read interval 2 ms.
// Operations are closed-loop (actual throughput differs during blocking).
// Reverse mode order in round 2. Synthetic 211.5 MiB database, rollback journal,
// existing destination, no VDR or production database access.
// The 8 s incremental deadline is a TEST-only bound, checked between steps;
// it is not present in the existing upstream candidate.
// integrity=ok after an aborted backup checks the retained previous copy,
// not a successfully published new backup.
// Local observations, 2026-12-16, SQLite 3.46.1, 16 runs:
// A: 4/4 DONE+finish OK, 0 write failures, max read 710.25 ms.
// B: 4/4 DONE+finish OK, 4 write failures, max read 1000.06 ms.
// C: 4/4 DONE+finish OK, 0 write failures, max read 158.633 ms;
//    RAM snapshot 132.726-158.982 ms, no writer retries.
// D: 0/4 DONE within test bound, 0 write failures, max read 3.99134 ms.
// All final files passed integrity and paired-row checks; for D these were
// previous copies after abort. Results are hardware-dependent and synthetic.
// The productive yaVDR logs (Dec 14 23:20:48 to Dec 16 16:32:31) showed
// 72 SQLITE_DONE step results, 31769 steps, 0 backup busy retries,
// 4 event lookups >=1 s, max app mutex wait 3729.706 ms and actual failed
// recordings2 updates during backup windows; persistent integrity_check ok.
// Destination was Kingston SATA SSD, not NVMe. No causal proof from logs alone.
#include <sqlite3.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
namespace fs=std::filesystem;
double ms(Clock::duration d){return std::chrono::duration<double,std::milli>(d).count();}
void ok(int rc,sqlite3* db){if(rc!=SQLITE_OK)throw std::runtime_error(std::to_string(rc)+": "+sqlite3_errmsg(db));}
sqlite3* op(const std::string& p,int flags=SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE){sqlite3* db=nullptr;ok(sqlite3_open_v2(p.c_str(),&db,flags|SQLITE_OPEN_FULLMUTEX,nullptr),db);return db;}
void sql(sqlite3* db,const char* s){ok(sqlite3_exec(db,s,nullptr,nullptr,nullptr),db);}
std::string scalar(sqlite3* db,const char* s){sqlite3_stmt* st=nullptr;ok(sqlite3_prepare_v2(db,s,-1,&st,nullptr),db);if(sqlite3_step(st)!=SQLITE_ROW)throw std::runtime_error(sqlite3_errmsg(db));std::string v=(const char*)sqlite3_column_text(st,0);ok(sqlite3_finalize(st),db);return v;}
struct Copy{int rc=-1,finish=-1,steps=0,busy=0;double maxms=0;};
Copy copy(sqlite3* dst,sqlite3* src,bool inc){Copy r;auto* b=sqlite3_backup_init(dst,"main",src,"main");if(!b){r.rc=sqlite3_errcode(dst);return r;}unsigned consecutive=0;auto deadline=Clock::now()+8s;do{auto t=Clock::now();r.rc=sqlite3_backup_step(b,inc?128:-1);r.maxms=std::max(r.maxms,ms(Clock::now()-t));++r.steps;if(!inc)break;if(r.rc==SQLITE_OK){consecutive=0;sqlite3_sleep(1);}else if((r.rc==SQLITE_BUSY||r.rc==SQLITE_LOCKED)&&consecutive<100){++consecutive;++r.busy;sqlite3_sleep(10);}else break;}while(Clock::now()<deadline);r.finish=sqlite3_backup_finish(b);return r;}
bool done(Copy r){return r.rc==SQLITE_DONE&&r.finish==SQLITE_OK;}
struct Stats{std::vector<double> t;int fail=0,retry=0,success=0;void print(const char* label){std::sort(t.begin(),t.end());std::cout<<' '<<label<<"_ok="<<success<<' '<<label<<"_fail="<<fail<<' '<<label<<"_retry="<<retry<<' '<<label<<"_p95="<<(t.empty()?0:t[(t.size()-1)*95/100])<<' '<<label<<"_max="<<(t.empty()?0:t.back());}};
int access(sqlite3* db,bool write,int id,int value){sqlite3_stmt* st=nullptr;int rc=sqlite3_prepare_v2(db,write?"UPDATE events SET runtime=? WHERE pair_id=?":"SELECT runtime FROM events WHERE id=?",-1,&st,nullptr);if(rc==SQLITE_OK){if(write){sqlite3_bind_int(st,1,value);sqlite3_bind_int(st,2,id);}else sqlite3_bind_int(st,1,id);rc=sqlite3_step(st);}sqlite3_finalize(st);return rc;}
void trial(const fs::path& seed,const fs::path& ram,const fs::path& disk,char mode,int interval,int round){auto src=ram/"live.db",dest=disk/"backup.db";fs::copy_file(seed,src);fs::copy_file(seed,dest);auto* live=op(src);auto* target=op(dest);sqlite3* separate=nullptr;sqlite3* snap=nullptr;if(mode=='B'||mode=='D')separate=op(src,SQLITE_OPEN_READONLY);if(mode=='C')snap=op(":memory:");std::mutex app;std::atomic<bool> stop{false};Stats reader,writer;std::atomic<int> ready{0};
 std::thread rd([&]{++ready;int i=1;while(!stop){auto t=Clock::now();int rc;{std::lock_guard<std::mutex> g(app);rc=access(live,false,1+(i++*131LL)%48000,0);}reader.t.push_back(ms(Clock::now()-t));if(rc==SQLITE_ROW)++reader.success;else ++reader.fail;std::this_thread::sleep_for(2ms);}});
 std::thread wr([&]{++ready;int i=1;while(!stop){auto t=Clock::now();int rc;int id=1+(i*137LL)%24000;int val=i++;if(mode=='D'){for(int n=0;;++n){{std::lock_guard<std::mutex> g(app);rc=access(live,true,id,val);}if((rc!=SQLITE_BUSY&&rc!=SQLITE_LOCKED)||n==100)break;++writer.retry;std::this_thread::sleep_for(10ms);}}else{std::lock_guard<std::mutex> g(app);rc=access(live,true,id,val);if(rc==SQLITE_BUSY||rc==SQLITE_LOCKED){++writer.retry;std::this_thread::sleep_for(1s);rc=access(live,true,id,val);}}writer.t.push_back(ms(Clock::now()-t));if(rc==SQLITE_DONE)++writer.success;else ++writer.fail;std::this_thread::sleep_for(std::chrono::milliseconds(interval));}});
 while(ready!=2)std::this_thread::yield();std::this_thread::sleep_for(100ms);auto t=Clock::now();Copy result,snapshot;double snapms=0;if(mode=='C'){snapshot=copy(snap,live,false);snapms=ms(Clock::now()-t);if(done(snapshot))result=copy(target,snap,false);}else result=copy(target,mode=='A'?live:separate,mode!='A');double total=ms(Clock::now()-t);stop=true;rd.join();wr.join();
 auto integrity=scalar(target,"PRAGMA integrity_check"),rows=scalar(target,"SELECT count(*) FROM events"),mismatch=scalar(target,"SELECT count(*) FROM (SELECT pair_id FROM events GROUP BY pair_id HAVING count(*)!=2 OR min(runtime)!=max(runtime))");std::cout<<"mode="<<mode<<" round="<<round<<" interval="<<interval<<" total_ms="<<total<<" snapshot_ms="<<snapms<<" snapshot_rc="<<snapshot.rc<<" max_step_ms="<<result.maxms<<" steps="<<result.steps<<" backup_retry="<<result.busy<<" rc="<<result.rc<<" finish="<<result.finish<<" integrity="<<integrity<<" rows="<<rows<<" mismatched_pairs="<<mismatch;reader.print("read");writer.print("write");std::cout<<std::endl;sqlite3_close(target);if(separate)sqlite3_close(separate);if(snap)sqlite3_close(snap);sqlite3_close(live);fs::remove(src);fs::remove(dest);if(integrity!="ok"||rows!="48000"||mismatch!="0")throw std::runtime_error("invalid backup");}
int main(int argc,char** argv){if(argc!=4)return 2;fs::path ram=argv[1],disk=argv[2];auto seed=ram/"seed.db";if(fs::exists(seed)||fs::exists(ram/"live.db")||fs::exists(disk/"backup.db"))return 2;auto* db=op(seed);sql(db,"PRAGMA journal_mode=DELETE; PRAGMA page_size=4096; CREATE TABLE events(id INTEGER PRIMARY KEY,pair_id INTEGER NOT NULL,runtime INTEGER NOT NULL,payload BLOB); CREATE INDEX pair_idx ON events(pair_id); BEGIN; WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<48000) INSERT INTO events SELECT i,(i+1)/2,0,zeroblob(4096) FROM n; COMMIT;");std::cout<<"sqlite="<<sqlite3_libversion()<<" db_bytes="<<fs::file_size(seed)<<" journal=DELETE\n";sqlite3_close(db);int round=std::stoi(argv[3]);for(int interval:{100,10})for(char mode:std::string(round==1?"ABCD":"DCBA"))trial(seed,ram,disk,mode,interval,round);fs::remove(seed);}
