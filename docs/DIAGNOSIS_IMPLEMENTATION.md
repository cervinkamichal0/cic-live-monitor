# Diagnosis N57 — ejecución 2026-12-04

> Actualización 2026-12-08: HSFZ local 6801 no tiene ruta de petición a CAN.
> La consulta directa no alcanza DDE. Desde 0.2.3 el collector usa Tester
> Assistant F0 con envoltorio UDS; los checks siguientes de HSFZ directo son
> históricos. La entrega TAS real sigue pendiente de prueba en E90.
> 2026-12-09: el callback del router SH4 de fábrica bloquea su reenvío CAN;
> esto no excluye toda la pasarela. El cliente TeleServices del Combox usa MOST
> 6/F2 para ECU ausentes del registro. Ver TRANSPORT_IMPLEMENTATION.md.

Plan: completar adquisición nativa contrastando trabajos PRG con EdiabasLib.

- Base: 21 tests Windows, 16 PASS y 5 POSIX omitidos.
- Ruling: continuar en feat/n57-monitor con el trabajo local existente; no separar
  las correcciones anteriores en otro checkout ni modificar AA.
- Ruling: EdiabasLib es referencia host GPLv3, no una dependencia del binario SH4.
  Usar una interfaz de ensayo sin sockets; jamás ejecutar un trabajo desconocido
  sobre un transporte real durante extracción.
- CFW: SDK local anterior revisado e integrado en a5725cb con la corrección
  genérica de autoarranque tras capacidades. No se fijó el HEAD antiguo.
- [x] Oracle y catálogo: 26 señales, 224 comparaciones nativas, BESTDIS privado.
- [x] Sesión HSFZ, trabajos/perfil v2, compatibilidad v1 y recolector persistente.
- [x] Pruebas Windows/Linux, render host, build SH4 y paquete verificado.
- [ ] QNX emulado: puerto de consola registrado inaccesible por timeout.
- [ ] E90: identificación/ruta, contraste, foco/PDC y estabilidad 30 minutos.
- Decisión anterior sustituida: la revisión completa halló ActMod_trq como par
  actual y la máscara 0x02 del modo como regeneración activa. Ambos integrados,
  con RPM/par en la misma respuesta; no se usa el par de embrague.
- Revisión: CFW autoarranque recibía capacidades tarde; regresión y corrección.
- Detalle UI anterior resuelto: ajuste tipográfico mantiene unidades completas
  en 800×480. Curvas visibles con estilos explícitos, contrastadas en capturas.
