# Contratos y ciclo de vida

## Fronteras

CFW carga `n57_monitor.so` mediante `cicfw_module_query` (módulo ABI 1).
El descriptor requiere framework ABI3 en `plugin.ini`. El adaptador comprueba
`struct_size`, capacidades de teclas/visibilidad, ruta gráfica y retorno
asíncrono al HMI antes de arrancar una vista.

Solo CFW conoce el HMI BMW y GF/layermanager. El renderizador hace `dlopen` de la
ruta pública prestada por el host, consulta `CicFwGfxV1` y presenta frames BGRA8888.
Nunca carga esa biblioteca dentro de HmiMain. No existe enlace con AA.

Un worker del módulo inicia y supervisa renderer y collector. Los callbacks HMI
solo cambian estado y encolan entrada, con una cola de 32 elementos. BACK puede
salir aunque la cola esté llena. La navegación del módulo y renderer usa el mismo
núcleo; no depende de que una respuesta IPC llegue para volver al HMI.

Pérdida de foco detiene ambos procesos. La finalización normal cierra el proveedor.
Tras caída del renderer, el supervisor solicita `restore` al proveedor en otro
proceso y pide retorno por el callback thread-safe del SDK. No libera capas ajenas.
No se hace `dlclose` del módulo dentro de HmiMain.

## IPC local

Cada sesión crea `/tmp/n57-<pid>-<serial>/` con permisos 0700:

- `super`: READY, ALIVE, EXIT desde renderer al supervisor.
- `ui`: muestras y estado desde collector; teclas desde módulo.
- `ctl`: página, lectura DTC, CSV y exportación desde renderer a collector.

Sockets Unix datagram no bloqueantes, mensajes ASCII de menos de 192 bytes.
No se transmite una estructura C, punteros ni Parcel prestados entre procesos.
La versión es `N57/1`; muestras:

```text
N57/1 S <signal_id> <value_base_units> <monotonic_ms_u32> <source>
N57/1 K <key> <steps> <pressed>
N57/1 T <status>
N57/1 I <identification_hex>
N57/1 PAGE <page>
N57/1 DTC
N57/1 LOG <0|1>
N57/1 EXPORT
```

El reloj de todos los procesos es CLOCK_MONOTONIC, con resta u32 para soportar
wrap. Muestras con fuente DEMO se rechazan en real y viceversa. Se rechazan
NaN, infinito, rangos imposibles, longitudes excesivas, NUL incrustado y campos sobrantes.

## Consulta y disponibilidad

Collector mantiene una petición en vuelo. Prioriza señales de la vista visible,
consulta temperaturas a 1 Hz y DPF cada 5 s como objetivos, no garantías. Una
consulta tiene deadline global de 2 s, máximo 32 tramas de 512 bytes. La pérdida
repetida obliga a reidentificar antes de continuar. DTC es una consulta exclusiva.

No hay un proveedor CDS inventado: si CFW publica señales internas validadas en
el futuro, se incorporarán como fuente CIC a este contrato sin cambiar los relojes.

## Dependencia de CFW

El código genérico y sus pruebas viven en `cic-plugin-framework`, desarrollado por
el agente framework_sdk. Este repositorio fija la revisión de ese SDK; no contiene
una copia, submódulo ni parche automático del framework. Sin CFW compatible la
app no se abre. El build solo lee sus headers públicos.
