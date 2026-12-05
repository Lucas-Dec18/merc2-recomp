# Recompilação do VU1 (plano)

## Por quê
Na abertura e nos menus o VU1 consome ~84% do tempo de CPU. Um único microprograma (entrada 0x030, ~3150 ciclos por execução, milhares de execuções por quadro) domina tudo. O interpretador (`ps2xRuntime/src/lib/vu`) é exato: ele modela as pipelines FMAC/FDIV/EFU/flags/store/VI e é validado por hash. Mas paga, a cada par de instruções e a cada lane:

- a decodificação genérica (switch por opcode);
- o cálculo de uso de registradores;
- a fila de pipelines;
- o cálculo exato de flags.

Em 2026-12-04 eu já tinha cortado ~20% (flags rápidos, escrita direta de VF/ACC; hashes idênticos). Para chegar a 30-60 fps é preciso de 5 a 10x.

## Abordagem (mesma semântica do interpretador)
1. **Captura**: com `PS2X_VU_CODEDUMP`, o runtime grava o microcódigo e as entradas usadas (hash FNV-1a do código). É conteúdo derivado do jogo: vive só em `local/` na máquina do jogador e nunca entra no repositório.
2. **Gerador** (`ps2xVuRecomp`, ferramenta do PS2Recomp): para cada par de instruções, emite C++ especializado:
   - **checagem de stall**: só os registradores e lanes daquele par, com latências constantes (o scoreboard `m_vfReady`/`m_viReady`/`m_accReady` continua dinâmico);
   - **execução**: a operação concreta (por exemplo, `MADD.xyz vf3, vf1, vf2x`), sem switch, com os índices de registrador fixos;
   - **flags**: a classe já conhecida (produto-soma ou não, lanes de `dest`), chamando versões especializadas de normalização e sticky;
   - **controle**: blocos básicos em `goto`, delay slot de desvio explícito, bits E/D/T/I/M resolvidos em tempo de compilação;
   - **pipelines raras** (FDIV, EFU, XGKICK, flags lidas por FMAND/FCAND etc.): continuam chamando as rotinas do interpretador.
3. **Runtime**: em `VU1Interpreter::run`, procurar a função compilada pelo par (hash do código, pc de entrada); se não houver, usar o interpretador.
4. **Validação**: `PS2X_VU_REC_VERIFY=1` executa as duas versões sobre cópias do estado e compara o hash por execução. A referência por hash continua `PS2X_VU_HASH=1` + `PS2X_NO_VIF_IRQ=1` (runs 100/1000/5000/20000 = d5fadb7f26f3c019 / c2a5375ac5c3cd3f / 860421729a51eb84 / bfbc68b5e4bdd96f).
5. **Empacotamento**: igual ao do código do EE (BYO ISO). No `--prepare`, a captura vem de uma execução curta, ou o gerador lê o microcódigo direto do ELF/ISO quando ele estiver embutido nos pacotes VIF.

## Etapas
1. Gerador mínimo: tradução 1:1 em chamadas às rotinas do interpretador por par (sem decodificar, sem `getDecodedInstructionPairForPc`). Validar o hash. Esperado: 1,5-2x.
2. Especializar as ops FMAC mais frequentes (MUL/MADD/MULA/MADDA/ADD/SUB com bc, ITOF/FTOI, LQ/SQ/IADDIU), com flags inline. Esperado: 3-5x.
3. Análise estática de pipeline por bloco básico: eliminar checagens de stall provadas desnecessárias. Esperado: 5-10x.
4. VU1 em thread própria, sobreposto ao EE (ganho limitado a ~1,2x enquanto o VU1 dominar).

Referências: o microVU do PCSX2 (GPL) para a semântica de flags e Q/P, e o god-of-war-recomp (GPL-3) para o modelo AOT com fallback e hash.
