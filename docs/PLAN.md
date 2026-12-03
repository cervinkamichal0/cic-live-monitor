# N57 Monitor — plan aprobado

E90 2009, N57 3.0 245 CV. Repositorio autónomo, dependencia obligatoria de CFW.
Sin dependencia de teléfono/PC durante uso. C89/C99, QNX 6.3 SH4 y LVGL 8.3.11.

1. Verificar identificación/transporte DDE, catálogo por perfil, nunca asumir DIDs.
2. Módulo native CFW + proceso LVGL + recolector independiente mediante IPC local.
3. Vistas conducción, motor, DPF, gráficas, diagnóstico y ajustes; iDrive completo.
4. Datos válidos/caducados, potencia estimada sincronizada, turbo relativo correcto.
5. CSV rotativo opcional, demo sin tráfico, lectura de averías bajo petición.
6. Tests host, render LVGL, cross-build SH4, paquete CFW y recibos.
7. QNX emulado y E90: identificación/lecturas, foco/PDC, referencia y estabilidad 30 min.

No borrado de averías, codificación, adaptaciones ni regeneración forzada.
Todo dato no verificado permanece no disponible. Las ampliaciones genéricas de
CFW se desarrollan en su propio repositorio por el agente framework_sdk.
