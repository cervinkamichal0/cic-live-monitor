# Transporte nativo de diagnosis — ejecución 2026-12-08/09

Objetivo: implementar diagnosis N57 hasta disponer de una versión que pueda
probarse. HSFZ directo a la DDE no alcanza CAN. La versión0.2.3 implementa el
intercambio Tester Assistant F0 usando HSFZ como portador; la entrega real al
asistente y a la DDE sigue pendiente de prueba en vehículo.

## Ruta elegida: Tester Assistant (decisión del usuario)

Continuar la decisión de la sesión anterior: usar Tester Assistant; no reabrir
la selección de ruta ni presentar su existencia como un nuevo descubrimiento.

Diseño acotado: mantener HSFZ como portador local hasta el asistente F0 y
encapsular exclusivamente las consultas permitidas a la ECU del perfil. El
collector conserva target12/tester del perfil, allowlist, NRC y plazos. El
portador usa targetF0; nunca envía la consulta desnuda a target12 ni hace
fallback directo. No requiere llamadas BMW desde workers ni cambios de SDK.

La referencia nativa HmiMain adquiere CPxyDiagnosis(0xF0) en 0x0825cdec,
envía desde63 haciaF0 en 0x082b2f7c y serializa el envoltorio UDS mediante
0x08d48040. El parseo 0x08d48124 exige cabecera positiva, ECU y longitud.
Esto demuestra protocolo y cliente nativo; la entrega HSFZ -> F0 y su retorno
al tester TCP todavía requieren prueba en vehículo. El paquete será candidato
de ensayo, no una versión de adquisición validada.

Plan de ejecución (en el checkout existente, conservando el trabajo de ayer):

- [x] Probar primero el intercambio TAS en host: envoltorio exacto, ACK/alive,
  NRC exterior/interior, pending, ECU ajena, longitud, fragmentación y máximo.
- [x] Añadir apertura TAS a la sesión sin ampliar la allowlist pública a 31.
  Separar NRC del asistente de NRC de la DDE y conservar cierre/invalidation.
- [x] Cambiar collector/probe a TAS; probar identificación, trabajos persistentes,
  reconexión y DTC autorizado; conservar el modo DEMO sin tráfico.
- [x] Regresiones host y POSIX disponibles, cross-build SH4, revisión del paquete
  y documentación. Sin despliegue físico ni commit/push en esta ejecución.

## Plan inicial del 2026-12-08 (histórico; sustituido por la ruta TAS anterior)

1. Cerrar envío y retorno nativos. Se investiga CPxyDiagnosis/MTP local y el
   IODevice CAN; no asumir endpoint, loopback o ABI por el nombre de una clase.
   Conservar evidencia de firmware y ensamblador fuera del repositorio.
2. Separar sesión UDS de HSFZ con un backend de tramas diagnósticas. Operaciones
   send/receive/close reciben contexto y deadline monotónico. Receive devuelve
   origen, destino y payload UDS; el backend conserva propiedad de su contexto.
   No se añaden llamadas BMW al worker N57 ni se cambia el SDK fijado.
3. La sesión mantiene allowlist, dirección de ECU/tester, respuesta esperada,
   NRC/pending, timeout total, invalidación y cierre. Pruebas host deben detectar
   datos de otra ECU, respuestas truncadas, errores, reconexión y cierre.
4. Integrar el backend nativo real con collector/módulo o proveedor independiente
   compatible con el SDK. Cerrar afinidad, cancelación, callbacks tardíos y ciclo
   de vida antes de preparar el paquete. Demo no envía diagnosis.
5. Ejecutar regresiones host, integración de procesos, cross-build SH4 y revisión
   del paquete. Una prueba simulada demuestra el contrato, no la ruta en el E90.

## Paso 2: interfaz acotada

Archivos: include/n57/diag.h, src/transport.c y pruebas nuevas de backend host.
N57DiagFrame: origen, destino, tamaño y hasta N57_DIAG_BYTES de UDS.
N57TransportOps: send(ctx,target,tester,request,size,deadline),
receive(ctx,frame,deadline), close(ctx).
Receive: 1=trama, 0=timeout/EOF, -1=error; errores propios del gateway pueden
propagarse separados de NRC. Attach valida operaciones y direcciones y conserva
los tiempos configurados. Close debe invocarse una sola vez por sesión abierta.

Se verifica primero con un backend host determinista. Este paso es infraestructura
del transporte solicitado y permanece incompleto hasta ejecutar los pasos 1 y 4.

## Investigación anterior al backend TAS: callback del router SH4 excluido

El seguimiento de la fábrica y su objeto de plataforma resuelve una condición
que el 2026-12-08 se había dejado como prerrequisito de ejecución: la instancia
normal del router HIGH no registra los testers locales ni procesa el reenvío
MOST/CAN. El mismo getter de plataforma devuelve una constante distinta de cero
y hace salir también de los métodos que escriben a CAN. No depende de leer
Diagmode. Activar únicamente ese modo o registrar F4 no habilita ese callback
en la instancia normal del firmware original analizado.

El enrutamiento MTP genérico no demuestra disponibilidad de ese backend. Esta
conclusión no excluye otros transportes IOC ni describe instancias parcheadas.
La investigación debe cerrar un transporte habilitado con envío, recepción y
propiedad del lector antes de integrar el collector. No se propone modificar
firmware para eludir estas comprobaciones.

### Corrección tras contrastar el cliente TeleServices del Combox

La conclusión inicial se extendió demasiado al descartar un puente HMI o
CPxyDiagnosis en general. El cliente real del Combox consulta el registro MOST
y, cuando no encuentra la ECU de destino, selecciona FBlock Diagnosis 6,
instancia F2. Envía por canal 0x50 y entrega el stream de respuesta mediante
callback. DF/EF usa además un envoltorio Tester Assistant según variante.

Por tanto, el callback SH4 excluido no representa toda la pasarela. El siguiente
punto de investigación es el servidor de 6/F2 y su ruta desde HmiMain, sin asumir
que el IOC es ya el propietario demostrado. Esta evidencia no constituye aún
backend de producto ni prueba de acceso real a DDE.

Evidencia privada fuera de Git:
`04_analysis/vehicle_diagnosis_20261106/combox_teleservices_2026-12-09/FINDINGS.md`
y decompilados de BMW_APPL con SHA y logs de importación efímera read-only.

Además, el mapa nativo de retorno guarda el routing por número de tester y lo
actualiza con peticiones posteriores. Un eventual backend debe garantizar su
propiedad y controlar respuestas tardías: el retorno no lleva una generación
de sesión propia de N57.

Evidencia privada fuera de Git:
`04_analysis/vehicle_diagnosis_20261106/transport_resume_2026-12-09/FINDINGS.md`,
decompilados dirigidos y verificador que comprueba hash, fábrica, vtable e
instrucciones (11 checks PASS). Pruebas host actuales: backend abstracto 1/1,
HSFZ sintético 10/10 PASS. No acreditan acceso a DDE. Sin cambios de código
ejecutable, build SH4, paquete, despliegue, commit ni push en esta continuación.
