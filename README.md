# N57 Monitor

Aplicación independiente para **BMW E90 2009, N57 3.0 245 CV**, sobre CIC HIGH,
QNX 6.3 / SH4. **CFW es una dependencia obligatoria**, no un directorio de este
repositorio. Tampoco depende de Android Auto.

<p align="center">
  <img src="docs/images/drive-1280.png" width="49%" alt="Conducción">
  <img src="docs/images/engine-1280.png" width="49%" alt="Motor">
  <img src="docs/images/dpf-active-1280.png" width="49%" alt="DPF regenerando">
  <img src="docs/images/charts-1280.png" width="49%" alt="Gráficas">
  <img src="docs/images/diagnosis-1280.png" width="49%" alt="Diagnóstico">
  <img src="docs/images/settings-1280.png" width="49%" alt="Ajustes">
</p>

*Vistas previas host con datos DEMO, no lecturas del coche.*

## Estado

0.3.0 en USB para la primera prueba en coche (2026-12-20). Lectura de valores aún **no comprobada en vehículo**.

| Área | Estado |
|---|---|
| Modelo, cálculos, caducidad, iDrive, favoritos, avisos personales | Implementados; tests host |
| LVGL 8.3.11 proporcionado por CFW | Seis pantallas; N57 compila solo su interfaz contra el SDK compartido |
| Módulo native CFW + renderer + recolector | Build SH4 y regresiones POSIX; ejecución QNX pendiente |
| Transporte MOIP (0.3.0) | `src/moip.c`: modelo 06/F7 en `127.0.0.1:10200`. **Ruta comprobada en coche**: la DDE contesta a `1A80` (2026-12-20). Ver [MOIP y KWP](docs/MOIP_KWP.md) |
| Perfil KWP D73N57B0 (0.3.0) | 15 señales `2C 10` generadas con `tools/kwp_catalog.py` + EdiabasLib; identidad real del coche; **escalas sin validar con lecturas reales** |
| Transporte Tester Assistant (0.2.x) | HSFZ hacia TAS F0; en coche solo ACK HSFZ, sin respuesta DDE. Se mantiene para perfiles v2 |
| Perfil UDS D73N57A0 (0.2.x) | 26 señales contrastadas en host; no corresponde a la DDE KWP de este E90 |
| Registro CSV, rotación, exportación y ajustes | Implementados; tests host |
| Build SH4 y paquete | Ver `out/receipt.json` y `docs/PROGRESS.md` |
| Foco, PDC, rendimiento y estabilidad de coche | **Pendientes** |

### Ruta actual (0.3.0): MOIP + KWP

La DDE de este E90 es **D73N57B0 (DDE7.3, KWP2000)**, no la UDS D73N57A0.
El recolector abre MOIP como modelo de diagnosis `06/F7`; F4 solo llega al
K-CAN y F7/FA llegan al PT-CAN. Identifica con `1A 80`, lee valores con
`2C 10 <id>` (respuesta `6C 10 <dato>`) y averías con `18 02 FF FF`. Perfil
`N57PROFILE 3`, privado en `private/diagnosis/dde.profile`. Detalles,
evidencias y formato en [docs/MOIP_KWP.md](docs/MOIP_KWP.md).

### Ruta anterior (0.2.x): Tester Assistant

La referencia de identificación `22 F1 50`, destino `12`, procede del trabajo
`IDENT` del PRG local D73N57A0. Esto es evidencia estática, no confirmación de
la centralita instalada. Desde 0.2.3, el recolector usa la ruta elegida de
**Tester Assistant**: el portador HSFZ local envía a F0 un envoltorio
`31 01 0F 0B + ECU + longitud BE16 + consulta`. La DDE 12 es destino interior.
Se extrae únicamente una respuesta TAS válida y se aplican las comprobaciones
de ECU, DID, NRC y plazos a la respuesta interior. El NRC del asistente se
informa separado del NRC DDE. La allowlist interior no cambia; no se admite
ejecutar rutinas 31 arbitrarias.

HmiMain contiene un cliente nativo que usa ese protocolo y el proxy F0. Esto
no prueba todavía que el portador HSFZ alcance ese asistente en el E90 ni que
la respuesta vuelva al tester F4. **0.2.3 es candidato de ensayo**, sin prueba
real de adquisición. Los tests sintéticos no sustituyen esa comprobación.
Ver [investigación del transporte](docs/TRANSPORT_IMPLEMENTATION.md).

La compatibilidad depende del perfil de software CIC, no solo del año del coche.
El SDK CFW actual no ofrece teclas/foco normalizados en perfiles C13 sin
`addHandlerWithMap`; ahí la app informa de la capacidad ausente y no abre el overlay.

`dde.profile` es privado y no viene en el paquete: sin perfil verificado no se
consultan señales. El candidato público solo permite identificación explícita.
El recolector admite trabajos completos `2C 03 F303` → `2C 01 F303 ...` → `22 F303`
y lecturas directas obtenidas de `STATUS_LESEN`. EdiabasLib confirmó ambas formas;
no se convierte F303 en un DID fijo. La lectura de averías usa la máscara del
perfil, contrastada con `FS_LESEN`, en lugar de fijar FF.

La herramienta host genera un candidato privado para D73N57A0 con `verified 0`.
No habilita el modo real ni inventa identidad. Par motor actual (`ActMod_trq`) y
RPM se leen en un mismo bloque para calcular potencia con muestras sincronizadas.
Regeneración activa: bit 0x02 de `CoEOM_stOpModeAct`, contrastado con el trabajo
`STATUS_REGENERATION_CSF`. Las correcciones elegidas usan
mg/ciclo y orden físico de cilindros, no la etiqueta `us` del trabajo específico.

## Pantallas

- **Conducción:** RPM, turbo relativo, aceite, refrigerante, potencia estimada y par.
- **Motor:** admisión y rail real/objetivo, aire, inyección y seis correcciones.
- **DPF:** regeneración, hollín, ceniza, diferencial, escape y distancia.
- **Gráficas:** tres favoritos, historial circular de cinco minutos, escala normalizada.
- **Diagnosis:** identidad y hasta ocho entradas de averías, sin borrado.
- **Ajustes:** CV/kW, CSV, exportación USB, máximos y tres límites personales.

Las capturas de `out/preview/` son **DEMO**, no lecturas del coche.

## Dependencias y build

Python 3.12+, GCC host; para SH4, toolchain QNX 6.3 `ntosh-gcc-3.3.5`.
`dependencies.lock.json` fija CFW y LVGL. No hay rutas personales obligatorias.
Solo se consumen los headers públicos `cicfw/module.h` y `cicfw/gfx.h`.

```powershell
$env:CFW_SDK_DIR = 'C:/ruta/cic-plugin-framework'
python -m unittest discover -s tests -v
python tools/build.py --host-test
python tools/build.py --sh4
```

`QNX_HOST` y `QNX_TARGET` permiten cambiar la ubicación del toolchain.
El SDK CFW fijado en dependencies.lock.json (`out/sdk` o el ZIP SDK extraído) incluye LVGL 8.3.11
compilado, cabeceras, configuración y manifiesto con hashes. `--sdk` acepta ese
SDK exportado; no hace falta el checkout CFW. N57 no descarga ni compila fuentes
LVGL y no distribuye una copia del motor ni un `lv_conf.h` propio.
`--dev` permite un SDK de trabajo y **no emite un paquete de release**.
Para las pruebas host, generar también la biblioteca host desde CFW:
`python tools/build_lvgl.py --host`.

En Windows el entorno restringido puede bloquear sockets localhost y el runtime
antiguo del compilador QNX. Las pruebas de red solo usan un servidor simulado local.

## Instalación mediante CFW

El build genera `out/n57-monitor-0.2.13-cfw.zip` con:

```text
plugins/n57-monitor/plugin.ini
plugins/n57-monitor/n57_monitor.so
plugins/n57-monitor/n57-render
plugins/n57-monitor/n57-restore
plugins/n57-monitor/n57-collect
plugins/n57-monitor/n57-probe
```

Copia la carpeta `plugins` a la raíz del USB. Debe quedar `plugins/n57-monitor/plugin.ini`. Si ya hay otras apps conserva sus carpetas. Para actualizar sustituye la carpeta de N57 completa. En CFW 0.8.5 usa **CD/Multimedia → Apps → Gestionar apps**. Selecciona + N57 Monitor o, si ya está instalado, N57 Monitor → Actualizar a 0.2.13. Espera al resultado y reinicia el CIC si CFW lo solicita. Para abrirlo vuelve a Apps.

En el laboratorio [feature/native-hmi](https://github.com/josemalm32/cic-plugin-framework/blob/c27259a/docs/rutas-hmi.md) el descriptor pide **Info vehículo → N57 Monitor**. Se gestiona desde Ajustes CFW. El XML y el manifiesto BMW se generan en el framework antes del arranque. Copiar el plugin al USB por sí solo no registra esta entrada. Sin acceso directo disponible se puede abrir desde las opciones de la instalación en el gestor experimental. El plugin conserva `autostart=0` y la ABI 4. La integración con el destino BMW en vehículo queda pendiente.

No se crea un autorun,
no se instala nada en flash y el build nunca copia a un USB físico.
CFW debe aportar la ABI 4 y las capacidades gráficas, teclas y visibilidad.
Los perfiles sin esas capacidades presentan el error antes de entrar al overlay.
Actualizar una biblioteca native ya cargada exige reiniciar CFW/HmiMain según
el procedimiento del framework; no se descarga código vivo.

El menú incluye dos pruebas por separado:

- **Prueba TAS / HSFZ: identificar DDE**. Envía una sola consulta de identificación
  por apertura usando el perfil de solo lectura incluido. El log distingue ACK,
  NACK y respuestas de TAS y de la DDE. Sal y vuelve a entrar para repetirla.
- **Prueba IPC / V850: comprobar canal 3**. Consulta los metadatos de
  `/dev/ipc/ioc/ch3` y registra también el estado de los canales 2, 5 y 6.
  La presencia del nodo comprueba su visibilidad desde QNX. La entrega de
  diagnosis por esta vía sigue pendiente. La prueba no abre los dispositivos.

- **Conexion V850: CH3 + CH4 (pasiva)**. Comprueba los dos nodos y busca
  los nombres completos en los descriptores de CicHighEceUsaRoot mediante
  pidin. Una captura por apertura. Atrás vuelve al menú. Si pidin no expone
  las rutas, la apertura queda sin verificar. Consultar las líneas [ioc-link]
  del registro CFW. No se abre ningún canal del IOC ni se usa TAS o la DDE.

Los procesos auxiliares solo se lanzan desde el módulo CFW y comprueban la
identidad de su proceso padre. Si desaparece HmiMain, salen sin continuar la sesión.

CFW reúne el módulo, el collector, el renderer y la recuperación en
`logs/n57-monitor/plugin.log`. La exportación genérica deja el fichero en
`CFWLOGS/n57-monitor/plugin.log` en el USB.
En diagnosis se registran el motivo de aceptación o bloqueo del perfil, la
conexión local, las tramas enviadas y recibidas, el ACK/NACK HSFZ y el resultado
de TAS y de la DDE por separado. Los errores de trabajos en vivo y el resultado
de la lectura de averías aparecen en el mismo fichero.

**Prueba de fondo (sin diagnosis)** muestra la referencia oscura del instalador
durante seis segundos y pasa al cuadro del N57 en modo demo. Ambas pantallas
usan fotogramas completos y la misma capa. El log anota el color del primer
píxel y el resultado que devolvió CFW al presentar cada fase. BACK sale.

## Manejo

- Giro: cambiar página. Pulsar: abrir/cerrar detalle o ejecutar opción seleccionada.
- Arriba/abajo: elegir indicador u opción.
- En detalle, derecha asigna el indicador al hueco de favorito actual; izquierda cambia hueco.
- En ajustes de aviso, izquierda/derecha modifica el límite; bajar del mínimo lo desactiva.
- BACK: cerrar detalle; desde la página principal de navegación, volver a CFW.
- MENU/PDC/pérdida de foco: retirar gráficos y detener adquisición. Al recuperar
  el terminalUI se reinicia la vista; no se intenta cubrir otras pantallas.

Los límites personales vienen desactivados; no son umbrales de avería BMW.
La fuente y caducidad de cada señal son independientes de la animación.

## Datos y registro

Potencia: `Nm × RPM × 2π / 60000`, en kW o CV, solo con par/RPM de la misma
fuente, vigentes y separados como máximo 200 ms. No representa una medición de
banco. Turbo relativo: `(admisión absoluta − atmosférica) / 1000`, en bar.

Caducidades: rápidas 2 s, temperaturas/atmosférica 5 s, DPF 15 s. Un valor
ausente o caducado se muestra `--`; no se usa un cero como lectura sustitutiva.

Datos persistentes en el `data_dir` de CFW, normalmente
`/mnt/hbdebug/cicfw/data/n57-monitor`, separado de los binarios versionados.
Ahí viven `dde.profile`, `settings.ini` y `logs/`, conservados al actualizar.
CSV opcional en `logs/`, máximo 10 MB por archivo y 100 MB totales; rota
únicamente nombres `session-XXXXXXXX.csv`. Exportación manual a
`N57_EXPORT/export-XXXXXXXX/` del USB, sin sobrescribir exportaciones previas.
El CSV usa unidades físicas base (potencia en kW), fuente y calidad; no depende
de la unidad elegida para mostrar. La app no borra datos privados al desinstalarse.

## Documentación

La candidata 0.2.5 mueve el directorio privado de cada sesión IPC a
`<data_dir>/run-<pid>-<serial>/`. En el CIC, `/tmp` apunta a `/dev/shmem`; los
registros de 0.2.4 localizan el corte en la creación de la antigua carpeta, antes
de abrir sockets o lanzar procesos. Ahora se informa del errno de creación y se
limita la ruta a 80 bytes sin truncarla. Una prueba rechaza esa creación en
`/tmp` y verifica arranque, comunicación y limpieza usando el directorio de datos.
La carga de LVGL de 0.2.4 sí pasó en el coche (`exit_code=0`); la nueva ruta IPC,
la presentación gráfica y TAS siguen pendientes de validación en vehículo.

La candidata 0.2.4 añade trazas de arranque, foco, IPC y lanzamiento de procesos
al `runtime.log` de CFW cuando ese registro está habilitado. El lanzador opcional
de registros usa `execv`: conserva el padre HmiMain que comprueban renderer y
collector. El lanzador anterior creaba un padre intermedio e impedía su ejecución.
Esto corrige un defecto reproducido en host; no demuestra que la pantalla ni la
ruta de diagnosis funcionen en el E90. La prueba del 09/12 instaló 0.2.3 pero no
produjo registros de hijos: falta identificar el bloqueo anterior a su arranque.

- [Plan aprobado](docs/PLAN.md)
- [Progreso, decisiones y límites](docs/PROGRESS.md)
- [Contrato y ciclo de vida](docs/ARCHITECTURE.md)
- [Perfiles y prueba de vehículo](docs/DATA_AND_VALIDATION.md)

CFW distribuye LVGL bajo MIT, con su licencia. N57 0.2.0 requiere la biblioteca
compartida de CFW 0.7 y comprueba su contrato antes de crear la interfaz. No se distribuyen PRG,
firmware, bibliotecas BMW, stubs de enlace, credenciales ni claves.

## Referencia diagnóstica host

Windows con .NET 8 SDK; EdiabasLib y BESTDIS solo se descargan/compilan en `out/`.
No se ejecutan en el CIC ni se incluyen en el paquete. La interfaz de ensayo no
abre sockets ni adaptadores. Preparación explícita, con acceso a red:

```powershell
python tools/prepare_reference.py
python -m unittest discover -s tests -p test_jobs.py -v
python tools/diag_catalog.py --prg C:/ruta/privada/d73n57a0.prg
```

El catálogo, comparación nativa y desensamblado quedan en `private/diagnosis/`.
Ver [perfiles y validación](docs/DATA_AND_VALIDATION.md) antes de usarlo en coche.

Captura pasiva ordenada de MOST y TDA en [tools/tda-passive](tools/tda-passive/README.md). Pendiente de prueba en CIC.

### Captura TDA desde iDrive en 0.2.15

Con el coche parado y el registro de CFW activado, elegir **Prueba IPC / V850: CH3 y TDA pasivo**. Esperar al resumen, salir y repetir tras actividad normal de TeleServices en el mismo arranque. Guardar PLUGIN.LOG y el slog original de esa sesión. Buscar las líneas [tda] en el log del plugin. Cada captura conserva hasta 32 eventos recientes con el número de línea local y sin texto libre. Una captura parcial o vacía no descarta el servicio. La opción de identificación TAS usa otra vía. Ver [estado de diagnosis](docs/ESTADO_DIAGNOSIS_E90.md).

En **0.2.16** la misma opción pasiva añade al log la línea [tda] MOIP historical. La pantalla muestra el número de trazas históricas de escucha y socket. Cero es inconcluyente. La traza de carga puede coexistir con un error. No hay conexión del plugin con MOST sobre IP.

## 0.2.17 · Prueba explícita de transporte local

La opción **Prueba MOIP / TCP local (sin envio)** realiza una única conexión de bucle local al servicio candidato de Second. Elegirla con el coche parado, el registro CFW activo y sin otra sesión de diagnosis. Esperar al resultado y volver con Atrás. No se ejecuta al instalar ni al seleccionar la captura pasiva. Aunque no escribe datos de aplicación, el servidor puede registrar la conexión y reservar temporalmente un cliente.

Guardar PLUGIN.LOG del mismo arranque y el slog si está disponible. Buscar [moip]. Un resultado positivo de TCP solo acredita que hubo un oyente local. Para atribuirlo a BMW hay que contrastarlo con el servicio de ese arranque. No hay petición MOST, TAS ni DDE. La prueba IPC / V850 sigue disponible por separado.
