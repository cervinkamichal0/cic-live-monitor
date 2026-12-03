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
- [ ] Módulo CFW, procesos e integración SDK final.
- [ ] Build, paquete, revisión y pruebas host/SH4.
- [ ] Emulador QNX y pruebas en vehículo (requieren entorno/evidencia real).

## Evidencia y decisiones

- 15 tests unittest host verdes: diez intercambios HSFZ simulados, tres
  ejecutables C de comportamiento y dos puertas de dependencias/paquete.
- Tests del núcleo observados fallar y pasar antes/después de implementación;
  igual para transporte, almacenamiento, UI, módulo, avisos e invalidación IPC.
- LVGL upstream emite un aviso al retirar la pantalla activa en cierre del
  display host. Las capturas y asserts terminan correctamente; no se oculta el aviso.
- Ruling: los perfiles de esta entrega soportan solo lecturas directas UDS 22.
  D73N57A0 STATUS usa definiciones dinámicas 2C/F303: no habilitarlas sin
  reconstruirlas y verificarlas. Coste: telemetría real pendiente de perfil/ruta.
- Ruling: no incorporar datos CDS privados a la app. Sin proveedor público CFW
  validado, la fuente CIC permanece no disponible; no afecta a modo DEMO.
- Transporte y cross-toolchain requieren ejecución fuera del aislamiento Windows
  por bloqueo de localhost/runtime antiguo; fuera de él pasan las pruebas de red.
- Binarios renderer, collector y probe enlazan SH4. Módulo espera extensión
  request_leave_fullscreen del SDK que implementa el agente del framework.
