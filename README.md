# merc2-recomp (Xbox 360)

Recompilação estática de *Mercenaries 2: World in Flames* (**Xbox 360**, USA) para rodar nativamente no
Windows, baseada no ReXGlue SDK.

*Static recompilation of Mercenaries 2: World in Flames (Xbox 360) for Windows, built on the ReXGlue SDK.
Work in progress, no release yet. Bring your own disc image.*

> **Estado: trabalho em andamento.** Não há instalador nem release.
>
> - Funciona: boot, vídeos de abertura, tela de título e gameplay no trecho do barco, a 60 FPS.
> - Água correta com o backend Vulkan (padrão). No D3D12 ela ainda sai errada.
> - Mira direta pelo mouse, medida a pé e no barco. Torreta e tanque ainda não foram testados.
> - Só o começo do jogo foi testado.

## O projeto mudou de plataforma

Este repositório começou como um recomp da versão de PlayStation 2. O trabalho passou para a versão de
Xbox 360. O código de PS2 continua no branch [`ps2`](https://github.com/Lucas-Dec18/merc2-recomp/tree/ps2),
sem manutenção.

## Traga sua própria ISO

O repositório **não** contém e **não aceita** nada derivado do jogo: ISO, XEX, assets ou o C++ gerado a
partir do executável. Cada pessoa usa o próprio disco. Não ajudamos a obter imagens do jogo.

## Compilar

Requisitos: Windows, Visual Studio 2022 Build Tools, LLVM (clang), CMake, Ninja, Python 3 e o ReXGlue SDK
0.15.0.

1. Aplique no código do SDK o patch `tools/sdk-patches/ringbuffer-reinit.patch` (evita uma trava em tela
   preta no boot) e compile o SDK. O `scripts/build_sdk.ps1` espera o clone em `local/refs/rexglue-sdk`.
2. Copie `config/local.example.toml` para `config/local.toml` e preencha `iso` e `sdk`.
3. Rode:

```powershell
.\scripts\setup.ps1
```

```powershell
.\scripts\build.ps1
```

```powershell
.\scripts\rodar.ps1
```

## Controles

| Tecla | Ação |
|---|---|
| F1 | captura ou solta o mouse |
| F5 / F6 | sensibilidade horizontal - / + |
| F7 / F8 | sensibilidade vertical - / + |
| F11 | janela ou tela cheia |
| WASD, setas, Espaço, Enter, Q/E | controle pelo teclado |

## Licença

GPL-3.0 (veja `LICENSE`). O patch em `tools/sdk-patches/` altera código do ReXGlue SDK e segue a licença
dele (BSD de 3 cláusulas, `tools/sdk-patches/LICENSE.rexglue`), que inclui o aviso do projeto Xenia.
