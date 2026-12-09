# Contratos y ciclo de vida

## Fronteras

CFW carga `n57_monitor.so` mediante `cicfw_module_query` (módulo ABI 1).
El descriptor requiere framework ABI3 en `plugin.ini`. El adaptador comprueba
`struct_size`, capacidades de teclas/visibilidad, ruta gráfica y retorno
asíncrono al HMI y `data_dir` persistente antes de arrancar una vista. Copia las
rutas al iniciar: el worker no conserva accesos al host prestado después de shutdown.

Solo CFW conoce el HMI BMW y GF/layermanager. El renderizador hace `dlopen` de la
ruta pública prestada por el host, consulta `CicFwGfxV1` y presenta frames BGRA8888.
Nunca carga esa biblioteca dentro de HmiMain. No existe enlace con AA.

Un worker del módulo inicia y supervisa renderer y collector. Los callbacks HMI
solo cambian estado y encolan entrada, con una cola de 32 elementos. BACK puede
salir aunque la cola esté llena. La navegación del módulo y renderer usa el mismo
núcleo; no depende de que una respuesta IPC llegue para volver al HMI. Solo aplica
a la réplica las teclas aceptadas. Las retiradas de foco incrementan una generación,
incluso si se recupera foco antes del siguiente sondeo.

Pérdida de foco detiene ambos procesos. La finalización normal cierra el proveedor.
Tras caída del renderer, el supervisor solicita `restore` al proveedor en otro
proceso y pide retorno por el callback thread-safe del SDK. No libera capas ajenas.
No se hace `dlclose` del módulo dentro de HmiMain.
Ambos hijos reciben el PID esperado de HmiMain y salen cuando cambia su padre.
Shutdown revoca bajo mutex el callback asíncrono antes de devolver el préstamo;
el worker puede terminar el cierre de procesos sin volver a llamar al host.

## IPC local

El collector posee una única sesión Tester Assistant sobre HSFZ local; el hilo
HMI nunca ejecuta diagnosis. El portador se dirige a F0 y el envoltorio conserva
la ECU interior del perfil. Validación y allowlist se aplican antes del envío;
no se habilita un servicio31 genérico. El retorno exige rutina, ECU y longitud
exactas, y separa NRC exterior del asistente y NRC interior de la DDE.
La entrega HSFZ -> F0 real sigue pendiente de vehículo; no hay fallback directo.
Los trabajos del perfil serializan preparación y lectura. Un resultado compartido
se decodifica de forma atómica y publica señales con la misma marca temporal.
Al perder conexión o rechazar un trabajo se invalidan todas las señales, se
cierra sesión y se vuelve a identificar antes de consultar trabajos otra vez.
Las definiciones F303 se reconstruyen en cada trabajo, sin caché entre ellos.
El catálogo agrupa RPM/par actual en la misma respuesta; el renderer deriva la
potencia con el mismo timestamp y fuente. Regeneración usa extracción de un bit
de la respuesta de su trabajo; no interpreta cualquier modo no cero como activa.
El mensaje `N57/1 P <rpm> <par> <timestamp> <fuente>` mantiene esa pareja atómica
también en IPC. Se validan ambos valores antes de modificar el modelo; el
publicador no envía un segundo valor individual de par para esa adquisición.
EdiabasLib/BESTDIS son herramientas host de contraste; no forman parte del ABI
CFW, del ejecutable SH4 ni de la instalación pública.

Cada sesión crea `<data_dir>/run-<pid>-<serial>/` con permisos 0700. No se usa
`/tmp`: en el CIC es un enlace a `/dev/shmem` y no se puede asumir semántica de
directorio de un filesystem normal. La ruta base se limita a 80 bytes, dejando
espacio para los endpoints en los buffers y `sockaddr_un`. Una ruta demasiado
larga o una creación fallida aborta con un error explícito antes de lanzar hijos.
Al cerrar solo se eliminan los endpoints y el directorio propiedad de esa sesión.

Endpoints:

- `super`: READY, ALIVE, EXIT desde renderer al supervisor.
- `ui`: muestras y estado desde collector; teclas desde módulo.
- `ctl`: página, lectura DTC, CSV y exportación desde renderer a collector.

Sockets Unix datagram no bloqueantes, mensajes ASCII de menos de 192 bytes.
No se transmite una estructura C, punteros ni Parcel prestados entre procesos.
La versión es `N57/1`; muestras:

```text
N57/1 S <signal_id> <value_base_units> <monotonic_ms_u32> <source>
N57/1 X <signal_id>
N57/1 K <key> <steps> <pressed>
N57/1 T <status>
N57/1 I <identification_hex>
N57/1 PAGE <page>
N57/1 C <id> DTC
N57/1 C <id> LOG <0|1>
N57/1 C <id> EXPORT
N57/1 A <id>
N57/1 D <generation> <index> <count> <description>
```

El reloj de todos los procesos es CLOCK_MONOTONIC, con resta u32 para soportar
wrap. Muestras con fuente DEMO se rechazan en real y viceversa. Se rechazan
NaN, infinito, rangos imposibles, longitudes excesivas, NUL incrustado y campos sobrantes.
Snapshots con cursor persistente ante EAGAIN reparan valores/metadatos/resultados.
Los comandos se reintentan hasta ACK y se deduplican por id para no repetir
efectos como exportar. La página visible se reanuncia periódicamente.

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

## Dependencia gráfica compartida (0.2.0)

CFW proporciona LVGL compilado, cabeceras y configuración. `n57-render` enlaza
`libcicfw-lvgl8.so.1` del HDD con ruta explícita; solo la UI es código del plugin.
El adaptador native no enlaza LVGL. `n57-restore` recupera el overlay sin LVGL;
la diagnosis tampoco depende del motor gráfico. El SDK puede distribuirse sin
checkout Git; inventario/hashes y huella de cabeceras quedan verificados y fijados.
