<!-- entry-sha256: 4bf8b81ff9c03021 -->
# Registro de cambios

<!-- entry-sha256: 6a49ab87c6ffe16a -->
## [Sin publicar]

### Añadido

- `README.md` y `CHANGELOG.md` en portugués, español, chino simplificado,
  hindi y francés, en `translations/`.

<!-- entry-sha256: 5b4899514f26b5bb -->
## [0.7.0] - la ABI de BooleOS 1.0

Para BooleOS 1.0.0-rc.1, la primera versión candidata. **Los programas
compilados para BooleOS antes de la 1.0 ya no se ejecutan**, igual que en el
propio BooleOS: vuelve a compilarlos o quédate en Balun 0.6.0.

### Añadido

- La ABI de BooleOS 1.0: `wait_status()` (52), `stat()` (53), `dir_read()`
  (54), `spawn()` (55), `sysinfo()` (56) y `rename()` (57).
  `wait_status()` con `NOS_WAIT_CTRL_C` termina el programa con Ctrl+C cuando
  Balun se ejecuta en una terminal.
- Nombres de archivo largos: de 1 a 255 caracteres ASCII imprimibles,
  guardados tal como se escriben y comparados sin distinguir mayúsculas de
  minúsculas, en lugar de nombres 8.3 en mayúsculas. Los alias 8.3 de los
  nombres largos no existen en el disco de Balun.
- La nota de ABI de clave/valor, con lo que exige un programa (una pantalla,
  SSE2), y carpetas de aplicación (`NAME.APP/I686.BAPP`).
- `SECURITY.md`: cómo informar una vulnerabilidad en privado.

### Cambiado

- Un programa sin la nota, o compilado para una ABI anterior a la 1.0, se
  rechaza (código de salida 126).
- Como en BooleOS 1.0: `uptime()` (6) y `ping()` (37) ya no existen; las
  cadenas y los argumentos llegan hasta 255 bytes y nunca se recortan
  (`-ENAMETOOLONG`, `-E2BIG`); `getarg()` responde `-ERANGE` si el búfer es
  pequeño; escribir en una tubería que nadie lee da `-EPIPE`; `gotoxy()` fuera
  de la pantalla y `pci_find()` por encima de 0xFFFF dan `-EINVAL`.
- Los programas de BooleOS ahora se llaman `NAME.bapp`.
- Las ramas siguen la división de BooleOS: `nightly` -> `current` -> `stable`.
- La tabla de estado de `README.md` tiene una fila por cada ABI de BooleOS.

### Probado

- Probado contra BooleOS 1.0.0-rc.1, en Linux y en Windows: selftest 52/52,
  el programa de compatibilidad de la 1.0 y un programa de la 0.34
  rechazado. Los programas que instala Balun son los de la 1.0.0-rc.1.

<!-- entry-sha256: 5625adf86cbe9124 -->
## [0.6.0] - la ABI de BooleOS 0.34

### Añadido

- La ABI de BooleOS 0.34: `mem_reserve()` (50), un bloque de memoria a ceros
  por programa en 0x10000000, de hasta 64 MB, que conserva un hijo creado con
  `fork()` y desaparece tras `exec()`; y `sleep()` (51), como mínimo los
  milisegundos indicados (0 cede la CPU). `pageref()` sobre ese bloque
  responde 1.

### Cambiado

- En Windows, `balun.exe` se enlaza en 0x20000000 en lugar de 0x10000000,
  para que el bloque de `mem_reserve()` tenga libre su dirección; cada proceso
  invitado reserva también esa ventana, y `fork()` la copia.

### Corregido

- La sección de estado y la tabla de versiones del README se quedaban en la
  0.4.0; ahora llegan hasta la 0.5.2.

### Probado

- Probado contra BooleOS 0.34.0, en Linux y en Windows: selftest 50/50 y los
  programas de compatibilidad de la 0.27 a la 0.34. Los programas que instala
  Balun son los de la 0.34.0.

<!-- entry-sha256: a1b45d77787958c8 -->
## [0.5.2] - el nombre del programa en su ventana

### Cambiado

- El título de la ventana es el del programa que tiene la pantalla (Raster,
  Edit, ...), no "BooleOS (Balun)", y cambia cuando otro programa toma la
  pantalla.
- El app id de la ventana (Wayland) y el WM_CLASS (X11) son balun-PROGRAM, así
  que la barra de tareas o el dock muestran la entrada propia del programa,
  con su nombre y su icono, en lugar de balun-gui. Las entradas de escritorio
  declaran StartupWMClass para que coincidan.

### Corregido

- En Windows, balun-app.cmd (los accesos directos del menú Inicio de Scoop)
  seguía pasando un --disk vacío, así que Raster, el shell y edit se detenían
  con "--disk : not a directory" en la 0.5.0 y la 0.5.1. Ahora usan el disco
  por defecto, %USERPROFILE%\BooleOS, y el CI de Windows ejecuta el
  lanzador tal como lo dispone el zip.

### Probado

- Probado contra BooleOS 0.33.0 (su commit de cierre, antes del tag): la misma
  ABI (0.32) y los mismos programas de usuario que la 0.32.0, así que no hay
  nada nuevo que soportar; selftest 48/48. Los programas que instala Balun
  siguen siendo los de la 0.32.0.

<!-- entry-sha256: f1c447cd5f53e96e -->
## [0.5.1] - el cursor del sistema anfitrión se oculta sobre la ventana

### Corregido
- Sobre la ventana de Balun solo se ve el puntero de Raster: balun-gui oculta
  el cursor del mouse del sistema anfitrión mientras está sobre la ventana
  (SDL lo oculta solo ahí, en X11, Wayland y Windows), donde antes se veían
  los dos cursores. Los casos de prueba `window_*` lo comprueban (nuevo paso
  de prueba `cursor:`).
- El job de Arch del flujo de release instala lo que lista el PKGBUILD
  (`depends`, `makedepends`), y la comprobación de empaquetado hace lo mismo,
  para que no puedan divergir: la primera ejecución de release de la 0.5.0 se
  detuvo por la falta de `hicolor-icon-theme`, que solo instalaba la
  comprobación de empaquetado.

<!-- entry-sha256: 3cc4d1d2dee23e29 -->
## [0.5.0] - menú de aplicaciones, una ventana 4:3, un disco por defecto

Probado contra BooleOS 0.32.0 (stable), en Linux y en Windows: selftest
48/48 en ambos.

### Añadido
- Un disco por defecto. Sin `--disk`, Balun usa la carpeta `BooleOS` de la
  carpeta personal (`~/BooleOS`, `%USERPROFILE%\BooleOS`) o `BALUN_DISK`, la
  crea con un `README.TXT` cuando no existe y muestra la carpeta en una línea,
  así que el selftest, el shell y edit funcionan sin opciones. `--temp-disk` es
  un disco desechable que se borra al terminar, `--no-disk` el comportamiento
  anterior. `balun-app` usa el disco por defecto (antes usaba
  `~/.local/share/balun/disk`). Pruebas: `default_disk`, `balun_disk_env`,
  `temp_disk`, `no_disk`.
- Cada release incluye `balun-guests-A.B.C.zip`, los programas de la versión de
  BooleOS contra la que se probó Balun (Raster, el shell y los demás) con su
  `ramfs.img`, compilados desde ese tag de BooleOS (`tools/guests-pack.sh`),
  para poder probar Raster sin una cadena de herramientas. README: "Try
  Raster".
- Programas de BooleOS en el menú de aplicaciones: los paquetes `.deb`, `.rpm`
  y de Arch, y `make install` después del nuevo `make apps`, instalan los
  programas de la versión de BooleOS a la que acompaña Balun
  (`tools/booleos-release.sh`, según la ABI) y entradas de escritorio con
  iconos para Raster, el shell y edit (`desktop/`). `balun-app NAME` los
  ejecuta, con el disco por defecto, `~/BooleOS`. En Windows el zip los lleva
  en `booleos\` con `balun-app.cmd`, y Scoop añade accesos directos al menú
  Inicio. `tests/desktop.sh` (en CI) valida las entradas y las ejecuta; los
  jobs de paquetes las comprueban después de instalar.
- `tools/packaging.py booleos`, y `check` ahora también comprueba la versión
  de BooleOS en el spec del RPM y en los PKGBUILD.

### Cambiado

- La ventana mantiene la forma 4:3 del framebuffer, así que no hay barras
  negras a los lados de la imagen: se abre en 1024x768, o en el mayor tamaño
  4:3 que quepa en una pantalla más pequeña, y vuelve a 4:3 después de
  redimensionarla, salvo que esté maximizada o en pantalla completa. Los
  nuevos pasos de prueba `size:` y `winsize:` y los casos `window_*` lo
  comprueban con el controlador ficticio de SDL, X11 (también en una pantalla
  de 1280x720) y Wayland.
- El manifiesto de Scoop instala el zip de Windows, desde
  `packaging/scoop/balun.json` (se escribe en `bucket/` con la release).
- La versión es la 0.5.0.

### Cambiado

- `CONTRIBUTING.md`: una release mueve las entradas de `[Unreleased]` bajo el
  encabezado de su versión.

<!-- entry-sha256: 7ef3be1799a3f64f -->
## [0.4.0] - BooleOS 0.32, paquetes

Probado contra BooleOS 0.32.0 (stable), en Linux y en Windows: selftest
48/48 en ambos.

### Añadido

- ABI 0.32, las llamadas del instalador de BooleOS 0.32: `disk_info` (46),
  `disk_io` (47), `disk_format` (48) y `boot_image` (49), con las
  comprobaciones del kernel en el orden del kernel. El disco se muestra como
  el disco ATA FAT16 de 32 MB con el que se prueba BooleOS, con su volumen
  siempre montado: las lecturas y escrituras en bruto y el formateo se
  rechazan con `EBUSY`, así que `install` se detiene con su mensaje de "en
  uso" y nada escribe nunca sectores en bruto. Sin `--disk` no hay disco
  (`ENODEV`). `boot_image` entrega la imagen de `--ramfs`, o empaqueta una
  carpeta de `--ramfs` en una imagen como lo hace `tools/make_ramfs.py`.
  Nuevos casos de prueba `install_mounted` y `boot_image_dir`.

- Paquetes: un spec de RPM para Fedora (compilado por COPR, `.copr/Makefile`)
  y openSUSE, `debian/` para Debian y Ubuntu, PKGBUILD de AUR (`balun` desde el
  código fuente, `balun-bin` desde los binarios de la release), un bucket de
  Scoop en este repositorio y manifiestos de winget (`packaging/README.md`).
  El workflow `packaging` compila, instala y ejecuta cada uno en su propio
  sistema.
- El workflow de release: en cada release de GitHub añade los binarios de
  Linux, un `.deb`, un `.rpm` y un zip de Windows, escribe el sha256 de los
  archivos en los manifiestos y, con los secretos configurados, envía los
  paquetes a COPR, AUR, OBS y winget.
- `make install` (ambos programas en `$(PREFIX)/bin`) y
  `tools/packaging.py` (versión y hashes de cada paquete). El
  mantenedor es BooleSystems <theshannondev@gmail.com>.
- Cada release incluye además un paquete de Arch (`.pkg.tar.zst`, para
  `pacman -U`), compilado desde el tag con el PKGBUILD de código fuente. El
  workflow de release se puede lanzar a mano con `only_files` para añadir los
  archivos que faltan a una release existente sin tocar los manifiestos.
- Los paquetes de Fedora vienen del proyecto de COPR `shannondev/balun`
  (`dnf copr enable shannondev/balun`); el workflow `copr` le pide una
  compilación a mano.

### Corregido

- `balun-gui` compila con SDL anteriores a la 2.24 (Ubuntu 22.04 tiene la
  2.0.20): intenta Wayland y luego la elección propia de SDL mediante
  `SDL_VIDEODRIVER`.

### Cambiado

- El manifiesto de Scoop pasa a una versión nueva solo con la release
  (`tools/packaging.py hashes`), ya que Scoop instala directamente desde
  `stable`; `tools/packaging.py version` lo deja en la última release.
- `CONTRIBUTING.md`: en cada release stable de BooleOS, el CI de Balun se
  ejecuta contra ella, y solo sale una versión nueva de Balun cuando esa
  release trae algo que Balun tiene que soportar (nueva ABI, llamadas al
  sistema nuevas o modificadas). Una ejecución en verde sin nada nuevo
  significa que no hay release de Balun.

<!-- entry-sha256: f57c825f244d2f2e -->
## [0.3.0] - Windows, una ventana, BooleOS 0.31

Probado contra BooleOS 0.31.0 (stable), en Linux y en Windows: selftest
47/47 en ambos.

### Añadido
- Anfitrión Windows (`src/host/windows/`): `balun.exe`, un programa MinGW-w64
  de 32 bits, ejecuta los mismos programas de BooleOS que en Linux, incluidos
  el shell, las tuberías, `fork()` y el selftest. Un manejador de excepciones
  vectorizado captura `int 0x80`; cada proceso de BooleOS es un nuevo
  `balun.exe` que su padre rellena antes de que se ejecute, ya que Windows no
  tiene `fork()`.
- Una ventana para los programas que dibujan: `balun-gui` (SDL2, `make gui`)
  muestra un framebuffer de 1024x768x32, y `fb_info`, `fb_take` y `fb_blit`
  funcionan como en BooleOS. Las teclas y el mouse en la ventana se convierten
  en eventos de entrada de BooleOS para el programa dueño de la pantalla.
  Raster funciona. `--gui auto|on|off`; sin el auxiliar o sin pantalla, Balun
  se queda en modo texto y las llamadas fb devuelven -ENODEV. En Linux la
  ventana va primero a Wayland y, sin él, a X11; `SDL_VIDEODRIVER` sigue
  eligiendo.
- Pruebas: Raster bajo Balun con el controlador de video ficticio de SDL,
  comprobado a partir de imágenes de la ventana (`tests/raster_check.py`), y el
  selftest con una ventana. En Linux la misma prueba se ejecuta en Xvfb y en un
  weston sin pantalla (primero Wayland, X11 sin él, gana el
  `SDL_VIDEODRIVER` de la persona). El CI ejecuta todas las pruebas también en
  Windows, contra BooleOS `stable` y `nightly`, y compila `balun-gui` en ambos
  anfitriones.

- `seek` (45), como en BooleOS 0.31: mueve la posición de un archivo del ramfs
  o del disco desde el principio, la posición actual o el final; -ESPIPE para
  una tubería o la pantalla, -EINVAL más allá del final o antes del principio.

### Cambiado
- ABI 0.31. Sigue a BooleOS 0.30: un fallo de CPU en cualquier programa que no
  sea el primero imprime la línea `[FAULT] stopped` de BooleOS y termina solo
  ese programa (comprobación 44 del selftest).
- Sigue a BooleOS 0.31: un programa arranca con `argc`, `argv` y un `envp`
  vacío en su pila (el argumento se divide por espacios y tabuladores), los
  registros generales a cero, solo IF activado en EFLAGS, la unidad x87 como
  después de `fninit` y MXCSR 0x1F80. `getarg` devuelve el argumento propio de
  cada proceso, no el último que algún programa pasó a `exec`. La línea
  `[EXEC] spawned` muestra ese primer esp.
- Una escritura en un archivo del disco mueve el tamaño que `seek` ve desde el
  final.
- Los programas invitados compilados con el gcc del anfitrión usan
  `-fno-omit-frame-pointer`: GCC 13 guarda el resultado de
  `__builtin_ia32_readeflags_u32` en la posición de pila equivocada cuando la
  direcciona desde esp (la comprobación 47 del selftest leía 0 en lugar de las
  banderas iniciales).
- Mientras un programa es dueño de la pantalla, lo que escribe en la consola va
  solo al registro serie, como en BooleOS.

<!-- entry-sha256: 587a5371c31d5c27 -->
## [0.2.0] - BooleOS 0.29

Probado contra BooleOS 0.29.0 (stable): selftest 42/42.

### Añadido
- `clock` (43): el reloj monótono en nanosegundos, a partir de los mismos
  ticks de 10 ms que `uptime`; el reloj de tiempo real devuelve -ENODEV.
- `icmp_echo` (44): comprueba sus argumentos como BooleOS y devuelve -ENODEV,
  ya que Balun no tiene tarjeta de red.
- Pruebas: los programas de compatibilidad binaria de BooleOS (`tools/compat`,
  compilados para 0.27, 0.28 y 0.29) y `abicheck` se ejecutan como casos de
  prueba.
- `tools/check-abi.sh` también compara los códigos de error con
  `kernel/nos_errno.h`.
- CONTRIBUTING.md: cada release de Balun sigue la última release stable de
  BooleOS, y los pasos para actualizar Balun cuando sale una nueva.

### Cambiado
- ABI 0.29. Las llamadas que fallan devuelven los códigos de error negativos
  que devuelve BooleOS 0.29 (`-ENOENT`, `-EBADF`, `-EFAULT`, `-EINVAL`, ...)
  en lugar de -1; un número de llamada desconocido y `--lenient` devuelven
  -ENOSYS.
- `setcolor` y `set_raw_mode` rechazan los argumentos fuera de rango con
  -EINVAL, como hace BooleOS 0.29.
- Los programas invitados se enlazan con `-lgcc`, como los enlaza BooleOS 0.29.

<!-- entry-sha256: 33db42a209403b78 -->
## [0.1.1] - selftest de BooleOS 41/41

Probado contra BooleOS 0.28.0 (stable).

### Añadido
- `pageref`: Balun lleva las cuentas de copy-on-write que lleva BooleOS.
  Después de `fork()` cada página del invitado está compartida y protegida
  contra escritura; la primera escritura (del programa o de una llamada como
  `read` o `getcwd`) le da al que escribe su propia copia. `src/core/pages.c`.
- PCI: `pci_list` (el `lspci` del shell) y `pci_find` muestran el bus de la
  máquina `pc` por defecto de QEMU, en la que se prueba BooleOS, sin la
  tarjeta de red.
- `--deny NUM`: trata una llamada al sistema como no soportada, para ver si un
  programa la necesita.
- Pruebas: `cowcall` (llamadas que escriben en una página compartida), `pci`,
  `pageref`; el caso del selftest ahora exige que pasen todas las
  comprobaciones, sin `--lenient`.

### Cambiado
- El CI se ejecuta dos veces: contra BooleOS `stable` (tiene que pasar; las
  releases salen de ahí) y contra BooleOS `nightly` (un aviso temprano que
  nunca bloquea).

### Corregido
- `pci_find` devolvía -1, que los programas interpretaban como "encontrado".

<!-- entry-sha256: 301d030a592aff46 -->
## [0.1.0] - primera versión

Programas de BooleOS 0.28 en Linux: el cargador ELF, las llamadas al sistema,
el ramfs, una carpeta como disco FAT16, la consola en una terminal, fork,
exec y tuberías. Probado contra BooleOS 0.28.0-nightly.
