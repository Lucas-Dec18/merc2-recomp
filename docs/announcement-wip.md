# Rascunho do post "work in progress" (não publicado)

Preencha os campos [entre colchetes] antes de postar. Anexe 1 vídeo curto (30–60 s) da abertura → título → menu → cena do barco, gravado do seu runtime.

---

## Versão em inglês (Reddit r/emulation-like, Discord, X)

**Title:** Mercenaries 2: World in Flames – static recompilation for PC (early WIP, not playable yet)

I'm working on a clean-room static recompilation of **Mercenaries 2: World in Flames** (PS2, USA, SLUS-21650) for Windows, built on PS2Recomp.

**Where it is right now**
- Boots, loads from the player's own disc image, runs the IOP/audio streaming loader
- EA intro → title screen → main menu → character select → opening cutscene all work
- Keyboard + mouse input (mouse look) implemented, gamepad supported
- VU1 microcode is being recompiled ahead-of-time to speed up rendering

**What's not there yet (being honest)**
- Performance is the big problem: roughly 2–4 fps in-game today, VU1 is the bottleneck. Target is 60 fps (with the community 60 fps patch)
- Haven't played actual gameplay yet; there are still visual bugs (fog/dotted lines, some textures)
- No installer/release yet. I've sent a listing request to RecompLauncher (it should show up as "Coming soon"); there is nothing for players to install yet

**Rules of the project**
- Bring your own disc image. The repo contains no ISO, ELF, IRX, assets or generated game code, and never will
- GPL-3.0, built on PS2Recomp
- No help with obtaining game images, please don't ask

Video: https://www.youtube.com/watch?v=bkQZyqw3Tms
Repo: https://github.com/Lucas-Dec18/merc2-recomp
Feedback and help with VU1 / GS performance very welcome.

---

## Versão em português (comunidade BR)

**Título:** Mercenaries 2: World in Flames – recompilação estática para PC (WIP inicial, ainda não jogável)

Estou desenvolvendo uma recompilação estática clean-room de **Mercenaries 2: World in Flames** (PS2, versão USA, SLUS-21650) para Windows, usando PS2Recomp.

**Estado atual**
- Inicia, lê a ISO do próprio jogador e carrega o áudio/streaming do IOP
- Abertura da EA → tela de título → menu → escolha de personagem → cutscene inicial funcionam
- Teclado e mouse (mouse look) implementados, controle também
- O microcódigo do VU1 está sendo recompilado antecipadamente para acelerar a renderização

**O que ainda falta (sendo sincero)**
- Desempenho: hoje ~2–4 fps no jogo; o gargalo é o VU1. A meta é 60 fps (com o patch de 60 fps da comunidade)
- Ainda não joguei gameplay de verdade; há bugs visuais (névoa/traços pontilhados, algumas texturas)
- Ainda não há instalador nem release. Já enviei o pedido de listagem ao RecompLauncher (deve aparecer como "Em breve"); ainda não há nada para instalar

**Regras do projeto**
- Traga sua própria ISO. O repositório não contém ISO, ELF, IRX, assets nem código gerado do jogo, e nunca conterá
- GPL-3.0, baseado no PS2Recomp
- Não ajudo a obter imagens do jogo, por favor não peçam

Vídeo: https://www.youtube.com/watch?v=bkQZyqw3Tms
Repositório: https://github.com/Lucas-Dec18/merc2-recomp
Feedback e ajuda com desempenho de VU1 / GS são bem-vindos.

---

## Antes de postar (checklist)
- [ ] Repo público sem `local/`, ISO, ELF, IRX, assets ou C++ gerado (conferir com `git ls-files`)
- [ ] LICENSE GPL-3.0 e créditos ao PS2Recomp no README
- [ ] Vídeo sem a ISO/caminhos pessoais visíveis na tela
- [ ] Instrumentação de debug por env que não precisa ir ao público: decidir manter ou remover
- [ ] README do repo com o mesmo texto de estado + aviso "não jogável"
