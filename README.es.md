# Generals Zero Hour FPS Unlock (ZH 60 FPS+)

**Idiomas:** [English](README.md) (principal) | **Español** | [Português (Brasil)](README.pt-BR.md)

> **Versión 1.0.2.** Este proyecto fue desarrollado con ayuda de
> inteligencia artificial. Se entrega "tal cual", sin garantía de ningún tipo,
> y lo usas bajo tu propio riesgo. Haz una copia de seguridad de tus partidas
> antes de probarlo. Consulta [DISCLAIMER.md](DISCLAIMER.md).

Mod para **Command & Conquer: Generals - Zero Hour** (Steam `Game.dat` /
EA App `game.dat`, build del 2025-02-20) que eleva la tasa de renderizado (**60 FPS** por defecto, configurable hasta 1000 y probado hasta **240 FPS**) manteniendo
la simulación a velocidad vanilla (el tick lógico original de **30 Hz** por
defecto; el ajuste de velocidad de la escaramuza sigue funcionando).

**Este es el desbloqueo de FPS para el Zero Hour original, con o sin tus mods
favoritos.** Es un mod basado en DLL: conserva el `Game.dat` real, sus reglas,
mapas y mods intactos.

![Antes/después: vanilla 30 FPS vs Generals Zero Hour FPS Unlock a 240 FPS](https://raw.githubusercontent.com/jberr98/generals-zero-hour-fps-unlock/main/media/generals-zero-hour-fps-unlock-before-after.gif)

*Replay Easy: 30 FPS (izquierda) vs FPS Unlock a 240 FPS (derecha). [Versión MP4](https://github.com/jberr98/generals-zero-hour-fps-unlock/blob/main/media/generals-zero-hour-fps-unlock-before-after.mp4).*

## Características

- **Límite de renderizado configurable (60 FPS por defecto, probado hasta 240 FPS)** sin acelerar la simulación más
  allá del ajuste de velocidad del propio juego.
- **La lógica sigue la velocidad del juego** (30 Hz por defecto: ritmo vanilla
  determinista; el ajuste Game Speed de la escaramuza y los cambios de FPS por
  script funcionan y escalan lógica, animaciones y efectos como en vanilla,
  limitados por `TargetFps` para "sin límite").
- **Reloj de animación W3D en tiempo real**: las animaciones corren a la tasa
  de renderizado en vez de dar saltos a 30 Hz.
- **Retroceso de armas y giro de torretas suaves** (retroceso escalado por
  tiempo real e interpolación del ángulo de torreta entre ticks lógicos).
- **Interpolación entre ticks lógicos** para transformaciones de unidades y
  estructuras, partículas (tierra de explosiones, fuego, humo), rayos láser
  (extremos y grosor, incluido el rayo orbital del Cañón de Partículas), altura
  de construcción de edificios y relojes de construcción. Los iconos HUD de las
  unidades (barra de vida, veteranía, leyendas, pips de munición/contenido,
  porcentaje de construcción) siguen la posición suavizada de la unidad en vez
  de dar saltos a 30 Hz cuando se mueven rápido.
- **Visuales controlados por ratón** (scroll de cámara, fantasma de colocación
  de edificios, arrastre/rotación) actualizados cada frame, con velocidad de
  scroll compensada a la vanilla.
- **Tiempos vanilla** para menús, UI en partida, auto-repetición de teclado,
  física de carrocería de vehículos, retroceso de armas, sacudida de cámara,
  subida del símbolo de ascenso de rango, viento, caída y hundimiento de
  árboles, parpadeo del cursor de texto y olas de la costa.
- **Pantallas de carga y multijugador:** el desbloqueo de FPS está desactivado;
  las pantallas de carga quedan en vanilla y el multijugador corre a velocidad
  vanilla (30 FPS en partidas multijugador estándar).
- **Objetivo de compatibilidad con mods**: apunta a compatibilidad completa
  con otros mods (no modifica datos del juego, usa firmas binarias, conserva
  la carga de plugins `.asi` y los conectores evitan conflictos de nombres de
  DLL), aunque no está garantizada con todos los mods.
- **Núcleo + conectores**: un DLL núcleo (`fps-unlock.dll`) y conectores finos
  (`dinput8.dll`, `winmm.dll`) para elegir un nombre de DLL que no choque con
  otros mods en la carpeta del juego.
- **Zoom-out de cámara** (`MaxCameraHeight`, por defecto 450 frente a 310 de
  vanilla) con dibujado de todo el terreno, aplicado en memoria en tiempo de
  ejecución (sin modificar archivos de datos del juego). Funciona en un
  jugador, escaramuza y replays; se desactiva en multijugador.
- **Pantalla completa sin bordes y bloqueo de cursor para `-win`**: coloca la
  ventana del juego como ventana sin bordes a pantalla completa y mantiene el
  ratón dentro de la ventana mientras tiene el foco.

## Mods probados

- **ShockWave:** probado en escaramuza/combate; experiencia valorada en
  **10/10**, incluso con algunos elementos a 30 Hz. Si notas algún
  inconveniente menor notable que no esté documentado, avísanos; la mayoría son
  detalles menores.
- **GenTool 8.9:** probado solo en modo convivencia (no es soporte completo de
  GenTool). Su `d3d8.dll` puede quedarse en la carpeta del juego: el núcleo
  mantiene su comprobación periódica de integridad, y el restyling sin bordes
  se omite mientras GenTool gestiona la posición de la ventana. Si los FPS
  parecen quedarse cerca de 30, mantén la ventana del juego en primer plano y
  sube o desactiva el FPS Limit propio de GenTool en su menú `Insert`. Otras
  versiones de GenTool no están probadas.
- **Otros mods:** se aceptan parches y pull requests para compatibilidad con
  mods (ver [CONTRIBUTING.md](CONTRIBUTING.md)). El soporte no está garantizado:
  los mods pueden introducir nuevas variables, assets, scripts y suposiciones
  del motor. El desarrollo y las pruebas se centran en **Zero Hour vanilla**;
  prueba con tu propio conjunto de mods.

## Otras opciones

Cada proyecto tiene sus prioridades y concesiones. Según lo que busques, estas opciones pueden encajar mejor:

- **Multijugador online a 60 Hz — [Generals Online](https://www.generals.online/):** servicio online gratuito gestionado por la comunidad, con launcher para Generals y Zero Hour. También lleva Zero Hour a altos FPS con su propia implementación y añade multijugador a 60 Hz, matchmaking, lobbies, perfiles, add-ons y más. Si tu objetivo principal es el multijugador, Generals Online es la mejor opción.
- **Versión actualizada con balance extra y soporte nativo de altos FPS — [Zero Hour Reforged](https://zerohour.gg/):** versión reconstruida para quienes prefieren actualizaciones continuas, cambios de balance adicionales y soporte nativo de 60 FPS o más.

Este mod mantiene un enfoque deliberadamente acotado: instalación mínima de dos archivos (`fps-unlock.dll` + un conector), sin launcher ni cuenta, datos del juego intactos y compatibilidad con el Zero Hour original y los mods clásicos. La compatibilidad con mods puede variar entre proyectos, así que si tu prioridad es conservar tu configuración de mods clásicos, este mod está pensado para eso.

## Instalación

Descarga el ZIP de la release. Se extrae en una sola carpeta llamada
`generals-zero-hour-fps-unlock` con una estructura simple:

```text
generals-zero-hour-fps-unlock/
  INSTALL.txt
  fps-unlock.dll
  fps-unlock.ini.example
  connectors/   (dinput8.dll, winmm.dll)
  docs/         (README en varios idiomas, licencia, notas)
```

1. Cierra el juego y extrae el ZIP donde quieras.
2. Copia `fps-unlock.dll` (núcleo, obligatorio) y **un** conector de
   `connectors/` a la carpeta del juego, junto a `Game.dat` / `Generals.exe`:
   - `connectors\dinput8.dll` — conector por defecto (reenvía `DirectInput8Create`).
   - `connectors\winmm.dll` — conector alternativo (reenvía todos los exports de
     WinMM). Úsalo si otro mod ya incluye su propio `dinput8.dll`.
3. Opcional: copia `fps-unlock.ini.example` como `fps-unlock.ini` en la misma
   carpeta y edítalo.
4. Inicia el juego normalmente.

Las instrucciones rápidas también están en [`INSTALL.txt`](INSTALL.txt)
(inglés, español y portugués).

Solo hace falta un conector. Pueden coexistir, pero ambos cargan el mismo
núcleo. Para desinstalar, borra `fps-unlock.dll` y el DLL conector de la carpeta
del juego. Los plugins `.asi` existentes en la carpeta del juego se siguen
cargando desde el núcleo.

El log se escribe en `fps-unlock.log` junto al núcleo (o en `%TEMP%` si la
carpeta del juego es de solo lectura).

### Log esperado (modo activo)

```text
fps-unlock core loaded: exe=...\Game.dat pid=...
Game.dat build: Steam 2025-02-20 (supported)
hook GameEngine::update @ ...
...
hook: installed
init complete
active=1 (gameMode=..., loading=0 network=no)
gameSpeed: engineFps=30
loop: 60.0 updates/s, 30.0 logic ticks/s, 60.0 draws/s, active=1, animMs=..., paused=0, interp=..., parts=..., rate=60.0
```

El objetivo por defecto es **60 FPS de renderizado** (`TargetFps`, configurable; probado hasta 240). Con la velocidad de juego por
defecto (30) los ticks lógicos deben mantenerse en **30.0/s**; si el ajuste
Game Speed de la escaramuza se pone en otro valor (15-60), los ticks lógicos
siguen esa tasa (p. ej. 59 ticks/s a 59) y las animaciones/efectos escalan
igual que en vanilla. En el mapa shell a 4K los FPS pueden bajar algo según la
escena y las partículas. Si el log muestra `note: update rate ... is below
TargetFps=60; another limiter is active`, revisa si hay otro limitador
(vsync, límite del driver u otro overlay).

## Configuración (`fps-unlock.ini`)

| Sección / Clave | Defecto | Descripción |
| --- | --- | --- |
| `[fps] TargetFps` | `60` | Límite de renderizado (medido con QueryPerformanceCounter; súbelo si quieres, probado hasta 240). |
| `[fps] LogicHz` | `30` | Tasa lógica de reserva si el juego no informa una; el ajuste Game Speed de la escaramuza / scripts la controlan en modo activo. |
| `[fps] DecoupleLogic` | `1` | Desacopla lógica del renderizado. |
| `[fps] AnimationClock` | `1` | Reloj en tiempo real para animaciones W3D. |
| `[fps] UnlockDraw` | `1` | Salta el limitador interno de dibujo y activa interpolación. |
| `[camera] MaxCameraHeight` | `450` | Altura máxima de cámara para alejar el zoom (vanilla `310`). `0` desactiva el override de cámara. Solo un jugador/escaramuza/replays. |
| `[camera] DrawEntireTerrain` | `1` | Dibuja todo el terreno mientras el zoom está alejado (evita zonas sin renderizar; puede costar algunos FPS en mapas grandes). |
| `[window] Borderless` | `1` | Con `-win`, convierte la ventana del juego en pantalla completa sin bordes. Se omite automáticamente si está presente el `d3d8.dll` de GenTool. |
| `[window] CursorLock` | `1` | Mantiene el cursor dentro de la ventana del juego mientras está en primer plano. |

## Conectores

| DLL conector | Reenvía a DLL del sistema | Notas |
| --- | --- | --- |
| `dinput8.dll` | `DInput8.dll` (`DirectInput8Create`) | Por defecto. Muy usado por cargadores ASI; cambia si hay conflicto. |
| `winmm.dll` | `winmm.dll` (todos los exports con nombre) | Buena alternativa si `dinput8.dll` ya está ocupado. |

`fps-unlock.dll` es el único archivo que instala hooks; los conectores solo lo
cargan y reenvían las llamadas a `System32`.

## Compatibilidad y problemas conocidos

- Probado con el `Game.dat` de Steam (SHA256 `420FBA1D...83EA1`) y el
  `game.dat` de EA App (SHA256 `253FEBA0...C0221`), builds del 2025-02-20; sus
  secciones `.text/.rdata/.data/.data1/.rsrc` son idénticas byte a byte. Otras
  ejecutables no están soportadas (el mod avisa en el log y se desactiva si
  faltan firmas requeridas).
- Probado hasta 240 FPS de renderizado (límite por defecto 60) / 30.0 ticks
  lógicos por segundo con la velocidad de juego por defecto en el mapa shell
  vanilla; el ajuste Game Speed de escaramuza, campaña y desafío aún necesitan
  pruebas visuales completas.
- Algunos efectos de construcción aún pueden mostrar saltos ocasionales a
  30 Hz o detalles visuales raros (animaciones de producción de unidades y
  algunas animaciones de construcción de edificios); el reloj de construcción
  está interpolado y se mantiene visible cada frame.
- La sacudida de cámara conserva su cadencia vanilla de 30 Hz; el suavizado de
  seguimiento de cámara bloqueada y unos pocos efectos menores (fundido del
  material secundario de sigilo, duración del texto cinemático de misión)
  siguen siendo efectos por frame y terminan antes que en vanilla a FPS altos.
- La opción `Save camera in replays` puede grabar mensajes extra de cámara a
  altos FPS.
- **Multijugador:** el desbloqueo de FPS, la interpolación y el ritmo QPC están
  desactivados, así que el juego usa su ritmo vanilla (30 FPS en partidas
  multijugador estándar) y el zoom-out de cámara se restaura/no se aplica. El
  modo sin bordes de `-win` y el bloqueo de cursor son funciones de ventana del
  cliente y sí siguen activos en multijugador.
- **Zoom-out de cámara:** solo se sobrescriben la altura máxima de cámara y el
  rango de dibujado del terreno; no se incluyen otras opciones de cámara ni
  controles/observador de replays o capturas de pantalla. Valores muy altos de
  `MaxCameraHeight` con `DrawEntireTerrain=1` pueden bajar los FPS en mapas
  grandes; `0` desactiva el override y `310` equivale al rango de zoom vanilla.
  La pantalla completa sin bordes asume que la resolución del juego coincide con
  la del escritorio (si no, la imagen se escala).
- **Compatibilidad con mods:** probado con ShockWave (experiencia valorada
  10/10) y GenTool 8.9 (solo modo convivencia); el soporte para ellos y otros
  mods **no está garantizado**; los mods pueden añadir nuevas variables y
  assets. El foco es Zero Hour vanilla.
- El viento de los árboles es suave, pero la caída, el hundimiento y el empuje
  lateral de los árboles mantienen el paso vanilla de 30 Hz y pueden verse a
  saltos con FPS altos.
## Qué sigue corriendo a 30 Hz (lista de comprobación)

Por diseño, la simulación y todo lo ligado a ella conservan la cadencia
original de 30 Hz (o la velocidad de juego elegida). Si ves alguno de estos
elementos a saltos con FPS altos es lo esperado, no una regresión:

- Lógica del juego, armas, movimiento, pathfinding, veteranía, muerte y
  descomposición (`SlowDeathBehavior`) y ajuste Game Speed de escaramuza.
- Simulación de partículas (explosiones, fuego, humo, tierra): se simula a
  30 Hz y se interpola para renderizar.
- Desvanecidos de decales del terreno/mundo y de drawables/tintes (incluidos
  decales de horda, nacionalismo/fanatismo, traje químico y edificios falsos).
- Caída, hundimiento y empuje lateral de árboles (el viento sí es suave).
- Frames, fundido y duración de la animación de ascenso de rango (la subida es
  suave y ahora coincide con la velocidad vanilla).
- Conteo de frames de cámara scriptada (zoom/pitch/rotación, escalado a tiempo
  real).
- Texto flotante de combate y parpadeo del cursor de texto.

El inventario técnico completo está en
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md) (en inglés).

## Compilación

Requisitos: Windows, Visual Studio 2022 Build Tools (x86), PowerShell.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Salidas:

- `bin\fps-unlock.dll` (núcleo)
- `bin\connectors\dinput8.dll`
- `bin\connectors\winmm.dll`

Instalación con el script (escribe en la carpeta del juego; confirmar con `-Yes`
e indicar la carpeta del juego con `-GameDir`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8 -GameDir "C:\Steam\steamapps\common\Command & Conquer Generals - Zero Hour"
# o: -Connector winmm
```

`scripts\test.ps1` compila un host de 32 bits que carga ambos conectores y
comprueba sus exports y la degradación segura del núcleo fuera de `Game.dat`.

## Cómo funciona

- `GameEngine::update` se engancha por firma binaria al cargar el DLL (antes de
  que inicialicen otros mods) y marca el ritmo de render con
  QueryPerformanceCounter; `GameLogic::update` sigue la velocidad actual del
  juego (30 Hz por defecto; Game Speed de escaramuza / límite FPS por script,
  limitado por `TargetFps`).
- `TheGameClient->UPDATE()` corre cada frame para ratón, fantasma de colocación
  y arrastre de cámara; el movimiento de cámara scriptado de `W3DView` usa el
  delta real del frame.
- `WW3D::Sync` recibe un reloj de animación basado en QPC.
- En cada draw se mezclan temporalmente matrices de objetos, posiciones
  cacheadas de objetos/drawables (usadas por barras de vida e iconos HUD) y
  campos de partículas entre el tick anterior y el actual, y se restauran los
  valores reales al terminar.
- La UI/input/física contados por frame (transiciones de UI, UI en partida,
  teclado, física de vehículos, retroceso de armas) se limitan a ticks lógicos;
  los relojes de construcción se reaplican e interpolan cada frame. El
  retroceso se escala por tiempo real, las torretas se interpolan entre ticks y
  el contador de parpadeo del cursor de texto avanza solo en ticks lógicos.
- El viento de los árboles se escala con el tiempo real entre frames; la caída,
  el hundimiento y el empuje lateral se congelan en frames intermedios para
  conservar el ritmo vanilla de 30 Hz.
- Las actualizaciones de terreno corren una vez por tick lógico; el tiempo de
  olas y las velocidades de scroll/ajuste de cámara se compensan a vanilla.
- La velocidad de subida de la animación de ascenso de rango se escala a la
  tasa real de renderizado (manteniendo unidades/segundo vanilla), y la
  sacudida de cámara repite en frames intermedios el paso vanilla de 30 Hz de
  amortiguación/oscilación.
- El zoom-out de cámara sobrescribe en memoria los campos de altura de cámara
  de `GlobalData` (`MaxCameraHeight`, `DrawEntireTerrain`) y refleja el nuevo
  límite en la altura máxima cacheada del `W3DView` actual, para que el zoom
  propio del juego (rueda del ratón) respete el nuevo límite; los valores se
  guardan y restauran al cambiar el estado activo y nunca se tocan en
  multijugador.
- Un hilo pequeño busca la ventana del juego cuando se lanza con `-win`: la
  convierte en popup sin bordes del tamaño del monitor (salvo que esté presente
  el `d3d8.dll` de GenTool) y confina el cursor al área cliente mientras el
  juego está en primer plano.
- Cuando se carga el `d3d8.dll` de GenTool, el núcleo mantiene su instantánea de
  integridad del código de `Game.dat` sincronizada con los puntos de hook
  parcheados, para que la verificación periódica de GenTool pase.

Detalles de offsets, firmas, trampas y receta de portado en
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md) (en inglés).

## Contribuciones

Se agradecen los pull requests, especialmente para compatibilidad con mods y
casos límite. El mod base prioriza Zero Hour vanilla; las contribuciones
específicas de mods deben quedar aisladas y no romper vanilla ni modificar
archivos de datos del juego. Consulta [CONTRIBUTING.md](CONTRIBUTING.md) (en
inglés) para las pautas.

## Apoyo

Si este proyecto te resulta útil y quieres apoyar su desarrollo:
https://ko-fi.com/jberr

## Créditos y licencia

El código del proyecto se publica bajo licencia MIT; ver [LICENSE](LICENSE).
`vendor/minhook` es MinHook de Tsuda Kageyu (BSD-2-Clause, ver
`vendor/minhook/LICENSE.txt`). Command & Conquer y Generals son marcas de
Electronic Arts; este proyecto no está afiliado ni respaldado por EA y no
incluye ni redistribuye assets del juego.
