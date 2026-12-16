# Desbloqueio de FPS para C&C Generals: Zero Hour (ZH 60 FPS+)

**Idiomas:** [English](README.md) (principal) | [Español](README.es.md) | **Português (Brasil)**

> **Versão 1.0.** Este projeto foi desenvolvido com auxílio de
> inteligência artificial. É fornecido "como está", sem garantia de qualquer
> tipo, e você o utiliza por sua conta e risco. Faça backup dos seus saves
> antes de testar. Veja [DISCLAIMER.md](DISCLAIMER.md).

Mod para **Command & Conquer: Generals – Zero Hour** (Steam `Game.dat` /
EA App `game.dat`, build de 2025-02-20) que eleva a taxa de renderização (**60 FPS** por padrão, configurável até 1000 e testado até **240 FPS**), mantendo a
simulação na velocidade vanilla (o tick lógico original de **30 Hz** por
padrão; o ajuste de velocidade da escaramuça continua funcionando).

**Este é o desbloqueio de FPS para o Zero Hour original, com ou sem seus mods
favoritos, não um jogo substituto.** Diferente do *Zero Hour Reforged*
(zerohour.gg), um fork separado de 64 bits com regras, modos e servidor
próprios que não suporta mods clássicos, este projeto mantém o `Game.dat`
real, suas regras, mapas e mods intactos.

## Recursos

- **Limite de renderização configurável (60 FPS por padrão, testado até 240 FPS)** sem acelerar a simulação além do
  ajuste de velocidade do próprio jogo.
- **A lógica segue a velocidade do jogo** (30 Hz por padrão: ritmo vanilla
  determinístico; o ajuste Game Speed da escaramuça e mudanças de FPS por
  script funcionam e escalam lógica, animações e efeitos como no vanilla,
  limitados por `TargetFps` para "sem limite").
- **Relógio de animação W3D em tempo real**: animações rodam na taxa de
  renderização em vez de dar saltos a 30 Hz.
- **Recuo de armas e rotação de torretas suaves** (recuo escalado por tempo
  real e interpolação do ângulo da torreta entre ticks lógicos).
- **Interpolação entre ticks lógicos** para transformações de unidades e
  estruturas, partículas (terra de explosões, fogo, fumaça), altura de
  construção de edifícios e relógios de construção. Os ícones HUD das
  unidades (barra de vida, veterania, legendas, pips de munição/conteúdo,
  porcentagem de construção) acompanham a posição suavizada da unidade em vez
  de saltar a 30 Hz quando ela se move rápido.
- **Visuais controlados pelo mouse** (scroll da câmera, fantasma de colocação
  de edifícios, arrasto/rotação) atualizados a cada frame, com velocidade de
  scroll compensada para a vanilla.
- **Tempos vanilla** para menus, UI em partida, auto-repetição do teclado,
  física da carroceria de veículos, recuo de armas, tremor de câmera, subida
  do símbolo de promoção de patente, vento, queda e afundamento de árvores,
  piscar do cursor de texto e ondas da costa.
- **Telas de carregamento e multijogador** ficam intactos (100% vanilla).
- **Objetivo de compatibilidade com mods**: busca compatibilidade completa
  com outros mods (não altera dados do jogo, usa assinaturas binárias,
  preserva o carregamento de plugins `.asi` e os conectores evitam conflitos
  de nomes de DLL), mas a compatibilidade completa não é garantida.
- **Núcleo + conectores**: um DLL núcleo (`fps-unlock.dll`) e conectores finos
  (`dinput8.dll`, `winmm.dll`) para escolher um nome de DLL que não conflite
  com outros mods na pasta do jogo.
- **Zoom-out de câmera estilo GenTool** (`MaxCameraHeight`, padrão 450 contra
  310 do vanilla) com desenho de todo o terreno, aplicado em memória em tempo
  de execução (sem alterar arquivos de dados do jogo). Funciona em um jogador,
  escaramuça e replays; o multijogador fica vanilla.
- **Tela cheia sem bordas e bloqueio de cursor para `-win`**: posiciona a
  janela do jogo como janela sem bordas em tela cheia (equivalente ao preset
  FULL do GenTool) e mantém o mouse dentro da janela enquanto ela tem foco. O
  restyle sem bordas é pulado automaticamente quando o `d3d8.dll` do GenTool
  está presente, pois o GenTool ainda oferece seus presets de janela no modo
  reduzido.
- **Coexistência segura com o GenTool 8.9**: o núcleo sincroniza o snapshot de
  integridade de código do GenTool para que sua verificação periódica, seu
  overlay/menu e seu contador de FPS continuem funcionando com o desbloqueio
  ativo. Não é necessário nem é reproduzida a funcionalidade completa do
  GenTool; no build de 2025 o GenTool já roda em modo reduzido.

## Coexistência com GenTool

**O GenTool 8.9 não é necessário**, mas pode continuar instalado: seu proxy
`d3d8.dll` na pasta do jogo é detectado e o mod coexiste com ele. O GenTool
verifica periodicamente a imagem de código do `Game.dat` contra um snapshot
codificado e deixa a tela preta se detectar código modificado; o
`fps-unlock.dll` localiza essa verificação e mantém o snapshot sincronizado com
os seus próprios hooks, para que o verificador, o overlay/menu (`Insert`) do
GenTool e este mod coexistam. O build de 2025 do GenTool roda em modo reduzido;
não é objetivo oferecer suporte completo às funções do GenTool.

Quando o `d3d8.dll` do GenTool está presente, o restyle da janela sem bordas é
pulado automaticamente para não brigar com os presets de posição de janela do
GenTool (que o GenTool ainda oferece em modo reduzido); o zoom-out e o bloqueio
de cursor continuam ativos. Verificado com e sem GenTool em `-win`: menu/shell
e escaramuça permaneceram visíveis durante vários ciclos de verificação do
GenTool (sem telas pretas), a lógica ficou em 30.0 ticks/s e
o override de altura de câmera funcionou nos dois casos.

Se o jogo parecer travado em ~30 FPS com o GenTool, verifique se a janela do
jogo (em modo janela) está em primeiro plano (o GenTool limita uma janela em
segundo plano a ~30 FPS) e/ou aumente ou desative o FPS Limit do próprio
GenTool no seu menu (`Insert`) (é um limite, não um acelerador). Outras
versões do GenTool não foram testadas; a sincronização do snapshot é localizada
por varredura e o log avisa se não for encontrada.

## Mods (ShockWave e outros)

- O mod foi **testado com o ShockWave** (escaramuça/combate): o jogo rodou com
  fluidez e a jogabilidade foi avaliada em **9.5–9.8/10** nesse teste. O núcleo
  procura não alterar os dados nem a lógica do jogo para que mods clássicos
  continuem funcionando.
- **NÃO há garantia de suporte ao ShockWave nem a qualquer outro mod.** Mods
  podem introduzir novas variáveis, assets, scripts e suposições do motor, e
  alguns detalhes visuais específicos de mods ficam fora do escopo. O
  desenvolvimento e os testes são focados no **Zero Hour vanilla**; problemas
  específicos de mods não são investigados a fundo. Teste com o seu próprio
  conjunto de mods.
- **Anéis de aura do ShockWave (corrigido):** os decais de
  traje químico e aura do ShockWave são objetos `FS_FAKE` invisíveis de curta
  duração (por exemplo `ChinaChemSuitDecal`) criados a cada tick lógico em cada
  unidade afetada. Como esses objetos são constantemente destruídos e
  reciclados, o cache de interpolação em `interp.cpp` (antes indexado apenas
  pelo ponteiro de Object) podia interpolar um decal novo a partir da
  transformação antiga de um decal morto em outra unidade, fazendo os círculos
  laranjas deslizarem de forma errática entre unidades. Corrigido tratando uma
  entrada como nova quando o `m_id` único do Drawable muda ou quando ela não
  foi vista no frame anterior. Verificado com ShockWave: os anéis permanecem
  nos pés das unidades. É uma correção genérica do núcleo, não um módulo
  específico do ShockWave.

## Instalação

Baixe o ZIP da release (inclui o núcleo, ambos os conectores, o INI de
exemplo, `INSTALL.txt` e a documentação):

1. Feche o jogo e extraia o ZIP onde quiser.
2. Copie `fps-unlock.dll` (núcleo, obrigatório) e **um** conector para a pasta
   do jogo, ao lado de `Game.dat` / `Generals.exe`:
   - `dinput8.dll` — conector padrão (encaminha `DirectInput8Create`).
   - `winmm.dll` — conector alternativo (encaminha todos os exports do WinMM).
     Use se outro mod já incluir seu próprio `dinput8.dll`.
3. Opcional: copie `fps-unlock.ini.example` como `fps-unlock.ini` na mesma
   pasta e edite.
4. Inicie o jogo normalmente.

As instruções rápidas também estão em [`INSTALL.txt`](INSTALL.txt) (inglês,
espanhol e português).

Apenas um conector é necessário. Eles podem coexistir, mas ambos carregam o
mesmo núcleo. Para desinstalar, apague `fps-unlock.dll` e o DLL conector da
pasta do jogo. Plugins `.asi` existentes na pasta do jogo continuam sendo
carregados pelo núcleo.

O log é gravado em `fps-unlock.log` ao lado do núcleo (ou em `%TEMP%` se a
pasta do jogo for somente leitura).

## Configuração (`fps-unlock.ini`)

| Seção / Chave | Padrão | Descrição |
| --- | --- | --- |
| `[fps] TargetFps` | `60` | Limite de renderização (medido com QueryPerformanceCounter; aumente se quiser, testado até 240). |
| `[fps] LogicHz` | `30` | Taxa lógica de reserva se o jogo não informar uma; o ajuste Game Speed da escaramuça / scripts controlam em modo ativo. |
| `[fps] DecoupleLogic` | `1` | Desacopla a lógica da renderização. |
| `[fps] AnimationClock` | `1` | Relógio em tempo real para animações W3D. |
| `[fps] UnlockDraw` | `1` | Ignora o limitador interno de desenho e ativa a interpolação. |
| `[camera] MaxCameraHeight` | `450` | Altura máxima de câmera para afastar o zoom (vanilla `310`). `0` desativa o override de câmera. Só um jogador/escaramuça/replays. |
| `[camera] DrawEntireTerrain` | `1` | Desenha todo o terreno enquanto o zoom está afastado (evita áreas sem renderização; pode custar alguns FPS em mapas grandes). |
| `[window] Borderless` | `1` | Com `-win`, transforma a janela do jogo em tela cheia sem bordas. Pulado automaticamente se o `d3d8.dll` do GenTool estiver presente. |
| `[window] CursorLock` | `1` | Mantém o cursor dentro da janela do jogo enquanto ela está em primeiro plano. |

## Conectores

| DLL conector | Encaminha para DLL do sistema | Notas |
| --- | --- | --- |
| `dinput8.dll` | `DInput8.dll` (`DirectInput8Create`) | Padrão. Muito usado por loaders ASI; troque se houver conflito. |
| `winmm.dll` | `winmm.dll` (todos os exports nomeados) | Boa alternativa se `dinput8.dll` já estiver em uso. |

`fps-unlock.dll` é o único arquivo que instala hooks; os conectores apenas o
carregam e encaminham as chamadas para `System32`.

## Compatibilidade e problemas conhecidos

- Testado com o `Game.dat` da Steam (SHA256 `420FBA1D...83EA1`) e o
  `game.dat` da EA App (SHA256 `253FEBA0...C0221`), builds de 2025-02-20; suas
  seções `.text/.rdata/.data/.data1/.rsrc` são idênticas byte a byte. Outros
  executáveis não são suportados (o mod avisa no log e se desativa se faltarem
  assinaturas obrigatórias).
- Testado até 240 FPS de renderização (limite padrão 60) / 30.0 ticks lógicos
  por segundo com a velocidade de jogo padrão no mapa shell vanilla; ajuste
  Game Speed da escaramuça, campanha e desafio ainda precisam de testes visuais
  completos.
- Alguns efeitos de construção ainda podem mostrar passos ocasionais de 30 Hz
  ou detalhes visuais estranhos (animações de produção de unidades e algumas
  animações de construção de edifícios); o relógio de construção é interpolado
  e permanece visível a cada frame.
- O tremor de câmera mantém sua cadência vanilla de 30 Hz; a suavização de
  seguimento de câmera travada e alguns efeitos menores (fade do material
  secundário de furtividade, duração do texto cinematográfico de missão) ainda
  são efeitos por frame e terminam mais rápido que no vanilla em FPS altos.
- A opção `Save camera in replays` pode gravar mensagens extras de câmera em
  FPS altos.
- O multijogador é intencionalmente mantido vanilla (o override de altura de
  câmera só é aplicado em um jogador/escaramuça/replay; o restyle sem bordas e o
  bloqueio de cursor são apenas do cliente).
- **Zoom-out de câmera:** só a altura máxima de câmera e o alcance de desenho
  do terreno são sobrescritos (Camera Height estilo GenTool); não inclui
  pitch/rotação de câmera, velocidade de scroll ajustável, controles/observador
  de replays nem capturas de tela do GenTool. Valores muito altos de
  `MaxCameraHeight` com `DrawEntireTerrain=1` podem reduzir os FPS em mapas
  grandes; `0` desativa o override e `310` equivale ao zoom vanilla. A tela
  cheia sem bordas presume que a resolução do jogo coincide com a do desktop
  (caso contrário, a imagem é escalada).
- Apenas coexistência com o GenTool 8.9 (não suporte completo ao GenTool);
  outras versões do GenTool não foram testadas (se a sincronização do snapshot
  de integridade não for encontrada, o log avisa uma vez). Os presets de janela
  do GenTool ficam a cargo do GenTool quando seu `d3d8.dll` está presente.
- **Compatibilidade com mods:** testado com ShockWave (avaliado em 9.5–9.8/10
  nesse teste), mas o suporte ao ShockWave e a outros mods **não é garantido**;
  mods podem adicionar novas variáveis e assets. O foco é o Zero Hour vanilla.
- O vento nas árvores é suave, mas a queda, o afundamento e o empurrão lateral
  das árvores mantêm o passo vanilla de 30 Hz e podem parecer aos saltos em FPS
  altos.
- Código assistido por IA pode conter erros; veja [DISCLAIMER.md](DISCLAIMER.md).

## O que continua rodando a 30 Hz (lista de verificação)

Por design, a simulação e tudo ligado a ela mantêm a cadência original de
30 Hz (ou a velocidade de jogo escolhida). Se você vir algum destes itens aos
saltos em FPS altos, é esperado, não uma regressão:

- Lógica do jogo, armas, movimento, pathfinding, veterania, morte e
  decomposição (`SlowDeathBehavior`) e ajuste Game Speed da escaramuça.
- Simulação de partículas (explosões, fogo, fumaça, terra): simulada a 30 Hz e
  interpolada para renderização.
- Fades de decais do terreno/mundo e de drawables/tintes (incluindo decais de
  horda, nacionalismo/fanatismo, traje químico e prédios falsos).
- Queda, afundamento e empurrão lateral de árvores (o vento é suave).
- Frames, fade e duração da animação de subida de patente (a subida é suave e
  agora corresponde à velocidade vanilla).
- Contagem de frames de câmera roteirizada (zoom/pitch/rotação, escalada para
  tempo real).
- Texto flutuante de combate e piscar do cursor de texto.

O inventário técnico completo está em
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md) (em inglês).

## Compilação

Requisitos: Windows, Visual Studio 2022 Build Tools (x86), PowerShell.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Saídas:

- `bin\fps-unlock.dll` (núcleo)
- `bin\connectors\dinput8.dll`
- `bin\connectors\winmm.dll`

Instalação com o script (grava na pasta do jogo; confirmar com `-Yes`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8
# ou: -Connector winmm
```

`scripts\test.ps1` compila um host de 32 bits que carrega ambos os conectores e
verifica seus exports e a degradação segura do núcleo fora do `Game.dat`.

## Como funciona

- `GameEngine::update` é conectado por assinatura binária ao carregar o DLL
  (antes de outros mods inicializarem) e marca o ritmo de render com
  QueryPerformanceCounter; `GameLogic::update` segue a velocidade atual do
  jogo (30 Hz por padrão; Game Speed da escaramuça / limite FPS por script,
  limitado por `TargetFps`).
- `TheGameClient->UPDATE()` roda a cada frame para mouse, fantasma de colocação
  e arrasto de câmera; o movimento de câmera scriptado do `W3DView` usa o delta
  real do frame.
- `WW3D::Sync` recebe um relógio de animação baseado em QPC.
- Em cada draw, matrizes de objetos, posições em cache de objetos/drawables
  (usadas por barras de vida e ícones HUD) e campos de partículas são
  misturados temporariamente entre o tick anterior e o atual, e os valores
  reais são restaurados no final.
- UI/input/física contados por frame (transições de UI, UI em partida, teclado,
  física de veículos, recuo de armas) são limitados a ticks lógicos; os
  relógios de construção são reaplicados e interpolados a cada frame. O recuo
  é escalado por tempo real, as torretas são interpoladas entre ticks e o
  contador de piscar do cursor de texto avança só em ticks lógicos.
- O vento nas árvores é escalado pelo tempo real entre frames; queda,
  afundamento e empurrão lateral são congelados em frames intermediários para
  manter a cadência vanilla de 30 Hz.
- Atualizações de terreno rodam uma vez por tick lógico; o tempo das ondas e as
  velocidades de scroll/ajuste de câmera são compensados para o vanilla.
- A velocidade de subida da animação de promoção de patente é escalada para a
  taxa real de renderização (mantendo unidades/segundo vanilla), e o tremor de
  câmera repete nos frames intermediários o passo vanilla de 30 Hz de
  amortecimento/oscilação.
- O zoom-out de câmera sobrescreve em memória os campos de altura de câmera do
  `GlobalData` (`MaxCameraHeight`, `DrawEntireTerrain`) e espelha o novo limite
  na altura máxima em cache do `W3DView` atual, para que o zoom do próprio jogo
  (roda do mouse) respeite o novo limite; os valores são salvos e restaurados
  ao mudar o estado ativo e nunca são alterados em multijogador.
- Uma pequena thread procura a janela do jogo quando iniciado com `-win`:
  transforma-a em popup sem bordas do tamanho do monitor (pulada se o
  `d3d8.dll` do GenTool estiver presente) e prende o cursor à área cliente
  enquanto o jogo está em primeiro plano.
- Quando o `d3d8.dll` do GenTool é carregado, o núcleo localiza a verificação
  incremental de integridade do código do `Game.dat` e mantém os bytes do
  snapshot sincronizados com os pontos de hook patchados, para que a
  verificação periódica do GenTool passe.

Detalhes de offsets, assinaturas, armadilhas e receita de portabilidade em
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md) (em inglês).

## Contribuições

Pull requests são bem-vindos, especialmente para compatibilidade com mods e
casos de borda. O mod base prioriza Zero Hour vanilla; contribuições
específicas de mods devem ficar isoladas e não quebrar o vanilla nem alterar
arquivos de dados do jogo. Veja [CONTRIBUTING.md](CONTRIBUTING.md) (em inglês)
para as diretrizes.

## Apoio

Se este projeto for útil para você e quiser apoiar seu desenvolvimento:
https://ko-fi.com/jberr

## Créditos e licença

O código do projeto é publicado sob a licença MIT; veja [LICENSE](LICENSE).
`vendor/minhook` é o MinHook de Tsuda Kageyu (BSD-2-Clause, veja
`vendor/minhook/LICENSE.txt`). Command & Conquer e Generals são marcas da
Electronic Arts; este projeto não é afiliado nem endossado pela EA e não
inclui nem redistribui assets do jogo.
