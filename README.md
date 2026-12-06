# merc2-recomp

Recompilação estática clean-room de *Mercenaries 2: World in Flames* (PS2, NTSC-U) para rodar
nativamente no Windows, baseada no [PS2Recomp](https://github.com/ran-j/PS2Recomp).

> **Estado: trabalho em andamento, AINDA NÃO JOGÁVEL.** Não há instalador nem release.
>
> - Funciona hoje: boot, carregamento a partir da sua ISO, abertura, tela de título, menu e cutscene inicial; teclado, mouse e controle.
> - Desempenho: cerca de 2–4 fps no jogo (o VU1 é o gargalo; um recompilador AOT do VU1 está em andamento). A meta é 60 fps.
> - Ainda não foi jogado gameplay de verdade; há bugs visuais (névoa, linhas pontilhadas, algumas texturas).
> - O pedido de listagem no RecompLauncher já foi enviado, mas ainda não há build nem instalador para jogadores.
>
> Licença: GPL-3.0 (veja `LICENSE`), baseado no PS2Recomp. Não ajudamos a obter imagens do jogo.

## Vídeo

[![Mercenaries 2: World in Flames – recompilação estática para PC (WIP)](https://img.youtube.com/vi/bkQZyqw3Tms/hqdefault.jpg)](https://www.youtube.com/watch?v=bkQZyqw3Tms)

Gravação do estado atual (lenta, 2–4 fps; o desempenho é o foco do trabalho).

## Bring Your Own ISO

Este repositório contém **apenas código original** (shims de host, configuração, scripts).
Ele **não** contém e **não aceita** nada derivado do jogo:

- ISO, ELF (`SLUS_216.50`), IRX, texturas, áudio, vídeo ou qualquer asset extraído;
- o C++ gerado pelo recompilador a partir do ELF (também é derivado do jogo).

Você precisa fornecer o seu próprio dump legal. O caminho dele é configuração local e nunca vai
para o git.

## Layout

| Pasta | Conteúdo | Versionado |
|---|---|---|
| `src/` | Código original do projeto | sim |
| `config/` | `local.example.toml` (modelo) | sim |
| `config/local.toml` | Seus caminhos locais | **não** |
| `local/` | ELF, IOP e C++ gerado | **não** |
| `build/` | Saída do CMake | **não** |

## Uso

1. Compile o PS2Recomp (fora deste repositório) e anote o caminho.
2. `copy config\local.example.toml config\local.toml` e preencha `iso` e `ps2recomp`.
3. Configure:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2RECOMP_DIR=C:/CAMINHO/PARA/PS2Recomp
cmake --build build
```

As etapas de extração e recompilação (que escrevem em `local/`) vêm a seguir.

## Regras para contribuir

Antes de cada commit, confira `git status`: nada de `.iso`, `.elf`, `.irx`, `SLUS_*`, assets ou
`local/`. O `.gitignore` bloqueia esses casos, mas a conferência é sua.
