# N57 Monitor 0.3.9

Monitor para BMW E90 N57 y CIC HIGH con QNX SH4. Requiere CFW con ABI 4, entrada de teclas, foco, registro y proveedor gráfico. Para esta versión se recomienda CFW 0.8.8.

## Uso en el CIC

1. Instalar el paquete desde Ajustes → CFW → Instalar y gestionar apps.
2. Abrir Información del vehículo → N57 Monitor. Girar cambia de página. En Diagnosis el giro selecciona y desplaza. Usar izquierda o derecha para salir de esa página.
3. En Diagnosis, pulsar Leer averías y seleccionar un código. Pulsar o usar Atrás para cerrar el detalle.

El idioma sigue el modelo RHMI 238. El valor 4 selecciona español y el resto inglés. Los textos del PRG sin traducción conservan el alemán.

## Distribución

El ZIP contiene el adaptador nativo, el recolector, el renderizador, el recuperador del overlay, el descriptor, el bloqueo de dependencias, la licencia de LVGL y un recibo de compilación. LVGL 8.3.11 se enlaza dentro de n57-render. La biblioteca gráfica de CFW sigue siendo necesaria.

El paquete privado añade dde.profile con la identidad observada y las tablas D73N57B0 compiladas en el recolector. No distribuirlo públicamente. Un perfil válido en la carpeta de datos tiene prioridad sobre el perfil de la app. Sin perfil verificado e identidad coincidente no se leen valores del motor. El ZIP genérico requiere un perfil externo y carece del catálogo privado.

La lectura KWP usa MOIP 06/F7, identificación 1A80, valores 2C10, lista 1802FFFF y detalle 17 de un código listado. No se habilita el borrado de averías. Los modos de prueba y la impresión de respuestas de identificación quedan fuera de la compilación SH4 de producción.

## Compilación y pruebas

El SDK público está fijado en dependencies.lock.json. Se comprueban revisión, cabeceras, contrato y árbol de fuentes LVGL. Para un SDK extraído, indicar mediante --static-lvgl el directorio con src, lvgl.h, lv_conf_template.h y LICENCE.txt del commit fijado. El SDK de host necesita la biblioteca de su plataforma.

```powershell
$env:CFW_SDK_DIR = (Resolve-Path ../cic-plugin-framework/out/sdk).Path
python -m unittest discover -s tests
python tools/build.py --host-test
python tools/build.py --sh4
python tools/verify_package.py out/n57-monitor-0.3.9-cfw.zip
```

Para el paquete personalizado, generar primero la tabla local y pasar un perfil verificado. El PRG y la identidad permanecen fuera de Git.

```powershell
python tools/dtc_catalog.py C:/EDIABAS/ECU/D73N57B0.prg private/diagnosis/dtc.h
python tools/build.py --sh4 --private-profile private/diagnosis/dde.profile
python tools/verify_package.py out/n57-monitor-0.3.9-private.zip
```

La validación de paquete comprueba la lista cerrada de archivos, el recibo, los hashes y los ELF SH4. Rechaza dependencias dinámicas de LVGL/UI y modos de laboratorio. El build no despliega al USB ni al coche.

## Validación pendiente

Comprobar en el coche el arranque en frío, la recuperación del overlay, el idioma, las lecturas en vivo y las averías. Las pruebas del PC y del enlace SH4 no acreditan el comportamiento en vehículo. Ver [historial](docs/PROGRESS.md) y [transporte](docs/MOIP_KWP.md).
