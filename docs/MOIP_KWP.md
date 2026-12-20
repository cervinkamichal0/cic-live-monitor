# Diagnosis DDE por MOIP y KWP (0.3.0)

## Evidencia en coche (E90 2009, N57, 2026-12-20)

| Log | Prueba | Resultado |
|---|---|---|
| CICD16 | MOIP 06/F4 -> JBE `00` | `1A80` positiva (~1,8 s la primera), `22F150` NRC 12 |
| CICD17 | 06/F4 -> DDE `12` | sin respuesta (contacto puesto) |
| CICD18 | 06/F4 -> JBE, CAS `40`, Kombi `60`, DDE, EGS `18`, DSC `29` | K-CAN contesta (30-160 ms); PT-CAN no |
| CICD110 | barrido de tester `-t` | **F7 y FA: la DDE contesta `1A80` (~100 ms)**, `22F150` NRC 12. EF/EE/EC/DF: ni la JBE contesta |

Conclusión: la JBE solo pasa al PT-CAN las peticiones de los modelos de
diagnosis F7/FA. No hace falta tocar la tabla de pasarela ni la codificación.

## Protocolo MOIP

1. `0008 06DB 0001 0002` (versión 1.2) y `0004 0109` (DevDeviceRegReady).
2. Esperar registro completo y estado de red `04`. Registrarse antes de `04`
   pierde el socket al transmitir (CICD16/17).
3. REG_MODEL `0008 0100 0506 <tester> 00`; esperar 2 s.
4. Petición: `len 02DB 0000 06 <tester> 0050 00 00 | <tester> <ecu> servicio...`.
5. Respuesta: `... 06 <tester> 0050 0C 00 | <ecu> <tester> respuesta...`;
   `0B/0A` = procesando, `0F`/`09` = error MOST.

## KWP de la DDE (D73N57B0)

| Uso | Petición | Respuesta |
|---|---|---|
| Identidad | `1A 80` | `5A 80 ...` (ref. BMW 8510221) |
| Valor en vivo | `2C 10 <id16> [<id16>...]` | `6C 10 <dato>` (sin repetir el id) |
| Averías | `18 02 FF FF` | `58 NN {código16 estado}*NN` |

`2C 10` solo lee; la lista blanca de `n57_request_allowed` admite `2C 10`,
`18 02`, `1A 80` además de los servicios UDS de los perfiles v2.

## Perfil `N57PROFILE 3`

```
N57PROFILE 3
target 12
tester f7
verified 1
identity 5a80...            # respuesta 1A80 observada en el coche
job <n> <NOMBRE> 2C10<ids> 6C10
value <señal> <job> <offset> <ancho> <little> <signed> <escala> <suma>
bit <señal> <job> <offset> <ancho> <máscara>
dtc 1802FFFF 5802
```

El offset cuenta desde el inicio de la respuesta (`6C 10` = bytes 0-1).

## Generar el perfil

```
python tools/prepare_reference.py          # una vez: EdiabasLib fijado
python tools/kwp_catalog.py --prg C:/EDIABAS/ECU/D73N57B0.prg \
    --identity <respuesta 1A80 del coche> --out private/diagnosis/dde.profile
```

El script ejecuta cada job del PRG en EdiabasLib con un banco genérico, sin
adaptador, y deduce offset, ancho, orden, signo, escala y suma alterando bytes
de la respuesta. Algunos jobs tratan aparte valores muy pequeños
(`STATUS_DIFFERENZDRUCK_CSF`), por eso la escala se ajusta con valores grandes.

Señales cubiertas: rpm, refrigerante, aceite, turbo real/objetivo,
atmosférica, rail real/objetivo, admisión, masa de aire, escape KAT y CSF,
diferencial DPF, regeneración en curso y km desde regeneración. Sin fuente
KWP aún: par, inyección, acelerador en %, hollín, ceniza, correcciones.

## Pendiente

- Lecturas reales en coche y comparar con INPA/ISTA.
- Paquete oficial con el SDK CFW fijado (0.3.0 se construyó con `--dev`).
- Usar el transporte del SDK CFW (`cicfw/diag.h`) cuando se exporte.
