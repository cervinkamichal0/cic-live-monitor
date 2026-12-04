# Ejecución — docs/PLAN.md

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
