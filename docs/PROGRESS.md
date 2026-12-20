# Ejecución — docs/PLAN.md

## N57 0.3.3: LVGL estático en el renderer (fondo blanco)

La demo LVGL de CFW se ve bien en el coche y lleva LVGL enlazado dentro;
el N57 usaba `libcicfw-lvgl8.so.1` y salía todo blanco. `tools/build.py
--static-lvgl <fuentes LVGL 8.3.11>` enlaza LVGL en `n57-render` (615 KB).
Pendiente de coche.

## N57 0.3.2: arranque con capacidades tardías

Coche 2026-12-20 (CFW 0.8.6): `init` llega con `caps=0` y las capacidades
llegan después; la 0.3.0 no creaba el hilo y "Abrir" volvía al menú. El hilo
y los recursos del host se toman ahora en el primer momento con capacidades
(init o "Abrir").

## N57 0.3.1: menú mínimo

El menú queda en "Abrir N57 Monitor" y la línea de estado. Se quitan la demo
y las pruebas TAS, fondo, IPC/V850 y MOIP de las 0.2.x.

## N57 0.3.0: DDE KWP por MOIP — 2026-12-20

- Evidencia en coche (logs CICD17/18/110): MOIP 06/F4 alcanza JBE, CAS y Kombi;
  la DDE, EGS y DSC no contestan con F4. Con el tester **F7 o FA** la DDE
  contesta `1A80` en ~100 ms y rechaza `22F150` (NRC 12): habla KWP.
- `src/moip.c` y `n57_session_open_moip`; el recolector usa MOIP con perfiles v3.
- Perfil v3 generado desde D73N57B0 con `tools/kwp_catalog.py` (banco genérico
  `BENCH_GENERIC=1` en `tools/ediabas-reference`). Identidad = `1A80` real.
- Averías KWP `18 02 FF FF` -> `58 NN {código16 estado}`.
- Build SH4 `--dev` (falta el SDK CFW fijado en el lock); copiado a mano al USB.
- Pendiente: lecturas reales en coche, validar escalas, recibo de paquete.

> [Estado de la diagnosis E90 a 14/12/2026](ESTADO_DIAGNOSIS_E90.md). Solo hay ACK HSFZ en el coche. Sin respuesta TAS/DDE ni CAN RAW demostrado. La 0.2.14 sigue en fuentes.

## N57 0.2.13 y entrada BMW

La versión 0.2.13 añade menu=VehicleInformation al descriptor native para la rama feature/native-hmi de CFW. El nuevo número permite actualizar desde 0.2.12. La versión de la traza de init procede de N57_VERSION y se contrasta durante el empaquetado. El recibo incluye el destino. Se conserva el SDK fijado y autostart=0. No hay cambios en la adquisición de datos respecto a la candidata anterior.

Validar con python tools/verify_package.py out/n57-monitor-0.2.13-cfw.zip. Desde la raíz de la rama del framework se pueden generar los enlaces de laboratorio con python tools/build_routes_lab.py ../cic-n57-monitor/packaging/plugin.ini. Este comando genera un conjunto de prueba de un solo plugin y requiere aportar por separado la app instalada y sus dependencias. Para una imagen con más plugins pasar también sus descriptores. El paquete USB de N57 funciona con el menú estándar de CFW 0.8.5. Probar foco, retorno y renderizado en vehículo sigue pendiente.

## Conexión V850 — candidata 0.2.12

El sexto botón conserva las pruebas anteriores. El recolector consulta CH3 y
CH4 con stat y ejecuta una vez pidin filtrado por CicHighEceUsaRoot. La
espera de salida está limitada a 1200 ms y la captura a 32767 bytes. Solo
se registra el resumen, sin volcar descriptores ajenos. El resultado depende
del formato y permisos de pidin en el CIC. No confirma tráfico ni diagnosis.
Faltan una prueba en E90 y el transporte de solicitud y respuesta por CfIpc.
El perfil de identificación de solo lectura sigue asociado a TAS. El catálogo
PRG privado sirve de referencia en PC y queda fuera del ZIP.

## Comparación de rutas — candidata 0.2.11

- Dos opciones independientes en el menú. TAS/HSFZ conserva el perfil de
  identificación incluido y ejecuta un intento por apertura.
- IPC/V850 comprueba el nodo `ch3` con `stat` desde el recolector. Los canales
  2, 5 y 6 sirven de referencia en el log. La prueba no abre dispositivos ni envía
  una petición a la DDE. El encaminamiento al objeto de diagnosis y su retorno
  siguen pendientes de acreditación en el E90.

## Comparación del fondo — candidata 0.2.10

- En el coche el instalador CFW muestra el fondo oscuro, la barra en color y
  el texto legible. La prueba del N57 reproduce ese fondo y luego muestra el
  cuadro Demo con el mismo renderer, el mismo overlay y fotogramas completos.
- Se registra el píxel de la esquina de ambos frames antes de interpretar el
  fallo. La comparación visual en coche queda pendiente.

## Evidencia de diagnosis — candidata 0.2.9

- Registro de la puerta de perfil, cada intento de identificación y su
  resultado con ACK y códigos de respuesta separados. Se distingue cierre TCP,
  espera agotada, NACK HSFZ, NRC TAS y NRC DDE.
- Pruebas con transportador local simulado cubren respuestas y fallos. La
  recogida de estas trazas mediante CFW en el coche queda pendiente.

## Logging compartido — candidata 0.2.8 + CFW 0.8.4

- El módulo usa `host->log` y lanza sus procesos con `host->spawn_logged`. CFW
  reúne sus trazas en un fichero por plugin y las exporta con el instalador genérico.
- Verificación en coche pendiente.


## Rendimiento y fondo — candidata 0.2.6 + CFW 0.8.3, 2026-12-09

- Coche con 0.2.5 (CFWDIAG/13): sesión y render arrancan (cid 301 1280x480), pero
  la pantalla sale blanca salvo el texto y va muy lenta. Render de host: fondo #0b1017.
- Lentitud: cada frame copiaba 1280x480x4 entero varias veces (render, packed de CFW,
  staging por VFB, blit GF) y Diagnosis/Ajustes/detalle se reconstruían cada 100 ms.
- 0.2.6: present_rect (CFW >= 0.8.3) con la caja sucia de LVGL; reconstrucción solo si
  cambia el contenido (hash); texto, color, fuente y agujas solo si cambian; gráfica solo
  con historial nuevo. Alfa forzado a 0xFF al copiar (hipótesis del blanco, sin confirmar).
- Validación del tamaño de la tabla gfx contra CICFW_GFX_BASE_SIZE: sigue en CFW 0.8.2.
- Build SH4 --dev (SDK sin fijar: CFW sin commit). Pendiente prueba en coche.

## Creación del directorio IPC — candidata 0.2.5, 2026-12-09

- CFWDIAG/11 confirma N57 0.2.4 activa, capabilities=3 y available=1.
  n57-lvgl-check.txt devuelve exit_code=0 en el coche.
- En demo e identificación se registra worker: starting session y luego
  Render detenido, sin IPC supervisor errno ni spawn. Según esas ramas, falla
  mkdir de la sesión /tmp/n57-PID-SERIAL y no se inicia ningún hijo. El código
  anterior convertía esa ausencia de renderer en un mensaje engañoso; no se
  capturó el errno exacto. /tmp es enlace a /dev/shmem en ese CIC.
- La sesión pasa a data_dir/run-PID-SERIAL, en el filesystem de datos de CFW.
  Se mantienen permisos privados, no se borran sesiones ajenas y se rechazan
  rutas demasiado largas en vez de truncarlas. Errores de creación se registran.
- Prueba con mkdir /tmp/n57-PID rechazado falla en 0.2.4 y pasa con la corrección,
  comprobando lanzamiento del renderer, heartbeat y limpieza al apagar supervisor.
- Sin cambios a CFW, LVGL, TAS, allowlist, AA o CarPlay. Presentación e identificación
  todavía requieren la prueba física; una regresión POSIX no sustituye al E90.

## Fallo en coche y candidata de diagnóstico 0.2.4 — 2026-12-09

- USB CFWDIAG/8 confirma CFW 0.8.2, N57 0.2.3 instalada y wrappers presentes.
  No hay logs de hijos, ni datos persistidos, ni sesión /tmp/n57-* al recoger.
  runtime.log muestra entrada de pantalla, visibilidad y retorno de foco.
  Esto no identifica aún la causa del bloqueo anterior al arranque de los hijos.
- Defecto independiente confirmado: diagwrap usaba spawnv, interponiendo un padre
  distinto del PID de supervisor esperado por renderer y collector. Prueba POSIX
  falla con padre incorrecto y pasa con execv, preservando argumentos, stderr,
  stdout y código de salida. El wrapper deja de registrar el código de salida
  por sí mismo: es el mismo proceso sustituido por el ejecutable real.
- El módulo registra init/capacidades, selección, eventos de foco/visibilidad,
  intento de sesión, errno de IPC y PIDs de procesos en runtime.log habilitado.
- No se cambia CFW, el SDK fijado, el transporte TAS ni las órdenes permitidas.
  La 0.2.4 es candidata para localizar el fallo en coche, no una solución validada.

## Tester Assistant implementado — 2026-12-09, candidato0.2.3

- Se retoma la ruta Tester Assistant elegida por el usuario en la sesión previa.
  Las investigaciones de router/IODevice inferiores son históricas, no la tarea
  pendiente ni motivo para reabrir la selección de transporte.
- HmiMain adquiere CPxyDiagnosis(F0), envuelve una consulta dirigida a ECU10 con
  31010F0B y la envía desde63 haciaF0; su parser exige ECU y longitud BE16.
  Evidencia privada en `04_analysis/vehicle_diagnosis_20261106/tester_assistant_2026-12-09/`.
- Collector y probe usan ahora TAS F0 sobre portador HSFZ local. DDE12/testerF4
  siguen siendo parámetros del perfil/candidato. Sin consulta directa ni fallback.
- No se amplía la allowlist a rutinas31: solo se encapsula el UDS ya permitido.
  NRC exterior del asistente separado del NRC DDE; ambos pending conservan techo
  total, direcciones y longitud exactas. Errores cierran e invalidan la sesión.
- Prueba nueva observada fallar por enviar lectura desnuda a12 y pasar con TAS.
  Windows: 51 descubiertas, 43 PASS y 8 POSIX omitidas. Linux local sin red externa:
  8/8 PASS, incluidos identificación TAS, trabajos, reconexión y DTC autorizado.
- Las pruebas Linux detectaron un fixture de foco anterior al margen de arranque
  de1s añadido ayer. Se actualiza el driver para probar margen y pérdida posterior;
  no se cambia código gráfico ni del supervisor en esta continuación.
- Revisión independiente del cambio TAS: sin hallazgos accionables. SH4 y paquete
  0.2.3 construidos contra SDK fijado0f0853e. Recibo distingue TAS y falta de
  validación de ruta en coche. Sin despliegue físico, commit ni push.
- Pendiente imprescindible: comprobar entrega HSFZ -> F0 -> DDE y retorno a F4
  en E90. El simulador y el build no prueban esa frontera ni verifican el perfil.

## Transporte DDE — investigación histórica 2026-12-08

- Confirmado en el router de CicHighEceUsaSecond: HSFZ 6801 no reenvía
  peticiones a CAN. `src/collector.c::identify` sigue abriendo 6801; los modos
  de identificación/instrumentos actuales no tienen transporte válido a DDE.
  Esta conclusión sustituye las menciones anteriores a ruta simplemente pendiente.
- El handle de `router+0x1a8` se inicializa a cero en 0x08278114 y se copia
  de `evento+0x2c` en 0x08279178. No es un descriptor disponible para HmiMain.
  0x08091c40 es un wrapper CHBIODevice: descriptor POSIX o dispositivo virtual
  registrado. No se ha identificado el productor CAN ni su apertura/endpoint.
- CPxyDiagnosis sí ofrece envío de bytes: 0x08d0e394, canales de función
  0x50/0x51 en proxy+0x6c8/+0x760 y recepción asíncrona 0x08d0e484.
  Faltan vinculación del proxy, entrega local al callback MOST del router,
  registro del tester y retorno exclusivo de respuestas.
- Las instancias de fábrica se recuperan del inicializador 0x08bb2f68;
  ZGW=0x10, CCC_GW=0x62, TESTERASSISTENT=0xf0. Sus valores de configuración
  no necesitan leer la .bss del coche; sí queda pendiente la disponibilidad
  real de cada proxy. No hay instancia DDE en esa fábrica.
- No se ha implementado un backend nativo basado en una apertura o loopback
  sin demostrar. El punto 3 (nuevo transporte del collector y prueba host)
  permanece pendiente; no se presenta un simulador como transporte al coche.
- Evidencia estática local en el handoff:
  `04_analysis/vehicle_diagnosis_20261106/ROUTER_TESTERMAP_2026-12-04.md`,
  ampliación del 2026-12-08 y decompilados asociados. Sin llamadas a ECU,
  cambios de firmware, despliegue, commit ni push. Código de producto sin cambios
  en esta investigación; se conservan los cambios locales preexistentes.

- 2026-12-03: repositorio nuevo en rama feat/n57-monitor; no existen cambios previos.
- Ruling: el repositorio nuevo ya proporciona aislamiento; no crear un worktree de CFW.
- Ruling: no hay ruta DDE probada ni perfil verificado. Implementar transporte y
  validación de perfiles; mantener modo real bloqueado hasta aportar evidencia.
- CFW SDK gráfico/foco: trabajo delegado en el repositorio del framework.
- Pre-flight: modelo -> IPC -> recolector/UI; SDK -> módulo/UI; perfil -> diagnosis.

## Pendiente

- [x] Modelo, cálculos, navegación, scheduler y protocolo con pruebas.
- [x] Transporte HSFZ, perfiles directos de lectura y almacenamiento (host).
- [x] Seis vistas LVGL reales y capturas 1280×480 / 800×480.
- [x] Módulo CFW y cuatro binarios SH4 contra el nuevo SDK público.
- [x] Build, paquete, revisión y pruebas host/SH4 (2026-12-04).
- [ ] Emulador QNX y pruebas en vehículo (requieren entorno/evidencia real).

## Evidencia y decisiones

- 15 tests unittest host verdes: diez intercambios HSFZ simulados, tres
  ejecutables C de comportamiento y dos puertas de dependencias/paquete.
- Tests del núcleo observados fallar y pasar antes/después de implementación;
  igual para transporte, almacenamiento, UI, módulo, avisos e invalidación IPC.
- LVGL upstream emite un aviso al retirar la pantalla activa en cierre del
  display host. Las capturas y asserts terminan correctamente; no se oculta el aviso.
- Decisión inicial 2026-12-03, sustituida el 2026-12-04: solo lecturas directas UDS 22.
  D73N57A0 STATUS usa definiciones dinámicas 2C/F303: no habilitarlas sin
  reconstruirlas y verificarlas. Coste: telemetría real pendiente de perfil/ruta.
- Ruling: no incorporar datos CDS privados a la app. Sin proveedor público CFW
  validado, la fuente CIC permanece no disponible; no afecta a modo DEMO.
- Transporte y cross-toolchain requieren ejecución fuera del aislamiento Windows
  por bloqueo de localhost/runtime antiguo; fuera de él pasan las pruebas de red.
- Los cuatro componentes enlazan SH4 contra SDK CFW3 con request_leave_fullscreen
  y data_dir públicos. Pendiente pin/paquete definitivo al commit del framework.

## Revisión independiente y correcciones

- Revisión read-only del commit inicial por app_review. Defectos importantes
  contrastados contra el código; corregidos en esta misma pasada.
- Hijos reciben PID esperado y salen al desaparecer supervisor; test Linux
  reproduce cierre de colector y liberación gráfica del renderer con LVGL real.
- Retirada de callback sincronizada antes de shutdown; worker solo usa rutas
  copiadas. Sin reinicio automático con snapshot de sesión fallida.
- Generación de foco evita colapsar retirada/recuperación rápidas. Cola no borra
  teclas de arranque ni cambia navegación para teclas rechazadas por saturación.
- Identificación nunca habilita DTC; comandos confirmados y deduplicados,
  snapshots con cursor/reintento. Pruebas Linux con cola llena y comandos repetidos.
- Datos privados fuera de versiones, mediante data_dir público CFW.
- Aguja oculta en lectura inválida: regresión LVGL observada RED -> GREEN.
- Caché del renderer incorpora fingerprint SDK; recibo exige revisión igual al lock.
- CDS, ruta DDE, señales/cadencias y PDC reales siguen pendientes de vehículo;
  ninguna prueba de host/ELF sustituye esa evidencia.

## Diagnosis contrastada — 2026-12-04

- EdiabasLib fijada a 568ce0e1ef0393293ed9202db46f20e083b45b48, compilada como
  referencia host. BESTDIS desensambla una copia privada; no se modificó el PRG original.
- `STATUS_LESEN` sí genera lecturas directas para los identificadores de su tabla.
  `STATUS_MOTORDREHZAHL` genera limpiar/definir F303 y leerlo. Ambos contrastados;
  se retira la limitación artificial del motor anterior.
- Perfil privado candidato D73N57A0: 24 señales, 178 comparaciones de decodificación
  entre referencia y binario C, con extremos enteros, límites y puntos físicos.
  SHA PRG, trabajos, argumentos, resultados y unidades en `private/diagnosis/catalog.json`.
  `verified 0`, sin identidad inventada; no instalado ni empaquetado.
- Par de motor y estado booleano de regeneración sin mapear por semántica pendiente.
  Correcciones en mg/hub y orden físico, no la etiqueta us del job de orden de encendido.
- Sesión HSFZ persistente: alive 12/13, ACK, NACK separado de NRC, pending con
  plazos acotados, trabajos serializados y respuestas compartidas. Preparaciones
  fallidas no permiten lectura; fallo invalida señales y exige reidentificar.
- DTC desde perfil (`FS_LESEN` genera 19 02 0C), sin máscara FF universal. V1
  permanece legible; sin registro DTC explícito no se consulta memoria de averías.
- Windows: 31 pruebas, 25 PASS y 6 POSIX omitidas. Linux local sin red externa:
  6/6 PASS, incluidos reconnect/reidentificación/preparación, DTC deduplicado,
  procesos huérfanos y ciclo de vida LVGL/supervisor.
- Render real LVGL 800×480 y 1280×480: seis pantallas, aviso upstream de cierre
  previamente documentado. Inspección visual: conducción legible; algunos textos
  de unidad de las tarjetas Motor a 800 se recortan (detalle UI anterior pendiente).
- Revisión independiente: corregido en CFW el orden de autoarranque, que ahora
  espera capacidades antes de `init`. SDK público fijado a
  a5725cb00c9d48fe85b8d7e540cb5de45d509fe7; CFW host y build SH4 pasan.
- SH4 N57: cuatro binarios enlazados; paquete y recibo verificados, 9 archivos de
  app y dependencias públicas; sin PRG, perfiles privados ni binarios EdiabasLib.
- El toolchain antiguo quedó bloqueado sin actividad al enlazar. Se cerró solo
  esa compilación y se añadió timeout/reintento acotado con regresión; el nuevo
  build final pasó. No se modificó el toolchain del sistema.
- Consola IDEmu: el puerto registrado no acepta conexión (timeout). No se afirma
  ejecución QNX de esta versión. Identidad, ruta DDE, foco/PDC y ensayo E90 de
  30 minutos siguen pendientes. No se desplegó al emulador, coche ni USB físico.

## Ampliación par/potencia, regeneración y capturas — 2026-12-04

- Corregida la revisión incompleta anterior: `ActMod_trq` sí identifica par motor
  actual en Nm. `STATUS_BLOCK_LESEN` agrupa Epm_nEng y ActMod_trq, con una sola
  respuesta y marca temporal; habilita la potencia estimada ya implementada.
- El código de `STATUS_REGENERATION_CSF` sí define el booleano activo: máscara
  0x02 de CoEOM_stOpModeAct. Registro v2 `bit` con validación de máscara/ancho.
- Catálogo privado: 26 señales en 25 trabajos, 224 comparaciones referencia/C,
  incluidas combinaciones y los 32 bits individuales del modo de regeneración.
  Continúa `verified 0`, sin identidad inventada ni despliegue.
- Pruebas Windows: 33 descubiertas, 27 PASS y 6 POSIX omitidas. Pruebas nuevas
  de RPM/par/potencia compartidos, bit/regeneración, máscaras inválidas y truncado.
- Capturas reales del renderer LVGL de seis pantallas a 1280×480 y 800×480;
  variante DPF con regeneración activa. Todas marcadas DEMO.
- Corregido el recorte de valores/unidades en tarjetas estrechas, con tamaño
  de fuente adaptativo después del layout y regresión de anchura de texto.
- La captura reveló curvas invisibles por depender de estilos de un tema que no
  se carga. Estilos explícitos y regresión que verifica píxeles de las curvas.
- Revisión independiente: la pareja RPM/par se separaba en IPC. Corregido con
  mensaje P atómico y validación previa de ambos valores. Regresión de modelo
  y prueba Linux con cola saturada; publicación y reconexión vuelven a pasar.
- SH4 y paquete: reconstruidos y verificados con el SDK fijado; QNX/E90 pendientes.

## LVGL compartido de CFW — 2026-12-04

- N57 0.2.0 compila solo la interfaz, usando cabeceras/configuración/biblioteca
  del SDK CFW 0.7. Sin descarga ni compilación LVGL en el plugin.
- Contrato comprobado antes de crear objetos; ELF exige NEEDED/RPATH de CFW.
- Recuperación mediante `n57-restore`, sin dependencia LVGL, incluso cuando falta
  o es incompatible. El supervisor conserva el código de error y avisa en Apps.
- SDK verifica inventario, hashes y huella pública fijada; build SH4 y UI host
  realizados. Pruebas finales y recibos se registran al terminar esta migración.

- Validación final: Windows 38 tests, 30 PASS y 8 POSIX omitidas; Linux 8/8
  integración y 6/6 build PASS. Regresión adicional de cabeceras sin pin: PASS.
- CFW host suite y build SH4 completos: OK. UI compartida 800/1280: OK.
- Revisión independiente: SDK de plataformas antiguas invalidado por huella,
  inventario exacto y cabeceras fijadas, exit78 propagado y rescate sin LVGL.
- CFW fijado a c3c3f55; paquete N57 0.2.0 y SDK extraído sin Git verificados.
- 0.2.1: CFW fijado a 0f0853e (SDK con ui.h, ABI 3/1/1 y LVGL sin cambios); binarios idénticos a 0.2.0. Sin validar en coche.
- Binario renderer reducido de 610344 a 35760 bytes (el motor lo aporta CFW).
- La suite host completa bajo Linux conserva fallos previos de macros POSIX con
  C99 estricto; se ejecutó por separado la suite POSIX prevista para Linux.
- No se ha desplegado al coche ni actualizado el USB E:. No se ha hecho push.

## Transporte: comprobación de la plataforma HIGH — 2026-12-09

- La fábrica construye un objeto de plataforma cuyo getter constante evita el
  registro inicial F2/F7/F4/FA y hace retornar al callback MOST y a los escritores
  CAN. Sustituye la hipótesis de que bastaría observar/activar el registro MTP.
- Callback del router SH4 -> CAN excluido para la instancia normal del firmware
  original analizado. Esto no descarta toda la pasarela ni CPxyDiagnosis.
- Corrección tras seguir BMW_APPL del Combox: el cliente TeleServices usa MOST
  Diagnosis6/F2 para destinos ausentes del registro MOST, con canal0x50 y
  retorno asíncrono. DF/EF incorpora una vía Tester Assistant según variante.
  Falta identificar el servidor6/F2 y su acceso desde HmiMain. IOC/MCGW como
  propietario sigue siendo una hipótesis, no un canal ya demostrado.
- No se ha implementado backend nativo ni habilitado adquisición DDE.
- Retorno por mapa de tester: una nueva petición actualiza el routing. La
  propiedad del tester y las respuestas tardías siguen siendo parte del contrato.
- Verificador offline: 11 checks PASS; host backend abstracto 1/1 y HSFZ
  sintético 10/10 PASS. Sin prueba en coche, nuevo build/paquete ni despliegue.
- Se conservan los cambios locales previos. Esta continuación modifica solo
  documentación y añade evidencia/herramienta offline fuera del repositorio.

Captura pasiva ordenada de MOST y TDA en [tools/tda-passive](../tools/tda-passive/README.md). Pendiente de prueba en CIC.

### 0.2.15 · 14 de diciembre de 2026

Localizado el origen XML de DUMM y la búsqueda por hilo del gestor en HmiMain. Captura pasiva ordenada en --ioc-check con selección F2 en mayúsculas y minúsculas, descarte de líneas inválidas y ventana de 32 eventos. Prueba C con entradas fragmentadas, privacidad y rotación. ZIP SH4 verificado con SDK 00ee0408. Sin conexión MOST del plugin ni prueba en QNX real. Ver ESTADO_DIAGNOSIS_E90.md.

### 0.2.16 · 14 de diciembre de 2026

Second confirma el evento lógico 11 y la creación dinámica del proxy. MoipServer es candidato sin validación en vehículo. Se separan cinco trazas pasivas y se incluye test_tda_check.c en el descubrimiento de pruebas host. 47 pruebas superadas y 11 omitidas. ZIP SH4 verificado, sin despliegue. Ver ESTADO_DIAGNOSIS_E90.md.

### 0.2.17 · 14 de diciembre de 2026

Prueba local de transporte MOIP por selección expresa. Reutiliza el establecimiento TCP sin activar la sesión de diagnosis. Cierra al primer bloque o al vencer el plazo. Desactivada al ocultar el módulo para evitar reintentos por foco. Comprobados servidor silencioso, rechazo, datos y cierre en PC. La integración con n57-collect en Linux aislado verificó el mensaje de UI, cero bytes de aplicación enviados, ausencia de reintento y de conexión a HSFZ. Paquete SH4 verificado sin despliegue. Pendiente de QNX y E90.

## 0.3.7 — D73N57B0

Lista KWP 18 02 FF FF, detalle 17 limitado al índice de la última lista con perfil e identidad verificados. El control de respuesta exige 57 01 y el código solicitado. Validación PC con tests/test_freeze.c compilado con -DN57_DTC_TABLE, src/core.c y src/profile.c, y tests/check_freeze.py con PRG y ejecutable como argumentos. EdiabasLib coincide en 24 + 24 + 21 condiciones de respuestas sintéticas para 4A5E, 4A5F y 40E9. Regeneración en hexadecimal. Build de desarrollo SH4 con LVGL estático. Pendiente comprobar MOIP, navegación y presentación en el coche.

## 0.3.8 — Localización

Menú nativo, páginas LVGL, estados y averías frecuentes en español e inglés. El módulo usa parcel_bytes del SDK y sincroniza LANG es/en con READY y ALIVE. Pruebas de host con paquetes simulados, cambio de idioma y LVGL a 1280x480 y 800x480. Falta validar en vehículo la recepción y formato de mmi.language y el cambio en vivo.

## 0.3.9 — Paquete de producción

LVGL estático obligatorio en SH4. Se eliminan las pantallas de referencia, V850 y comprobación de nodos, la dependencia en ejecución del LVGL compartido y las herramientas de identificación del ZIP. El SDK se actualiza a 590789d con contrato LVGL conservado y huellas explícitas. Se usa el árbol de LVGL contrastado con el archivo local de 8.3.11. El verificador rechaza bibliotecas de interfaz compartida y ejecutables de prueba. El receptor de datos mantiene las comprobaciones de perfil e identidad. Validación en vehículo pendiente.
