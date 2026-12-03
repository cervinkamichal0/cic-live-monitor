# Perfiles y validación

## Perfil de telemetría

La app busca `dde.profile` en su carpeta instalada. Es un archivo privado,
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

El motor actual no implementa definiciones dinámicas `2C` ni ejecuta PRG. El PRG
D73N57A0 local contiene, por ejemplo, `STATUS_MOTORDREHZAHL` con limpieza de
`F303`, construcción de definición desde `SG_Funktionen/Epm_nEng` y posterior
lectura `22F303`. No es correcto convertir ese trabajo en un DID directo fijo.
Su soporte requiere reconstruir tabla, secuencia y efectos y añadir pruebas antes
de habilitarlo. Tampoco se confunde `EnginePowerclass` con potencia instantánea.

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
| Pantallas | LVGL real, capturas 1280×480 y 800×480 | Implementado |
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
