// merc2 - mouse como camera, mesmo comportamento do recomp de PS2 (Pad.cpp, modo "stick"):
//
// * O movimento relativo do mouse (pointer lock do SDK, contagens cruas) e acumulado e drenado em tempo
//   real por um filtro exponencial curto (MERC2X_MOUSE_SMOOTH, ms, padrao 20): a camera segue a velocidade
//   da mao de forma suave e a rotacao total bate com o movimento fisico.
// * Velocidade -> analogico: sens (MERC2X_MOUSE_SENS, padrao 0.02: medido ~0.15 grau/contagem, ~2400 contagens por volta) x porcentagem H/V de
//   mouse_config.txt ("horizontal=100" / "vertical=100", F5/F6 = H -/+5%, F7/F8 = V -/+5%).
// * Zona morta do jogo invertida exatamente (sub_8285A770 do XEX: 0.20 por eixo + 0.30 radial;
//   MERC2X_MOUSE_DEADZONE / MERC2X_MOUSE_RADIAL_DEADZONE): movimento lento ainda gira a camera, em qualquer direcao.
// * Curva sqrt (padrao; MERC2X_MOUSE_CURVE=linear desliga): entrega sign*sqrt(|v|*ganho) (MERC2X_MOUSE_LINGAIN, padrao 1.5), para jogos que
//   elevam o analogico ao quadrado (no PS2 a camera fazia x*|x|) -> giro linear com a velocidade do mouse.
// * Botoes: esquerdo = RT (tiro), direito = LT, meio = RS.
// F1 liga/desliga a captura (main.cpp).
#include "merc2_mouse.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace merc2::mouse {
namespace {

using Clock = std::chrono::steady_clock;

f32 EnvF(const char* name, f32 def, f32 lo, f32 hi) {
  const char* v = std::getenv(name);
  if (!v || !*v) return def;
  return std::clamp(static_cast<f32>(std::atof(v)), lo, hi);
}

std::mutex g_mutex;
f32 g_pend_x = 0, g_pend_y = 0;
f32 g_dir_x = 0, g_dir_y = 0;  // contagens cruas para a mira direta
std::atomic<long long> g_direct_ms{-100000};
long long NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::atomic<bool> g_captured{false};
std::atomic<bool> g_btn[3] = {false, false, false};
std::atomic<int> g_pct[2] = {100, 100};
bool g_cfg_loaded = false;

const char* kCfgFile = "mouse_config.txt";

void LoadConfig() {
  g_cfg_loaded = true;
  std::ifstream in(kCfgFile);
  std::string line;
  while (std::getline(in, line)) {
    int v = 0;
    if (std::sscanf(line.c_str(), "horizontal=%d", &v) == 1) g_pct[0] = std::clamp(v, 5, 500);
    if (std::sscanf(line.c_str(), "vertical=%d", &v) == 1) g_pct[1] = std::clamp(v, -500, 500);
  }
}

void SaveConfig() {
  std::ofstream out(kCfgFile, std::ios::trunc);
  out << "horizontal=" << g_pct[0].load() << "\nvertical=" << g_pct[1].load() << "\n";
}

}  // namespace

void Feed(f32 dx, f32 dy) {
  if (!g_captured.load(std::memory_order_relaxed)) return;
  std::lock_guard lock(g_mutex);
  g_pend_x += dx;
  g_pend_y += dy;
  g_dir_x += dx;
  g_dir_y += dy;
}

void SetButton(int button, bool down) {
  if (button >= 0 && button < 3) g_btn[button].store(down, std::memory_order_relaxed);
}

void SetCaptured(bool captured) {
  g_captured.store(captured, std::memory_order_relaxed);
  std::lock_guard lock(g_mutex);
  g_pend_x = g_pend_y = 0;  // sem salto ao recapturar
  g_dir_x = g_dir_y = 0;
  if (!captured) for (auto& b : g_btn) b.store(false, std::memory_order_relaxed);
  std::fprintf(stderr, "[mouse] captura %s\n", captured ? "ligada" : "desligada");
}

bool Captured() { return g_captured.load(std::memory_order_relaxed); }

void AdjustSensitivity(int axis, int delta_pct) {
  {
    std::lock_guard lock(g_mutex);
    if (!g_cfg_loaded) LoadConfig();
  }
  axis = axis ? 1 : 0;
  const int v = std::clamp(g_pct[axis].load() + delta_pct, 5, 500);
  g_pct[axis].store(v);
  SaveConfig();
  std::fprintf(stderr, "[mouse] sensibilidade %s = %d%%\n", axis ? "vertical" : "horizontal", v);
}

namespace {
// Mouse simulado para testes automaticos: MERC2X_MOUSE_FAKE="t0..t1=cx,cy;t2..t3=cx,cy" (segundos desde a
// abertura do programa; contagens por segundo). Liga a captura sozinho.
struct FakeSeg { f32 t0, t1, cx, cy; };
const Clock::time_point kStart = Clock::now();
std::vector<FakeSeg> ParseFake() {
  std::vector<FakeSeg> segs;
  const char* s = std::getenv("MERC2X_MOUSE_FAKE");
  if (!s) return segs;
  std::string str(s);
  size_t pos = 0;
  while (pos < str.size()) {
    size_t end = str.find(';', pos);
    std::string item = str.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
    pos = end == std::string::npos ? str.size() : end + 1;
    FakeSeg g{};
    const size_t dots = item.find(".."), eq = item.find('='), comma = item.find(',');
    if (dots == std::string::npos || eq == std::string::npos || comma == std::string::npos) continue;
    g.t0 = static_cast<f32>(std::atof(item.substr(0, dots).c_str()));
    g.t1 = static_cast<f32>(std::atof(item.substr(dots + 2, eq - dots - 2).c_str()));
    g.cx = static_cast<f32>(std::atof(item.substr(eq + 1, comma - eq - 1).c_str()));
    g.cy = static_cast<f32>(std::atof(item.substr(comma + 1).c_str()));
    segs.push_back(g);
  }
  std::fprintf(stderr, "[mouse] %zu trechos de mouse simulado\n", segs.size());
  return segs;
}
void TickFake() {
  static const std::vector<FakeSeg> segs = ParseFake();
  if (segs.empty()) return;
  static f32 last_t = -1;
  const f32 t = std::chrono::duration<f32>(Clock::now() - kStart).count();
  if (!g_captured.load(std::memory_order_relaxed) && t >= segs.front().t0) g_captured.store(true);  // so a partir do 1o trecho
  if (last_t >= 0) {
    std::lock_guard lock(g_mutex);
    for (const auto& g : segs) {
      const f32 a = std::max(last_t, g.t0), b = std::min(t, g.t1);
      if (b > a) { g_pend_x += g.cx * (b - a); g_pend_y += g.cy * (b - a); g_dir_x += g.cx * (b - a); g_dir_y += g.cy * (b - a); }
    }
  }
  last_t = t;
}
}  // namespace

void Apply(Pad& pad) {
  TickFake();
  if (!g_captured.load(std::memory_order_relaxed)) return;
  static const f32 kTau = EnvF("MERC2X_MOUSE_SMOOTH", 20.0f, 0.0f, 200.0f) / 1000.0f;
  static const f32 kSens = EnvF("MERC2X_MOUSE_SENS", 0.02f, 0.001f, 10.0f);
  // Zona morta do jogo (sub_8285A770): 0.2 por eixo (reescala 1/(1-0.2)=1.25) e 0.3 radial (1/0.7).
  static const f32 kDz = EnvF("MERC2X_MOUSE_DEADZONE", 0.20f, 0.0f, 0.5f);
  static const f32 kRadDz = EnvF("MERC2X_MOUSE_RADIAL_DEADZONE", 0.30f, 0.0f, 0.9f);
  // Padrao sqrt: a camera do jogo eleva o analogico ao quadrado (x*|x|, igual ao PS2). MERC2X_MOUSE_CURVE=linear desliga.
  static const bool kSqrt = [] { const char* c = std::getenv("MERC2X_MOUSE_CURVE"); return !(c && !std::strcmp(c, "linear")); }();
  static const f32 kLinGain = EnvF("MERC2X_MOUSE_LINGAIN", 1.5f, 0.05f, 20.0f);
  static const bool kLog = std::getenv("MERC2X_MOUSE_LOG") != nullptr;
  static Clock::time_point last{};
  static f32 out_x = 0, out_y = 0;

  if (g_btn[0].load(std::memory_order_relaxed)) pad.rt = 0xFF;
  if (g_btn[1].load(std::memory_order_relaxed)) pad.lt = 0xFF;
  if (g_btn[2].load(std::memory_order_relaxed)) pad.buttons |= 0x0080;  // RS

  // Mesmo com a mira direta ativa (hooks de camera em merc2_camera.cpp) o analogico continua recebendo o mouse,
  // como no PS2: as cameras ignoram esse valor e usam o angulo direto, mas o resto do jogo (controle do
  // veiculo/tanque, sub_8242F958 "analogico mexendo", torretas que seguem o analogico) continua vendo o movimento.
  const auto now = Clock::now();
  if (!last.time_since_epoch().count()) last = now;  // primeira chamada: so inicia o relogio
  f32 dt = std::chrono::duration<f32>(now - last).count();
  if (dt >= 0.004f) {
    last = now;
    dt = std::min(dt, 0.1f);
    f32 cx, cy;
    {
      std::lock_guard lock(g_mutex);
      if (!g_cfg_loaded) LoadConfig();
      const f32 k = kTau > 0.0f ? 1.0f - std::exp(-dt / kTau) : 1.0f;
      cx = g_pend_x * k;
      cy = g_pend_y * k;
      g_pend_x -= cx;
      g_pend_y -= cy;
    }
    // Analogico por (pixel/quadro a 60 Hz), com a porcentagem H/V do usuario.
    const f32 vx = (cx / dt) / 60.0f * kSens * g_pct[0].load(std::memory_order_relaxed) / 100.0f;
    const f32 vy = -(cy / dt) / 60.0f * kSens * g_pct[1].load(std::memory_order_relaxed) / 100.0f;
    // Magnitude desejada na saida do filtro do jogo (linear ou sqrt), direcao do movimento do mouse.
    f32 mag = std::sqrt(vx * vx + vy * vy);
    if (mag < 0.002f) {
      out_x = out_y = 0.0f;
    } else {
      f32 r = kSqrt ? std::sqrt(std::min(mag * kLinGain, 400.0f)) : mag;
      r = std::min(r, 1.0f);
      if (kDz > 0.0f) {
        // Inversao exata da zona morta do 360 (sub_8285A770): por eixo a = max(|x|-0.2,0)*1.25, depois
        // radial r = (|a|-0.3)/0.7. Para entregar r na direcao (vx,vy): |a| = 0.3+0.7r e x = 0.2 + a/1.25.
        const f32 a = kRadDz + (1.0f - kRadDz) * r;
        auto inv = [&](f32 c) {
          const f32 ac = a * c / mag;
          if (std::fabs(ac) < 1e-6f) return 0.0f;
          const f32 s = ac < 0.0f ? -1.0f : 1.0f;
          return s * std::min(1.0f, kDz + std::fabs(ac) * (1.0f - kDz));
        };
        out_x = inv(vx);
        out_y = inv(vy);
      } else {
        out_x = r * vx / mag;
        out_y = r * vy / mag;
      }
    }
    if (kLog && (cx != 0 || cy != 0))
      std::fprintf(stderr, "[mouse] dt=%.3f c=(%.1f,%.1f) v=(%.3f,%.3f) stick=(%.3f,%.3f)\n", dt, cx, cy, vx, vy, out_x, out_y);
  }
  // Com a captura ligada o analogico direito e so do mouse (o SDK tambem somaria o mouse cru).
  pad.rx = static_cast<i16>(std::clamp(out_x * 32767.0f, -32767.0f, 32767.0f));
  pad.ry = static_cast<i16>(std::clamp(out_y * 32767.0f, -32767.0f, 32767.0f));
}

}  // namespace merc2::mouse

namespace merc2::mouse {

void MarkDirect() { g_direct_ms.store(NowMs(), std::memory_order_relaxed); }

bool DirectActive() {
  return g_captured.load(std::memory_order_relaxed) && NowMs() - g_direct_ms.load(std::memory_order_relaxed) < 250;
}

bool TakeDirect(f32& dx, f32& dy) {
  std::lock_guard lock(g_mutex);
  if (!g_cfg_loaded) LoadConfig();
  // Mira direta parada por um tempo (veiculo, menu): descarta o que acumulou, sem salto ao voltar.
  const bool fresh = NowMs() - g_direct_ms.load(std::memory_order_relaxed) < 250;
  dx = fresh ? g_dir_x : 0.0f;
  dy = fresh ? g_dir_y : 0.0f;
  g_dir_x = g_dir_y = 0;
  return g_captured.load(std::memory_order_relaxed);
}

int Percent(int axis) { return g_pct[axis ? 1 : 0].load(std::memory_order_relaxed); }

}  // namespace merc2::mouse
