// merc2 - mouse como camera (porte do filtro suave/adaptativo feito no recomp de PS2).
#pragma once

#include <rex/types.h>

namespace merc2::mouse {

// Thread da janela (eventos do SDK).
void Feed(f32 dx, f32 dy);                 // movimento relativo (pointer lock ligado)
void SetButton(int button, bool down);     // 0 esq, 1 dir, 2 meio
void SetCaptured(bool captured);
bool Captured();
void AdjustSensitivity(int axis, int delta_pct);  // axis 0 = horizontal, 1 = vertical

// Thread do jogo (XInputGetState do usuario 0): escreve o analogico direito e os botoes do mouse.
struct Pad {
  u16 buttons;
  u8 lt, rt;
  i16 rx, ry;
};
void Apply(Pad& pad);

// Mira direta (como o mercYawStep/mercPitchStep do PS2): a camera a pe pede as contagens do mouse direto. Enquanto
// ela estiver ativa (MarkDirect nos ultimos 250 ms) o mouse nao vira analogico. TakeDirect devolve as contagens
// acumuladas desde a ultima chamada (x direita, y baixo) e zera.
void MarkDirect();
bool DirectActive();
bool TakeDirect(f32& dx, f32& dy);
int Percent(int axis);  // 0 = horizontal, 1 = vertical (mouse_config.txt)

}  // namespace merc2::mouse
