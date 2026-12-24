// merc2 - ReXGlue Recompiled Project
//
// Hooks do jogo (Mercenaries 2, Xbox 360). Variaveis de ambiente de depuracao usam o prefixo MERC2X_.
//
// Entrada programada para testes automaticos (sem precisar de foco na janela):
//   MERC2X_AUTOINPUT="start@40+0.3,a@60..120/5+0.2"
//     botao@inicio[..fim/passo]+duracao (segundos desde a abertura do programa).
//     Botoes: a b x y start back lb rb ls rs up down left right lt rt.
//   MERC2X_PADCMD_FILE=<arquivo>
//     Cada linha nova "botao [duracao]" escrita no arquivo aperta o botao na hora (padrao 0.2 s).
//   MERC2X_INPUT_TRACE=1: registra as leituras do controle.
//
// So o usuario 0 e afetado; o estado real do controle/teclado continua valendo (OR dos botoes).
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include <rex/chrono.h>
#include <rex/ppc/hook.h>
#include <rex/types.h>

#include "generated/default/merc2_funcs.h"
#include "merc2_mouse.h"

namespace {

using Clock = std::chrono::steady_clock;
const Clock::time_point kProcessStart = Clock::now();

// XINPUT_STATE em memoria do guest (big endian).
struct GuestXInputState {
  rex::be_u32 packet;
  rex::be_u16 buttons;
  u8 left_trigger;
  u8 right_trigger;
  rex::be_i16 lx, ly, rx, ry;
};

struct Press {
  u16 buttons = 0;
  bool lt = false, rt = false;
  i16 lx = 0, ly = 0, rx = 0, ry = 0;  // analogicos (lsup/lsdown/lsleft/lsright, rsup...)
  double start = 0, end = 0;
  bool down_sent = false, up_sent = false;  // eventos de XInputGetKeystroke ja entregues
};

// XINPUT_KEYSTROKE em memoria do guest (big endian).
struct GuestKeystroke {
  rex::be_u16 virtual_key;
  rex::be_u16 unicode;
  rex::be_u16 flags;
  u8 user_index;
  u8 hid_code;
};

// Botao XInput -> VK_PAD_* (XInputGetKeystroke).
u16 PadVirtualKey(const Press& p) {
  static const struct { u16 m; u16 vk; } kMap[] = {
      {0x1000, 0x5800}, {0x2000, 0x5801}, {0x4000, 0x5802}, {0x8000, 0x5803},
      {0x0200, 0x5804}, {0x0100, 0x5805}, {0x0010, 0x5814}, {0x0020, 0x5815},
      {0x0001, 0x5810}, {0x0002, 0x5811}, {0x0004, 0x5812}, {0x0008, 0x5813},
      {0x0040, 0x5816}, {0x0080, 0x5817}};
  if (p.lt) return 0x5806;
  if (p.rt) return 0x5807;
  for (const auto& e : kMap) {
    if (p.buttons & e.m) return e.vk;
  }
  return 0;
}

bool ParseButton(const std::string& name, Press& p) {
  static const struct { const char* n; u16 m; } kMap[] = {
      {"up", 0x0001},   {"down", 0x0002}, {"left", 0x0004}, {"right", 0x0008},
      {"start", 0x0010}, {"back", 0x0020}, {"ls", 0x0040},   {"rs", 0x0080},
      {"lb", 0x0100},   {"rb", 0x0200},   {"a", 0x1000},    {"b", 0x2000},
      {"x", 0x4000},    {"y", 0x8000}};
  if (name == "lt") { p.lt = true; return true; }
  if (name == "rt") { p.rt = true; return true; }
  // Analogicos: lsup/lsdown/lsleft/lsright e rsup/rsdown/rsleft/rsright (curso todo); sufixo h = ~80% (metade cai na zona morta do jogo).
  if (name.size() >= 4 && (name[0] == 'l' || name[0] == 'r') && name[1] == 's') {
    std::string d = name.substr(2);
    i16 v = 32767;
    if (!d.empty() && d.back() == 'h') { v = 26000; d.pop_back(); }
    i16& x = name[0] == 'l' ? p.lx : p.rx;
    i16& y = name[0] == 'l' ? p.ly : p.ry;
    if (d == "up") y = v; else if (d == "down") y = static_cast<i16>(-v);
    else if (d == "right") x = v; else if (d == "left") x = static_cast<i16>(-v);
    else return false;
    return true;
  }
  for (const auto& e : kMap) {
    if (name == e.n) { p.buttons |= e.m; return true; }
  }
  return false;
}

class AutoInput {
 public:
  AutoInput() {
    if (const char* s = std::getenv("MERC2X_AUTOINPUT")) ParseScript(s);
    if (const char* f = std::getenv("MERC2X_PADCMD_FILE")) cmd_file_ = f;
    active_ = !presses_.empty() || !cmd_file_.empty();
  }

  bool active() const { return active_; }

  void Apply(GuestXInputState& st) {
    std::lock_guard lock(mutex_);
    const auto now = Clock::now();
    // Tempo contado desde a abertura do programa (igual ao relogio dos testes/capturas).
    const double t = std::chrono::duration<double>(now - kProcessStart).count();
    if (!started_) {
      started_ = true;
      std::fprintf(stderr, "[autoinput] primeira leitura do controle em t=%.1f s\n", t);
    }
    if (++reads_ % 600 == 0) std::fprintf(stderr, "[autoinput] %u leituras, t=%.1f s\n", reads_, t);
    PollCommandFile(t);
    u16 add = 0;
    bool lt = false, rt = false;
    bool stick = false;
    for (const auto& p : presses_) {
      if (t >= p.start && t < p.end) { add |= p.buttons; lt |= p.lt; rt |= p.rt; 
        if (p.lx) st.lx = p.lx; if (p.ly) st.ly = p.ly; if (p.rx) st.rx = p.rx; if (p.ry) st.ry = p.ry;
        if (p.lx || p.ly || p.rx || p.ry) stick = true;
      }
    }
    if (add) st.buttons = static_cast<u16>(st.buttons | add);
    if (lt) st.left_trigger = 255;
    if (rt) st.right_trigger = 255;
    if (add || lt || rt || stick) st.packet = static_cast<u32>(st.packet + 1 + (++packet_bump_));
  }

  // Entrega no maximo um evento de tecla (KEYDOWN no inicio do toque, KEYUP no fim).
  bool NextKeystroke(GuestKeystroke& ks) {
    std::lock_guard lock(mutex_);
    const double t = std::chrono::duration<double>(Clock::now() - kProcessStart).count();
    PollCommandFile(t);
    for (auto& p : presses_) {
      const u16 vk = PadVirtualKey(p);
      if (!vk) continue;
      u16 flags = 0;
      if (t >= p.start && !p.down_sent) { p.down_sent = true; flags = 0x0001; }       // KEYDOWN
      else if (t >= p.end && p.down_sent && !p.up_sent) { p.up_sent = true; flags = 0x0002; }  // KEYUP
      if (!flags) continue;
      ks.virtual_key = vk;
      ks.unicode = 0;
      ks.flags = flags;
      ks.user_index = 0;
      ks.hid_code = 0;
      std::fprintf(stderr, "[autoinput] tecla 0x%04X %s em t=%.1f s\n", vk, flags == 1 ? "down" : "up", t);
      return true;
    }
    return false;
  }

 private:
  void ParseScript(const std::string& s) {
    size_t pos = 0;
    while (pos < s.size()) {
      size_t comma = s.find(',', pos);
      std::string item = s.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
      pos = comma == std::string::npos ? s.size() : comma + 1;
      // botao@inicio[..fim/passo]+duracao
      size_t at = item.find('@');
      if (at == std::string::npos) continue;
      Press base;
      if (!ParseButton(item.substr(0, at), base)) {
        std::fprintf(stderr, "[autoinput] botao desconhecido: %s\n", item.c_str());
        continue;
      }
      double start = 0, end = -1, step = 0, dur = 0.2;
      std::string rest = item.substr(at + 1);
      size_t plus = rest.find('+');
      if (plus != std::string::npos) { dur = std::atof(rest.c_str() + plus + 1); rest.resize(plus); }
      size_t dots = rest.find("..");
      start = std::atof(rest.c_str());
      if (dots != std::string::npos) {
        end = std::atof(rest.c_str() + dots + 2);
        size_t slash = rest.find('/', dots);
        step = slash != std::string::npos ? std::atof(rest.c_str() + slash + 1) : 1.0;
      }
      if (end < start || step <= 0) { end = start; step = 1; }
      for (double t = start; t <= end + 1e-9; t += step) {
        Press p = base;
        p.start = t;
        p.end = t + dur;
        presses_.push_back(p);
      }
    }
    std::fprintf(stderr, "[autoinput] %zu toques programados\n", presses_.size());
  }

  void PollCommandFile(double t) {
    if (cmd_file_.empty() || ++poll_count_ % 8) return;
    std::ifstream in(cmd_file_);
    if (!in) return;
    std::string line;
    size_t n = 0;
    while (std::getline(in, line)) {
      if (n++ < lines_done_) continue;
      char name[32] = {};
      double dur = 0.2;
      if (std::sscanf(line.c_str(), "%31s %lf", name, &dur) < 1) continue;
      Press p;
      if (!ParseButton(name, p)) continue;
      p.start = t;
      p.end = t + dur;
      presses_.push_back(p);
      std::fprintf(stderr, "[padcmd] %s %.2f s em t=%.1f\n", name, dur, t);
    }
    lines_done_ = n;
  }

  std::mutex mutex_;
  std::vector<Press> presses_;
  std::string cmd_file_;
  bool active_ = false;
  bool started_ = false;
  u32 reads_ = 0;
  size_t lines_done_ = 0;
  u32 poll_count_ = 0;
  u32 packet_bump_ = 0;
};

AutoInput& GetAutoInput() {
  static AutoInput instance;
  return instance;
}

}  // namespace

// sub_82583030 = XInputGetState(user, state) do XAPI (chama XamInputGetState(user, 1, state)).
// Chamado pelo jogo (sub_8227E268, sub_8239BA58) e pela checagem de conexao (sub_82859E70).
REX_DETOUR(sub_82583030, u32, (u32 user, GuestXInputState* state)) {
  const u32 result = original(user, state);
  auto& ai = GetAutoInput();
  if (std::getenv("MERC2X_INPUT_TRACE")) {
    static u32 calls[8][2] = {};
    const u32 u = user & 7;
    const u32 ok = result == 0 ? 0 : 1;
    if ((calls[u][ok]++ % 300) == 0) {
      std::fprintf(stderr, "[input] user=%u result=0x%X chamadas=%u botoes=0x%04X\n", user, result,
                   calls[u][ok], state ? static_cast<u32>(static_cast<u16>(state->buttons)) : 0u);
    }
  }
  if (ai.active() && user == 0 && state && result == 0) {
    ai.Apply(*state);
  }
  if (user == 0 && state && result == 0) {  // Apply nao faz nada sem captura (nem mouse simulado)
    merc2::mouse::Pad p{static_cast<u16>(state->buttons), state->left_trigger, state->right_trigger,
                        static_cast<i16>(state->rx), static_cast<i16>(state->ry)};
    merc2::mouse::Apply(p);
    const bool changed = p.buttons != static_cast<u16>(state->buttons) || p.lt != state->left_trigger ||
                         p.rt != state->right_trigger || p.rx != static_cast<i16>(state->rx) ||
                         p.ry != static_cast<i16>(state->ry);
    state->buttons = p.buttons;
    state->left_trigger = p.lt;
    state->right_trigger = p.rt;
    state->rx = p.rx;
    state->ry = p.ry;
    if (changed) state->packet = static_cast<u32>(state->packet + 1);
  }
  return result;
}
