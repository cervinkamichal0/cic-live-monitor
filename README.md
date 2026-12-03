# N57 Monitor

Aplicación independiente para **BMW E90 2009, N57 3.0 245 CV**, sobre CIC HIGH,
QNX 6.3 / SH4. **CFW es una dependencia obligatoria**, no un directorio de este
repositorio. Tampoco depende de Android Auto.

## Estado

Desarrollo local. No instalada ni probada en vehículo.

| Área | Estado |
|---|---|
| Modelo, cálculos, caducidad, iDrive, favoritos, avisos personales | Implementados; tests host |
| LVGL 8.3.11: seis pantallas | Render real host a 1280×480 y 800×480 |
| Módulo native CFW + renderer + recolector | Implementados; integración QNX pendiente |
| Transporte HSFZ local de solo lectura | Tests de servidor simulado; ruta a DDE pendiente |
| Perfil N57 real, unidades y cadencias | **Pendiente de identificar/validar en el E90** |
| Registro CSV, rotación, exportación y ajustes | Implementados; tests host |
| Build SH4 y paquete | Ver `out/receipt.json` y `docs/PROGRESS.md` |
| Foco, PDC, rendimiento y estabilidad de coche | **Pendientes** |

La referencia de identificación `22 F1 50`, destino `12`, procede del trabajo
`IDENT` del PRG local D73N57A0. Esto es evidencia estática, no confirmación de
la centralita instalada ni del enrutamiento del servidor CIC. El tester F4 sigue
el prototipo HSFZ existente y debe contrastarse en vehículo.

**No se entrega un perfil de telemetría inventado.** `dde.profile` no viene en el
paquete: sin él no se consultan señales. El candidato incluido solo permite la
prueba explícita de identificación. Varios trabajos STATUS del PRG local usan
definiciones dinámicas `2C ...` antes de `22 F3 03`; esa secuencia no se ejecuta
en esta versión, que admite lecturas directas `22` y averías `19 02`.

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
`LVGL_ARCHIVE` permite usar un tar local: se comprueba su SHA256. En su ausencia,
el build descarga la revisión fijada. `--sdk` y `--lvgl-archive` equivalen a esas
variables. `--dev` permite un SDK de trabajo y **no emite un paquete de release**.
La caché y todos los artefactos quedan en `out/` de este repositorio.

En Windows el entorno restringido puede bloquear sockets localhost y el runtime
antiguo del compilador QNX. Las pruebas de red solo usan un servidor simulado local.

## Instalación mediante CFW

El build genera `out/n57-monitor-0.1.0-cfw.zip` con:

```text
plugins/n57-monitor/plugin.ini
plugins/n57-monitor/n57_monitor.so
plugins/n57-monitor/n57-render
plugins/n57-monitor/n57-collect
plugins/n57-monitor/n57-probe
```

Extraer en USB y usar **Apps → Gestionar apps** de CFW. No se crea un autorun,
no se instala nada en flash y el build nunca copia a un USB físico.
CFW debe aportar la ABI 3 y las capacidades gráficas, teclas y visibilidad.
Los perfiles sin esas capacidades presentan el error antes de entrar al overlay.
Actualizar una biblioteca native ya cargada exige reiniciar CFW/HmiMain según
el procedimiento del framework; no se descarga código vivo.

Menú de la app: instrumentos reales, demostración e identificación de DDE.
Los procesos auxiliares solo se lanzan desde el módulo CFW.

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

CSV opcional en `logs/`, máximo 10 MB por archivo y 100 MB totales; rota
únicamente nombres `session-XXXXXXXX.csv`. Exportación manual a
`N57_EXPORT/export-XXXXXXXX/` del USB, sin sobrescribir exportaciones previas.
El CSV usa unidades físicas base (potencia en kW), fuente y calidad; no depende
de la unidad elegida para mostrar. Los ajustes se guardan en `settings.ini`.

## Documentación

- [Plan aprobado](docs/PLAN.md)
- [Progreso, decisiones y límites](docs/PROGRESS.md)
- [Contrato y ciclo de vida](docs/ARCHITECTURE.md)
- [Perfiles y prueba de vehículo](docs/DATA_AND_VALIDATION.md)

LVGL se distribuye bajo MIT con su licencia incluida. No se distribuyen PRG,
firmware, bibliotecas BMW, stubs de enlace, credenciales ni claves.
