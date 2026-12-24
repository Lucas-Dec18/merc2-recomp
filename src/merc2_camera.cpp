// merc2 - camera/mira com mouse (porta dos ajustes do recomp de PS2: Pad.cpp mercStickCurve/mercYawStep/
// mercPitchStep, torreta e camera de veiculo). Ganchos com acesso direto a memoria do guest (big endian).
//
// Depuracao:
//   MERC2X_DUMP_IMAGE=<arquivo>: grava a imagem do XEX (0x82000000..0x83000000) uma vez, na 1a atualizacao do pad.
//   MERC2X_SCAN="t0,..,t5" (+ MERC2X_SCAN_OUT=arquivo): 6 fotos da memoria do guest (segundos desde a abertura). Depois da
//     ultima, lista floats parados entre t0 e t1, lineares em t1..t3 e voltando no mesmo ritmo em t3..t5 (camera
//     girando para um lado e depois para o outro). Resultado em stderr ([scan]).
//   MERC2X_WATCH="addr[,addr...]": imprime esses floats (hex do guest) a cada 0.5 s ([watch]).
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>

#include <atomic>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <rex/ppc/hook.h>
#include <rex/types.h>

#include "generated/default/merc2_funcs.h"
#include "merc2_mouse.h"

namespace {

using Clock = std::chrono::steady_clock;
const Clock::time_point kStart = Clock::now();
double Now() { return std::chrono::duration<double>(Clock::now() - kStart).count(); }

u32 Rd32(const u8* base, u32 a) {
  u32 v;
  std::memcpy(&v, base + a, 4);
  return _byteswap_ulong(v);
}
float RdF(const u8* base, u32 a) {
  const u32 v = Rd32(base, a);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

std::vector<double> ParseList(const char* s) {
  std::vector<double> v;
  while (s && *s) {
    v.push_back(std::atof(s));
    s = std::strchr(s, ',');
    if (s) ++s;
  }
  return v;
}

// Regioes do guest ja reservadas e legiveis no host (0x40000000..0xBFFFFFFF; espelhos fisicos acima ficam fora).
struct Region { u32 start, size; };
std::vector<Region> GuestRegions(const u8* base) {
  std::vector<Region> out;
  u64 a = 0x40000000ull;
  while (a < 0xC0000000ull) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(base + a, &mbi, sizeof(mbi))) break;
    const u64 rs = reinterpret_cast<const u8*>(mbi.BaseAddress) - base;
    u64 re = rs + mbi.RegionSize;
    if (re > 0xC0000000ull) re = 0xC0000000ull;
    const bool ok = mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_EXECUTE_READWRITE)) &&
                    !(mbi.Protect & PAGE_GUARD);
    if (ok && re > a) out.push_back({static_cast<u32>(a), static_cast<u32>(re - a)});
    a = re;
  }
  return out;
}

struct Scan {
  std::vector<double> times;
  std::vector<Region> regions;
  std::vector<std::vector<u32>> snaps;  // palavras (host order apos bswap) de todas as regioes
  size_t next = 0;

  void Tick(const u8* base) {
    if (next >= times.size() || Now() < times[next]) return;
    times[next] = Now();  // instante real da foto
    if (next == 0) {
      regions = GuestRegions(base);
      u64 total = 0;
      for (auto& r : regions) total += r.size;
      std::fprintf(stderr, "[scan] %zu regioes, %.1f MB\n", regions.size(), total / 1048576.0);
    }
    std::vector<u32> s;
    for (auto& r : regions) {
      const size_t n = r.size / 4;
      const size_t o = s.size();
      s.resize(o + n);
      std::memcpy(s.data() + o, base + r.start, n * 4);
    }
    snaps.push_back(std::move(s));
    std::fprintf(stderr, "[scan] foto %zu em t=%.1f\n", next, Now());
    if (++next == times.size()) Analyze();
  }

  void Analyze() {
    const size_t n = snaps[0].size();
    for (auto& s : snaps) if (s.size() != n) { std::fprintf(stderr, "[scan] tamanhos diferentes\n"); return; }
    const double dt2 = times[2] - times[1], dt3 = times[3] - times[2], dt4 = times[4] - times[3], dt5 = times[5] - times[4];
    FILE* out = nullptr;
    u32 dump_lo = 0, dump_hi = 0;  // MERC2X_SCAN_RANGE=lo-hi (hex): todo float que mudou nessa faixa vai para o arquivo
    if (const char* rg = std::getenv("MERC2X_SCAN_RANGE")) {
      dump_lo = static_cast<u32>(std::strtoul(rg, nullptr, 16));
      if (const char* d = std::strchr(rg, '-')) dump_hi = static_cast<u32>(std::strtoul(d + 1, nullptr, 16));
    }
    if (const char* fn = std::getenv("MERC2X_SCAN_OUT")) fopen_s(&out, fn, "w");
    size_t idx = 0, found = 0;
    for (auto& r : regions) {
      for (u32 i = 0; i < r.size / 4; ++i, ++idx) {
        float f[6];
        for (int k = 0; k < 6; ++k) {
          const u32 w = _byteswap_ulong(snaps[k][idx]);
          std::memcpy(&f[k], &w, 4);
        }
        const u32 ga = r.start + i * 4;
        if (ga >= dump_lo && ga < dump_hi && out) {
          bool ch = false;
          for (int k = 1; k < 6; ++k) ch = ch || snaps[k][idx] != snaps[0][idx];
          if (ch) std::fprintf(out, "[faixa] %08X: %g %g %g %g %g %g\n", ga, f[0], f[1], f[2], f[3], f[4], f[5]);
        }
        if (snaps[0][idx] != snaps[1][idx]) continue;  // parado sem entrada
        bool bad = false;
        for (float v : f) bad = bad || !std::isfinite(v) || std::fabs(v) > 1000.0f;
        if (bad) continue;
        const double r2 = (f[2] - f[1]) / dt2, r3 = (f[3] - f[2]) / dt3;
        if (std::fabs(r2) < 1e-3 || std::fabs(r3) < 1e-3 || (r2 > 0) != (r3 > 0)) continue;
        const double r4 = (f[4] - f[3]) / dt4, r5 = (f[5] - f[4]) / dt5;
        const double q = r2 / r3, q4 = -r4 / r3, q5 = -r5 / r3;
        if (q < 0.6 || q > 1.6 || q4 < 0.6 || q4 > 1.6 || q5 < 0.6 || q5 > 1.6) continue;
        ++found;
        char line[256];
        std::snprintf(line, sizeof(line), "[scan] %08X: %g %g %g %g %g %g  taxa %.4f %.4f %.4f %.4f /s\n", r.start + i * 4, f[0], f[1],
                      f[2], f[3], f[4], f[5], r2, r3, r4, r5);
        if (out) std::fputs(line, out);
        if (found <= 60) std::fputs(line, stderr);
      }
    }
    std::fprintf(stderr, "[scan] %zu candidatos\n", found);
    if (out) std::fclose(out);
    snaps.clear();
    snaps.shrink_to_fit();
  }
};

Scan& GetScan() {
  static Scan s = [] {
    Scan x;
    x.times = ParseList(std::getenv("MERC2X_SCAN"));
    if (x.times.size() != 6) x.times.clear();
    return x;
  }();
  return s;
}

// MERC2X_POKE="addr:+v@t0..t1;addr:=v@t0..t1": soma v ao float a cada quadro (ou grava v) nesse intervalo de tempo.
struct Poke { u32 addr; bool add; float v; double t0, t1; };
void PokeTick(u8* base) {
  static const std::vector<Poke> pokes = [] {
    std::vector<Poke> out;
    const char* s = std::getenv("MERC2X_POKE");
    while (s && *s) {
      Poke p{};
      char op = 0;
      if (std::sscanf(s, "%x:%c%f@%lf..%lf", &p.addr, &op, &p.v, &p.t0, &p.t1) == 5) { p.add = op == '+'; out.push_back(p); }
      s = std::strchr(s, ';');
      if (s) ++s;
    }
    std::fprintf(stderr, "[poke] %zu escritas programadas\n", out.size());
    return out;
  }();
  if (pokes.empty()) return;
  const double t = Now();
  for (const auto& p : pokes) {
    if (t < p.t0 || t >= p.t1) continue;
    float f = p.add ? RdF(base, p.addr) + p.v : p.v;
    u32 w;
    std::memcpy(&w, &f, 4);
    w = _byteswap_ulong(w);
    std::memcpy(base + p.addr, &w, 4);
  }
}

void Watch(const u8* base) {
  static const std::vector<u32> addrs = [] {
    std::vector<u32> v;
    const char* s = std::getenv("MERC2X_WATCH");
    while (s && *s) {
      v.push_back(static_cast<u32>(std::strtoul(s, nullptr, 16)));
      s = std::strchr(s, ',');
      if (s) ++s;
    }
    return v;
  }();
  if (addrs.empty()) return;
  static double last = 0;
  const double t = Now();
  if (t - last < 0.5) return;
  last = t;
  std::string line;
  char buf[64];
  for (u32 a : addrs) {
    std::snprintf(buf, sizeof(buf), " %08X=%g", a, RdF(base, a));
    line += buf;
  }
  std::fprintf(stderr, "[watch] t=%.1f%s\n", t, line.c_str());
}

// MERC2X_HWBP="addr[,addr..]@t[+dur]": breakpoint de hardware de ESCRITA (4 bytes) nesses enderecos do guest (ate
// 4) em todas as threads a partir de t segundos, por dur s (padrao 3). No fim lista as funcoes do host (simbolos do
// PDB: sub_XXXXXXXX = funcao do jogo) que escreveram, com contagem ([hwbp]).
std::atomic<u32> g_hwbp_hits[4096];
std::atomic<u64> g_hwbp_rip[4096];
u64 g_hwbp_lo = 0, g_hwbp_hi = 0;
struct HwStack { std::atomic<u32> n{0}; u64 f[12]; };
HwStack g_hwbp_stk[64];
std::atomic<u32> g_hwbp_nstk{0};
LONG CALLBACK HwbpHandler(EXCEPTION_POINTERS* ep) {
  if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
  const u64 dr6 = ep->ContextRecord->Dr6;
  if (!(dr6 & 0xF)) return EXCEPTION_CONTINUE_SEARCH;
  const u64 rip = reinterpret_cast<u64>(ep->ExceptionRecord->ExceptionAddress);
  const u32 h = static_cast<u32>((rip * 0x9E3779B97F4A7C15ull) >> 52) & 4095;
  for (u32 i = 0; i < 4096; ++i) {
    const u32 k = (h + i) & 4095;
    u64 cur = g_hwbp_rip[k].load();
    if (cur == rip || (cur == 0 && g_hwbp_rip[k].compare_exchange_strong(cur, rip)) || cur == rip) {
      g_hwbp_hits[k].fetch_add(1);
      break;
    }
  }
  {
    void* fr[24];
    const USHORT c = RtlCaptureStackBackTrace(0, 24, fr, nullptr);
    u64 key = 0;
    for (USHORT i = 0; i < c; ++i) key = key * 31 + reinterpret_cast<u64>(fr[i]);
    bool found = false;
    const u32 ns = std::min<u32>(g_hwbp_nstk.load(), 64);
    for (u32 i = 0; i < ns && !found; ++i) {
      if (g_hwbp_stk[i].f[11] == key) { g_hwbp_stk[i].n.fetch_add(1); found = true; }
    }
    if (!found) {
      const u32 i = g_hwbp_nstk.fetch_add(1);
      if (i < 64) {
        for (USHORT j = 0; j < 11; ++j) g_hwbp_stk[i].f[j] = j < c ? reinterpret_cast<u64>(fr[j]) : 0;
        g_hwbp_stk[i].f[11] = key;
        g_hwbp_stk[i].n.store(1);
      }
    }
  }
  ep->ContextRecord->Dr6 = 0;
  return EXCEPTION_CONTINUE_EXECUTION;
}
void SetHwbpAllThreads(const u8* base, const std::vector<u32>& addrs, bool on) {
  const DWORD pid = GetCurrentProcessId(), self = GetCurrentThreadId();
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snap == INVALID_HANDLE_VALUE) return;
  THREADENTRY32 te{sizeof(te)};
  int n = 0;
  for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
    if (te.th32OwnerProcessID != pid) continue;
    HANDLE th = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
    if (!th) continue;
    const bool me = te.th32ThreadID == self;
    if (!me) SuspendThread(th);
    CONTEXT c{};
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (me ? true : GetThreadContext(th, &c)) {
      if (me) { c.ContextFlags = CONTEXT_DEBUG_REGISTERS; GetThreadContext(GetCurrentThread(), &c); }
      u64 dr7 = 0;
      u64* drs[4] = {&c.Dr0, &c.Dr1, &c.Dr2, &c.Dr3};
      for (size_t i = 0; i < addrs.size() && i < 4; ++i) {
        *drs[i] = on ? reinterpret_cast<u64>(base + addrs[i]) : 0;
        // L; RW=01 escrita (MERC2X_HWBP_RW=1: RW=11 leitura+escrita); LEN=11 4 B (MERC2X_HWBP_LEN8=1: LEN=10 8 B)
        static const u64 rw = std::getenv("MERC2X_HWBP_RW") ? 0x3ull : 0x1ull;
        static const u64 len = std::getenv("MERC2X_HWBP_LEN8") ? 0x2ull : 0x3ull;
        if (on) dr7 |= (1ull << (i * 2)) | (rw << (16 + i * 4)) | (len << (18 + i * 4));
      }
      c.Dr7 = dr7;
      c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
      if (SetThreadContext(me ? GetCurrentThread() : th, &c)) ++n;
    }
    if (!me) ResumeThread(th);
    CloseHandle(th);
  }
  CloseHandle(snap);
  std::fprintf(stderr, "[hwbp] %s em %d threads\n", on ? "ligado" : "desligado", n);
}
void HwbpTick(const u8* base) {
  static const char* spec = std::getenv("MERC2X_HWBP");
  if (!spec) return;
  static std::vector<u32> addrs;
  static double t0 = -1, dur = 3;
  static int state = 0;
  if (state == 0) {
    const char* s = spec;
    while (*s && *s != '@') {
      addrs.push_back(static_cast<u32>(std::strtoul(s, nullptr, 16)));
      while (*s && *s != ',' && *s != '@') ++s;
      if (*s == ',') ++s;
    }
    if (*s == '@') {
      t0 = std::atof(s + 1);
      if (const char* p = std::strchr(s, '+')) dur = std::atof(p + 1);
    }
    AddVectoredExceptionHandler(1, HwbpHandler);
    state = 1;
  }
  const double t = Now();
  if (state == 1 && t >= t0) { SetHwbpAllThreads(base, addrs, true); state = 2; }
  if (state == 2 && t >= t0 + dur) {
    SetHwbpAllThreads(base, addrs, false);
    state = 3;
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    for (u32 k = 0; k < 4096; ++k) {
      const u64 rip = g_hwbp_rip[k].load();
      if (!rip) continue;
      alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256] = {};
      auto* si = reinterpret_cast<SYMBOL_INFO*>(buf);
      si->SizeOfStruct = sizeof(SYMBOL_INFO);
      si->MaxNameLen = 255;
      DWORD64 disp = 0;
      const char* name = SymFromAddr(proc, rip, &disp, si) ? si->Name : "?";
      std::fprintf(stderr, "[hwbp] %6u x %s+0x%llX (rip %llX)\n", g_hwbp_hits[k].load(), name,
                   static_cast<unsigned long long>(disp), static_cast<unsigned long long>(rip));
    }
    for (u32 i = 0; i < std::min<u32>(g_hwbp_nstk.load(), 64); ++i) {
      std::string line;
      for (int j = 0; j < 11; ++j) {
        const u64 a = g_hwbp_stk[i].f[j];
        if (!a) break;
        alignas(SYMBOL_INFO) char b2[sizeof(SYMBOL_INFO) + 256] = {};
        auto* s2 = reinterpret_cast<SYMBOL_INFO*>(b2);
        s2->SizeOfStruct = sizeof(SYMBOL_INFO);
        s2->MaxNameLen = 255;
        DWORD64 d2 = 0;
        if (SymFromAddr(proc, a, &d2, s2) && std::strncmp(s2->Name, "__imp__sub_", 11) == 0) { line += " <- "; line += s2->Name + 7; }
      }
      std::fprintf(stderr, "[hwbp] pilha %u x%s\n", g_hwbp_stk[i].n.load(), line.c_str());
    }
  }
}
}  // namespace

REX_EXTERN(__imp__sub_8225D188);

// sub_8225D188: atualizacao do controle por quadro (le XInput -> tabela estilo PS2 -> normaliza).
REX_HOOK_RAW(sub_8225D188) {
  static bool dumped = false;
  if (!dumped) {
    dumped = true;
    if (const char* f = std::getenv("MERC2X_DUMP_IMAGE")) {
      FILE* o = nullptr;
      if (fopen_s(&o, f, "wb") == 0 && o) {
        std::fwrite(base + 0x82000000u, 1, 0x01000000u, o);
        std::fclose(o);
        std::fprintf(stderr, "[camera] imagem gravada em %s\n", f);
      }
    }
  }
  GetScan().Tick(base);
  Watch(base);
  PokeTick(base);
  HwbpTick(base);
  __imp__sub_8225D188(ctx, base);
}

// Tratadores de evento das cameras (guardam o analogico direito X em +0x600 e Y em +0x604 do objeto camera).
// MERC2X_CAMLOG=1: registra qual tratador recebe eventos e o objeto (r3), uma vez por segundo por tratador.
namespace {
void CamLog(const char* fn, u32 obj) {
  static const bool on = std::getenv("MERC2X_CAMLOG") != nullptr;
  if (!on) return;
  struct E { const char* fn; u32 obj; double last; };
  static E seen[32];
  static int n = 0;
  const double t = Now();
  for (int i = 0; i < n; ++i) {
    if (seen[i].fn == fn && seen[i].obj == obj) {
      if (t - seen[i].last >= 1.0) { seen[i].last = t; std::fprintf(stderr, "[camlog] t=%.1f %s obj=%08X\n", t, fn, obj); }
      return;
    }
  }
  if (n < 32) seen[n++] = {fn, obj, t};
  std::fprintf(stderr, "[camlog] t=%.1f %s obj=%08X (novo)\n", t, fn, obj);
}
}  // namespace
#define MERC2X_CAMHOOK(name)                     \
  REX_EXTERN(__imp__##name);                     \
  REX_HOOK_RAW(name) {                           \
    CamLog(#name, ctx.r3.u32);                   \
    __imp__##name(ctx, base);                    \
  }
MERC2X_CAMHOOK(sub_824BF888)
MERC2X_CAMHOOK(sub_824C0DF0)
MERC2X_CAMHOOK(sub_824C5E18)
MERC2X_CAMHOOK(sub_824C7118)
MERC2X_CAMHOOK(sub_824C8AD0)
MERC2X_CAMHOOK(sub_824C94F8)

// --- Mira a pe direta (porta do mercYawStep/mercPitchStep do PS2) ------------------------------------------------
// sub_824C5200(cam, dt=f1, ..., r7 = &giroYaw, r8 = &giroPitch) e o calculo de giro da camera humana (a pe): le o
// analogico direito guardado em cam+0x600 (X, ja negado) e cam+0x604 (Y), aplica a curva x*|x|, a aceleracao
// ("boost", tabelas em +0x610.. e tempos +0x750/+0x754) e a suavizacao, soma os extras de +0x400/+0x404 (coice,
// etc.) e devolve o giro do quadro. O chamador (sub_824C5520) soma o yaw em cam+0x608 (radianos) e o pitch em
// cam+0x60C (0..1). Com o mouse capturado: o analogico entra zerado (sem curva, boost nem atraso) e o movimento do
// mouse vai direto para o giro: MERC2X_AIM_RAD (rad/contagem, padrao 0.0015 = igual ao PS2) x % do mouse_config.
// O pitch e normalizado: MERC2X_AIM_PITCH_RANGE = radianos que o 0..1 cobre. MERC2X_AIMLOG=1 registra.
REX_EXTERN(__imp__sub_824C5200);
REX_HOOK_RAW(sub_824C5200) {
  static const bool off = std::getenv("MERC2X_AIM_STICK") != nullptr;  // volta ao mouse como analogico
  const u32 cam = ctx.r3.u32, yaw_p = ctx.r7.u32, pitch_p = ctx.r8.u32;
  const bool direct = !off && merc2::mouse::Captured();
  if (direct) {
    const u32 zero = 0;
    std::memcpy(base + cam + 0x600, &zero, 4);
    std::memcpy(base + cam + 0x604, &zero, 4);
  }
  __imp__sub_824C5200(ctx, base);
  if (!direct) {
    static const bool slog = std::getenv("MERC2X_AIMLOG") != nullptr;
    if (slog && (RdF(base, yaw_p) != 0 || RdF(base, pitch_p) != 0))
      std::fprintf(stderr, "[aim-stick] t=%.2f cam=%08X giro=(%.4f,%.4f) yaw=%.4f pitch=%.4f\n", Now(), cam, RdF(base, yaw_p), RdF(base, pitch_p),
                   RdF(base, cam + 0x608), RdF(base, cam + 0x60C));
    return;
  }
  f32 dx = 0, dy = 0;
  merc2::mouse::TakeDirect(dx, dy);
  merc2::mouse::MarkDirect();
  static const f32 kRad = [] { const char* v = std::getenv("MERC2X_AIM_RAD"); return v ? static_cast<f32>(std::atof(v)) : 0.0015f; }();
  static const f32 kRange = [] { const char* v = std::getenv("MERC2X_AIM_PITCH_RANGE"); return v ? static_cast<f32>(std::atof(v)) : 1.2f; }();  // medido: 0..1 ~ 1.2 rad perto do centro
  static const f32 kSignX = std::getenv("MERC2X_AIM_FLIPX") ? 1.0f : -1.0f;
  static const f32 kSignY = std::getenv("MERC2X_AIM_FLIPY") ? 1.0f : -1.0f;
  const f32 yaw = dx * kRad * merc2::mouse::Percent(0) / 100.0f * kSignX;
  const f32 pitch = dy * kRad * merc2::mouse::Percent(1) / 100.0f / kRange * kSignY;
  auto add = [&](u32 a, f32 d) {
    if (d == 0.0f) return;
    const f32 v = RdF(base, a) + d;
    u32 w;
    std::memcpy(&w, &v, 4);
    w = _byteswap_ulong(w);
    std::memcpy(base + a, &w, 4);
  };
  add(yaw_p, yaw);
  add(pitch_p, pitch);
  static const bool log = std::getenv("MERC2X_AIMLOG") != nullptr;
  if (log && (dx != 0 || dy != 0))
    std::fprintf(stderr, "[aim] t=%.2f cam=%08X c=(%.1f,%.1f) giro=(%.4f,%.4f) yaw=%.4f pitch=%.4f\n", Now(), cam, dx, dy,
                 RdF(base, yaw_p), RdF(base, pitch_p), RdF(base, cam + 0x608), RdF(base, cam + 0x60C));
}
MERC2X_CAMHOOK(sub_824C0518)
MERC2X_CAMHOOK(sub_824C0AA0)
MERC2X_CAMHOOK(sub_824BF3E0)
MERC2X_CAMHOOK(sub_824C12F8)
MERC2X_CAMHOOK(sub_824C1EB0)
MERC2X_CAMHOOK(sub_824B1BE8)
MERC2X_CAMHOOK(sub_824BF700)
MERC2X_CAMHOOK(sub_824C23A0)
MERC2X_CAMHOOK(sub_824C4B70)
MERC2X_CAMHOOK(sub_824C6F78)
MERC2X_CAMHOOK(sub_824C75F0)
MERC2X_CAMHOOK(sub_824C86E0)
MERC2X_CAMHOOK(sub_824C9058)
MERC2X_CAMHOOK(sub_824C5520)

// --- Camera de veiculo (barco, carro, tanque...) ----------------------------------------------------------------
// sub_824C0518 suaviza o analogico (cam+0x600 X / +0x604 Y) em +0x634 / +0x630 (fator 0.75..0.85 por quadro: atraso)
// e chama sub_824C07F8(r3, cam = r4, dt = f1), que gira: yaw -= +0x668 * (+0x630) * dt e pitch (+0x610, -1.2..0.25)
// += +0x66C * (+0x634) * dt. +0x63C e o tempo de "controle manual" (cheio = a camera fica onde o jogador deixou;
// zerado = volta para tras do veiculo). Como no tanque do PS2, o mouse vira exatamente o giro do quadro:
// +0x630/+0x634 = giro desejado / (taxa * dt), sem a suavizacao, e mexer o mouse renova o tempo de controle manual
// (+0x63C = +0x65C + +0x658, igual ao analogico). MERC2X_VEH_STICK=1 volta ao mouse como analogico.
REX_EXTERN(__imp__sub_824C07F8);
REX_HOOK_RAW(sub_824C07F8) {
  static const bool off = std::getenv("MERC2X_VEH_STICK") != nullptr;
  const u32 cam = ctx.r4.u32;
  const f32 dt = static_cast<f32>(ctx.f1.f64);
  {
    static const bool vlog = std::getenv("MERC2X_AIMLOG") != nullptr;
    if (vlog && !merc2::mouse::Captured() && (RdF(base, cam + 0x630) != 0 || RdF(base, cam + 0x634) != 0))
      std::fprintf(stderr, "[veh-stick] t=%.2f cam=%08X suave=(%.3f,%.3f) X=%.3f Y=%.3f pitch=%.4f\n", Now(), cam, RdF(base, cam + 0x630),
                   RdF(base, cam + 0x634), RdF(base, cam + 0x604), RdF(base, cam + 0x600), RdF(base, cam + 0x610));
  }
  if (!off && merc2::mouse::Captured() && dt > 1e-4f) {
    f32 dx = 0, dy = 0;
    merc2::mouse::TakeDirect(dx, dy);
    merc2::mouse::MarkDirect();
    static const f32 kRad = [] { const char* v = std::getenv("MERC2X_AIM_RAD"); return v ? static_cast<f32>(std::atof(v)) : 0.0015f; }();
    static const f32 kSignX = std::getenv("MERC2X_VEH_FLIPX") ? -1.0f : 1.0f;
    static const f32 kSignY = std::getenv("MERC2X_VEH_FLIPY") ? 1.0f : -1.0f;
    const f32 yaw = dx * kRad * merc2::mouse::Percent(0) / 100.0f * kSignX;    // rad neste quadro
    const f32 pitch = dy * kRad * merc2::mouse::Percent(1) / 100.0f * kSignY;  // rad neste quadro
    auto wr = [&](u32 a, f32 v) {
      u32 w;
      std::memcpy(&w, &v, 4);
      w = _byteswap_ulong(w);
      std::memcpy(base + a, &w, 4);
    };
    const f32 rate_yaw = RdF(base, cam + 0x668), rate_pitch = RdF(base, cam + 0x66C);
    wr(cam + 0x630, std::fabs(rate_yaw) > 1e-6f ? yaw / (rate_yaw * dt) : 0.0f);
    wr(cam + 0x634, std::fabs(rate_pitch) > 1e-6f ? pitch / (rate_pitch * dt) : 0.0f);
    if (dx != 0 || dy != 0) wr(cam + 0x63C, RdF(base, cam + 0x65C) + RdF(base, cam + 0x658));
    static const bool log = std::getenv("MERC2X_AIMLOG") != nullptr;
    if (log && (dx != 0 || dy != 0))
      std::fprintf(stderr, "[veh] t=%.2f cam=%08X dt=%.4f c=(%.1f,%.1f) taxa=(%.3f,%.3f) pitch=%.4f\n", Now(), cam, dt, dx, dy,
                   rate_yaw, rate_pitch, RdF(base, cam + 0x610));
  }
  __imp__sub_824C07F8(ctx, base);
}

// --- Camera de torreta (metralhadora montada / torreta fisica; vtable 0x820F0378, nome "turret") -----------------
// sub_824C9198 (atualizacao) -> sub_824C9058 suaviza o analogico (+0x604 = X, +0x600 = Y, ambos negados) em
// +0x638 / +0x620 -> giro do quadro yaw = +0x658 * suave * dt, pitch = +0x65C * suave * dt -> sub_824C9768(cam, dt,
// r5, r6 = &giroYaw, r7 = &giroPitch) e a ASSISTENCIA DE MIRA: com um alvo travado (+0x644) ela puxa o yaw para o
// alvo e reduz o pitch -- com o mouse isso e exatamente o "puxa a mira para o lado/baixo". Depois o chamador soma
// em +0x608 (yaw) / +0x60C (pitch) e limita a +0x668/+0x66C e +0x660/+0x664 (sub_824C95F0). Como no PS2 (angulo
// do mouse escrito direto no canhao): com o mouse capturado o giro do quadro e so o do mouse, sem suavizacao nem
// assistencia; os limites do jogo continuam valendo. MERC2X_TURRET_STICK=1 volta ao comportamento do analogico.
REX_EXTERN(__imp__sub_824C9768);
REX_HOOK_RAW(sub_824C9768) {
  static const bool off = std::getenv("MERC2X_TURRET_STICK") != nullptr;
  static const bool log = std::getenv("MERC2X_AIMLOG") != nullptr;
  const u32 cam = ctx.r3.u32, yaw_p = ctx.r6.u32, pitch_p = ctx.r7.u32;
  const f32 in_yaw = RdF(base, yaw_p), in_pitch = RdF(base, pitch_p);
  __imp__sub_824C9768(ctx, base);
  if (off || !merc2::mouse::Captured()) {
    if (log && (in_yaw != 0 || in_pitch != 0))
      std::fprintf(stderr, "[turret-stick] t=%.2f cam=%08X giro=(%.4f,%.4f) apos assist=(%.4f,%.4f) yaw=%.4f pitch=%.4f\n", Now(), cam,
                   in_yaw, in_pitch, RdF(base, yaw_p), RdF(base, pitch_p), RdF(base, cam + 0x608), RdF(base, cam + 0x60C));
    return;
  }
  f32 dx = 0, dy = 0;
  merc2::mouse::TakeDirect(dx, dy);
  merc2::mouse::MarkDirect();
  static const f32 kRad = [] { const char* v = std::getenv("MERC2X_AIM_RAD"); return v ? static_cast<f32>(std::atof(v)) : 0.0015f; }();
  // Mesmo sentido do analogico: X equivalente = dx, Y equivalente = -dy; giro = taxa * (-eixo).
  const f32 sy = RdF(base, cam + 0x658) < 0 ? -1.0f : 1.0f, sp = RdF(base, cam + 0x65C) < 0 ? -1.0f : 1.0f;
  const f32 yaw = -dx * kRad * merc2::mouse::Percent(0) / 100.0f * sy;
  const f32 pitch = dy * kRad * merc2::mouse::Percent(1) / 100.0f * sp;
  auto wr = [&](u32 a, f32 v) {
    u32 w;
    std::memcpy(&w, &v, 4);
    w = _byteswap_ulong(w);
    std::memcpy(base + a, &w, 4);
  };
  wr(yaw_p, yaw);
  wr(pitch_p, pitch);
  if (log && (dx != 0 || dy != 0 || in_yaw != 0 || in_pitch != 0))
    std::fprintf(stderr, "[turret] t=%.2f cam=%08X c=(%.1f,%.1f) giro=(%.4f,%.4f) jogo=(%.4f,%.4f) yaw=%.4f [%.3f,%.3f] pitch=%.4f [%.3f,%.3f]\n",
                 Now(), cam, dx, dy, yaw, pitch, in_yaw, in_pitch, RdF(base, cam + 0x608), RdF(base, cam + 0x668), RdF(base, cam + 0x66C),
                 RdF(base, cam + 0x60C), RdF(base, cam + 0x660), RdF(base, cam + 0x664));
}
