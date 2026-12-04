# Registro de cambios del TFM

Registro de trabajo del TFM sobre este repositorio: qué se ha cambiado, por qué y cómo se ha comprobado. Sirve de base para redactar la memoria en Overleaf.

- **Este fichero:** el porqué de cada cambio, la verificación y el capítulo de la memoria al que afecta.
- **Readmes de cada ejemplo:** qué hace el código y cómo se usa (en inglés).
- **`releases.md`:** versiones publicadas de la librería.

### Cómo se actualiza

- Cada bloque de trabajo terminado añade una entrada al principio del **Registro**, con fecha, rama y commits.
- Cada entrada sigue la misma plantilla: **Qué**, **Por qué**, **Verificación**, **Commits** y **Memoria** (capítulo afectado).
- El **Estado actual** se reescribe cuando cambia algo de lo que describe; el registro no se reescribe, solo se añade.
- Los **Pendientes** son internos: no pasan a la memoria.

Plantilla:

```markdown
### AAAA-MM-DD · Título corto
Rama: `...` · Commits: `abc1234`, `def5678`
**Qué.** ...
**Por qué.** ...
**Verificación.** ...
**Memoria.** Capítulo N (sección ...). Hecho / pendiente de redactar.
```

---

## Estado actual

*Actualizado: 2026-11-24 · rama `clasificador-estados`*

**Firmware (ejemplo *Chain token passing*).** Estado congelado desde el 2026-11-19 y documentado en el capítulo 3 de la memoria.

- Testigo en cadena con mensajes *unicast*, reintentos y tiempos de espera. Todos los mensajes se envían con su longitud real.
- Informe `DATA_REPORT_MODEL` (tipo 17): un bloque por nodo, en el orden del tren, con su hijo, su nieto y `acc_x`/`acc_y`. Ocupa 50 B con 5 dispositivos y caben hasta 8. El tipo de informe viaja con el `TOKEN_HANDOFF`.
- El coordinador analiza la composición del tren (EQUAL / MISSING / NEW_DEVICES / REORDERED, ventana de 30 ciclos).
- Referencias por pareja de dispositivos: mediana provisional desde 3 medidas y fija a las 30; `unseen_cycles` con tope de 10.
- 25 entradas del modelo calculadas en el coordinador, idénticas a las de Python (diferencia máxima 3·10⁻⁵).
- Salidas configurables: `READABLE_OUTPUT`, `COMPOSITION_OUTPUT`, `RAW_DATA_OUTPUT`, `FEATURES_OUTPUT` y `AI_DEPLOYMENT`. Este último está desactivado hasta reentrenar el modelo con las 25 entradas.

**Procesado de datos (`extras/AI Integration/`).** Los registros de ensayos (`ensayos_placas.json`, `ensayos_simulador.json`) están junto a los scripts y se suben a Git; los datos, no. Formato en crudo común al simulador y a las placas (27 columnas). En los dos, las distancias son medidas directas de cada pareja (hijo y nieto); el simulador marca además los ciclos con un nodo sin responder (`node_unresponsive`). Cálculo de las 25 entradas con la misma calibración que el coordinador. `grabador_serie.py` graba las placas.

**Hardware.** ESP32 UWB de MakerFabs (ESP32-WROOM-32 + DW1000), canal 5, modo 1 (110 kbps, PRF 16 MHz, preámbulo 2048).

---

## Correspondencia con la memoria

La memoria está en el repositorio `TFM-Jaime-P-rez` (proyecto de Overleaf).

| Capítulo (Overleaf) | Entradas de este registro | Estado |
|---|---|---|
| 3 · Diseño del firmware | 2026-11-06, 2026-11-10/11, 2026-10-26/27 (firmware), 2026-11-26 (licencia) | Redactado (2026-11-21); procedencia y licencia añadidas (2026-11-30) |
| 4 · Modelo de detección | 2026-11-10 (selección de variables, nieto) | Pendiente: metodología del análisis de variables |
| 5 · Datos del gemelo digital | 2026-11-09/11, 2026-11-16/17 y 2026-11-24 (procesado y simulador) | Redactado (2026-11-30, rama `entrega-4` del repositorio de la memoria); pendiente: resultados de las campañas |
| 6 · Resultados | — | Pendiente: tiempo de ciclo, inferencia, ensayos en placas |

---

## Registro

*Lo más reciente primero.*

### 2026-12-04 · Coordinador separado en tres secciones (cadena, composición, entradas del modelo)
Rama: `clasificador-estados`

**Qué.** Reorganización sin cambios de comportamiento:

| Sección | Ficheros | Recibe | Entrega |
|---|---|---|---|
| 1. Gestión de la cadena | `Coordinator.ino` | Radio: medidas, testigo, informes | `CycleData` |
| 2. Composición | `composition.h/.cpp` (sin cambios) | Orden de la cadena de `CycleData` | Composición guardada, comparación, evento |
| 3. Entradas del modelo | `model_inputs.h/.cpp` (nuevo), con `link_references` y `model_features` | `CycleData` + composición | Referencias, fila `RAW_DATA`, 25 entradas |

- **`cycle_data.h/.cpp` (nuevo):** estructura `CycleData` con los datos de cada ciclo (número, duración, coordinador, hijo, orden de la cadena, medidas, bloques del informe, IMU propia) y dos búsquedas (`cycleMeasureBetween()`, `cycleBlockOf()`). La rellena `collectCycleData()` en `processCycle()`.
- **`model_inputs.h/.cpp` (nuevo):** se llevan aquí, desde `Coordinator.ino`, `updateCompositionLinks()`, `updateObservedExtraLinks()`, `buildRawRow()` y `referencesCalibrating()`. El módulo guarda su propio estado (tabla de referencias, fila y entradas) y da acceso con `modelRow()`, `modelFeatures()`, `findModelReference()` y `modelReferencesCalibrating()`. Ya no lee variables del coordinador.
- `Coordinator.ino` deja de tener `link_references`, `cycle_row`, `model_features` y `searchBlock()`. `processCycle()` queda en cuatro pasos: datos del ciclo → composición → entradas del modelo → salidas.
- Dependencias: la sección 1 no usa las otras dos; la 3 necesita la 2 (el modelo exige un orden estable de posiciones); la 2 funciona sin la 3.

**Por qué.** Para que cada parte dependa solo de sí misma y de lo que recibe: se puede probar, explicar y cambiar por separado (por ejemplo, otro tipo de informe solo toca la sección 1).

**Verificación.** Banco de pruebas en PC que alimenta `processCycle()` con los datos de la sección 1 durante 82 ciclos: arranque y consolidación, ciclos de discovery, tren calibrado, falta un vagón, ciclo sin informe, predicción incierta y con error, y entrada de un vagón nuevo. Todas las salidas activadas (COMPOSITION, READABLE, RAW_DATA, FEATURES). La salida antes y después de la reorganización es **idéntica carácter a carácter**, sin modelo (2151 líneas) y con `AI_DEPLOYMENT` y librería de Edge Impulse simulada (2559 líneas).

**Pendiente.**
- Las salidas por el monitor serie siguen en `Coordinator.ino` (capa final; se pueden llevar a su propio fichero).
- Filtrado de medidas (medir solo con el hijo y el nieto del ciclo anterior fuera de los ciclos de discovery): diseñado y aplazado; con la cadena actual de 4 dispositivos apenas influye.

### 2026-12-04 · Contador de redescubrimiento en el bloque de ciclo
Rama: `clasificador-estados`

**Qué.** Con `READABLE_OUTPUT`, antes de LINKS aparece, centrado en el bloque, `Cycle k/N` (`N` = `UPDATE_DISCOVERY_ATTEMPTS`). En el ciclo en que el coordinador hace discovery aparece `Cycle N/N. Re-discovery`. Una variable nueva, `cycle_with_discovery`, se activa al arrancar una fase de discovery y se borra al final del ciclo (`END_CYCLE`). Cubre también el arranque y el redescubrimiento forzado cuando no responde ningún nodo.

**Por qué.** Para saber, al mirar el monitor, si un ciclo largo es de discovery (en las medidas de tiempos, los ciclos de discovery duraban 900–1100 ms frente a ~320 ms).

**Verificación.** En PC, con la misma lógica de contador que el estado `DISCOVERY` de `loop()`: ciclo 1 → `Cycle 20/20. Re-discovery`; ciclos 2–20 → `Cycle 1/20` … `Cycle 19/20`; ciclo 21 → `Cycle 20/20. Re-discovery`; ciclo 22 → `Cycle 1/20`.

**Limitación.** Solo refleja el discovery del coordinador. Los nodos llevan su propio contador y pueden redescubrir en otros ciclos, que también saldrán largos sin la marca.

### 2026-12-03 · Limpieza: fuera las salidas Kamada-Kawai y RX-distancia (y ArduinoJson)
Rama: `clasificador-estados`

**Qué.**
- **Coordinador:** se quitan `KAMADA_KAWAI_PLOTTING` con `showJSONData()`, `RX_DISTANCE_PLOTTING` con `showRXDistData()` y la variable `last_KK_plot_timestamp`. Con ello se va el `#include <ArduinoJson.h>`: **el coordinador ya no depende de ArduinoJson** (ni en el IDE de Arduino ni en PlatformIO).
- Se mantienen el campo `rxPower` de cada medida y el parámetro `rx_pwr` de `logMeasure()`: están en la librería, el nodo usa la misma función y se siguen mostrando con `DEBUG_COORDINATOR`.
- **`extras/`:** se borran `Chain Plotter (Kamada-Kawai)/`, `RX-Distance relation/` y `2D positioning plotting/`. Las dos primeras leían esas salidas; la tercera era de un ejemplo que ya no está en esta rama. Siguen en `main` y en el historial. El readme de *extras* lo indica.
- Readme del ejemplo (tabla de defines) y bloque de PlatformIO del README principal (sin la línea de ArduinoJson) actualizados.

**Por qué.** Esta rama es la del clasificador: el coordinador solo trabaja con el informe del modelo. Esas salidas no se usaban, y ArduinoJson era una dependencia más que instalar (y en PlatformIO apuntaba a una ruta del snap de Arduino que cambia con cada actualización).

**Verificación.** El coordinador compila en PC **sin ninguna cabecera de ArduinoJson disponible**, con `AI_DEPLOYMENT` a `false` y a `true` (librería de Edge Impulse simulada). Las salidas del bloque de ciclo son idénticas a las de antes.

**Pendiente (decidido no hacerlo ahora):** quitar `USE_TINYML_MODEL` / `REPORT_TYPE`, que en esta rama siempre valen `DATA_REPORT_MODEL`. Se verá si se diseñan otros tipos de informe.

### 2026-12-03 · Salidas del coordinador por módulos y predicción "provisional" corregida
Rama: `clasificador-estados`

**Qué.** El bloque de cada ciclo (cabecera `CYCLE n | ms` y línea de cierre, sin cambios) pasa a estar hecho de módulos independientes, cada uno con su define:

| Define | Módulo |
|---|---|
| `COMPOSITION_OUTPUT` | **COMPOSITION**: solo composición guardada y observada, comparación y evento |
| `READABLE_OUTPUT` | **LINKS**: todas las distancias del ciclo, con columnas `DISTANCE`, `REFERENCE` y `HOP`, ordenadas por salto. Incluye las parejas de la composición (vistas o `NOT SEEN` + `unseen for N cycles`), las observadas fuera de ella (`not in composition`) y las medidas propias del coordinador a 3 o más saltos (`hop N not used by the model`). El primer dispositivo de cada pareja es el que midió |
| | **INACTIVE MEASURES**: con la misma notación (`B2-B3`) y, si la pareja es de la composición, `unseen for N cycles` |
| | **IMU DATA**: como antes |
| `AI_DEPLOYMENT` | **PREDICTION**: clase ganadora (`UNCERTAIN` bajo el umbral), probabilidad de cada clase, tiempo de inferencia y aviso `provisional` |
| `RAW_DATA_OUTPUT` | Fila `RAW_DATA:` justo después del bloque, sin cambios |
| `FEATURES_OUTPUT` | Sin cambios; a `false`, solo para depuración |

- Desaparece la sección NODE BLOCKS: lo útil (qué medidas trae cada nodo) ya se ve en LINKS.
- Desaparece la línea suelta `AI_PREDICTION:`, que no leía ningún script. La información del modelo (nombre, versión, número de entradas) se muestra una sola vez al arrancar (`checkAIModel()`).
- `struct LinkRow` se declara antes de la primera función: los prototipos que genera el IDE de Arduino o PlatformIO se insertan ahí y necesitan conocer el tipo.

**Predicción "provisional" (para la memoria).** El modelo recibe la desviación de cada distancia respecto a su referencia. Mientras una referencia se está estableciendo, puede moverse, y las desviaciones aún no son definitivas. Por eso la predicción se marca como provisional **si alguna referencia que usa el modelo se está estableciendo**: la pareja existe, tiene medidas y su referencia aún no está fija (menos de 30 medidas). Pasa en los ~30 primeros ciclos tras arrancar y, durante un tiempo, tras un cambio de composición si las parejas nuevas no llegaron ya calibradas.

Antes también la marcaban como provisional las posiciones que no existen en el tren (con menos de 5 dispositivos) y las parejas nunca vistas. Eso no es calibración (el modelo ya recibe esos casos como "no visto"), y con un tren de 4 dispositivos todas las predicciones salían provisionales. El aviso solo afecta al monitor serie: no cambia la predicción, ni las entradas del modelo, ni `RAW_DATA`.

**Verificación.** Código real del coordinador compilado y ejecutado en PC:
- Arranque, tren de 4: referencias `calibrating 5/30`, C1-B3 con `hop 3 not used by the model`, provisional.
- Tren de 4 calibrado: todo `(fixed)`, no provisional (antes lo habría sido siempre).
- Falta B3 (como en las placas): B2-B3 y B4-B3 `NOT SEEN` con `unseen for 2 cycles`, y en INACTIVE MEASURES con sus ciclos; C1-B3 sin ciclos.
- Entra B3: B2-B3 y B4-B3 `not in composition` y calibrando; no provisional, porque no entran en el modelo.
- Con `AI_DEPLOYMENT = true` y una librería de Edge Impulse simulada: casos `OK`, provisional, `UNCERTAIN` y error de `run_classifier`.

**Corrección (mismo día).** En las placas, C1-B2 (a 3 saltos) mostraba `1.10 m (calibrating 2/30)` sin avanzar. Era una referencia que quedaba de una composición anterior, cuando B2 estaba a 1 salto del coordinador: las parejas a 3 o más saltos no se calibran, y la entrada se queda en la tabla hasta que se reutiliza su hueco. Ahora, en las filas `hop N not used by the model`, REFERENCE es siempre `-`. Reproducido en PC (C1 > B2 al arrancar, luego C1 > B3 > B4 > B2): antes `calibrating 2/30`, ahora `-`.

**Memoria.** Capítulo 3 (tabla de salidas del coordinador y predicción provisional). **Pendiente** de pasar.

### 2026-12-02 · Dirección del nodo configurable desde fuera (PlatformIO)
Rama: `clasificador-estados`

**Qué.** En `Node.ino`, `#define DEVICE_ADDR` queda dentro de `#ifndef DEVICE_ADDR … #endif`. Si la dirección llega definida desde fuera (por ejemplo, con `build_flags = '-DDEVICE_ADDR="B1:…"'` en un entorno de PlatformIO), se usa esa; si no, la del código, como siempre. También se actualizan las referencias al modelo en el readme y en el comentario de `AI_DEPLOYMENT`: ahora es una librería de Edge Impulse instalada aparte (ver commits `ee72163` y `815facc`, del autor).

**Por qué.** Con PlatformIO se usa un entorno por placa (`[env:B1]`, `[env:B2]`…), cada uno con su dirección y su puerto. Así no hay que editar el código antes de programar cada nodo, y no se le puede subir a una placa la dirección de otra. Sin el `#ifndef`, el `#define` del código pisaría el de PlatformIO y todos los nodos tendrían la misma dirección.

**Verificación.** Se ha pasado el bloque por el preprocesador: sin definición externa da `"B2:00:5B:D5:A9:9A:E2:9C"`, y con `-DDEVICE_ADDR="B4:…"` da la B4, sin aviso de redefinición. En el IDE de Arduino no cambia nada.

### 2026-12-02 · Registros de ensayos fuera de `datasets_procesados/` y subidos a Git
Rama: `clasificador-estados`

**Qué.**
- `ensayos_placas.json` y `ensayos_simulador.json` pasan a `extras/AI Integration/`, junto a los scripts. Antes estaban en `datasets_procesados/placas/` y `datasets_procesados/simulador/`.
- Al estar fuera de las carpetas ignoradas, **se suben a Git**. Los datos (`datasets_simulador/` y `datasets_procesados/`) siguen sin subirse.
- `grabador_serie.py` (`REGISTRO_PLACAS`) y `exportar_edge_impulse.py` (`ORIGENES`) leen y escriben la nueva ruta. Las grabaciones y los resultados siguen en `datasets_procesados/<origen>/<ensayo>/`, y las rutas de cada entrada se siguen contando desde `datasets_procesados/placas/`. No cambian claves, valores ni variables de configuración.
- Si falta `ensayos_simulador.json`, el exportador lo crea con el bloque `"general"` por defecto (`PARAMETROS_GENERALES_SIMULADOR`, como hace el grabador con las placas) y `"ensayos"` vacío, y pide rellenarlo. Se sube ya creado, vacío.
- Readme de *AI Integration*, `guia_exportacion.md` y `datasets_simulador/readme.md` actualizados.

**Por qué.**
- El registro del simulador se escribe a mano y no se puede regenerar, pero estaba dentro de una carpeta ignorada por Git. Solo existía en el PC donde se escribió: en otro ordenador (Ubuntu/Windows), o tras borrar `datasets_procesados/`, no había registro y el exportador se paraba. Además, nadie creaba `datasets_procesados/simulador/`.
- Ahora los registros son iguales en todos los ordenadores, y `datasets_procesados/simulador/` se puede borrar para liberar espacio: se regenera exportando. `datasets_procesados/placas/` no se debe borrar, porque contiene las grabaciones, que son irrepetibles.

**Verificación.** Copia de `AI Integration/` en una carpeta temporal, con un ensayo sintético del simulador:

| Caso | Resultado |
|---|---|
| Simulador sin registro | Se crea `ensayos_simulador.json` en `AI Integration/` con `general` y `ensayos: []`; el exportador se para con el aviso |
| Simulador con un ensayo | Exporta; resultados en `datasets_procesados/simulador/<ensayo>/` |
| Placas sin registro | Mensaje de siempre: se crea con la primera grabación |
| El grabador apunta un ensayo | `ensayos_placas.json` se crea en `AI Integration/`; el exportador lo exporta y añade `parametros_usados`, `revision`… |
| Se borra `datasets_procesados/` | Los registros siguen ahí. El simulador se vuelve a exportar igual; el ensayo de placas se salta con aviso (falta su crudo) |
| `git check-ignore` | Los dos registros se suben; `datasets_procesados/…` y `datasets_simulador/…` siguen ignorados |

**Memoria.** Capítulo 5 (registro de ensayos; tabla de ficheros). Hecho.

### 2026-12-01 · Parejas observadas fuera de la composición: se calibran y se muestran
Rama: `clasificador-estados`

**Qué.** Afecta solo al coordinador:
- **Nueva `updateObservedExtraLinks()`** en `processCycle()`, justo después de `updateCompositionLinks()`. Recorre los enlaces y las parejas a dos saltos de la **cadena observada** y, para las que no están en la composición guardada, actualiza su referencia con las mismas reglas (mediana, 3 medidas mínimas, fija a las 30, `unseen_cycles`).
- **No entran en el modelo.** Las 25 entradas siguen saliendo solo de la composición guardada (`buildRawRow()` no cambia).
- **Sección LINKS de `COMPOSITION_OUTPUT`**: después de las parejas de la composición aparece `Not in composition (observed this cycle):` con las parejas extra, su distancia y su referencia. Solo se imprime si hay alguna. La fila de cada pareja se ha sacado a `printLinkRow()`.
- `pairInComposition()` (*link_references*) pasa a ser pública.

**Por qué.** Con la composición C1 > B4 consolidada, al sustituir B4 por B3 el monitor solo mostraba C1-B4 como no visto y nunca C1-B3: el resultado es MISSING, que tiene prioridad y nunca cambia la composición, así que el enlace nuevo no aparecía en ningún sitio. Ahora se ve lo que está pasando en el tren aunque la composición no cambie. Además, cuando un cambio sí se adopta (NEW_DEVICES), las parejas nuevas llegan ya calibradas en vez de empezar desde cero. Se descartó recomponer a mano (comando por el monitor serie).

**Verificación.** El coordinador compila en PC. Se ha ejecutado en PC el código real del coordinador (composición, referencias y salida serie) con tres casos:

| Caso | Resultado |
|---|---|
| C1 > B4 consolidada; B4 sustituido por B3 | C1-B4 `NOT SEEN (fixed) unseen for 10+ cycles`; C1-B3 en *Not in composition*, `calibrating 12/30` |
| Tren de 5; B3 sustituido por B5 | B2-B3, B3-B4 y B1-B3 no vistas; B2-B5, B5-B4 y B1-B5 en *Not in composition* |
| C1 > B1 consolidada; se añade B2 | Durante el cambio pendiente, B1-B2 y C1-B2 calibran fuera de la composición; al adoptarse, aparecen en la composición ya `(fixed)` |

**Coherencia con Python.** Tras adoptar un cambio, las parejas nuevas tienen en el coordinador una referencia ya calibrada, mientras que los scripts de *AI Integration* empiezan a calibrarlas desde la adopción. Solo afecta a grabaciones con cambios de composición; en las grabaciones con composición fija, todo coincide igual que antes.

**Pendiente en placas:** repetir la sustitución C1 > B4 → C1 > B3 y comprobar que aparece C1-B3.

**Memoria.** Capítulo 3 (sección de referencias y tabla de salidas). Hecho.

### 2026-11-30 · F6: el tiempo máximo del turno cierra la fase de medida en vez de cortar el turno
Rama: `clasificador-estados`

**Qué.** Afecta solo a `Node.ino`:
- **`INITIATOR_TIMEOUT` pasa de 500 a 1500 ms.** Se mantiene el nombre.
- **Al superarse, ya no se llama a `switchToResponder()`.** Si el nodo está en `DISCOVERY`, `RANGING` o `WAIT_FOR_RANGE`, se llama a la nueva `closeRangingPhase()`. Esta función abandona la medida en curso (`range_pending`), pone a `false` `_wait_for_range`, `_ranging` y `_discovery`, y pasa a `TOKEN_HANDOFF_STATE`. Ese estado elige el nodo más cercano entre los ya medidos; si no hay ninguno, el nodo actúa como cola.
- **En el resto de estados no hace nada:** ya terminan por sus propios reintentos o tiempos de espera.
- **El cambio a *responder*** lo sigue haciendo el flujo normal: con el ACK del testigo, o en `IDLE` si el nodo ha sido la cola.

**Por qué.** Antes, con 500 ms, el límite saltaba en ciclos normales. Un turno con descubrimiento son unos 400 ms, y un solo dispositivo que no respondiera añadía 250 ms. Al saltar, el nodo pasaba a *responder* a mitad de las medidas, pero su máquina de estados seguía midiendo. La librería solo procesa los POLL_ACK como iniciador, así que ninguna medida se completaba, el nodo se declaraba cola y **la cadena se cortaba en él**: los vagones de detrás no informaban en ese ciclo. Ahora el turno nunca se corta a mitad; como mucho, el testigo pasa con las medidas que ya hay. Los 1500 ms quedan por debajo de los 2500 ms que espera el padre (`WAITING_RETURN_TIME`). Se revisarán junto con F5.

**Verificación.** El nodo compila en PC. Se ha probado la máquina de estados de `Node.ino` en PC con un reloj simulado, en un turno que empezó en t = 0:

| Situación | Versión anterior | Versión nueva |
|---|---|---|
| t = 600 ms, esperando una medida | Pasa a *responder* y sigue esperando la medida, que ya no puede completar | Sigue midiendo |
| t = 1400 ms, esperando una medida | Igual que arriba | Sigue midiendo |
| t = 1600 ms, sin ningún nodo medido | — | Pasa a `RETURN_TO_PARENT` (cola) |
| t = 1600 ms, con W2 medido | — | Pasa el testigo a W2 (`WAIT_TOKEN_HANDOFF_ACK`) |
| t = 1600 ms, esperando el ACK del testigo | — | No se toca |

**Pendiente en placas:** en los ciclos con descubrimiento no debe aparecer el aviso. Con un nodo apagado, la cadena debe seguir informando.

**Memoria.** Capítulo 3, sección del protocolo: el límite de tiempo del turno, cuando se describa el protocolo con más detalle (por ahora no se menciona).

### 2026-11-30 · F8: mensajes de un emisor desconocido y `getDistantDevice()`
Rama: `clasificador-estados`

**Qué.** Son tres cambios en `DW1000Ranging.cpp`:
- **Los manejadores ignoran los mensajes cuyo emisor no está en la lista de la librería** (`searchDistantDevice()` devuelve `nullptr`). Son diez: MODE_SWITCH(_ACK), STOP_RANGING(_ACK), TOKEN_HANDOFF(_ACK/_NACK), REQUEST_DATA, DATA_REPORT_MODEL y DATA_REPORT_ACK. En TOKEN_HANDOFF, el tipo de informe solo se toma si el emisor es conocido.
- **`removeNetworkDevices()` corrige `_lastDistantDevice`** al desplazar la lista. Si se borra el último emisor, pasa a −1; si se borra uno anterior, se le resta 1.
- **`getDistantDevice()` devuelve `nullptr`** si no hay un último emisor válido. `_lastDistantDevice` empieza en −1, no en 0.

**Por qué.** Antes, si el emisor no estaba en la lista, `_lastDistantDevice` no se actualizaba, pero el callback se llamaba igualmente. El programa recibía como emisor al dispositivo del mensaje anterior, sin ningún aviso. La librería borra de su lista los dispositivos que llevan 6 s sin actividad (`INACTIVITY_TIME`), así que basta con que una placa pase unos segundos sin oír a otra para que pase esto. Por ejemplo, si un nodo recibe el testigo de un padre que ya no está en su lista, guarda como padre al último dispositivo con el que habló y le envía a él el ACK y el informe, y la cadena se corta. Ahora el mensaje se ignora: de todas formas no podía contestarse, porque las respuestas también necesitan al emisor en la lista. El emisor reintenta o lo trata como un fallo de comunicación, y el siguiente descubrimiento lo vuelve a añadir.

**Verificación.**
- **Compilación:** la librería, el coordinador, el nodo y los tres ejemplos de *1-1 Distance* (que también usan `getDistantDevice()`) compilan en PC.
- **Prueba en PC con una trama simulada:** un TOKEN_HANDOFF llega por el SPI simulado del DW1000.

  | Caso | Versión anterior | Versión nueva |
  |---|---|---|
  | Emisor desconocido, cuando el último mensaje era de W1 | Callback llamado, `getDistantDevice()` = W1 | Callback no llamado |
  | Emisor conocido (C1) | `getDistantDevice()` = C1 | `getDistantDevice()` = C1 |
  | Se borra el primer dispositivo y el último emisor era W2 | — | Sigue apuntando a W2 |
  | Se borra el propio último emisor | — | `nullptr` |

- **Pendiente:** en las placas, el funcionamiento normal no debe cambiar.

**Memoria.** No aplica (corrección de robustez).

### 2026-11-30 · Fase 1 (cerrada): corrección de fallos de la librería y de los programas
Rama: `clasificador-estados` · Commits: `18dca06`, `869fc1a`, `3c927ab`, `876b2ad`, `cb2196a`, `8c74efc` y la corrección final

**Qué.**
- **F7. Filtro de destino completo.** El filtro "¿es para mí?" de `DW1000Ranging::loop()` incluye ahora todos los mensajes *unicast* con dirección corta: POLL, POLL_ACK, RANGE, RANGE_REPORT, RANGE_FAILED, MODE_SWITCH(_ACK), REQUEST_DATA, DATA_REPORT_ACK, STOP_RANGING(_ACK), TOKEN_HANDOFF(_ACK/_NACK) y DATA_REPORT_MODEL. Antes faltaban POLL_ACK, RANGE_REPORT, RANGE_FAILED, los ACK de MODE_SWITCH y STOP_RANGING y el NACK del testigo, así que un dispositivo podía procesar un mensaje dirigido a otro.
- **F4.** Ya no se usa un puntero antes de comprobar que existe: `target` en el ACK del informe del coordinador y `parent` en el ACK del testigo del nodo (commit `876b2ad`).
- **F3. Índices −1 comprobados.** `searchDevice()` y `searchMeasure()` devuelven −1 si no encuentran el dispositivo o la medida, y en siete sitios ese valor se usaba directamente como índice. Afectaba al ACK del testigo, al ACK implícito y a `TokenHandoffFailed()`, tanto en el coordinador como en el nodo. Ahora el índice se guarda y solo se usa si no es −1. Con la lógica actual no llegaba a ocurrir, porque `Existing_devices` nunca borra dispositivos y el paso del testigo no se intenta sin un nodo válido. Es una protección frente a cambios futuros: escribir en `Existing_devices[-1]` corrompería otra variable sin dar ningún aviso. Además, el aviso de `TokenHandoffFailed()` imprime ahora `token_target_address` (el nodo que falló), en lugar de volver a llamar a `getClosestNodeAddress()`.
- **F2. La radio vuelve a escuchar tras el vigilante de transmisión.** Si una transmisión no se confirma en `TX_WATCHDOG_TIMEOUT` (150 ms, ahora como constante en `DW1000Ranging.h`), el vigilante hace `DW1000.idle()`, que apaga la radio, y ahora llama además a `receiver()`. Antes nadie la volvía a poner en recepción: un iniciador quedaba sordo hasta su siguiente envío, y un *responder* hasta 3 s, hasta el `resetInactive()` de `DEFAULT_RESET_PERIOD`. Para el resto de la cadena eso era un nodo que no respondía durante unos 3 ciclos. Hay dos casos en que salta el vigilante:
  - una transmisión retardada que sale tarde, donde `idle()` es necesario para cancelarla;
  - una confirmación de envío perdida. Aquí la radio ya escuchaba y era el propio `idle()` el que la dejaba sorda.
- **Tabla de referencias llena.** `updateLinkReference()` avisa por el puerto serie ("ERROR: References table full") si una pareja de la composición no tiene hueco en la tabla. Antes se quedaba sin referencia en silencio. `MAX_LINK_REFS` sigue en 12: caben trenes de hasta 7 dispositivos (11 parejas). Con 8 se queda fuera la última pareja a dos saltos, que no usa el modelo de 5 posiciones, y el aviso sale en cada ciclo.
- **Correcciones de compilación:**
  - En el filtro faltaba un `||` y sobraba otro al final.
  - En el coordinador quedaba un `if(target)` suelto que dejaba sin efecto el `else` del aviso de error.
  - En `updateLinkReference()` faltaba la llave de cierre del aviso.
- **Descartado:**
  - **F9 (distancias negativas a 0).** Se mantiene el valor absoluto, por decisión propia. La medida TWR no tiene signo según la orientación: los negativos solo aparecen a muy corta distancia, por ruido o por la calibración del retardo de antena.
  - **Línea `TIMING:`.** Se deja para más adelante; por ahora no se añaden salidas nuevas.

**Por qué no se filtran BLINK ni RANGING_INIT.** Sus tramas no llevan la dirección corta de destino en los bytes 5–6:
- El BLINK es de difusión y no tiene campo de destino; esos bytes son parte de la dirección larga del emisor.
- El RANGING_INIT usa la trama larga, con la dirección de destino de 8 bytes en los bytes 5–12.

Aplicarles el filtro de dirección corta los descartaría al azar.

**Verificación.**
- La librería (`DW1000Ranging.cpp`), el coordinador con sus módulos y el nodo compilan en PC con sustitutos de Arduino y de ArduinoJson. Las versiones anteriores a las correcciones no compilaban.
- La tabla de referencias se probó en PC con trenes de 5, 7, 8 y 10 dispositivos tras 40 ciclos:
  - con 5 y 7, todas las parejas tienen referencia;
  - con 8, queda sin hueco W5–W7;
  - con 10, quedan sin hueco las 5 últimas parejas a dos saltos.
- Queda probar en las placas que el comportamiento normal no cambia: ciclos completos y, al apagar un nodo, paso del testigo al siguiente más cercano.

**Memoria.** No aplica (corrección de robustez).

### 2026-11-26 · Cabeceras de licencia restauradas en la librería
Rama: `clasificador-estados`

**Qué.**
- `DW1000.cpp`, `DW1000Device.h/.cpp` y `DW1000Ranging.h/.cpp` recuperan la cabecera original: copyright de Thomas Trojer y Leopold Sayous y texto de la Apache License 2.0. Se ha copiado de la versión de Pizzo00 en `jremington/UWB-Indoor-Localization_Arduino`.
- Los 12 ficheros `DW1000*` modificados respecto a esa versión llevan ahora la nota *Modified by Jaime Pérez (2025-2026)*. Son los 5 anteriores más `DW1000.h`, `DW1000Constants.h`, `DW1000CompileOptions.h`, `DW1000Mac.h/.cpp` y `DW1000Time.h/.cpp`.
- `deprecated.h` y `require_cpp11.h` no han cambiado respecto al original y conservan su cabecera.

**Por qué.** La Apache 2.0 (apartado 4) obliga a conservar los avisos de copyright y de licencia de los ficheros de origen, y a marcar los ficheros modificados. Cuatro de los cinco ficheros ya llegaron sin cabecera al primer commit, así que había que recuperarla del original.

**Verificación.** Solo se han añadido comentarios, dentro del primer bloque de cada fichero. Se ha comprobado con un diff contra los ficheros de Pizzo00 qué ficheros estaban modificados.

**Memoria.** Capítulo 3, apartado de la librería: procedencia y licencia (2026-11-30). La licencia del repositorio sigue en los pendientes.

### 2026-11-24 · Adaptador del simulador: medidas directas al hijo y al nieto, y nodos sin responder
Rama: `clasificador-estados` · Simulador: `Simulador-CARLA`, rama `uwb-pairs`

**Qué.**
- **`adaptador_simulador.py`** lee el formato nuevo del simulador:
  - `coord/rx_crd.csv`, con `uwb_son` y `uwb_grandson` de cada vagón;
  - `coord/uwb_crd.csv`, con las medidas de la locomotora a w1 y w2. Se toma la fila más cercana por `frame` al mensaje de w1, o a su ranura; a más de media ranura no se usa.
- Cada pareja es una **medida directa**: ya no se resta nada. Una pareja cuenta como vista si llegó el mensaje y la medida no está vacía.
- **Un solo nombre por vehículo** (`crd`, `w1`…`w4`): `w1` es `w1`, sin traducir ids.
- **Solo se acepta el formato nuevo.** Un ensayo antiguo se rechaza con un aviso claro, también desde el exportador, que lo salta.
- **Nodos sin responder.** El adaptador lee los episodios `node_unresponsive` de `config.json` y marca cada ciclo según el instante de la ranura del vagón. El exportador añade la columna `unresponsive_nodes` al archivo de revisión, sin cambiar las etiquetas: con el tren íntegro, esos ciclos son OK. La composición guarda los episodios, los ciclos marcados y cuántos de ellos tienen mensaje del vagón, que debe ser 0.
- **Campo `nodos_sin_responder` en `ensayos_simulador.json`.** Es solo informativo y se rellena a mano; ningún script lo usa, porque mandan los episodios de `config.json`. Está documentado en el readme.
- **Documentación:**
  - readme de AI Integration, `datasets_simulador/readme.md`, `guia_exportacion.md` y cabecera de `formato_crudo.py`;
  - se borra `guia_simulador.md`, que ahora vive en el repositorio del simulador;
  - se arregla la referencia rota a `registro_cambios.md`.

**Por qué.**
- **Distancias.** La resta d(wk) − d(wk−1) tenía dos problemas. Duplicaba el ruido. Y en curva acortaba la distancia, porque solo coincide con la distancia real en recta. Además, el nieto no era una medida independiente, así que el simulador no podía enseñar la redundancia. Ahora el simulador mide igual que las placas.
- **Nodos sin responder.** Los episodios `node_unresponsive` etiquetados como OK son los ejemplos de enlaces perdidos con el tren íntegro que el modelo necesita para aprender la redundancia del nieto. La columna de revisión permite buscar falsas alarmas en esos ciclos.

**Verificación.** Se probó con un ensayo sintético en el formato nuevo: tren recto, w2 sin responder entre 20 y 30 s y un ciclo sin el mensaje de w1. La prueba pasa la cadena completa, del adaptador al exportador.
- **Con w2 sin responder,** se ven `c_w1`, `w1_w3` y `w3_w4`, y no se ven `w1_w2`, `w2_w3`, `c_w2` ni `w2_w4`. `hop2_w1_w3` mantiene su desviación ≈ 0.
- **Sin el mensaje de w1,** el coordinador usa la fila de su ranura.
- **Ciclos marcados:** se marcan 10 y ninguno tiene mensaje de w2.
- **Formato antiguo:** se rechaza con el aviso.
- **Pendiente:** verificar con los ensayos reales del laboratorio (nominal, desacople y `node_unresponsive`).

**Memoria.** Capítulo 5 (adaptación al formato común). Los ensayos del capítulo 5 hay que repetirlos con el simulador actual.

### 2026-11-21 · Memoria: proyecto de Overleaf y capítulo 3
Sin cambios en el código.

**Qué.** Se ha creado el proyecto de la memoria en Overleaf:
- `main.tex` y `preambulo.tex`, con las macros `\pendiente`, `\huecofigura` y `\cod`.
- Un fichero por capítulo con `subfiles`, para que cada capítulo compile también por separado.
- Una carpeta `entregas/` con las versiones que se envían.

Se ha redactado el capítulo 3 (Diseño del firmware): plataforma, protocolo, mensajes, informe, composición, entradas del modelo, procesado del ciclo y verificación.

**Por qué.** La memoria se escribe directamente en sus capítulos, en lugar de acumular documentos sueltos que luego haya que reescribir. Cada entrega es una compilación de los capítulos.

**Criterios de redacción acordados:**
- La memoria describe el diseño final y por qué es así, no el historial.
- No incluye sección de limitaciones.
- Los dispositivos son las ESP32.
- Las cifras de tiempo se marcan con `\pendiente` hasta medirlas.

**Memoria.** Capítulo 3 redactado. Pendiente de completar: foto de las placas, captura del monitor serie, tiempo de ciclo, tiempo de inferencia y validación en placas.

### 2026-11-18/19 · Documentación del firmware
Rama: `clasificador-estados` · Commits: `8238763`, `c4a48e0`, `2224878`, `92fd3de`

**Qué.** Se ha reescrito el readme de *Chain token passing*: informe de datos, composición, referencias, entradas del modelo, configuración y salidas. También se ha actualizado la documentación general.

**Por qué.** Que el readme describa el firmware tal como está, y sirva de referencia para la memoria.

**Memoria.** Fuente del capítulo 3.

### 2026-11-16/17 · Guía del simulador
Rama: `clasificador-estados` · Commits: `252314b` … `fe909e3`

**Qué.** Guía para generar un ensayo nuevo con CARLA: contenedor, `DISPLAY`, lanzamiento, conda, `ENABLE_RENDER`.

**Por qué.** Poder regenerar ensayos de forma reproducible.

**Memoria.** No entra en la memoria: es documentación de uso. *(Detalle en la conversación del simulador.)*

### 2026-11-10/11 · Redundancia del nieto, calibración por medidas y composición desde el informe
Rama: `clasificador-estados` · Commits: `6ec9cf6`, `d87e64b`, `95d7963`, `12feee0`, `9d93dcf`, `4d6ea0e`, `9c5c3b2`, `4c7f5a7`

**Qué.**
- **Modelo de 25 entradas.** Por cada enlace: `seen`, `unseen_cycles`, `deviation_m` y `acc_x_diff_ms2`. Por cada pareja a dos saltos (`c_w2`, `w1_w3`, `w2_w4`): las tres primeras.
- **Calibración dinámica.** La referencia de cada pareja cuenta medidas, no ciclos: mediana provisional desde 3 medidas y fija a las 30. Es la misma regla en el coordinador y en Python.
- **Composición desde el informe.** La cadena observada se toma del orden de los bloques del informe (`chain_order`), no de las medidas.
- **Fila en crudo.** Usa el formato del informe de modo modelo: 27 columnas, con las parejas a dos saltos.
- **Uso del modelo condicionado.** Las referencias, la fila en crudo, las entradas y la predicción solo existen con `USE_TINYML_MODEL`.
- **Columnas renombradas.** Nombres en inglés en el crudo, las entradas y las marcas.
- **Salida legible.** Un bloque por ciclo (`showCycle()`), sin medidas repetidas.
- Los datasets procesados dejan de seguirse en Git.

**Por qué.**
- **Nieto con distancia.** Sin el nieto, el modelo confundía un nodo apagado o un fallo de radio con una rotura. Con el nieto solo como "visto", un vagón que se aleja pero sigue al alcance se daba por bueno. Resultados (red 20-10, 5 semillas):

  | | Sin nieto | Solo "visto" | Desviación |
  |---|---|---|---|
  | Falsas alarmas con nodo apagado | 44,0 % | 24,1 % | 13,5 % |
  | Detección de la rotura | 50,2 % | 94,9 % | 95,9 % |
  | Detección con la medida directa perdida | 1,4 % | 3,6 % | 78,7 % |

- **Calibración por medidas.** Con la calibración por ciclos, un nieto que empieza a verse tarde (por ejemplo, en una curva) no tenía referencia en Python y sí en la placa.
- **Composición desde el informe.** Reconstruir la cadena desde las medidas creaba atajos con las medidas al nieto. Por ejemplo, con W2 caído al arrancar: `C1 > W1 > W3 > W4 > W2`.

**Verificación.**
- Los crudos del simulador, pasados por el código C del coordinador y por Python, dan las mismas 25 entradas (diferencia máxima 3·10⁻⁵).
- La composición se probó en PC con estos casos: informe completo, cortado, sin informe (con y sin hijo del coordinador) y dirección repetida.

**Memoria.** Capítulo 3 (secciones 3.5–3.7). La metodología de la comparación del nieto va en el capítulo 4.

### 2026-11-09 · Procesado de datos con nieto
Rama: `clasificador-estados` · Commits: `ba7ea71`, `309303e`, `6ec9cf6`

**Qué.** Nuevas carpetas de procesado y formato en crudo con las medidas al nieto. Paso intermedio de 16 columnas, antes de las 25. Readme con indicaciones de uso.

**Memoria.** Capítulo 5. *(Detalle en la conversación del simulador.)*

### 2026-11-06 · Mensajes con su longitud real e informe `DATA_REPORT_MODEL`
Rama: `clasificador-estados` · Commits: `f0a8296`, `4efa62f`, `3e67e17`, `6e3611c`, `1fd1bcb`, `34fb46b`, `a503643`, `d39e43d`, `6f1599a`, `a377821`, `1ece0ae`

**Qué.**
- **`transmit()` con la longitud real.** Cada mensaje se envía con su longitud (ACK 10 B, POLL 16 B, RANGE 28 B…), comentada campo a campo. La recepción usa la longitud de la trama.
- **Buffer limpio.** Se limpia el buffer en cada envío.
- **Orden de lectura.** El nodo y el coordinador leen el informe recibido antes de enviar su ACK, porque el ACK sobrescribe el buffer compartido.
- **Nuevo informe `DATA_REPORT_MODEL`.** Tiene un bloque por nodo (`NodeBlock`) con un byte de control (bits 0–1: número de medidas), el hijo, el nieto, `acc_x` y `acc_y`. Las distancias van en cm (`uint16`) y las aceleraciones en mm/s² (`int16`), saturadas.
- **Tipo de informe.** Es un campo obligatorio del `TOKEN_HANDOFF` (+1 B).
- **Informes antiguos eliminados.** Se quitan los informes local y agregado.

**Por qué.**
- **Longitud real.** Antes, todos los mensajes ocupaban 90 B en el aire. Con el modo 1, una trama de 90 B tarda unos 9,5 ms y una de 16 B unos 3,9 ms.
- **Informe ajustado.** Solo viaja lo que usa el modelo. El ahorro de la IMU (de 6 ejes a 2) y de la potencia RX paga la redundancia del nieto: 82 B → 50 B con 5 dispositivos.

**Verificación.**
- El informe se probó en PC con bloques de 0, 1 y 2 medidas, saturación, informes cortados y un informe que no cabe.
- Se corrigieron dos errores: un RANGE en broadcast con 5 o más dispositivos escribía fuera del buffer, y en recepción se leía el buffer entero en lugar de la trama.

**Memoria.** Capítulo 3 (secciones 3.3 y 3.4).

### 2026-10-26/27 · Primera versión del análisis en el coordinador y grabación con las placas
Rama: `clasificador-estados` · Commits: `bf6fbbe` … `4b57be4`

**Qué.**
- Composición del tren en el coordinador (`composition.h/.cpp`).
- Módulos de referencias por enlace y de entradas del modelo, en la versión de 37 columnas.
- Fila en crudo `RAW_DATA`.
- Modelo de 37 columnas ejecutándose en el coordinador.
- `grabador_serie.py` (reinicia el coordinador al empezar) y exportador de grabaciones de las ESP32: marcas, tramos y calibración con huecos.

**Por qué.** Primera integración de la composición y del modelo en el coordinador, y de la cadena de datos con las placas. La sustituyen las entradas del 2026-11-06 y del 2026-11-10/11.

**Memoria.** Solo como contexto. La memoria describe la versión final.

---

## Pendientes y problemas conocidos (interno)

*No pasan a la memoria. Se tachan o se mueven al registro cuando se resuelven.*

### Duración del ciclo (objetivo < 250 ms; antes, 400–500 ms en LOS)

Estimaciones a partir del código, sin medir:

- **Salida serie del coordinador.** Con `READABLE_OUTPUT` + `COMPOSITION_OUTPUT` + `RAW_DATA_OUTPUT` se imprimen unos 1300 caracteres por ciclo: unos 110 ms a 115200 baudios. Ese tiempo se suma a la duración del ciclo siguiente.
- **Depuración en los nodos.** `DEBUG_NODE` está a `true` en `Node.ino`, y los nodos imprimen mientras tienen el testigo.
- **`delay(10)` fijos.** Hay unos 120 ms por ciclo con 4 nodos: 2 en el coordinador, 3 por nodo intermedio y 1 en la cola.
- **Descubrimiento periódico.** Cada 6 ciclos: 500 ms en el coordinador + 300 ms por nodo, en serie. Añade unos 280 ms de media por ciclo y hace muy irregular `cycle_duration_ms`.
- **`DEFAULT_REPLY_DELAY_TIME` (8 ms).** Probablemente sobredimensionado.
- **Hipótesis por comprobar.** Los nodos hacen poll a los dispositivos anteriores de la cadena, que tienen el ranging apagado. `PollUnicastFailed()` no los marca como inactivos, así que cada uno podría costar 5 × 50 ms, salvo que los frene el borrado por inactividad de la librería (3 s).

**Plan propuesto** (la línea `TIMING:` queda descartada por ahora; la duración del ciclo ya sale en `cycle_duration_ms` de la fila `RAW_DATA`):
1. Medida de referencia de `cycle_duration_ms` con la depuración desactivada.
2. Quitar los `delay(10)`.
3. Bajar el retardo de respuesta, y enviar sin retardo POLL_ACK y RANGE_REPORT.
4. Decidir qué se hace con el descubrimiento.

### Protocolo
- **Cascada de timeouts.** Todos los nodos esperan el informe de su hijo con el mismo plazo (2500 ms), y el padre empieza a esperar antes que el hijo. Si falla un nodo profundo, vence antes el plazo del primer nodo, y al coordinador solo llega el bloque de W1: la línea se corta casi en la cabeza, no en el punto del fallo. Opciones: un plazo que dependa de la profundidad del nodo, o informes parciales. **Aplazado (F5):** si hace falta, se aumentará el tiempo de espera.
- **SPI dentro de la interrupción del DW1000 (F1).** La ISR lee y escribe registros por SPI. No se ha observado ningún fallo, así que no se toca. Si apareciera, la opción sería un `#define DW1000_DEFERRED_IRQ` opcional: la ISR solo marca un flag y el trabajo se hace en `loop()`.
- **Bits de estado en el byte de control.** Por ejemplo: cola por tiempo agotado, IMU no válida.

### Coordinador y modelo
- `MAX_LINK_REFS`: con 12 caben trenes de hasta 7 dispositivos; para 8 o más, `(2*MAX_CHAIN_LENGTH - 3 + 4)`. Ahora avisa si se llena. Las parejas observadas fuera de la composición también ocupan huecos (son las primeras que se reutilizan).
- **Coherencia con Python tras adoptar un cambio de composición:** el coordinador ya trae calibradas las parejas nuevas; Python las calibra desde la adopción. Igualarlo si se graban datos con cambios de composición.
- **Aviso de predicción provisional.** Contar solo las parejas en calibración (0 < `num_samples` < 30) e ignorar las que nunca se han visto.
- **`encodeDistance()` trunca en vez de redondear.** Sesgo medio de unos −0,5 cm. El simulador da las distancias sin cuantizar a cm.
- **Despliegue del modelo.** Desplegarlo cuando esté reentrenado (`AI_DEPLOYMENT`) y **medir el tiempo de inferencia en las placas** (encargo del tutor).
- **Grabación con el firmware nuevo.** Probar en las placas la grabación con `grabador_serie.py`.

### Procesado de datos
- Verificar el adaptador nuevo con los ensayos reales del laboratorio: nominal, desacople y `node_unresponsive`.
- Repetir los ensayos del simulador (desacople, prefallo, frenado) con el formato nuevo y actualizar la tabla de etiquetado del readme.

### Hardware y librería
- IMU en `readImu()` cuando llegue el hardware.
- Sacar el modelo de Edge Impulse de `src/`: pesa 24 MB y se compila con cualquier sketch.
- **Release v2.0.0:**
  - `library.properties`: nombre, URL del repositorio equivocada, `depends=ArduinoJson`.
  - Renombrar `example/` → `examples/`.
  - Añadir `LICENSE` y decidir la licencia del repositorio. La librería original de thotro (y la de MakerFabs) es Apache 2.0, y la carpeta de Pizzo00 dice Apache 2.0 en su README. Pero el `LICENSE` de la raíz de `jremington/UWB-Indoor-Localization_Arduino` es **GPL-3.0**. Hay que aclarar con el tutor qué licencia aplica a las modificaciones de jremington y de Pizzo00 y, con ello, la del TFM.
  - Crear un apartado de créditos (o un `NOTICE`) con la cadena de procedencia: thotro → MakerFabs → jremington/Pizzo00 → este repositorio.
  - Actualizar `releases.md`.
