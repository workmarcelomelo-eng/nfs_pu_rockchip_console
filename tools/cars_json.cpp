// cars.json for the online server (web/online/netgather.mjs): every racer of nfs5.car with its performance index, stock and fully
// tuned, sorted by stock. The numbers come from the game's own "similar opponents" (runtime/ext/opp_similar.cpp), taken in whole.
//   g++ -O1 -Iruntime/ext -o out/cars_json tools/cars_json.cpp && out/cars_json <FEData/Data folder> <folder of the .sim files> > cars.json
// The result is made from the player's own game data: like nfs5.car, never into the repository.
#include "../runtime/ext/opp_similar.cpp"
#include <dirent.h>
static std::string g_dir;
extern "C" int fileio_resolve_game(const char *win, char *out, size_t cap) {          // the names' case differs from disk to disk
    DIR *d = opendir(g_dir.c_str()); if (!d) return 0;
    int ok = 0;
    while (dirent *e = readdir(d)) if (!strcasecmp(e->d_name, win)) { snprintf(out, cap, "%s/%s", g_dir.c_str(), e->d_name); ok = 1; break; }
    closedir(d); return ok;
}
static std::vector<uint8_t> All(const std::string &p) {
    std::vector<uint8_t> v; FILE *f = fopen(p.c_str(), "rb"); if (!f) { perror(p.c_str()); exit(1); }
    uint8_t b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + n);
    fclose(f); return v;
}
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "cars_json <FEData/Data> <sim folder>\n"); return 1; }
    g_dir = argv[2];
    const std::vector<uint8_t> car = All(std::string(argv[1]) + "/nfs5.car"), prt = All(std::string(argv[1]) + "/nfs5.prt");
    if (car.size() % 0x670 || prt.size() % kPartSize) { fprintf(stderr, "not the tables expected: %zu, %zu bytes\n", car.size(), prt.size()); return 1; }
    OppGame g = {}; g.part_table = prt.data(); g.part_count = (int)(prt.size() / kPartSize);
    RefreshParts(&g);
    std::vector<CarPerf> list;
    for (size_t o = 0; o < car.size(); o += 0x670) {
        const uint8_t *rec = car.data() + o;
        if (Rd<int16_t>(rec, kRecKind) != 0) continue;
        const std::string sim = Str(rec, kRecSim, 50); char path[1024];
        if (!fileio_resolve_game((sim + ".sim").c_str(), path, sizeof path)) fprintf(stderr, "id %d %s: no %s.sim, default taken\n", Rd<uint16_t>(rec, 0), Str(rec, kRecName, 50).c_str(), sim.c_str());
        const CarPerf &c = PerfFor(rec);
        if (c.valid) list.push_back(c); else fprintf(stderr, "id %d %s: no index, left out\n", c.id, c.name.c_str());
    }
    std::stable_sort(list.begin(), list.end(), [](const CarPerf &a, const CarPerf &b) { return a.stockIx < b.stockIx; });
    printf("[\n");
    for (size_t i = 0; i < list.size(); ++i) {
        std::string n; for (unsigned char ch : list[i].name) { char t[8]; if (ch == '"' || ch == '\\') { n += '\\'; n += (char)ch; } else if (ch < 32 || ch > 126) { snprintf(t, sizeof t, "\\u%04x", ch); n += t; } else n += (char)ch; }
        printf(" {\"id\":%d,\"name\":\"%s\",\"stock\":%.1f,\"tuned\":%.1f}%s\n", list[i].id, n.c_str(), list[i].stockIx, list[i].tunedIx, i + 1 < list.size() ? "," : "");
    }
    printf("]\n");
}
