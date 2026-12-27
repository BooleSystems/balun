<!-- translation-source-sha256: 881cc511d9d8aab7 -->
# Balun

[English](../README.md) | [Português](README.pt-BR.md) | **Español** | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | [Français](README.fr.md)

Balun ejecuta programas de BooleOS en Linux y Windows. Carga un programa ELF
i686 de BooleOS en un proceso normal del anfitrión y responde él mismo a sus
llamadas al sistema (`int 0x80`), así que un programa compilado para BooleOS se
ejecuta en una terminal sin máquina virtual. Los programas que dibujan, como
Raster, reciben una ventana.

Un balun es el transformador que une una línea balanceada con una no
balanceada. Su gemelo en el otro sentido, Rectifier (programas de Linux en
BooleOS), está planeado para después de BooleOS 1.0.

## Estado

Balun 0.7.0 implementa todas las llamadas al sistema de la ABI de BooleOS 1.0 y
está probado con BooleOS 1.0.0-rc.1, en Linux y en Windows. Los programas en
modo texto funcionan: `hello`, `init`, `cat`, `forktest` y el shell (`ls`, `cd`,
`mkdir`, `mv`, `cat`, `run`, `ps`, `lspci`, tuberías, programas en segundo
plano). También funciona Raster, el escritorio de BooleOS, en una ventana con el
teclado y el mouse. El selftest de BooleOS pasa las 52 comprobaciones que
ejecuta, y también pasa el programa de compatibilidad binaria que BooleOS guarda
en `tools/compat` para la 1.0. Un fallo en un programa que no sea el primero
termina solo ese programa. Los archivos tienen nombres largos, como en BooleOS
1.0. Las llamadas de disco del instalador ven el disco de Balun como un disco
ATA FAT16 de 32 MB cuyo volumen está siempre montado, así que el acceso directo
a sectores y el formateo se rechazan igual que BooleOS los rechaza en un disco
montado, e `install` lo dice; Balun nunca escribe sectores directamente.

| ABI de BooleOS | Balun       | Probado con    |
|-------------|----------------|----------------|
| 0.28        | 0.1.0 a 0.1.1  | BooleOS 0.28.0 |
| 0.29        | 0.2.0          | BooleOS 0.29.0 |
| 0.31        | 0.3.0          | BooleOS 0.31.0, Linux y Windows |
| 0.32        | 0.4.0 a 0.5.2  | BooleOS 0.32.0 y 0.33.0, Linux y Windows |
| 0.34        | 0.6.0          | BooleOS 0.34.0, Linux y Windows |
| 1.0         | 0.7.0          | BooleOS 1.0.0-rc.1, Linux y Windows |

Cada versión de Balun apunta a la última versión de BooleOS (la rama `stable`
de BooleOS). Con cada nueva versión estable de BooleOS, la CI de Balun se
ejecuta contra ella, y solo sale una versión nueva de Balun cuando esa versión
de BooleOS trae algo que Balun tiene que soportar (una ABI nueva, llamadas al
sistema nuevas o cambiadas). La rama `nightly` de BooleOS solo se vigila, como
aviso de lo que cambiará la próxima versión. Los pasos están en
[CONTRIBUTING.md](../CONTRIBUTING.md).

Todo programa de BooleOS lleva una nota de ABI. `balun --info PROGRAM` muestra
la ABI para la que se compiló un programa. Un programa compilado para una ABI
más nueva que la de Balun se rechaza (código de salida 126), y también uno
compilado antes de BooleOS 1.0, igual que lo rechaza el propio BooleOS:
recompílalo, o usa Balun 0.6.0 con BooleOS 0.34. Una versión de Balun emparejada
con una versión candidata de BooleOS es una versión preliminar en GitHub, y los
gestores de paquetes se quedan en la versión anterior a ella.

## Instalación

Cada versión tiene archivos listos en su
[página de versiones de GitHub](https://github.com/BooleSystems/balun/releases):
los binarios de Linux, un `.deb` (Debian 12 y posteriores, Ubuntu 24.04 y
posteriores), un `.rpm` (Fedora), un `.pkg.tar.zst` (Arch) y los archivos de
Windows. En Arch, descarga el `.pkg.tar.zst` e instálalo con
`sudo pacman -U balun-X.Y.Z-1-x86_64.pkg.tar.zst` (hasta que estén los paquetes
de AUR, una versión nueva implica descargar el archivo nuevo).

En Windows, [Scoop](https://scoop.sh) lo instala y lo actualiza:

```
scoop bucket add balun https://github.com/BooleSystems/balun
scoop install balun/balun
```

`scoop update balun` obtiene una versión nueva.

En Fedora, desde [COPR](https://copr.fedorainfracloud.org/coprs/shannondev/balun/)
(cuando termine su primera compilación); `dnf upgrade` obtiene las versiones
nuevas:

```
sudo dnf copr enable shannondev/balun
sudo dnf install balun
```

Los paquetes para Arch (AUR), Debian, Ubuntu y openSUSE (OBS) y winget están
preparados en [packaging/](../packaging/README.md) y estarán disponibles en cuanto
se publiquen.

En Linux, `balun` y `balun-gui` tienen que estar en el mismo directorio (balun
busca el programa auxiliar de la ventana junto a sí mismo); todos los paquetes
lo hacen así.

## En el menú de aplicaciones

Los paquetes (`.deb`, `.rpm`, Arch, y `make install` con `make apps`) también
instalan los programas de la versión de BooleOS que corresponde a Balun, y ponen
tres de ellos en el menú de aplicaciones, junto al resto de tus aplicaciones:
**Raster (BooleOS)**, el escritorio, en una ventana, y **BooleOS Shell** y
**BooleOS Edit**, en una terminal. Detrás de ellos está `balun-app NAME`, que
ejecuta cualquiera de esos programas (`raster`, `shell`, `edit`, `cat`, ...)
desde `/usr/share/balun/booleos/ramfs.img`, con el disco predeterminado de
Balun, `~/BooleOS` (consulta "El disco" más abajo).

En Windows, Scoop pone los mismos tres en el menú Inicio (Scoop Apps), y
`balun-app NAME` funciona desde una terminal; el disco es
`%USERPROFILE%\BooleOS`.

Desde una copia del código fuente:

```
tools/fetch-booleos.sh booleos-src      # la versión de BooleOS emparejada
make && make gui && make apps BOOLEOS=booleos-src
sudo make install PREFIX=/usr
```

## Probar Raster

Cada versión tiene también `balun-guests-A.B.C.zip`: los programas de la versión
de BooleOS con la que se probó Balun (Raster, el shell, `edit`, `cat` y los
demás) con la imagen ramfs con la que arrancan, así que no hay que compilar
nada. Descomprímelo y, desde su directorio:

```
balun --ramfs ramfs.img raster.bapp
```

Raster, el escritorio de BooleOS, se abre en una ventana. El shell es
`balun --ramfs ramfs.img shell.bapp`; lo que guarda va a `~/BooleOS` (desde la
0.5.0; consulta "El disco"). Con un paquete instalado (desde la 0.5.0) están en
el menú de aplicaciones: consulta "En el menú de aplicaciones".

## Compilación

En Linux, Balun es un programa x86 de 32 bits estático y no PIE. En un sistema
Debian o Ubuntu de 64 bits:

```
sudo apt-get install gcc-multilib
make
```

En Windows, compílalo en un shell MSYS2 MINGW32 (o con compilación cruzada desde
Linux con `make HOST=windows CC=i686-w64-mingw32-gcc`):

```
pacman -S make python mingw-w64-i686-gcc
make HOST=windows
```

La ventana de los programas que dibujan es un segundo programa, `balun-gui`,
compilado con SDL2. Va junto a `balun`; sin él, Balun ejecuta solo programas en
modo texto.

En Linux:

```
sudo apt-get install libsdl2-dev pkg-config
make gui
sudo make install        # ambos en /usr/local/bin (PREFIX=... para cambiarlo)
```

En Windows, `balun-gui.exe` es un programa de 64 bits (con `balun.exe` comparte
solo campos simples de 32 bits, y MSYS2 tiene SDL2 para Windows de 64 bits):

```
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf
PATH=/mingw64/bin:$PATH make gui HOST=windows
```

Para compilar los programas de usuario de BooleOS y ejecutar las pruebas, apunta
`BOOLEOS` a una copia del repositorio de BooleOS (su rama `stable`, la última
versión):

```
make guests BOOLEOS=../BooleOS
make test
```

`make guests` compila los programas de `user/` de BooleOS fuera de su árbol, en
`build/guests`, con `i686-elf-gcc` si está instalado y con el gcc del anfitrión
si no; en el árbol de BooleOS no cambia nada. `tools/check-abi.sh
../BooleOS` compara con BooleOS la copia que tiene Balun de los números de
llamada al sistema y de la versión de la ABI. En Windows, `make test
HOST=windows` ejecuta las mismas pruebas; la CI compila los programas de BooleOS
una vez, en Linux, y se los pasa al trabajo de Windows. La CI
(`.github/workflows/test.yml`) hace todo esto en cada push y una vez al día, en
Linux y en Windows, dos veces en cada uno:

- contra `stable` de BooleOS: este trabajo tiene que pasar, y una versión de
  Balun se publica solo cuando pasa;
- contra `nightly` de BooleOS: un aviso temprano. Puede fallar mientras BooleOS
  trabaja en una ABI nueva (una llamada al sistema nueva, una versión nueva de
  la ABI) y nunca bloquea una versión de Balun; dice lo que la próxima versión
  de Balun tendrá que añadir.

## Uso

```
balun [options] PROGRAM [ARG...]
balun --info PROGRAM
```

`PROGRAM` es un archivo de este equipo, o un nombre de BooleOS que se busca como
lo hace BooleOS: primero en el ramfs y luego en el disco. Las palabras que lo
siguen forman la única cadena de argumentos que el programa lee con
`nos_getarg()`.

| Opción | Qué hace |
|--------|--------------|
| `--disk DIR` | un directorio que hace de disco FAT16 (nombres largos, sin distinguir mayúsculas de minúsculas) |
| `--temp-disk` | un disco nuevo y vacío, que se borra al terminar la sesión |
| `--no-disk` | ningún disco |
| `--ramfs PATH` | el ramfs: un `ramfs.img` (como lo genera BooleOS) o un directorio de archivos |
| `--timeout SECS` | termina la sesión después de SECS segundos |
| `--lenient` | una llamada no soportada devuelve -ENOSYS (-38) en lugar de detener el programa |
| `--gui MODE` | `auto`, `on` u `off`: una ventana para los programas que dibujan (ver más abajo) |
| `--deny NUM` | trata la llamada al sistema NUM como no soportada, para ver si un programa la necesita (se puede repetir) |
| `--ansi`, `--no-ansi` | colores y movimientos del cursor (por defecto: activado cuando stdout es una terminal) |
| `--echo`, `--no-echo` | muestra lo que lee el programa (por defecto: activado cuando stdin es una terminal) |
| `-v`, `--verbose` | el registro serie de BooleOS en stderr |
| `--version` | la versión y la ABI de Balun |

### El disco

Sin `--disk`, el disco es la carpeta `BooleOS` de tu carpeta personal
(`~/BooleOS`, en Windows `%USERPROFILE%\BooleOS`), o la carpeta indicada en
`BALUN_DISK`. Balun la crea la primera vez, con un `README.TXT` que dice qué es,
y muestra en una línea la carpeta que usa. Es una carpeta aparte y no tu propia
carpeta personal, porque los programas de BooleOS crean y borran archivos en el
disco (el selftest lo hace). Los archivos que copies ahí aparecen en BooleOS si
un disco FAT puede guardar su nombre (ASCII imprimible, sin ninguno de
`\ / : * ? " < > |`, sin terminar en punto ni en espacio; las mayúsculas y
minúsculas no importan); los archivos que guarda un programa quedan para la
próxima ejecución. `--temp-disk` da en su lugar un disco desechable, y
`--no-disk` ninguno, como en una máquina que no tiene.

El shell:

```
balun --ramfs build/guests/ramfs.img build/guests/shell.bapp
```

Ctrl+C llega al programa como en BooleOS; Ctrl+\ termina la sesión.

Raster, en una ventana:

```
balun --ramfs build/guests/ramfs.img build/guests/raster.bapp
```

Con `--gui auto` (el valor por defecto), Balun inicia `balun-gui` cuando está
junto a `balun` y hay una pantalla (en Linux, `DISPLAY` o `WAYLAND_DISPLAY`). En
Linux, la ventana va a Wayland cuando hay una sesión de Wayland (GNOME, KDE,
COSMIC, sway...) y a X11 en los demás casos, en lugar del valor por defecto de
SDL, que es X11 a través de XWayland; define `SDL_VIDEODRIVER` (por ejemplo,
`x11`) para elegirlo tú. `balun-gui --video-drivers` lista los controladores que
tiene su SDL, y `-v` muestra el que usó la ventana.
La ventana es una pantalla de BooleOS de 1024x768: se abre cuando un programa
toma la pantalla (`fb_take`) y se oculta cuando el programa la suelta o termina.
Mientras está abierta, el programa recibe las teclas y el mouse de la ventana, y
su salida de texto va al registro serie (`-v`), como en BooleOS. Cerrar la
ventana envía Esc. Con `--gui off`, o sin el programa auxiliar o sin una
pantalla, Balun es una máquina BooleOS en modo texto: `fb_info` devuelve -ENODEV
y Raster dice que la pantalla está en modo texto. `--gui on` falla si no se
puede abrir la ventana.

Códigos de salida: el del propio primer programa, o

| Código | Significado |
|------|---------|
| 124 | se agotó `--timeout` |
| 125 | el programa hizo una llamada al sistema que Balun no soporta, o una indicada en `--deny` (el mensaje dice el número de la llamada). Hoy Balun soporta todas las llamadas de su ABI, así que esto viene de un programa más nuevo o de `--deny` |
| 126 | no se pudo cargar el programa (ELF incorrecto, ABI más nueva) |
| 127 | no se encontró el programa |
| 128+N | el programa falló (139 para un fallo de página) |
| 130 | Ctrl+\ |

Cuando termina el primer programa, lo que haya dejado en ejecución (un `run` en
segundo plano, un hijo creado con fork) tiene 2 segundos para acabar y después
se detiene.

## Diferencias con BooleOS

- `pageref` responde lo mismo que respondería BooleOS: Balun cuenta, para cada
  página del invitado, cuántos procesos la comparten después de `fork()`, y la
  primera escritura en una página compartida le da a quien escribe su propia
  copia (la copia la hace Linux). Hay una diferencia: un `read` hacia un búfer
  le da a quien lee su propia copia de todo el búfer de una vez, mientras que
  BooleOS copia solo las páginas que escribe.
- PCI muestra el bus de la máquina en la que se prueba BooleOS (la máquina `pc`
  predeterminada de QEMU: puente de host 440FX, PIIX3 ISA e IDE, PIIX4 ACPI,
  VGA), sin la tarjeta de red y sin BAR. Los dispositivos son solo nombres: no
  se puede hacer nada con ellos.
- No hay dispositivos USB ni de red. Sin tarjeta de red, `icmp_echo` devuelve
  -ENODEV y `ping` -1, como en una máquina BooleOS que no la tiene.
- El framebuffer es siempre de 1024x768 a 32 bits. La ventana se abre con ese
  tamaño, o más pequeña si no cabe en la pantalla, y siempre conserva su forma
  4:3: después de cambiar de tamaño vuelve a esa forma, así que la imagen la
  llena sin barras negras (una ventana maximizada o a pantalla completa todavía
  puede tenerlas). El mouse es el puntero de la ventana: los movimientos llegan
  al programa como movimientos relativos, y cada vez que un programa toma la
  pantalla, Balun lleva primero su puntero a la esquina superior izquierda y
  luego a donde está el puntero de la ventana. Sobre la ventana solo se ve el
  puntero del propio programa (Raster dibuja uno): el cursor del anfitrión se
  oculta ahí.
- Un fallo en el primer programa termina la sesión (en BooleOS ese es el shell
  de arranque); un fallo en cualquier otro programa imprime la línea `[FAULT]
  stopped` de BooleOS y termina solo ese programa.
- `clock(MONOTONIC)` cuenta desde el inicio de la sesión de Balun en ticks de
  10 ms, como `uptime`; `clock(REALTIME)` devuelve -ENODEV, como en BooleOS
  0.29.
- Las llamadas que fallan devuelven los mismos códigos de error negativos que
  devuelve BooleOS (`-ENOENT`, `-EBADF`, `-EFAULT`, ...; `kernel/nos_errno.h`),
  y un número de llamada desconocido devuelve -ENOSYS.
- `meminfo` y las columnas RUNS y ESP de `ps` son aproximaciones: los números
  que BooleOS obtiene de su propio gestor de memoria y de su planificador no
  existen en Linux.
- Los programas se ejecutan tan rápido como lo permita el anfitrión, así que
  todo lo que espera en bucle a un temporizador (`spintest`) va mucho más
  rápido que en QEMU.

## Cómo está hecho Balun

El código está en dos partes, para poder añadir un segundo sistema operativo
anfitrión sin tocar el lado de BooleOS:

```
src/core/         BooleOS en sí, igual en todos los anfitriones
  abi.h           números de llamada al sistema, límites, la nota de ABI
  elf.c           comprueba un programa como lo hace el kernel de BooleOS
  guest.c         la memoria, el inicio y el final de un programa
  pages.c         contabilidad de copy-on-write, para pageref
  sys.c           las llamadas al sistema y lo que hace cada una en BooleOS
  fs.c            el ramfs y las reglas de FAT16 (nombres largos, archivos en uso)
  console.c       la consola VGA y el teclado en una terminal
  gui.c           el framebuffer y los eventos de entrada de la ventana
  proc.c          la tabla de procesos que comparten todos los procesos invitados
  main.c          el comando balun
src/host.h        lo que core necesita del anfitrión, y nada más
src/host/linux/   el anfitrión Linux
  cpu.c           captura de int 0x80 (seccomp, SIGSYS), fallos, inicio del código invitado
  system.c        memoria en direcciones fijas, procesos, el supervisor de la sesión, tiempo
  files.c         archivos, directorios y tuberías
  terminal.c      entrada de terminal en modo raw, stdout y stderr
  gui.c           inicio de balun-gui
src/host/windows/ el anfitrión Windows, los mismos archivos
src/gui/          balun-gui, la ventana (SDL2), el mismo código en ambos anfitriones
```

`src/core` incluye solo cabeceras estándar de C y `host.h`; se compila con
`-std=c11` y sin definiciones de POSIX, así que una llamada de Linux que se
cuele ahí rompe la compilación. `make HOST=<name>` elige el directorio
`src/host/<name>`.

En Linux, cada proceso de BooleOS es un proceso de Linux. El programa invitado
se mapea en sus direcciones reales (desde 0x00800000), y un filtro seccomp
convierte cada llamada al sistema hecha desde debajo de 0x08000000 en un SIGSYS,
que Balun maneja en su propia pila y pasa a `core_syscall()`. El `fork()` de
BooleOS es un `fork()` de Linux; `exec()` inicia un proceso nuevo que carga el
programa nuevo.

En Windows, `int 0x80` desde modo usuario es una violación de acceso, que un
manejador de excepciones vectorizado captura y pasa a `core_syscall()`. Windows
no tiene `fork()`, así que cada proceso de BooleOS es un `balun.exe` nuevo, que
se inicia suspendido y que su padre rellena antes de que se ejecute: la memoria
del invitado, las variables globales del propio Balun (en secciones propias), su
heap (una arena en una dirección fija) y los mapeos compartidos, todo en las
mismas direcciones, ya que `balun.exe` se enlaza en una base fija sin ASLR. Los
archivos y las tuberías son handles heredables, y un job object contiene los
procesos de la sesión. `src/host/windows/win.h` tiene los detalles.

La ventana es un programa aparte para que `balun` siga sin depender de SDL ni de
las bibliotecas gráficas del anfitrión. `balun` y `balun-gui` comparten un
bloque de memoria (`src/core/gui.h`): los píxeles, el dueño de la pantalla y un
búfer circular de eventos de entrada. Cada proceso invitado mapea el bloque, así
que `fb_blit` copia directamente en él y `balun-gui` muestra el nuevo fotograma.

## Licencia

Balun es software libre bajo la GNU General Public License, versión 3 o (a tu
elección) cualquier versión posterior (`GPL-3.0-or-later`); el texto completo
está en [LICENSE](../LICENSE). Cada archivo fuente empieza con su línea SPDX.

Copyright (c) 2026 TheShannonDev. Algunas partes de Balun siguen el código del
kernel de BooleOS (comportamiento de las llamadas al sistema, comprobaciones de
ELF y de la nota de ABI, reglas de nombres de FAT16) y conservan el copyright de
BooleOS.
