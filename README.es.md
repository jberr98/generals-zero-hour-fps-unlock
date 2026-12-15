# Desbloqueo de FPS para C&C Generals: Zero Hour (ZH 60 FPS+)

**Idiomas:** [English](README.md) (principal) | **Español** | [Português (Brasil)](README.pt-BR.md)

> **Versión beta (v0.1.6-beta).** Este proyecto fue desarrollado con ayuda de
> inteligencia artificial. Se entrega "tal cual", sin garantía de ningún tipo,
> y lo usas bajo tu propio riesgo. Haz una copia de seguridad de tus partidas
> antes de probarlo. Consulta [DISCLAIMER.md](DISCLAIMER.md).

Mod para **Command & Conquer: Generals - Zero Hour** (Steam `Game.dat` /
EA App `game.dat`, build del 2025-02-20) que eleva la tasa de renderizado hasta **240 FPS** manteniendo
la simulación a velocidad vanilla (el tick lógico original de **30 Hz** por
defecto; el ajuste de velocidad de la escaramuza sigue funcionando).

**Este es el desbloqueo de FPS para el Zero Hour original, con o sin tus mods
favoritos, no un juego de reemplazo.** A diferencia de *Zero Hour Reforged*
(zerohour.gg), un fork separado de 64 bits con sus propias reglas, modos y
servidor que no soporta mods clásicos, este proyecto conserva el `Game.dat`
real, sus reglas, mapas y mods intactos.

## Características

- **Renderizado hasta 240 FPS** (configurable) sin acelerar la simulación más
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
  estructuras, partículas (tierra de explosiones, fuego, humo), altura de
  construcción de edificios y relojes de construcción. Los iconos HUD de las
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
- **Pantallas de carga y multijugador** quedan intactos (100% vanilla).
- **Objetivo de compatibilidad con mods**: apunta a compatibilidad completa
  con otros mods (no modifica datos del juego, usa firmas binarias, conserva
  la carga de plugins `.asi` y los conectores evitan conflictos de nombres de
  DLL), aunque no está garantizada con todos los mods.
- **Núcleo + conectores**: un DLL núcleo (`fps-unlock.dll`) y conectores finos
  (`dinput8.dll`, `winmm.dll`) para elegir un nombre de DLL que no choque con
  otros mods en la carpeta del juego.
- **Funciona junto a GenTool 8.9**: el núcleo sincroniza la instantánea de
  integridad de código de GenTool para que su comprobación periódica, su
  overlay/menú y su contador de FPS sigan funcionando con el desbloqueo activo.

## Compatibilidad con GenTool

**GenTool 8.9 es compatible** junto con este mod (su proxy `d3d8.dll` se queda
en la carpeta del juego). GenTool verifica periódicamente la imagen de código
de `Game.dat` contra una instantánea codificada y pone la pantalla en negro si
detecta código modificado; `fps-unlock.dll` localiza esa comprobación y
mantiene la instantánea sincronizada con sus propios hooks, de modo que el
verificador, el overlay/menú (`Insert`) de GenTool y este mod conviven.
Verificado en el mapa shell vanilla con `-win`: el menú de GenTool se abre y
se dibuja correctamente, el overlay de FPS de Steam muestra 240 FPS en menús y
~125–170 FPS en el mapa shell a 4K, la lógica se mantiene en 30.0 ticks/s y la
pantalla sigue visible tras varios ciclos de comprobación de GenTool (sin
pantallas negras).

Si el juego parece quedarse a ~30 FPS con GenTool, comprueba que la ventana del
juego (en modo ventana) esté en primer plano (GenTool limita a ~30 FPS una
ventana en segundo plano) y/o sube o desactiva el FPS Limit propio de GenTool
en su menú (`Insert`) (es un límite, no un acelerador). Otras versiones de
GenTool no están probadas; la sincronización de la instantánea se localiza por
escaneo y el log avisa si no se encuentra.

## Mods (ShockWave y otros)

- El mod se **probó con ShockWave** (escaramuza/combate): el juego corrió con
  fluidez y la jugabilidad se valoró en **9.5–9.8/10** en esa prueba. El núcleo
  procura no tocar los datos ni la lógica del juego para que los mods clásicos
  sigan funcionando.
- **NO se garantiza soporte para ShockWave ni para ningún otro mod.** Los mods
  pueden introducir nuevas variables, assets, scripts y suposiciones del motor,
  y algunos detalles visuales propios de cada mod quedan fuera de alcance. El
  desarrollo y las pruebas se centran en **Zero Hour vanilla**; los problemas
  específicos de mods no se investigan a fondo. Prueba con tu propio conjunto
  de mods.
- **Nota sobre ShockWave:** algunos decales circulares en el suelo de unidades
  personalizadas mostraron una alternancia/fusión muy rápida en la prueba con
  ShockWave. El estado y desvanecido de los decales del motor corren una vez
  por tick lógico (no por frame renderizado), así que parece comportamiento o
  assets propios del mod y no se está persiguiendo para la beta.

## Instalación

Descarga el ZIP de la release (incluye el núcleo, ambos conectores, el INI de
ejemplo, `INSTALL.txt` y la documentación):

1. Cierra el juego y extrae el ZIP donde quieras.
2. Copia `fps-unlock.dll` (núcleo, obligatorio) y **un** conector a la carpeta
   del juego, junto a `Game.dat` / `Generals.exe`:
   - `dinput8.dll` — conector por defecto (reenvía `DirectInput8Create`).
   - `winmm.dll` — conector alternativo (reenvía todos los exports de WinMM).
     Úsalo si otro mod ya incluye su propio `dinput8.dll`.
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
loop: 240.0 updates/s, 30.0 logic ticks/s, 240.0 draws/s, active=1, animMs=..., paused=0, interp=..., parts=..., rate=240.0
```

El objetivo es **240 FPS de renderizado**. Con la velocidad de juego por
defecto (30) los ticks lógicos deben mantenerse en **30.0/s**; si el ajuste
Game Speed de la escaramuza se pone en otro valor (15-60), los ticks lógicos
siguen esa tasa (p. ej. 59 ticks/s a 59) y las animaciones/efectos escalan
igual que en vanilla. En el mapa shell a 4K los FPS pueden bajar algo según la
escena y las partículas. Si el log muestra `note: update rate ... is below
TargetFps=240; another limiter is active`, revisa si hay otro limitador
(GenTool, vsync, límite del driver).

## Configuración (`fps-unlock.ini`)

| Clave | Defecto | Descripción |
| --- | --- | --- |
| `TargetFps` | `240` | Límite de renderizado (medido con QueryPerformanceCounter). |
| `LogicHz` | `30` | Tasa lógica de reserva si el juego no informa una; el ajuste Game Speed de la escaramuza / scripts la controlan en modo activo. |
| `DecoupleLogic` | `1` | Desacopla lógica del renderizado. |
| `AnimationClock` | `1` | Reloj en tiempo real para animaciones W3D. |
| `UnlockDraw` | `1` | Salta el limitador interno de dibujo y activa interpolación. |

## Conectores

| DLL conector | Reenvía a DLL del sistema | Notas |
| --- | --- | --- |
| `dinput8.dll` | `DInput8.dll` (`DirectInput8Create`) | Por defecto. Muy usado por cargadores ASI; cambia si hay conflicto. |
| `winmm.dll` | `winmm.dll` (todos los exports con nombre) | Buena alternativa si `dinput8.dll` ya está ocupado. |

`fps-unlock.dll` es el único archivo que instala hooks; los conectores solo lo
cargan y reenvían las llamadas a `System32`.

## Compatibilidad y problemas conocidos (beta)

- Probado con el `Game.dat` de Steam (SHA256 `420FBA1D...83EA1`) y el
  `game.dat` de EA App (SHA256 `253FEBA0...C0221`), builds del 2025-02-20; sus
  secciones `.text/.rdata/.data/.data1/.rsrc` son idénticas byte a byte. Otras
  ejecutables no están soportadas (el mod avisa en el log y se desactiva si
  faltan firmas requeridas).
- Probado hasta 240 FPS de renderizado / 30.0 ticks lógicos por segundo con la
  velocidad de juego por defecto en el mapa shell vanilla; el ajuste Game Speed
  de escaramuza, campaña y desafío aún necesitan pruebas visuales completas.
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
- El multijugador queda intencionalmente en vanilla.
- GenTool 8.9 es compatible; otras versiones de GenTool no están probadas (si
  no se localiza la sincronización de la instantánea de integridad, el log
  avisa una vez).
- **Compatibilidad con mods:** probado con ShockWave (valorado 9.5–9.8/10 en esa
  prueba), pero el soporte para ShockWave y otros mods **no está garantizado**;
  los mods pueden añadir nuevas variables y assets. El foco es Zero Hour
  vanilla.
- El viento de los árboles es suave, pero la caída, el hundimiento y el empuje
  lateral de los árboles mantienen el paso vanilla de 30 Hz y pueden verse a
  saltos con FPS altos.
- El código asistido por IA puede contener errores; ver
  [DISCLAIMER.md](DISCLAIMER.md).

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

Instalación con el script (escribe en la carpeta del juego; confirmar con `-Yes`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1 -Yes -Connector dinput8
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
- Cuando se carga el `d3d8.dll` de GenTool, el núcleo localiza su comprobación
  incremental de integridad del código de `Game.dat` y mantiene los bytes de su
  instantánea sincronizados con los puntos de hook parcheados, para que la
  verificación periódica de GenTool pase.

Detalles de offsets, firmas, trampas y receta de portado en
[`docs/REVERSE_ENGINEERING.md`](docs/REVERSE_ENGINEERING.md) (en inglés).

## Créditos y licencia

El código del proyecto se publica bajo licencia MIT; ver [LICENSE](LICENSE).
`vendor/minhook` es MinHook de Tsuda Kageyu (BSD-2-Clause, ver
`vendor/minhook/LICENSE.txt`). Command & Conquer y Generals son marcas de
Electronic Arts; este proyecto no está afiliado ni respaldado por EA y no
incluye ni redistribuye assets del juego.
