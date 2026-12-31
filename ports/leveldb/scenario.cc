#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "leveldb/cache.h"
#include "leveldb/db.h"
#include "leveldb/filter_policy.h"
#include "leveldb/write_batch.h"
#include "util/random.h"
using namespace leveldb;

static void Check(const Status& s) {
  if (!s.ok()) { std::printf("failed: %s\n", s.ToString().c_str()); std::exit(1); }
}
static std::string Key(uint32_t n) { char b[32]; std::snprintf(b, sizeof b, "key%08" PRIu32, n); return b; }
static std::string Value(Random* r, int len) {
  std::string v;
  for (int i = 0; i < len; i++) v.push_back(char(' ' + r->Uniform(95)));
  return v;
}
static uint64_t Mix(uint64_t h, const Slice& s) {
  for (size_t i = 0; i < s.size(); i++) h = (h ^ uint8_t(s[i])) * 1099511628211ull;
  return (h ^ s.size()) * 1099511628211ull;
}
static void Dump(DB* db, const char* what, const Snapshot* snap) {
  ReadOptions ro; ro.snapshot = snap; ro.verify_checksums = true;
  Iterator* it = db->NewIterator(ro);
  uint64_t h = 14695981039346656037ull; int n = 0;
  for (it->SeekToFirst(); it->Valid(); it->Next()) { h = Mix(Mix(h, it->key()), it->value()); n++; }
  uint64_t b = 14695981039346656037ull; int m = 0;
  for (it->SeekToLast(); it->Valid(); it->Prev()) { b = Mix(Mix(b, it->key()), it->value()); m++; }
  Check(it->status());
  std::printf("%s: %d entries %016" PRIx64 ", backwards %d %016" PRIx64 "\n", what, n, h, m, b);
  delete it;
}
static void Layout(DB* db) {
  std::string v;
  for (int l = 0; l < 7; l++) {
    db->GetProperty("leveldb.num-files-at-level" + std::to_string(l), &v);
    std::printf("%s%s", l ? " " : "files: ", v.c_str());
  }
  std::printf("\n");
  db->GetProperty("leveldb.sstables", &v);
  std::printf("%s", v.c_str());
}
static void Gets(DB* db, uint32_t seed, uint32_t keys) {
  Random r(seed); int found = 0; uint64_t h = 1;
  for (int i = 0; i < 5000; i++) {
    std::string v; Status s = db->Get(ReadOptions(), Key(r.Uniform(int(keys * 2))), &v);
    if (s.ok()) { found++; h = Mix(h, v); } else if (!s.IsNotFound()) Check(s);
  }
  std::printf("gets: %d found %016" PRIx64 "\n", found, h);
}
static Options Opts(const FilterPolicy* f) { Options o; o.create_if_missing = true; o.filter_policy = f; o.max_file_size = 1 << 20; return o; }

// Nothing here depends on when the background thread runs, so the files are
// the same byte for byte.
static void Write(const std::string& dir) {
  const FilterPolicy* f = NewBloomFilterPolicy(10);
  Options o = Opts(f); o.write_buffer_size = 64 << 20;
  DestroyDB(dir, o);
  DB* db; Check(DB::Open(o, dir, &db));
  Random r(301);
  for (int round = 0; round < 4; round++) {
    for (int i = 0; i < 20000; i++) {
      std::string k = Key(r.Uniform(30000));
      if (r.OneIn(5)) Check(db->Delete(WriteOptions(), k));
      else Check(db->Put(WriteOptions(), k, Value(&r, int(r.Skewed(9)))));
    }
    WriteBatch b;
    for (int i = 0; i < 1000; i++) { b.Put(Key(100000 + r.Uniform(2000)), Value(&r, 20)); if (i % 7 == 0) b.Delete(Key(r.Uniform(30000))); }
    WriteBatch c; c.Put("extra", std::to_string(round)); b.Append(c);
    WriteOptions w; w.sync = true; Check(db->Write(w, &b));
    if (round == 1) { std::string a = Key(5000), z = Key(15000); Slice sa(a), sz(z); db->CompactRange(&sa, &sz); }
    if (round == 2) db->CompactRange(nullptr, nullptr);
    Dump(db, "round", nullptr); Layout(db);
  }
  const Snapshot* snap = db->GetSnapshot();
  for (int i = 0; i < 30000; i += 3) Check(db->Delete(WriteOptions(), Key(uint32_t(i))));
  Dump(db, "snapshot", snap); Dump(db, "now", nullptr);
  db->CompactRange(nullptr, nullptr);
  Dump(db, "snapshot", snap); Layout(db);
  db->ReleaseSnapshot(snap);
  std::string a = Key(1000), z = Key(20000), y = Key(200000);
  Range rs[2] = {Range(a, z), Range(z, y)}; uint64_t sizes[2];
  db->GetApproximateSizes(rs, 2, sizes);
  std::printf("sizes: %" PRIu64 " %" PRIu64 "\n", sizes[0], sizes[1]);
  Gets(db, 17, 30000);
  delete db; delete f;
}
static void Read(const std::string& dir) {
  const FilterPolicy* f = NewBloomFilterPolicy(10);
  Options o = Opts(f); o.create_if_missing = false; o.paranoid_checks = true;
  DB* db; Check(DB::Open(o, dir, &db));
  Dump(db, "read", nullptr); Gets(db, 99, 30000);
  Iterator* it = db->NewIterator(ReadOptions()); Random r(5); uint64_t h = 1;
  for (int i = 0; i < 2000; i++) {
    it->Seek(Key(r.Uniform(120000)));
    for (int j = 0; j < 20 && it->Valid(); j++) { h = Mix(h, it->key()); if (r.OneIn(3)) it->Prev(); else it->Next(); }
  }
  std::printf("walk: %016" PRIx64 "\n", h);
  delete it; Layout(db); delete db; delete f;
}
// Small buffers, so that compactions run all the time, checked against a map.
static void Stress(const std::string& dir) {
  Options o; o.create_if_missing = true; o.write_buffer_size = 64 << 10; o.max_file_size = 1 << 20; o.block_size = 512;
  DestroyDB(dir, o);
  DB* db; Check(DB::Open(o, dir, &db));
  std::map<std::string, std::string> model; Random r(42);
  for (int i = 0; i < 200000; i++) {
    std::string k = Key(r.Uniform(20000));
    switch (r.Uniform(4)) {
      case 0: Check(db->Delete(WriteOptions(), k)); model.erase(k); break;
      case 1: { std::string v; Status s = db->Get(ReadOptions(), k, &v); auto it = model.find(k);
        if (s.ok() != (it != model.end()) || (s.ok() && v != it->second)) { std::printf("wrong %s\n", k.c_str()); std::exit(1); } break; }
      default: { std::string v = Value(&r, int(r.Uniform(100))); Check(db->Put(WriteOptions(), k, v)); model[k] = v; }
    }
    if (i % 50000 == 49999) { delete db; Check(DB::Open(o, dir, &db)); Dump(db, "stress", nullptr); std::printf("model: %d\n", int(model.size())); }
  }
  delete db;
  Check(RepairDB(dir, o)); Check(DB::Open(o, dir, &db)); Dump(db, "repaired", nullptr); delete db;
  Check(DestroyDB(dir, o));
}
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void Bench(const std::string& dir) {
  const FilterPolicy* f = NewBloomFilterPolicy(10); Cache* cache = NewLRUCache(64 << 20);
  Options o; o.create_if_missing = true; o.filter_policy = f; o.block_cache = cache;
  const int n = 1000000; DB* db;
  auto line = [&](const char* what, int count, double t) { std::printf("%-11s %7.3f us/op\n", what, (Now() - t) * 1e6 / count); };
  Random r(301); std::string data; while (data.size() < 1 << 20) data += Value(&r, 100);
  for (int random = 0; random < 2; random++) {
    DestroyDB(dir, o); Check(DB::Open(o, dir, &db)); double t = Now(); size_t at = 0;
    for (int i = 0; i < n; i++) { uint32_t k = random ? r.Uniform(n) : uint32_t(i); Check(db->Put(WriteOptions(), Key(k), Slice(data.data() + at, 100))); at = (at + 100) % (data.size() - 100); }
    line(random ? "fillrandom" : "fillseq", n, t); if (!random) delete db;
  }
  double t = Now(); db->CompactRange(nullptr, nullptr); line("compact", n, t);
  std::string v; int found = 0; t = Now();
  for (int i = 0; i < n; i++) found += db->Get(ReadOptions(), Key(r.Uniform(n)), &v).ok(); line("readrandom", n, t);
  t = Now(); for (int i = 0; i < n; i++) found += db->Get(ReadOptions(), Key(r.Uniform(n)) + ".", &v).ok(); line("readmissing", n, t);
  t = Now(); for (int i = 0; i < n; i++) found += db->Get(ReadOptions(), Key(r.Uniform(n / 100)), &v).ok(); line("readhot", n, t);
  Iterator* it = db->NewIterator(ReadOptions()); size_t bytes = 0; int m = 0; t = Now();
  for (it->SeekToFirst(); it->Valid(); it->Next()) { bytes += it->value().size(); m++; } line("readseq", m, t);
  t = Now(); for (it->SeekToLast(); it->Valid(); it->Prev()) bytes += it->key().size(); line("readreverse", m, t);
  t = Now(); for (int i = 0; i < n / 4; i++) { it->Seek(Key(r.Uniform(n))); bytes += it->Valid(); } line("seekrandom", n / 4, t);
  delete it; std::printf("%d %zu\n", found, bytes); delete db; DestroyDB(dir, o); delete cache; delete f;
}
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  std::string mode = argv[1], dir = argv[2];
  if (mode == "write") Write(dir); else if (mode == "read") Read(dir); else if (mode == "stress") Stress(dir); else Bench(dir);
}
