// xiso: lista/extrai arquivos de uma imagem XDVDFS (Xbox / Xbox 360, XGD1/2/3).
// Uso: xiso <iso> list
//      xiso <iso> extract <caminho\no\disco> <arquivo_saida>
//      xiso <iso> extractall <pasta_saida>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <filesystem>
#include <algorithm>
namespace fs = std::filesystem;

static FILE* g_f;
static uint64_t g_base;
static const uint64_t kSector = 0x800;

static bool readAt(uint64_t off, void* dst, size_t n) {
    if (_fseeki64(g_f, (int64_t)off, SEEK_SET) != 0) return false;
    return fread(dst, 1, n, g_f) == n;
}

struct Entry { std::string name; uint32_t sector, size; uint8_t attr; };

static void readDir(uint32_t sector, uint32_t size, std::vector<Entry>& out) {
    if (size == 0) return;
    std::vector<uint8_t> buf(size);
    if (!readAt(g_base + sector * kSector, buf.data(), size)) return;
    std::vector<uint32_t> stack{0};
    std::vector<bool> seen(size / 4 + 1, false);
    while (!stack.empty()) {
        uint32_t o = stack.back(); stack.pop_back();
        if (o + 14 > size || seen[o / 4]) continue;
        seen[o / 4] = true;
        uint16_t l, r; uint32_t s, z; memcpy(&l, &buf[o], 2); memcpy(&r, &buf[o + 2], 2);
        memcpy(&s, &buf[o + 4], 4); memcpy(&z, &buf[o + 8], 4);
        if (l == 0xFFFF) continue; // padding
        uint8_t a = buf[o + 12], nl = buf[o + 13];
        if (o + 14 + nl > size) continue;
        out.push_back({std::string((char*)&buf[o + 14], nl), s, z, a});
        if (l) stack.push_back(l * 4u);
        if (r) stack.push_back(r * 4u);
    }
    std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; });
}

static bool copyOut(uint32_t sector, uint32_t size, const fs::path& dst) {
    fs::create_directories(dst.parent_path());
    FILE* o = _wfopen(dst.wstring().c_str(), L"wb");
    if (!o) return false;
    std::vector<uint8_t> b(1 << 20);
    uint64_t off = g_base + sector * kSector, left = size;
    while (left) {
        size_t n = (size_t)std::min<uint64_t>(left, b.size());
        if (!readAt(off, b.data(), n)) { fclose(o); return false; }
        fwrite(b.data(), 1, n, o); off += n; left -= n;
    }
    fclose(o);
    return true;
}

static uint64_t g_total = 0, g_files = 0;
static void walk(uint32_t sector, uint32_t size, const std::string& path, int mode, const fs::path& outDir) {
    std::vector<Entry> es; readDir(sector, size, es);
    for (auto& e : es) {
        std::string p = path.empty() ? e.name : path + "\\" + e.name;
        if (e.attr & 0x10) {
            if (mode == 0) printf("%-70s <DIR>\n", p.c_str());
            walk(e.sector, e.size, p, mode, outDir);
        } else {
            g_total += e.size; g_files++;
            if (mode == 0) printf("%-70s %12u  sec=%u\n", p.c_str(), e.size, e.sector);
            else if (!copyOut(e.sector, e.size, outDir / fs::path(p))) fprintf(stderr, "falha: %s\n", p.c_str());
        }
    }
}

static bool findFile(uint32_t sector, uint32_t size, std::string rest, Entry& found) {
    auto pos = rest.find_first_of("\\/");
    std::string head = rest.substr(0, pos);
    std::vector<Entry> es; readDir(sector, size, es);
    for (auto& e : es) if (_stricmp(e.name.c_str(), head.c_str()) == 0) {
        if (pos == std::string::npos) { found = e; return true; }
        return findFile(e.sector, e.size, rest.substr(pos + 1), found);
    }
    return false;
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "uso: xiso <iso> list|extract <arq> <saida>|extractall <pasta>\n"); return 1; }
    g_f = fopen(argv[1], "rb");
    if (!g_f) { fprintf(stderr, "nao abriu %s\n", argv[1]); return 1; }
    // Particao de jogo: XGD3 0x2080000, XGD2 0xFD90000, XGD1 0x18300000, XISO "pura" 0.
    const uint64_t bases[] = {0, 0x2080000, 0xFD90000, 0x18300000};
    char magic[20]; uint32_t rootSec = 0, rootSize = 0; bool ok = false;
    for (uint64_t b : bases) {
        if (readAt(b + 32 * kSector, magic, 20) && memcmp(magic, "MICROSOFT*XBOX*MEDIA", 20) == 0) {
            readAt(b + 32 * kSector + 20, &rootSec, 4); readAt(b + 32 * kSector + 24, &rootSize, 4);
            g_base = b; ok = true; break;
        }
    }
    if (!ok) { fprintf(stderr, "XDVDFS nao encontrado\n"); return 1; }
    fprintf(stderr, "particao=0x%llX raiz sec=%u tam=%u\n", (unsigned long long)g_base, rootSec, rootSize);
    std::string cmd = argv[2];
    if (cmd == "list") { walk(rootSec, rootSize, "", 0, {}); fprintf(stderr, "%llu arquivos, %llu bytes\n", g_files, g_total); }
    else if (cmd == "extractall" && argc >= 4) { walk(rootSec, rootSize, "", 1, fs::u8path(argv[3])); fprintf(stderr, "%llu arquivos, %llu bytes\n", g_files, g_total); }
    else if (cmd == "extract" && argc >= 5) {
        Entry e; if (!findFile(rootSec, rootSize, argv[3], e)) { fprintf(stderr, "nao achado\n"); return 1; }
        return copyOut(e.sector, e.size, fs::u8path(argv[4])) ? 0 : 1;
    } else return 1;
    return 0;
}
