# Perfiles y validación

## Perfil de telemetría

La app busca `dde.profile` en su `data_dir` persistente de CFW, fuera del directorio
versionado de binarios. Es un archivo privado,
seleccionado tras identificar la DDE y contrastar peticiones/unidades. Formato:

```text
N57PROFILE 1
name <nombre del perfil>
target <direccion hexadecimal>
tester <direccion hexadecimal>
verified 1
evidence <referencia a captura y verificacion de unidades>
identity <respuesta positiva 62F150... completa esperada>
read <id> <peticion22DID_hex> <prefijo62DID_hex> <offset> <bytes> <little> <signed> <scale> <add>
```

Los ejemplos numéricos de las pruebas son sintéticos, no DIDs del N57. No hay
perfil de producción incluido. Las líneas duplicadas, campos desconocidos,
señales repetidas y servicios de escritura hacen rechazar el perfil completo.
El offset se cuenta desde el servicio positivo, sin cabecera HSFZ. Anchos 1–4
bytes, orden y signo explícitos. Primero se aplica `raw × scale + add`, después
el rango físico de la señal. IDs y unidades están en `include/n57/core.h`.

`verified 1` declara el trabajo de validación del propietario del perfil; el
parser no puede certificarlo. Por eso también se exige evidencia e identidad
exacta y debe mantenerse privado hasta contrastarlo.

El recolector no interpreta PRG. Ejecuta trabajos acotados del perfil, contrastados
en host con EdiabasLib. `STATUS_MOTORDREHZAHL` limpia F303, lo define y lee 22F303;
`STATUS_LESEN` también produce lecturas directas para los identificadores de su
tabla. Ambas rutas están implementadas. No se trata F303 como un DID fijo ni se
confunde `EnginePowerclass` con potencia instantánea.

## Perfil versión 2 y procedencia

Conserva las cabeceras de v1, sustituye `read` por los registros siguientes y exige
la procedencia. Los valores hexadecimales del ejemplo son sintéticos:

```text
N57PROFILE 2
name synthetic-example
target 12
tester f4
verified 0
evidence host-only-synthetic
provenance <SHA256 del PRG, 64 hex>
reference <revision EdiabasLib, 40 hex>
job 0 STATUS_FIXTURE 22f303 62f303
step 0 2c03f303 6c03f303
step 0 2c01f30312340102 6c01f303
value 0 0 3 2 0 0 0.5 0
dtc 19020c 5902
```

`job`: índice consecutivo, nombre de procedencia, lectura y prefijo positivo.
`step`: preparación del trabajo; únicamente limpieza y definición F303 por
identificador, posición 1 y longitudes de 1–4 bytes. No admite servicios arbitrarios.
La lectura F303 exige ambos pasos, en ese orden, cada vez que se ejecuta el trabajo.
Una preparación negativa impide la lectura. No se cachean definiciones entre trabajos.
`value`: señal, trabajo, offset, ancho, endian, signo, escala y suma. Un trabajo
puede producir varias señales con el mismo timestamp. Máximo 26 trabajos/resultados.
`bit <señal> <trabajo> <offset> <ancho> <máscara_hex>`: extrae un único bit de
un entero big-endian como 0/1. Rechaza máscara cero, varios bits o fuera del ancho.
`dtc`: lectura 19 02 con máscara específica del perfil. Es opcional; sin ella
la lectura de averías queda deshabilitada, también para perfiles v1 antiguos.

La sesión TAS sobre HSFZ usa F4 como tester: EdiabasLib convierte el F1 del telegrama
BMW-FAST a su tester ENET (F4 por defecto). DDE candidata: 12. Esto no demuestra
enrutamiento desde CIC al motor. El portador apunta a Tester Assistant F0;
ECU12 queda dentro de `31 01 0F 0B + target + length_BE16 + UDS`. Solo se
envuelve una consulta ya admitida por la allowlist y no hay fallback directo.
El retorno positivo exige `71 01 0F 0B + ECU + length_BE16 + UDS`, sin bytes
sobrantes. NRC exterior31 se informa como fallo del gateway (rc4, gateway_nrc),
distinto del NRC interior de la ECU (rc1, nrc). Ambos pending respetan el techo
total. Plazos: respuesta/conexión 2 s, pending 5 s,
techo total por intercambio 15 s. Alive recibe 13 sin prolongar esos plazos.
NACK es un fallo de gateway, diferente de NRC de ECU. Fallo de trabajo invalida
las señales, cierra sesión y exige identificar de nuevo antes de reconstruir.

`tools/prepare_reference.py` fija fuentes por Git blob hash y registra hashes de
ejecutables. `tools/diag_catalog.py` ejecuta la referencia sin transporte real,
contrasta extremos enteros y límites físicos con el decodificador C y deja
`catalog.json`, `dde.profile` y BESTDIS en una carpeta ignorada `private/` u `out/`.
No admite otras variantes N57 sin sus correspondencias específicas.

El candidato tiene 26 señales en 25 trabajos y `verified 0`. El par procede de
`ActMod_trq` (par motor actual), leído junto con `Epm_nEng` mediante
`STATUS_BLOCK_LESEN` y argumentos `3;JA;LABEL;Epm_nEng;ActMod_trq`. Ambas muestras
comparten respuesta y timestamp; la fórmula existente deriva potencia y conserva
sus requisitos de vigencia/fuente/sincronización. No se usa la capa de embrague.
`STATUS_REGENERATION_CSF` lee solicitado, modo, bloqueo, distancia y tiempo. Su
código aplica máscara 0x02 al modo para generar `STAT_REGENERATION_LAEUFT_WERT`.
El perfil aplica ese bit al offset 4 (4 bytes) de la respuesta agrupada; el
contraste incluye los 32 bits individuales y combinaciones para no confundir
otros estados con regeneración activa.
Las correcciones seleccionan orden físico de cilindros y mg/hub. Distancia DPF:
metros del resultado PRG convertidos a km. El modo real continúa bloqueado.

Después de identificar el coche, regenerar con `--identity <62F150 observada>`.
Solo tras contrastar las señales con la herramienta de referencia, conservar
la captura en `evidence` y cambiar explícitamente `verified` a 1. Copiar ese
archivo privado al `data_dir` de la app; el build no lo instala ni lo empaqueta.

## Prueba de identificación

Desde la app se selecciona explícitamente «Identificar DDE». Se consulta únicamente
el candidato estático incluido; no se barre el bus ni se cambian sesiones.
Guardar la respuesta positiva completa, versión de app/CFW y logs del ensayo.
Una respuesta del gateway del CIC no prueba que haya respondido el motor.

El helper `n57-probe` imprime cuatro estados distintos: identificación positiva,
respuesta negativa, ACK/EOF/timeout y error de protocolo. No asigna un motor a
una identidad desconocida ni instala un perfil automáticamente.

## Matriz de aceptación

| Prueba | Evidencia necesaria | Estado |
|---|---|---|
| Núcleo y almacenaje | GCC host, asserts y unittest | Implementado |
| HSFZ | Servidor simulado, fragmentación/ACK/NRC/pending | Implementado |
| Tester Assistant F0 | Envoltorio nativo contrastado y servidor sintético; NRC, plazos, ECU, longitud | Implementado en 0.2.3; entrega real pendiente |
| Trabajos PRG | EdiabasLib fijada, BESTDIS, catálogo privado, comparación nativa | 26 señales, 224 comparaciones host (2026-12-04) |
| Pantallas | LVGL real, capturas 1280×480 y 800×480 | Implementado |
| Ciclo de vida POSIX | Procesos reales, huérfanos, foco rápido, IPC saturado | Tests Linux |
| SH4 | ELF32 LE EM_SH, imports, recibo | Ver artefactos de build |
| QNX emulado | Ejecución real de binarios, overlay/input/salida | Pendiente |
| Identificación DDE | Respuesta de ECU, no ACK | Pendiente de E90 |
| Señales | Contraste con herramienta de referencia | Pendiente de E90 |
| PDC/MENU | Cesión y recuperación de foco sin cubrir HMI | Pendiente de E90 |
| Estabilidad | 30 min, FPS/CPU/RSS/cadencia sin crecimiento continuo | Pendiente de E90 |

Objetivo inicial de dibujo: 15 FPS; datos rápidos hasta 10 Hz. Ninguno está
garantizado por el build ni por la emulación. Un acompañante puede observar y
registrar pruebas posteriores de conducción; la primera verificación será parado.

## Recuperación

Salir con BACK o MENU. El supervisor termina los hijos, y el proveedor CFW retira
su displayable. Si un rescate falla se conserva el bloqueo/recibo del proveedor;
no borrar esos archivos a ciegas ni iniciar otro overlay. Conservar logs y seguir
la recuperación documentada por CFW. No hay cambios en flash ni en Android Auto.

## LVGL de CFW (N57 0.2.0)

La UI host se valida contra una biblioteca compartida, no recompilando LVGL en
el plugin. El renderer SH4 exige SONAME/RPATH de CFW. El SDK exportado comprueba
inventario y hashes, y el lock fija cabeceras públicas y biblioteca SH4.
La recuperación del overlay usa `n57-restore`, sin dependencia de LVGL, y el
supervisor muestra el motivo de incompatibilidad. Coche y cargador QNX pendientes.
