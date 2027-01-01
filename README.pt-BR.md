# Generals Zero Hour FPS Unlock (ZH 60 FPS+)

**Idiomas:** [English](README.md) (principal) | [Español](README.es.md) | **Português (Brasil)**

> **Versão 1.0.2.** Este projeto foi desenvolvido com auxílio de
> inteligência artificial. É fornecido "como está", sem garantia de qualquer
> tipo, e você o utiliza por sua conta e risco. Faça backup dos seus saves
> antes de testar. Veja [DISCLAIMER.md](DISCLAIMER.md).

Mod para **Command & Conquer: Generals – Zero Hour** (Steam `Game.dat` /
EA App `game.dat`, build de 2025-02-20) que eleva a taxa de renderização (**60 FPS** por padrão, configurável até 1000 e testado até **240 FPS**), mantendo a
simulação na velocidade vanilla (o tick lógico original de **30 Hz** por
padrão; o ajuste de velocidade da escaramuça continua funcionando).

**Este é o desbloqueio de FPS para o Zero Hour original, com ou sem seus mods
favoritos.** É um mod baseado em DLL: mantém o `Game.dat` real, suas regras,
mapas e mods intactos.

![Antes/depois: vanilla 30 FPS vs Generals Zero Hour FPS Unlock a 240 FPS](https://raw.githubusercontent.com/jberr98/generals-zero-hour-fps-unlock/main/media/generals-zero-hour-fps-unlock-before-after.gif)

*Replay Easy: 30 FPS (esquerda) vs FPS Unlock a 240 FPS (direita). [Versão MP4](https://github.com/jberr98/generals-zero-hour-fps-unlock/blob/main/media/generals-zero-hour-fps-unlock-before-after.mp4).*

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
  estruturas, partículas (terra de explosões, fogo, fumaça), raios laser
  (extremos e espessura, incluindo o raio orbital do Canhão de Partículas),
  altura de construção de edifícios e relógios de construção. Os ícones HUD das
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
- **Telas de carregamento e multijogador:** o desbloqueio de FPS fica
  desativado; as telas de carregamento permanecem vanilla e o multijogador roda
  em velocidade vanilla (30 FPS em partidas multijogador padrão).
- **Objetivo de compatibilidade com mods**: busca compatibilidade completa
  com outros mods (não altera dados do jogo, usa assinaturas binárias,
  preserva o carregamento de plugins `.asi` e os conectores evitam conflitos
  de nomes de DLL), mas a compatibilidade completa não é garantida.
- **Núcleo + conectores**: um DLL núcleo (`fps-unlock.dll`) e conectores finos
  (`dinput8.dll`, `winmm.dll`) para escolher um nome de DLL que não conflite
  com outros mods na pasta do jogo.
- **Zoom-out de câmera** (`MaxCameraHeight`, padrão 450 contra 310 do vanilla)
  com desenho de todo o terreno, aplicado em memória em tempo de execução (sem
  alterar arquivos de dados do jogo). Funciona em um jogador, escaramuça e
  replays; fica desativado no multijogador.
- **Tela cheia sem bordas e bloqueio de cursor para `-win`**: posiciona a
  janela do jogo como janela sem bordas em tela cheia e mantém o mouse dentro
  da janela enquanto ela tem foco.

## Mods testados

- **ShockWave:** testado em escaramuça/combate; experiência avaliada em
  **10/10**, mesmo com alguns elementos a 30 Hz. Se notar algum problema menor
  notável que não esteja documentado, avise; a maioria são detalhes menores.
- **GenTool 8.9:** testado apenas em modo de coexistência (não é suporte
  completo ao GenTool). Seu `d3d8.dll` pode continuar na pasta do jogo: o
  núcleo mantém sua verificação periódica de integridade funcionando, e o
  restyle sem bordas é pulado enquanto o GenTool cuida do posicionamento da
  janela. Se o FPS parecer travado perto de 30, mantenha a janela do jogo em
  primeiro plano e aumente ou desative o FPS Limit do próprio GenTool no menu
  `Insert`. Outras versões do GenTool não foram testadas.
- **Outros mods:** patches e pull requests para compatibilidade com mods são
  bem-vindos (veja [CONTRIBUTING.md](CONTRIBUTING.md)). O suporte não é
  garantido: mods podem introduzir novas variáveis, assets, scripts e
  suposições do motor. O desenvolvimento e os testes são focados no **Zero Hour
  vanilla**; teste com o seu próprio conjunto de mods.

## Outras opções

Cada projeto tem suas prioridades e concessões. Dependendo do que você procura, estas opções podem encaixar melhor:

- **Multijogador online a 60 Hz — [Generals Online](https://www.generals.online/):** serviço online gratuito gerido pela comunidade, com launcher para Generals e Zero Hour. Também leva Zero Hour a altos FPS com implementação própria e adiciona multijogador a 60 Hz, matchmaking, lobbies, perfis, add-ons e mais. Se o seu foco principal é o multijogador, Generals Online é a melhor escolha.
- **Versão atualizada com balance extra e suporte nativo a altos FPS — [Zero Hour Reforged](https://zerohour.gg/):** versão reconstruída para quem prefere atualizações contínuas, ajustes adicionais de balanceamento e suporte nativo a 60 FPS ou mais.

Este mod mantém um foco deliberadamente restrito: instalação mínima de dois arquivos (`fps-unlock.dll` + um conector), sem launcher nem conta, dados do jogo intactos e compatibilidade com o Zero Hour original e mods clássicos. A compatibilidade com mods pode variar entre projetos, então se a sua prioridade é manter sua configuração de mods clássicos, este mod foi feito para isso.

## Instalação

Baixe o ZIP da release. Ele extrai para uma única pasta chamada
`generals-zero-hour-fps-unlock` com uma estrutura simples:

```text
generals-zero-hour-fps-unlock/
  INSTALL.txt
  fps-unlock.dll
  fps-unlock.ini.example
  connectors/   (dinput8.dll, winmm.dll)
  docs/         (README em vários idiomas, licença, notas)
```

1. Feche o jogo e extraia o ZIP onde quiser.
2. Copie `fps-unlock.dll` (núcleo, obrigatório) e **um** conector de
   `connectors/` para a pasta do jogo, ao lado de `Game.dat` / `Generals.exe`:
   - `connectors\dinput8.dll` — conector padrão (encaminha `DirectInput8Create`).
   - `connectors\winmm.dll` — conector alternativo (encaminha todos os exports
     do WinMM). Use se outro mod já incluir seu próprio `dinput8.dll`.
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
- **Multijogador:** o desbloqueio de FPS, a interpolação e o ritmo QPC ficam
  desativados, então o jogo usa o ritmo vanilla (30 FPS em partidas multijogador
  padrão) e o zoom-out de câmera é restaurado/não é aplicado. O modo sem bordas
  de `-win` e o bloqueio de cursor são recursos de janela do cliente e continuam
  ativos no multijogador.
- **Zoom-out de câmera:** só a altura máxima de câmera e o alcance de desenho
  do terreno são sobrescritos; outras opções de câmera e recursos de
  replay/observador/capturas de tela não estão incluídos. Valores muito altos de
  `MaxCameraHeight` com `DrawEntireTerrain=1` podem reduzir os FPS em mapas
  grandes; `0` desativa o override e `310` equivale ao zoom vanilla. A tela
  cheia sem bordas presume que a resolução do jogo coincide com a do desktop
  (caso contrário, a imagem é escalada).
- **Compatibilidade com mods:** testado com ShockWave (experiência avaliada em
  10/10) e GenTool 8.9 (apenas modo de coexistência); o suporte a eles e a
  outros mods **não é garantido**; mods podem adicionar novas variáveis e
  assets. O foco é o Zero Hour vanilla.
- O vento nas árvores é suave, mas a queda, o afundamento e o empurrão lateral
  das árvores mantêm o passo vanilla de 30 Hz e podem parecer aos saltos em FPS
  altos.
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

Instalação com o script (grava na pasta do jogo; confirmar com `-Yes`
e informar a pasta do jogo com `-GameDir`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8 -GameDir "C:\Steam\steamapps\common\Command & Conquer Generals - Zero Hour"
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
- Quando o `d3d8.dll` do GenTool é carregado, o núcleo mantém o snapshot de
  integridade do código do `Game.dat` sincronizado com os pontos de hook
  patchados, para que a verificação periódica do GenTool passe.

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
