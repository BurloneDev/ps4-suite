# PS4 Suite

App para PS4 con GoldHEN que une PS4 Thermal Control 1.01, PS4 60FPS Patcher 1.02 y PS4 PerfBoost 1.01 en un solo `.pkg` con siete pestañas: Temperatura, 60 FPS, Estado, Limpieza, Disco, Mando y Sistema.

![Temperatura](docs/vista-temperatura.png)

![Sistema](docs/vista-sistema.png)

> **Aviso:** solo para consolas propias con GoldHEN. Probada en una PS4 Slim con firmware 14.02. Cambia el control del ventilador y archivos de GoldHEN: úsala bajo tu responsabilidad. No está afiliada a Sony ni a GoldHEN. No incluye juegos.

Creada por **BurloneDev**.

**[Descargar el .pkg](https://github.com/BurloneDev/ps4-suite/releases/latest)** · **[Manual de instalación y uso (PDF)](docs/Manual.pdf)**

## Parches de 60 FPS
La app no trae los parches de juegos: son obra de illusion y otros autores, del proyecto [PS4-PS5-Game-Patch](https://github.com/illusion0001/PS4-PS5-Game-Patch).

1. Descarga [patch1.zip](https://github.com/illusion0001/PS4-PS5-Game-Patch/releases/latest/download/patch1.zip) de ese proyecto.
2. Descomprímelo en la raíz de un USB. Debe quedar `patches/xml`.
3. Conecta el USB, abre la pestaña 60 FPS y pulsa Triángulo.

## Controles
| Botón | Acción |
|---|---|
| L1 / R1 | Cambiar de pestaña |
| Círculo | Volver o salir; durante la prueba de disco, cancelar |
| L3 | Mostrar u ocultar lo que tarda la propia app |

| Pestaña | Botones |
|---|---|
| Temperatura | Cruceta arriba/abajo ±1 °C, L2/R2 perfil (65, 70, 75, 79 °C), X aplicar, Triángulo restaurar 79 °C |
| 60 FPS | Cruceta navegar, L2/R2 Original o 60 FPS, X ver o activar parches, Cuadrado `game_patch`, Options `fliprate_remover`, Triángulo importar USB y buscar de nuevo |
| Estado | X «Listo para jugar» |
| Limpieza | Cruceta elegir, Cuadrado marcar, X escanear y después limpiar |
| Disco | Cruceta ver el detalle de cada juego, X medir el disco, Triángulo calcular el espacio de nuevo |
| Mando | X empezar la prueba; mantener Círculo u Options 2 segundos, terminar |
| Sistema | Cruceta elegir, X cambiar o ejecutar, izquierda y derecha cambiar la alerta |

En las apps separadas los perfiles iban con L1/R1; aquí van con L2/R2 porque L1/R1 cambia de pestaña.

## Reglas que se conservan
- **Ventilador:** solo acepta de 60 a 79 °C, cambia un byte de la tabla y la relee (`src/fan_control.cpp`).
- **Limpieza:** lista blanca en `classify()` (`src/cleaner.cpp`). No toca partidas, juegos, `plugins.ini` ni `appcache`. Conserva volcados y logs de menos de 24 horas.
- **Parches:** `game_patch.prx` lee `/data/GoldHEN/patches/settings/0x<hash>.txt`, no el `isEnabled` del XML. La app escribe ambos.
- **Prueba de disco:** 256 MB en `/user/temp_bench.bin`, que se borra al terminar, cancelar o fallar.

Los juegos se buscan al entrar por primera vez en la pestaña 60 FPS. Ahí también se instalan, apagados, los plugins que falten.

## Ajustes y respaldo
- `/data/ps4suite/ajustes.ini`: último umbral aplicado, si se aplica al abrir y la temperatura de alerta. Un valor fuera de 60-79 °C se ignora.
- Respaldo: `PS4Suite/respaldo.psb` en el USB. Es un solo archivo con los ajustes, `plugins.ini`, los parches activos y los XML, y una suma que detecta archivos cortados o alterados.
- Al restaurar no se reemplazan los XML que ya están. Si hay un `plugins.ini`, solo se cambian `game_patch` y `fliprate_remover`.
- Antes de restaurar o de volver a Original se guarda el estado en `/data/ps4suite/anterior.psb`, para «Deshacer».
- El gráfico y la alerta funcionan solo con la suite abierta: no queda nada corriendo durante los juegos.

## Rendimiento
- La pantalla solo se dibuja si se pulsa un botón o cambia un dato visible. El disco y la RAM se leen solo en la pestaña Estado.
- L3 muestra las medidas tomadas en la consola: abrir la app, dibujar, enviar a la TV y buscar juegos. A 60 Hz hay 16,7 ms por cuadro. La memoria es aproximada: el total de memoria directa menos el mayor bloque libre.

## Estructura
- `src/suite.cpp`: pestañas y reparto de botones.
- `src/thermal_*.cpp`, `fan_control.cpp`: temperatura.
- `src/fps_*.cpp`, `patch_*.cpp`, `game_scanner.cpp`, `sfo_parser.cpp`: parches.
- `src/perf_*.cpp`, `sys_monitor.cpp`, `cleaner.cpp`, `disk_bench.cpp`: estado, limpieza y disco.
- `src/tools_*.cpp`, `settings.cpp`, `backup.cpp`: ficha del sistema, ajustes y respaldo.
- `src/pad_test.cpp`, `pad_ui.cpp`: test de mando. La pantalla se dibuja en cada cambio solo mientras dura la prueba.
- `src/storage.cpp`, `disk_ui.cpp`: espacio por juego y velocidad del disco.
- `src/ui.cpp`, `canvas.cpp`, `font_data.cpp`: piezas comunes de pantalla.
- `src/platform_ps4.cpp`, `files_ps4.cpp`, `os_ps4.cpp`: lo que solo existe en la consola.
- `assets/`: plugins oficiales de [GoldHEN Plugins 1.188](https://github.com/GoldHEN/GoldHEN_Plugins_Repository) (GPL-3.0, sin modificar).
- `third_party/`: tinyxml2 (licencia zlib) y la licencia de la fuente Inter (SIL OFL 1.1). `tools/make_font.py` genera la fuente embebida.
- `tests/`: pruebas de PC y vista previa.
- `docs/`: manual y capturas. `Manual.pdf` se imprime desde `manual.html` con Chromium.

## Compilar (Ubuntu 24.04 o WSL)
1. `sudo apt install clang lld make g++`
2. Descarga `toolchain-llvm-18.tar.gz` de [OpenOrbis v0.5.4](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4) y extráelo.
3. `export OO_PS4_TOOLCHAIN=/ruta/a/OpenOrbis/PS4Toolchain`
4. El empaquetador necesita OpenSSL 1.1, que Ubuntu 24.04 no incluye. Compila OpenSSL 1.1.1w y añade su carpeta a `LD_LIBRARY_PATH`.
5. `make test` y después `make`.

Opcional: con `make patches` antes de compilar, la base de parches queda dentro de tu `.pkg` y no hace falta el USB. Necesita `curl`, `unzip` y `python3`. No publiques ese `.pkg`: los parches no indican licencia.

## Licencias y créditos
- Copyright (C) 2026 BurloneDev. El código de este repositorio se publica con GPL-3.0 (ver `LICENSE`).
- `game_patch.prx` y `fliprate_remover.prx`: [GoldHEN Plugins Repository](https://github.com/GoldHEN/GoldHEN_Plugins_Repository), GPL-3.0. Su código fuente está en la versión [1.188](https://github.com/GoldHEN/GoldHEN_Plugins_Repository/releases/tag/1.188).
- Parches de juegos: [PS4-PS5-Game-Patch](https://github.com/illusion0001/PS4-PS5-Game-Patch), de illusion y otros autores, nombrados en cada XML. No se incluyen aquí porque ese proyecto no indica una licencia: se descargan del original.
- [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain), tinyxml2 (zlib) e Inter (SIL OFL 1.1).
