> **Actualización 2026-12-20:** la ruta MOIP con tester F7 alcanza la DDE (KWP). Ver [MOIP_KWP.md](MOIP_KWP.md). Lo siguiente es histórico.

# CIC High E90 · Estado de la diagnosis desde CFW

**Corte del 14 de diciembre de 2026.** Repositorio cic-n57-monitor, base 8ddd98c con cambios locales. Este informe actualiza las conclusiones de los días 4 a 13. El material de análisis y los registros originales están en el espacio de trabajo CIC_HIGH_HANDOFF, fuera de este repositorio.

## Qué se ha conseguido en el coche

**Todavía no hay una lectura de la DDE desde CFW ni una captura que demuestre que la petición del plugin salió al CAN.** No se ha recibido una respuesta de aplicación de TAS. Tampoco se ha demostrado una interfaz para elegir libremente ID, DLC y datos desde QNX. Sigue abierta la posibilidad de hacer diagnosis mediante la pasarela original aunque no exista una interfaz CAN RAW.

El objetivo de producto es ofrecer a los plugins de CFW una interfaz de diagnosis similar a EDIABAS. El primer criterio de éxito es una identificación de solo lectura de una ECU conocida, con solicitud y respuesta correlacionadas. La capacidad de enviar y recibir tramas CAN propias requiere una demostración independiente.

### Prueba del 13 de diciembre

Fuente local en `CFWLOGS/n57-monitor/PLUGIN.LOG`, líneas 190–215. Tiempos del recolector en milisegundos, relativos al envío.

| Tiempo | Observación | Qué demuestra |
|---|---|---|
| Antes del envío | Conexión a localhost:6801 | Hay un servicio local HSFZ accesible. |
| 0 ms | Tester F4, destino exterior F0, destino interior 12, identificación 22 F1 50 | El recolector escribió una petición. La variante de DDE y las direcciones siguen siendo candidatas. |
| +40 ms | Respuesta de transporte de tipo 02 | ACK HSFZ. No confirma ejecución TAS, selección MOST ni salida CAN. |
| +2005 ms | read timeout, no response after ack | No llegó respuesta de aplicación dentro de la ventana. |
| +2006 ms | rc=2 ack=1 dde_nrc=00 tas_nrc=00 bytes=0 | No se recibió ni respuesta positiva ni negativa. Los ceros no significan aceptación. |

La prueba IOC encontró los nodos CH2, CH3, CH4, CH5 y CH6 mediante stat. La consulta pidin terminó tras 1208 ms con cero bytes. No se demostró apertura por Root ni tráfico. El estado de pantalla «sin respuesta DDE» tampoco permite saber si la DDE recibió la petición.

El verificador de TDA revisó 162 archivos .log y slog.txt. Encontró el ACK y el timeout del plugin. No encontró las marcas buscadas de selección de instancia, respuesta del cliente TDA o entrega a la DDE. Los archivos pueden solaparse y el nivel de logging puede ocultar eventos.

## Qué hacía BMW y qué hace el plugin

| Cliente | Comportamiento observado en código | Límite |
|---|---|---|
| Combox BMW_APPL y TDA de CicHighEceUsaSecond | Para dirección física buscan Diagnosis 06 con la instancia de la ECU. Si falta en el registro, eligen 06/F2 y conservan el destino físico. El Combox usa FunctionID 50. | La selección de un proxy no demuestra que haya proveedor. |
| Esos clientes para DF/EF | Activan la rama TAS. La codificación selecciona variante y existen formatos KWP y UDS. | No extrapolar la rama funcional a la identificación física de la DDE. |
| HmiMain C1A | CIbaCommunication usa CPxyDiagnosis 06/F0, origen 63 y destino interior 10. Construye y analiza el envoltorio UDS de Tester Assistant. | Demuestra otro uso nativo de TAS. No demuestra equivalencia con F4 por TCP ni con la ECU 12. |
| N57 Monitor | HSFZ local con TAS F0, tester F4 y perfil candidato DDE 12. | Solo transporte reconocido en el coche. Las respuestas satisfactorias anteriores proceden del simulador. |

**Corrección importante.** La petición física de TeleServices constituye la referencia más útil para la DDE. Sustituir F0 por F2 en el socket no reproduce esa ruta. F2 puede designar una instancia de servicio o aparecer en un mapa de testers. Son registros distintos. No copiar la identidad de otro cliente.

El router SH4 diferencia el mapa de clientes lógicos, los dispositivos locales y el retorno por tester. El recorrido de descubrimiento funcional limita las instancias a las inferiores a F0. La rama individual puede crear un proxy por dirección. Por ello, el filtro del recorrido funcional no demuestra por sí solo que F0 sea imposible. La recepción HSFZ estudiada carece de una salida CAN directa hacia la DDE. Una pasarela posterior necesitaría un servicio operativo y un retorno válido.

El V850 contiene TPGW, de la familia Diagnosis 06, con instancia inicial FF. Ni FF ni la presencia del cliente de F2 identifican al propietario efectivo de F2 o F0 en el E90. No extrapolar la implementación de ZGW de otras plataformas ni presuponer el encaminamiento de la JBE instalada.

### Selector de Second

Campo TDA_CFG_IND_PDM_GR_NBR, bloque Telefon_Telematik_Online. El cliente lee 80 bytes y extrae el nibble bajo del desplazamiento 0x22. Coincide con nueve definiciones NCS E89 entre CIC.C08 y CIC.C1A. Esas definiciones describen el formato, no el valor instalado.

| Grupo | Par interno del selector funcional |
|---|---|
| 0 o 2 | F3/F2 |
| 1, 3, 4, 5 o 6 | F0/F0 |
| 7 u otro no determinado | No inferir la variante. El selector puede conservar estado previo. |

Este dato contextualiza las solicitudes funcionales. No decide por sí solo la ruta física ni acredita el registro de un servidor.

## CAN y Vehicle, resultados separados

- **TX.** En los dos bancos de CI62F1 se localizaron cinco llamadas directas al gestor TX. Corresponden a energía, gestión de red, dos ramas de transporte restringido y la matriz. La tabla TX contiene 61 entradas, 54 IDs distintos y longitudes de hasta ocho bytes. Dos constructores con campos variables carecían de llamadas relativas directas y punteros absolutos en el barrido. No se excluyen referencias indirectas. No se observó en banco que un envío del plugin produjera una trama.
- **RX.** Hay copia del buzón, filtrado y cola. La unión teórica es de 216 IDs fijos y 121 de matriz si se carga la configuración. Los 337 no son una lista de tráfico observado. La matriz A9284327.0da contiene 128 filas RX, 531 transformaciones y 179 objetos de salida. Se encontraron 306 reglas de bits y 225 de bytes.
- **Vehicle.** El bloque 05/00 contiene 91 funciones de salida. Una lista temporal admite 80. La inclusión efectiva de cada función depende de cómo se construya la lista. El registro de funciones disponibles y la lista de clientes suscritos son distintos.
- **IPC.** CH3 y CH4 son referencias de la comunicación QNX–IOC. Se identificó una vía condicional de retorno por CfIpc y CH4. CH5 tiene consumidores NDR. No se acreditó un canal de tramas arbitrarias. CANMESSAGE en Second pertenece al ámbito de diagnosis.

| ID CAN | Función 05/00 | Evidencia |
|---|---|---|
| 1A0 | 221 | Second solicita CarSpeed. La función 500 es diferente. |
| 1D0 | 22B | Root y Second solicitan EngineStatus. Dos bits de estado, insuficientes para RPM. |
| 304, 3B0, 1C6 | 228, 22C, 232 | Root solicita GearBox, ReverseGear y PDCAcousticMessage respectivamente. |
| 23A | 224 | Second solicita IgnitionKey. |
| 0AA | CB9, CBE | Byte 3 y bytes 5,4 respectivamente. RPM sigue siendo hipótesis. |
| 1C2 | 231 | Copia ocho bytes en posiciones 2–9 de un objeto de diez bytes. No acredita acceso CAN RAW. |
| 1D0 | CC3 | Candidata adicional de matriz. |

Los grupos de suscripción identificados en Root y Second no solicitan 231, 500, CB9, CBE ni CC3. La búsqueda no cubre todo consumidor dinámico. Vehicle queda como fuente complementaria de telemetría.

## Estado de entrega y siguiente prueba

El último ZIP de plugin existente es 0.2.13. La candidata 0.2.14 está en fuentes locales. El chequeo IOC añade lectura pasiva del selector y recuentos históricos. No cambia el transporte de identificación. El compilador y ensamblador QNX 6.3 fallaron con WinError 623 en Windows. No existe ZIP SH4 0.2.14 validado. En PC pasaron 45 pruebas y se omitieron 10. El lector C también pasó su prueba específica.

Alternativa experimental en `tools/tda-passive/` y `out/tda-passive.zip`. SHA-256 del ZIP original: 09A679E72A4C27F1B88E7FBB82F8CDAF2B11C314AC5E715573B5CDA29DFE5A45. Se comprobó el archivo ZIP. **El script no se ha ejecutado en QNX ni se pudo validar con la shell local.** No es instalable desde el menú CFW. No inicia una consulta BMW.

1. Conservar el log original. Extraer la carpeta tda-passive en la raíz del USB. Con el coche parado, ejecutar en la consola del CIC, usando un nombre nuevo si ya hay una captura.

       /bin/ksh /fs/usb0/tda-passive/tda.sh > /fs/usb0/TDA_01.LOG

2. Conservar la salida, los errores de consola, el slog y el PLUGIN.LOG del mismo arranque. Anotar versión, hora y si hubo actividad normal de TeleServices. Evitar mezclar sesiones. La salida resumida carece de marcas de tiempo suficientes para correlacionar respuestas.
3. Si no hay datos, comprobar que el script terminó, que la lectura fue válida y que existen trazas BMW. Un historial vacío no descarta el servicio. Si hay CONNECTED, comprobar desconexiones posteriores. Buscar el registro de dispositivos locales para identificar al proveedor en ese arranque.
4. Si aparece una selección F2 con TAS=0, contrastar el destino físico y la respuesta en la misma operación. En banco, correlacionar con una captura CAN independiente para demostrar salida y retorno. Un ACK, un proxy o un contador de respuestas aislado no bastan.
5. Solo tras una identificación válida y repetible, evaluar el backend de solo lectura de CFW. Mantener el simulador, los límites de las consultas y el control de respuestas tardías. Sin prueba de transporte, no atribuir un timeout a la DDE.

## Ampliación del 14 de diciembre · Consultas físicas originales de TeleServices

El CIC y el Combox contienen catálogos PDM internos aun sin XML externo. En Second, 0x08A628D8 carga el bloque de 41 781 bytes y 0x08A61030 lee una matriz de 10 por 7. El bloque de BMW_APPL mide 41 780 bytes. Ambos tienen 25 secciones. El extractor identifica en ambos los mismos 29 registros con par 12/F2 al comparar sección, nombre, servicio y argumento. Esta coincidencia se limita a esos campos. No identifica al nodo que publica 06/F2.

| Sección | Registros coincidentes |
|---|---:|
| ATM_2 | 4 |
| ATM_3 | 9 |
| ATM_4 | 2 |
| ATM_5 | 12 |
| TBG_0 | 2 |

De los 29, 27 son lecturas de 12 identificadores distintos con servicio 22. Diez coinciden en los literales de solicitud de trabajos D73N57A0 del N57, entre ellos STATUS_SYSTEMCHECK_AEP_INFO_1 y _2, STATUS_MESSWERTE_IBS y STATUS_IGRINFO_AEP. No hubo coincidencia literal para 403A y 4040. El catálogo incluye otras variantes. El nombre de la sección no identifica por sí mismo la variante del coche. F150 no aparece en los 29 registros comparados. Sigue siendo una consulta del perfil de identificación del plugin, sin prueba de que TeleServices la usara para esa ECU.

Second separa selección, conexión y envío. En 0x08A87F8C selecciona el proxy. En 0x08A87DDA compara la clave del evento con la esperada. La entrada 11 del despacho de 0x08A87C78 conduce a la ruta de envío. Con la marca TAS a cero, 0x08A87A30 salta al envío común sin construir la envoltura TAS. El aviso diagReqPhysical: send OK indica éxito local del envío. DiagnosisChannel received indica actividad del canal. Se requiere aún correlación de destino y respuesta. Ninguna de estas conclusiones está validada en ejecución en el E90.

Reproducir con python 04_analysis/vehicle_diagnosis_20261106/check_pdm_d73.py desde el espacio de trabajo privado. El script compara patrones de registros y literales del B1V. No ejecuta trabajos ni decodifica todos los tipos PDM. Se amplió check_tda_evidence.py para buscar las etapas de TeleServices en las capturas. El ZIP de consola anterior no incluye estas nuevas búsquedas. Conservar el slog original para el análisis.

## Cliente nativo de Second y límites de la prueba del 14 de diciembre

**La ruta física existe en el código de Second. Sigue pendiente demostrar que un proceso independiente de CFW puede usarla y que el vehículo transmite la petición por CAN.** El análisis es estático y corresponde a CicHighEceUsaSecond.

| Etapa | Evidencia en SH4 | Alcance |
|---|---|---|
| Creación | 0x08A84564 crea CPVehicleBusManager mediante 0x08A87F3C y lo guarda en +0x0C. Pasa la interfaz secundaria de CPDiagManager (+8) como receptor a 0x08A87F8C. | El cliente necesita un receptor de eventos con estado. |
| Contexto MOST | 0x080731D8 intenta recuperar el contexto mediante 0x0808378C y vuelve a comprobarlo. 0x08092B68 llama a pthread_getspecific y selecciona una entrada por índice dentro de los datos del hilo. El mensaje de error en 0x0985F130 menciona un hilo sin soporte MOST. | El registro depende del entorno de ejecución del hilo. No se ha identificado una API pública que lo inicialice para otro proceso QNX. |
| Proxy | 0x0809BF28 consulta la caché. Su llamador 0x08325D7C crea el proxy si falta. 0x0829FF90 construye tres canales. 0x0829F7F8 configura el primero con FunctionID 0x50. | La existencia de un objeto local no acredita que la instancia remota esté disponible. |
| Eventos | 0x08A87D88 filtra por clave. En 0x08A87C78 los eventos 1 y 7 conducen a recepción, 4 y 14 a error y 11 a la preparación del envío. | El evento 11 corresponde a CONNECTED del dispositivo lógico, según dos receptores de Second. |
| Retorno | 0x08A8792C comprueba 0x50 y entrega el flujo al receptor. La tabla secundaria 0x09B1144C apunta a 0x08A838B0, que ajusta el puntero en −8 y salta a 0x08A838BC. Allí se separan TAS y la respuesta física. | Se ha identificado el receptor interno de Diagnosis. La recepción de 0x05/0x00 por Vehicle es una cuestión distinta. |

**Corrección para la captura pasiva.** En la traza `TDA: diagResponse from TGT 0x%02X`, el argumento procede de 0x08A7F4FC, que lee el byte +0x10 de la petición guardada en CPDiagManager +0x14. El texto puede aparecer también en rutas de error. Un contador de destino 0x12 solo vincula la actividad a una petición dirigida a la DDE. Para acreditar una lectura hace falta validar el contenido de la respuesta y correlacionarlo con esa petición. Para atribuir la transmisión al CAN hace falta además una captura independiente del bus.

El V850 implementa un proveedor local para 06/F2, según el análisis siguiente. Queda por localizar una interfaz de diagnosis expuesta a otros procesos y comprobar qué proveedor resuelve MOST en el coche.

## Proveedor 06/F2 y recorrido hacia la DDE

**El candidato identificado en el firmware es el servicio de diagnosis de TPGW del IOC V850.** F2 designa una instancia MOST. El destino físico de la consulta N57 sigue siendo 0x12. El registro inicial 06/FF y los objetos por instancia son vías distintas que comparten cola. Las direcciones siguientes corresponden al banco A.

### Cómo se identifica al proveedor

Antes de iniciar el objeto general TPGW, 0x237CE llama a 0x2A5BA. El bucle combina el bloque 06 con F2, F4, F7 y FA, copiados desde ROM a 0xFFFF4048 en ambos bancos. 0x2478E deriva el bloque 06 a 0x26002. El constructor 0x4AD36 conserva bloque e instancia en los desplazamientos +0x10 y +0x11 del objeto. La tabla 0x10D20 remite a 0x10CE0 y al receptor 0x25E16. Así se vincula F2 al receptor independientemente de la entrada FF.

**El resultado del inicializador no acredita que el objeto esté disponible para responder.** En esta imagen 0x4B36A, 0x4B33C y 0x4B35C devuelven 1 al retornar. Después, 0x266A4 intenta insertar clave y objeto en la colección que consulta 0x266E0. El resultado de inserción decide la traza 0x6205 o 0x6206 si está habilitada, pero 0x26002 devuelve el estado anterior. Es una posibilidad de fallo, sin evidencia de que haya ocurrido en el E90.

### Ida y retorno

| Tramo | Evidencia y límite |
|---|---|
| Second en SH4 | CPDiagManager delega en CPVehicleBusManager. Si falta la instancia física en el registro, CPxyDiagnosis selecciona 06/F2 para la consulta física con función 0x50. |
| MOST hacia el IOC | El cliente y el proveedor coinciden en bloque, instancia y función. Falta observar la resolución y entrega en el mismo arranque. |
| IOC hacia CAN | 0x25E16 encola, 0x2A542 consume y 0x2A458 despacha. 0x22508 filtra antes del transporte segmentado. El código alcanza la cola CAN y el controlador. No hay captura de esa transmisión para la consulta del plugin. |
| Bus del CIC hacia DDE | La pasarela JBE/JBBF del E90 es la hipótesis de reenvío hacia PT-CAN. Faltan la variante instalada, su ruta efectiva y una respuesta atribuible a la DDE. El firmware del CIC por sí solo no permite cerrar este tramo. |
| Regreso al IOC | 0x22570 puede derivar por 0x2A238 o 0x2A2DE a 0x24094. 0x266E0 busca el objeto por bloque e instancia. Si existe, 0x24064 y 0x23E34 consultan el remitente guardado mediante 0x263FC. |
| Regreso a Second | El receptor de función 0x50 entrega el flujo a CPDiagManager por 0x08A838BC. Falta correlacionar el contenido de una respuesta válida con la consulta y las capturas del bus. |

El ensayo HSFZ local solo produjo ACK y timeout. No consta que entrara en el cliente nativo de Second. Para cerrar la ruta se necesitan registros MOST y capturas pasivas sincronizadas a ambos lados de la pasarela durante una identificación de fábrica de solo lectura.

Evidencia local en `04_analysis/ioc_v850_20261212`. Se descompilaron 12 entradas del banco A en `f2_owner.txt` y `f2_status.txt`. Se verificaron ambos bancos con `check_diag_instances.py`, `check_diag_queue.py` y `check_reply_owner.py`. La revisión de los retornos constantes corresponde solo al banco A.

Los cuatro volcados locales de Ghidra en `04_analysis/vehicle_diagnosis_20261106` son `tda_lifecycle.txt`, `tda_broker.txt`, `tda_registry.txt` y `tda_events.txt`. Contienen 50 entradas y 48 direcciones distintas.

## ¿Puede el plugin pedir una identificación a Second?

En la revisión de CFW fijada en dependencies.lock.json (00ee0408), los cinco encabezados públicos de include/cicfw carecen de una API de diagnosis MOST. CicFwHostV1 permite leer un parcel recibido, gestionar la interfaz, registrar mensajes y lanzar procesos. El callback event entrega eventos al módulo. Ninguna de esas firmas documenta el envío de solicitudes a TDA.

En Second, 0x08A68370 espera un objeto de comando ya construido en +0x258. Si falta, abandona el despacho. El caso 1 genera la traza de recepción de diag_request. El mismo despacho trata estados de sesión y operaciones PDM. La tabla de nombres de comandos en 0x09F71504 contiene diag_request y diag_response. La rutina 0x08A77F30 trata el evento de la máquina de estados. Ninguna de las dos funciones demuestra que exista un servicio QNX público con ese nombre.

El límite de la evidencia está antes de ese despacho. Falta determinar quién suministra el objeto de comando y si ofrece una interfaz local documentada. No se ha descartado otra interfaz del sistema. Evidencia local en 04_analysis/vehicle_diagnosis_20261106/tda_interface.txt.

## Índice de evidencia para retomar

Rutas relativas a CIC_HIGH_HANDOFF. No publicar volcados privados, firmware, PRG ni logs del coche junto con el código.

- `04_analysis/vehicle_diagnosis_20261106/` contiene `router_with_literals.c`, `ROUTER_TESTERMAP_2026-12-04.md` y `check_tda_evidence.py`. Revisar las correcciones posteriores antes de usar las conclusiones del día 4.
- Dentro de esa carpeta, consultar `combox_teleservices_2026-12-09/FINDINGS.md`, `tester_assistant_2026-12-09/FINDINGS.md`, `transport_resume_2026-12-09/FINDINGS.md` y `tas_binary_verification_20261209/PUBLISHER_STATUS.md`. El selector está en `second_tda_selection.txt` y `second_tda_platform.txt`. La tabla de dispositivos está en `can_owner_followup/coding_table.txt`.
- `04_analysis/ioc_v850_20261212/` contiene `INFORME.md`, `IPC_SIN_MOST.md`, `JBE_E90.md`, `RX_CAN.md`, `RUTA_CAN_SH4.md`, listados de ambos bancos y `decode_rx_matrix.py`.
- Dentro del repositorio, consultar [transporte](TRANSPORT_IMPLEMENTATION.md), [diagnosis](DIAGNOSIS_IMPLEMENTATION.md), [progreso](PROGRESS.md), [lector](../include/n57/tda_check.h), [prueba del lector](../tests/test_tda_check.c) e [instrucciones de consola](../tools/tda-passive/README.md).

Comprobaciones repetidas al cerrar este informe, desde CIC_HIGH_HANDOFF. Los cinco verificadores terminaron con código cero. El último necesita los DATEN locales para contrastar la codificación. Comprueban evidencias estáticas y registros existentes, sin comunicación con el vehículo.

```powershell
python 04_analysis/ioc_v850_20261212/check_vehicle_notifications.py
python 04_analysis/ioc_v850_20261212/check_qnx_vehicle.py
python 04_analysis/ioc_v850_20261212/check_return.py
python 04_analysis/ioc_v850_20261212/check_ch4.py
python 04_analysis/vehicle_diagnosis_20261106/check_tda_evidence.py
```

## Actualización del 14 de diciembre · Origen del comando y contexto de HmiMain

Esta revisión sustituye la incógnita del productor de +0x258 y el estado anterior del build. En Second, la función 0x08A69690 recibe el evento DUMM 0xC0000001. En esa rama comprueba tdsState 2 y coincidencia de cola con +0x264. Libera el comando previo, asigna a +0x258 el resultado de 0x08A81D50 y retira el fichero recibido. El parser abre el archivo y registra manejadores XML. Si obtiene un objeto consulta su tipo, lo registra y procesa el evento mediante 0x08A7AF44. El despacho 0x08A68370 lee ese mismo campo y distingue diag_request en el caso 1. La máquina de estados condiciona la ejecución. Esta ruta es parte de una sesión TeleServices. No se ha identificado una API pública de petición local en ella. El desplazamiento pertenece al receptor de este flujo, sin atribuirlo a CPDiagManager.

Evidencia privada en 04_analysis/vehicle_diagnosis_20261106/tda_dumm.txt y tda_origin.txt, junto a tda_interface.txt. Se usó el mismo ELF de Second, SHA-256 a06dad1541fd36bfe03ddd38dba873c38bd5d94c5cffda33658073fc3fa219d8.

### Cliente ya presente en el proceso del módulo

El módulo native vive en HmiMain. El proceso n57-collect es independiente. En la imagen dbeef804385e0441190ddaa15be84a99b068e82b6d3337fd287259a4cb1921ad, el getter 0x08BB2E10 solicita el bloque 06 con instancia parametrizada y aplica dynamic_cast. El constructor 0x08BB2D8C configura la función 0x50 en +0x6C8. El uso demostrado por CIbaCommunication es F0.

0x08D0D8CC obtiene el gestor con 0x08D2BB28 y usa su tabla virtual +0x10 sin comprobar antes si el gestor es nulo. 0x08D2BD88 toma la clave pthread_self mediante 0x08D75F94 y busca bajo bloqueo en un registro. En ausencia de entrada devuelve cero. Verificado el paso del resultado en r0 en ensamblador. Por ello compartir proceso resulta insuficiente para llamar al getter. No se ha comprobado qué callbacks CFW coinciden con un hilo registrado. Tampoco se sabe si la búsqueda virtual puede crear un proxy o si F2 está conectado.

Evidencia privada en 04_analysis/video_audit_20261105/n57_hmi_{context,manager,tls,key}.txt y tas_binary_verification_20261209/hmi_verified.txt. La revisión pública CFW 00ee0408 no ofrece consulta del gestor ni suscripción de diagnosis. La primera comprobación pendiente en el host es registrar presencia de contexto en los callbacks reales sin llamar al getter de diagnosis. Después hay que distinguir resolución, conexión y recepción de la función 0x50. Mantener el acceso a BMW en el host, fuera del recolector y del contrato actual del plugin.

### Paquetes verificados en PC

0.2.14 y 0.2.15 compilaron con el SDK fijado y pasaron verify_package.py. La 0.2.15 añade el historial ordenado a la opción IPC. Las líneas son relativas al slog de cada ejecución, con límite de 1200 ms y 2 MiB. Se indican líneas descartadas y marcas omitidas. Puede haber rotación o solapamiento. Las marcas no identifican una transacción ni acreditan conexión del plugin. Sin ejecución en coche.

## 14 de diciembre · Fábricas de HmiMain y despacho de acciones

Corrección de la hipótesis de conexión directa. El cliente integrado de HmiMain no equivale al de Second. El verificador privado `04_analysis/vehicle_diagnosis_20261106/check_hmi_node.py` comprueba el SHA-256, símbolos, tablas virtuales, argumentos SH4, volcados y firmas históricas. Ejecutarlo con Python y pyelftools. Los volcados `n57_hmi_*.txt` están en `04_analysis/video_audit_20261105`. Usar procunits y active para las entradas completas de funciones con prólogo de coma flotante.

- **Registro por hilo.** Las tablas de CHmiICProcUnit, CSpeechAppProcUnit, CA4AProcUnit y CRemotingProcUnit conducen a inicializadores que llaman a 0x08D21F68 sobre el subobjeto +0x5E0. El registro usa 0x08D2BCF0 y la retirada 0x08D2BD58. No se ha comprobado el registro de los hilos del Dispatcher. Las direcciones estudiadas del getter, la caché y la fábrica no figuran como funciones exportadas en la tabla dinámica examinada.
- **Acción del menú.** En CFW 00ee0408, packaging/flash/CFW.manifest declara MOST id 0 y omite asyncCallbacks. Según PLUGIN_SYSTEM_RECONSTRUCTION.md su valor por defecto es true. En HmiMain 0x08E5EB94 distingue post del mensaje 0x40000000 frente a invokeCommand directo. 0x08E57208 construye Dispatcher(4,4). El runtime llama a cf_mod_select desde el despacho. Compartir HmiMain o tener un conector de aplicaciones MOST no acredita el contexto ISvcNode en ese callback. La configuración efectiva instalada requiere verificación.
- **Caché y fábrica.** Para CSvcMultiNode, el método virtual +0x10 resuelve a 0x08D22478. Busca con 0x08D22450 y 0x08D28908 por bloque e instancia. Si falta, 0x08D18D9C intenta fábrica específica y comodín FF. Con éxito se asocia el padre y se registra el proxy mediante +0x28. Pedir el proxy puede cambiar el estado local. No usar el getter como observador pasivo.
- **Resultado del barrido.** Entre 166 llamadas candidatas a 0x08D18B98 de la forma mov.l literal y bsrf, las 16 del bloque 06 registran 37 62 3F 47 63 A0 3C 60 31 26 54 36 55 4B 10 F0. Coincide con el inicializador 0x08BB2F68. Faltan 12, F2 y FF. No se ha demostrado una fábrica de F2 en HmiMain. El barrido no excluye registros indirectos, posteriores o de bibliotecas. El comodín local y el objeto general del IOC son conceptos distintos.
- **Actividad.** CSvcBase.setActive en 0x08D16944 distingue 0 inactivo, 1 pendiente de temporizador y 2 activo en +0x58. onActivationTimer en 0x08D170A4 completa la activación diferida. El canal en 0x08D1B450 exige 2 para delegar el envío. El texto OTF old/new expresa booleanos y puede faltar en una transición diferida. En 162 ficheros históricos no se encontraron las firmas específicas de actividad o fallo de fábrica para 06.12, 06.F0 o 06.F2. No es evidencia de ausencia de servicio.

El siguiente contraste es la fábrica y el registro en Second, donde se ha observado selección de F2 en el código. Para HmiMain, F0 puede servir como control del cliente local si se acredita su actividad. La presencia de F0 no resuelve el acceso físico a la DDE. Ninguna de estas comprobaciones ejecutó tráfico de diagnosis.

## 14 de diciembre · Second, conexión lógica y MOST sobre IP

En el ELF de Second, 0x08325D7C obtiene el bloque 06, aplica la correspondencia de bloques 0x08085F78 y combina el bloque resultante con la instancia. Para F2 consulta la caché con 0x0809BF28. Si falta, crea directamente el objeto de diagnosis de 0x5DC bytes y lo registra con 0x08077264. Esta rama no depende de la lista de 16 instancias de HmiMain. Si existe, añade el receptor mediante 0x08F68358.

La tabla 0x098F431C del objeto tiene en +0x34 el método 0x08F68070. El registro puede llamarlo con los datos del proveedor encontrado. El constructor base comienza con el campo +0x12 a 0x7FFF. Al cambiar la vinculación puede generar 11 y al incorporar un suscriptor a un objeto ya vinculado puede generar también 11. Los despachos completos 0x0810A758 y 0x0825C724 identifican 11 CONNECTED, 12 DISCONNECTED, 13 INSTS_CHANGE y 14 ERROR_INTERNAL. Estos números son decimales. Una notificación CONNECTED puede corresponder a una suscripción nueva sobre un enlace previo. No cuenta transmisiones ni identifica al cliente que originó una lectura.

### Candidato MoipServer

El inicio de navegación de Second en 0x08155E28 llama al método virtual +0x40 de la tabla examinada en 0x0988A78C. La entrada remite a 0x08155BB8, que solicita MoipServer mediante 0x08155AB4. El cargador registra el texto loaded antes de comprobar el resultado y puede emitir después not available. La llamada de inicio no garantiza disponibilidad.

El constructor 0x0810A12C crea el gestor y escribe el aviso de escucha. Esa línea no comprueba por sí misma la aceptación de una conexión. 0x090F2864 tiene una traza separada de socket. El receptor 0x0810B6C0 procesa actualizaciones de registro público y cambios de configuración. 0x0810B4F0 y 0x0810B5EC distinguen proxies de dispositivos y dispositivos lógicos. Queda por comprobar qué servicios admite la configuración instalada, si existe un cliente local compatible y si la interfaz ofrece diagnosis 06/F2. No se ha establecido una sesión ni se ha probado que el servicio esté en ejecución. En 162 ficheros de registros existentes no se encontraron las firmas buscadas de MoipServer, servicio/socket MOST sobre IP, registro público Config.OK o LogDev 06F2.

Evidencia privada de 04_analysis/vehicle_diagnosis_20261106 en tda_proxy_path.txt, tda_lifecycle.txt, tda_broker.txt, tda_bind.txt, tda_event_codes.txt, tda_moip_registry.txt, tda_moip_start.txt, tda_moip_component.txt y tda_moip_lifecycle.txt. Usar las entradas completas de tda_event_codes.txt frente a las parciales de tda_connected.txt. La llamada final de 0x08155BB8 se contrastó con ensamblador y la función de carga por separado.

0.2.16 conserva contadores históricos de intento, carga, indisponibilidad, aviso de escucha y aviso de socket. MOIP trazas suma solo las dos últimas categorías. Los valores no expresan sesiones ni disponibilidad actual. La opción pasiva no inicia el servicio, no abre conexiones y no registra direcciones ni contenido libre. La identificación del menú sigue usando HSFZ.

## 14 de diciembre · Configuración TCP y prueba 0.2.17

El inicializador 0x08109F00 configura el objeto de Second con el nombre moip, la cadena de bucle local y el valor 0x27D8 (10200). 0x0810A02C entrega el puerto a 0x090F25BC. Los métodos 0x0810A11A y 0x090F260C devuelven el subobjeto y su valor. El gestor 0x0810D058 lo pasa a 0x090F2620 y al constructor interno 0x08F7D1A0. La operación del servidor 0x090F2864 utiliza 0x08F7D1FC y la rama examinada acaba en accept mediante 0x08F813B8. La mera cadena de bucle local no demuestra la interfaz de escucha efectiva, ni que se haya cargado el componente. Evidencia en tda_moip_config.txt, tda_moip_params.txt, tda_moip_tcp.txt y tda_moip_lifecycle.txt de la carpeta privada de diagnosis.

La opción nueva usa exclusivamente 127.0.0.1 y el puerto predeterminado del ELF. No explora otros destinos. Se ejecuta en n57-collect, con 750 ms de plazo para conectar y 400 ms de espera de lectura. Solo recibe un bloque de hasta 1024 bytes, sin conservar su contenido. Cierra incluso en error y no ejecuta trabajos ni carga perfil. No es una observación pasiva, pues una conexión puede ocupar un recurso del servidor.

| result en PLUGIN.LOG | Significado |
|---|---|
| -1 | No se estableció TCP. Revisar la línea de error o timeout. |
| 0 | Conectado sin datos espontáneos en la ventana. |
| 1 | Se recibió algún dato sin validar su protocolo. |
| 2 | El otro extremo cerró la comunicación. |
| 3 | Falló la espera o la lectura tras conectar. |

El marcador app_tx=0 describe bytes de aplicación. Ningún código de resultado prueba por sí mismo la identidad de MoipServer, conexión lógica 06/F2 ni respuesta DDE. Para verificar el proveedor hace falta una traza atribuible al mismo arranque. En el banco se usó un servidor de prueba sin software BMW. La captura de pantalla de out/preview/moip-800.png corresponde al ejemplo de UI, no a una ejecución en el coche.

Validación local de 0.2.17 en Windows con 48 pruebas superadas y 12 omitidas. En Linux aislado pasaron 10 pruebas seleccionadas, incluida la sesión del recolector, con solapamiento entre suites. La UI host de 800 y 1280 pasó con avisos de LVGL al destruir la pantalla al final de las pruebas. SHA-256 del paquete local 91A53CEF3D3C19E8A9AAFBF74F2B465B0052A51CE170976268C6563A331694BC.
