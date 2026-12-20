# Prueba pasiva de TeleServices en CIC High

Extrae la carpeta tda-passive en la raíz del USB. Con el coche parado, en la consola QNX ejecuta

    /bin/ksh /fs/usb0/tda-passive/tda.sh > /fs/usb0/TDA.LOG

No es un instalador. Solo la redirección escribe en el USB. El script consulta el bloque de codificación y el historial de sloginfo. No activa TeleServices ni envía diagnosis. El archivo ref80.bin contiene 80 bytes de referencia, no se escribe en la EEPROM.

- group indica el selector de Second para solicitudes funcionales. unknown admite lectura ausente, herramienta incompatible o valor indeterminado.
- LogDev CONNECTED o DISCONNECTED son eventos históricos. No identifican al propietario actual.
- TDA instance indica la selección del cliente. TAS=0 indica que el cliente no activó TAS en esa operación.
- TDA response target 12 indica una traza del cliente, sin probar su origen físico ni correlación con nuestro plugin.
- slog_completed=1 significa que el comando terminó correctamente. Sin coincidencias, el resultado sigue siendo inconcluso.

Ejecutar tras un arranque normal. Conservar TDA.LOG con los logs del mismo arranque. No usar la opción de identificación del plugin para generar supuestas trazas del cliente TDA. La ruta HSFZ es independiente.

### Captura pasiva ordenada de MOST y TDA

Extraer out/tda-timeline.zip en la raiz del USB. Con el coche parado, ejecutar en QNX tras el arranque y repetir tras actividad normal de TeleServices, en la misma sesion.

    /bin/ksh /fs/usb0/tda-passive/timeline.sh > /fs/usb0/TDA_INICIO.LOG
    /bin/ksh /fs/usb0/tda-passive/timeline.sh > /fs/usb0/TDA_DESPUES.LOG

Cada archivo resume el historial disponible de sloginfo. Los numeros son posiciones de linea dentro de cada captura. Los historiales pueden solaparse o rotar. No restar posiciones entre archivos. f2_connected refleja un evento historico. f2_selected_tas0 indica seleccion del cliente. request_target_12 procede de la solicitud. Ninguna marca acredita por si sola entrega CAN ni respuesta de la DDE. Si slog_completed falta o vale 0, la lectura es incompleta. Cero coincidencias es inconcluyente. No se activa diagnosis. Pendiente de prueba en CIC.
