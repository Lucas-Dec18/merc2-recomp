# RecompLauncher support: draft notes (not published)

Rascunho para o suporte ao RecompLauncher. Nada aqui foi enviado ou publicado.

## O que ainda falta (de verdade) antes de enviar
1. O jogo precisa mostrar imagem (hoje: tela branca).
2. Programa unico `Merc2Recomp.exe` com `--prepare` (sem janela, imprime linhas `progress 0.4 Texto`,
   imprime `progress 1 Already built` e sai com 0 se ja estiver pronto) e `--game=<iso>`.
   Hoje existem so `scripts/build_runner.ps1` e `ps2EntryRunner.exe` (codigo gerado embutido).
3. `--prepare` precisa extrair ELF/IRX da ISO do jogador, gerar o C++ e compilar NA MAQUINA DO JOGADOR.
   Isso exige um compilador (hoje VS Build Tools, >25 min). Decidir: toolchain portatil empacotada,
   ou runner generico que carrega o ELF em tempo de execucao (grande mudanca).
4. Respeitar `RECOMPLAUNCHER=1` (sem autoatualizacao) e `RECOMPLAUNCHER_DATA` / `--data` (tudo em {data}).
   Saves em `{data}/mc0`: confirmar onde o runtime grava o cartao de memoria.
5. Release no GitHub: `Merc2Recomp-vX.Y.Z-Windows-x64.zip` com `recomplauncher.json` na raiz.
   Nunca incluir ISO, ELF, IRX, assets nem o C++ gerado.
6. Licenca GPL-3.0 (PS2Recomp e GPL-3.0) + codigo-fonte do patch publicado; badge do RecompLauncher no README.
7. Validar o JSON contra https://recomplauncher.com/schema/recomplauncher.json (nao validado ainda).

## Sobre a ISO
O projeto exige que cada pessoa use a PROPRIA copia do jogo (a ISO e so um caminho). O README publico
nao deve indicar onde baixar imagens de disco.
