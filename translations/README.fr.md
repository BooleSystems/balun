<!-- translation-source-sha256: 881cc511d9d8aab7 -->
# Balun

[English](../README.md) | [Português](README.pt-BR.md) | [Español](README.es.md) | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | **Français**

Balun exécute des programmes BooleOS sous Linux et Windows. Il charge un
programme ELF i686 de BooleOS dans un processus ordinaire de l'hôte et répond
lui-même à ses appels système (`int 0x80`), de sorte qu'un programme compilé
pour BooleOS tourne dans un terminal sans machine virtuelle. Les programmes
qui dessinent, comme Raster, ont une fenêtre.

Un balun est le transformateur qui relie une ligne symétrique à une ligne
asymétrique. Son jumeau dans l'autre sens, Rectifier (des programmes Linux
sur BooleOS), est prévu pour après BooleOS 1.0.

## État

Balun 0.7.0 implémente tous les appels système de l'ABI de BooleOS 1.0 et est
testé avec BooleOS 1.0.0-rc.1, sous Linux et sous Windows. Les programmes en
mode texte fonctionnent : `hello`, `init`, `cat`, `forktest` et le shell
(`ls`, `cd`, `mkdir`, `mv`, `cat`, `run`, `ps`, `lspci`, les tubes, les
programmes en arrière-plan). Raster, le bureau de BooleOS, fonctionne aussi,
dans une fenêtre avec le clavier et la souris. Le selftest de BooleOS réussit
les 52 vérifications qu'il exécute, et le programme de compatibilité binaire
que BooleOS garde dans `tools/compat` pour la 1.0 réussit aussi. Un plantage
dans un programme autre que le premier ne met fin qu'à ce programme. Les
fichiers ont des noms longs, comme sur BooleOS 1.0. Les appels disque de
l'installateur voient le disque de Balun comme un disque ATA FAT16 de 32 Mo
dont le volume est toujours monté. L'accès direct aux secteurs et le
formatage sont donc refusés comme BooleOS les refuse sur un disque monté, et
`install` le signale ; Balun n'écrit jamais de secteurs bruts.

| ABI de BooleOS | Balun         | Testé avec     |
|----------------|---------------|----------------|
| 0.28           | 0.1.0 à 0.1.1 | BooleOS 0.28.0 |
| 0.29           | 0.2.0         | BooleOS 0.29.0 |
| 0.31           | 0.3.0         | BooleOS 0.31.0, Linux et Windows |
| 0.32           | 0.4.0 à 0.5.2 | BooleOS 0.32.0 et 0.33.0, Linux et Windows |
| 0.34           | 0.6.0         | BooleOS 0.34.0, Linux et Windows |
| 1.0            | 0.7.0         | BooleOS 1.0.0-rc.1, Linux et Windows |

Chaque version de Balun vise la dernière version de BooleOS (la branche
`stable` de BooleOS). À chaque nouvelle version stable de BooleOS, la CI de
Balun s'exécute dessus, et une nouvelle version de Balun ne sort que si cette
version de BooleOS apporte quelque chose que Balun doit prendre en charge
(une nouvelle ABI, des appels système nouveaux ou modifiés). La branche
`nightly` de BooleOS est seulement surveillée, pour savoir à l'avance ce que
la prochaine version changera. Les étapes sont dans
[CONTRIBUTING.md](../CONTRIBUTING.md).

Chaque programme BooleOS porte une note d'ABI. `balun --info PROGRAM` affiche
l'ABI pour laquelle un programme a été compilé. Un programme compilé pour une
ABI plus récente que celle de Balun est refusé (code de sortie 126), tout
comme un programme compilé avant BooleOS 1.0, que BooleOS lui-même refuse :
recompilez-le, ou utilisez Balun 0.6.0 avec BooleOS 0.34. Une version de
Balun associée à une version candidate de BooleOS est une préversion sur
GitHub, et les gestionnaires de paquets restent sur la version d'avant.

## Installation

Chaque version a des fichiers prêts à l'emploi sur sa
[page de version GitHub](https://github.com/BooleSystems/balun/releases) :
les binaires Linux, un `.deb` (Debian 12 et suivantes, Ubuntu 24.04 et
suivantes), un `.rpm` (Fedora), un `.pkg.tar.zst` (Arch) et les fichiers
Windows. Sur Arch, téléchargez le `.pkg.tar.zst` et installez-le avec
`sudo pacman -U balun-X.Y.Z-1-x86_64.pkg.tar.zst` (tant que les paquets AUR
ne sont pas en ligne, passer à une nouvelle version demande de télécharger le
nouveau fichier).

Sous Windows, [Scoop](https://scoop.sh) l'installe et le met à jour :

```
scoop bucket add balun https://github.com/BooleSystems/balun
scoop install balun/balun
```

`scoop update balun` récupère une nouvelle version.

Sur Fedora, depuis [COPR](https://copr.fedorainfracloud.org/coprs/shannondev/balun/)
(une fois sa première compilation terminée) ; `dnf upgrade` récupère les
nouvelles versions :

```
sudo dnf copr enable shannondev/balun
sudo dnf install balun
```

Les paquets pour Arch (AUR), Debian, Ubuntu et openSUSE (OBS) et winget sont
préparés dans [packaging/](../packaging/README.md) et arriveront dès leur
publication.

Sous Linux, `balun` et `balun-gui` doivent se trouver dans le même répertoire
(balun cherche le programme de fenêtre à côté de lui) ; tous les paquets le
font.

## Dans le menu des applications

Les paquets (`.deb`, `.rpm`, Arch, et `make install` avec `make apps`)
installent aussi les programmes de la version de BooleOS qui va avec Balun, et
en mettent trois dans le menu des applications, à côté de vos autres
applications : **Raster (BooleOS)**, le bureau, dans une fenêtre, et
**BooleOS Shell** et **BooleOS Edit**, dans un terminal. Derrière eux se
trouve `balun-app NAME`, qui exécute n'importe lequel de ces programmes
(`raster`, `shell`, `edit`, `cat`, ...) depuis
`/usr/share/balun/booleos/ramfs.img`, avec le disque par défaut de Balun,
`~/BooleOS` (voir « Le disque » plus bas).

Sous Windows, Scoop met les trois mêmes dans le menu Démarrer (Scoop Apps),
et `balun-app NAME` fonctionne depuis un terminal ; le disque est
`%USERPROFILE%\BooleOS`.

Depuis une copie des sources :

```
tools/fetch-booleos.sh booleos-src      # la version de BooleOS associée
make && make gui && make apps BOOLEOS=booleos-src
sudo make install PREFIX=/usr
```

## Essayer Raster

Chaque version a aussi `balun-guests-A.B.C.zip` : les programmes de la
version de BooleOS avec laquelle Balun a été testé (Raster, le shell, `edit`,
`cat` et les autres) avec l'image ramfs avec laquelle ils démarrent, il n'y a
donc rien à compiler. Décompressez-le et, depuis son répertoire :

```
balun --ramfs ramfs.img raster.bapp
```

Raster, le bureau de BooleOS, s'ouvre dans une fenêtre. Le shell se lance avec
`balun --ramfs ramfs.img shell.bapp` ; ce qu'il enregistre va dans
`~/BooleOS` (depuis la 0.5.0 ; voir « Le disque »).
Si un paquet est installé (depuis la 0.5.0), ils sont plutôt dans le menu des
applications : voir « Dans le menu des applications ».

## Compilation

Sous Linux, Balun est un programme x86 32 bits statique, non PIE. Sur un
système Debian ou Ubuntu 64 bits :

```
sudo apt-get install gcc-multilib
make
```

Sous Windows, compilez-le dans un shell MSYS2 MINGW32 (ou en compilation
croisée depuis Linux avec `make HOST=windows CC=i686-w64-mingw32-gcc`) :

```
pacman -S make python mingw-w64-i686-gcc
make HOST=windows
```

La fenêtre des programmes qui dessinent est un second programme, `balun-gui`,
compilé avec SDL2. Il se place à côté de `balun` ; sans lui, Balun n'exécute
que les programmes en mode texte.

Sous Linux :

```
sudo apt-get install libsdl2-dev pkg-config
make gui
sudo make install        # les deux dans /usr/local/bin (PREFIX=... pour changer)
```

Sous Windows, `balun-gui.exe` est un programme 64 bits (il ne partage que de
simples champs de 32 bits avec `balun.exe`, et MSYS2 a SDL2 pour Windows
64 bits) :

```
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf
PATH=/mingw64/bin:$PATH make gui HOST=windows
```

Pour compiler les programmes utilisateur de BooleOS et lancer les tests,
faites pointer `BOOLEOS` vers une copie de travail de BooleOS (sa branche
`stable`, la dernière version) :

```
make guests BOOLEOS=../BooleOS
make test
```

`make guests` compile les programmes `user/` de BooleOS hors de son
arborescence, dans `build/guests`, avec `i686-elf-gcc` s'il est installé et
le gcc de l'hôte sinon ; rien ne change dans l'arborescence de BooleOS.
`tools/check-abi.sh ../BooleOS` compare avec BooleOS la copie que Balun a des
numéros d'appels système et de la version de l'ABI. Sous Windows,
`make test HOST=windows` lance les mêmes tests ; la CI compile les programmes
BooleOS une fois, sous Linux, et les transmet au job Windows. La CI
(`.github/workflows/test.yml`) fait tout cela à chaque push et une fois par
jour, sous Linux et sous Windows, deux fois sur chacun :

- avec BooleOS `stable` : ce job doit réussir, et une version de Balun n'est
  publiée que dans ce cas ;
- avec BooleOS `nightly` : une alerte précoce. Il peut échouer pendant que
  BooleOS travaille sur une nouvelle ABI (un nouvel appel système, une
  nouvelle version de l'ABI) et ne bloque jamais une version de Balun ; il dit
  ce que la prochaine version de Balun devra ajouter.

## Utilisation

```
balun [options] PROGRAM [ARG...]
balun --info PROGRAM
```

`PROGRAM` est un fichier de cet ordinateur, ou un nom BooleOS recherché comme
le fait BooleOS : d'abord le ramfs, puis le disque. Les mots qui le suivent
deviennent l'unique chaîne d'argument que le programme lit avec
`nos_getarg()`.

| Option | Effet |
|--------|-------|
| `--disk DIR` | un répertoire qui tient lieu de disque FAT16 (noms longs, insensible à la casse) |
| `--temp-disk` | un nouveau disque vide, supprimé à la fin de la session |
| `--no-disk` | aucun disque |
| `--ramfs PATH` | le ramfs : un `ramfs.img` (tel que BooleOS le construit) ou un répertoire de fichiers |
| `--timeout SECS` | met fin à la session au bout de SECS secondes |
| `--lenient` | un appel non pris en charge renvoie -ENOSYS (-38) au lieu d'arrêter le programme |
| `--gui MODE` | `auto`, `on` ou `off` : une fenêtre pour les programmes qui dessinent (voir plus bas) |
| `--deny NUM` | traite l'appel système NUM comme non pris en charge, pour voir si un programme en a besoin (peut être répétée) |
| `--ansi`, `--no-ansi` | couleurs et déplacements du curseur (par défaut : activé quand stdout est un terminal) |
| `--echo`, `--no-echo` | affiche ce que le programme lit (par défaut : activé quand stdin est un terminal) |
| `-v`, `--verbose` | le journal série de BooleOS sur stderr |
| `--version` | la version de Balun et son ABI |

### Le disque

Sans `--disk`, le disque est le dossier `BooleOS` de votre dossier personnel
(`~/BooleOS`, sous Windows `%USERPROFILE%\BooleOS`), ou le dossier indiqué
dans `BALUN_DISK`. Balun le crée la première fois, avec un `README.TXT` qui
dit ce que c'est, et affiche sur une ligne le dossier qu'il utilise. C'est un
dossier à part et non votre dossier personnel lui-même, parce que les
programmes BooleOS créent et suppriment des fichiers sur le disque (le
selftest le fait). Les fichiers que vous y copiez apparaissent dans BooleOS si
un disque FAT peut contenir leur nom (ASCII imprimable, aucun des caractères
`\ / : * ? " < > |`, sans point ni espace à la fin ; la casse ne compte pas) ;
les fichiers qu'un programme enregistre restent pour la fois suivante.
`--temp-disk` donne à la place un disque jetable, et `--no-disk` aucun disque,
comme sur une machine qui n'en a pas.

Le shell :

```
balun --ramfs build/guests/ramfs.img build/guests/shell.bapp
```

Ctrl+C arrive au programme comme sur BooleOS ; Ctrl+\ met fin à la session.

Raster, dans une fenêtre :

```
balun --ramfs build/guests/ramfs.img build/guests/raster.bapp
```

Avec `--gui auto` (la valeur par défaut), Balun lance `balun-gui` quand il se
trouve à côté de `balun` et qu'il y a un affichage (sous Linux, `DISPLAY` ou
`WAYLAND_DISPLAY`).
Sous Linux, la fenêtre va sur Wayland quand il y a une session Wayland (GNOME,
KDE, COSMIC, sway...) et sur X11 sinon, au lieu du choix par défaut de SDL,
X11 à travers XWayland ; définissez `SDL_VIDEODRIVER` (par exemple `x11`) pour
choisir vous-même. `balun-gui --video-drivers` liste les pilotes de sa SDL, et
`-v` montre celui que la fenêtre a utilisé.
La fenêtre est un écran BooleOS de 1024x768 : elle s'ouvre quand un programme
prend l'écran (`fb_take`) et se masque quand le programme le rend ou se
termine. Tant qu'elle est ouverte, le programme reçoit les touches et la
souris de la fenêtre, et sa sortie texte va dans le journal série (`-v`),
comme sur BooleOS. Fermer la fenêtre envoie Échap. Avec `--gui off`, ou sans
le programme de fenêtre ou sans affichage, Balun est une machine BooleOS en
mode texte : `fb_info` renvoie -ENODEV et Raster dit que l'écran est en mode
texte. `--gui on` échoue si la fenêtre ne peut pas être ouverte.

Codes de sortie : le code de sortie du premier programme, ou

| Code | Signification |
|------|---------------|
| 124 | le délai de `--timeout` est écoulé |
| 125 | le programme a fait un appel système que Balun ne prend pas en charge, ou un appel donné à `--deny` (le message indique le numéro de l'appel). Aujourd'hui Balun prend en charge tous les appels de son ABI, cela vient donc d'un programme plus récent ou de `--deny` |
| 126 | le programme n'a pas pu être chargé (ELF incorrect, ABI plus récente) |
| 127 | le programme est introuvable |
| 128+N | le programme a planté (139 pour un défaut de page) |
| 130 | Ctrl+\ |

Quand le premier programme se termine, tout ce qu'il a laissé tourner (un
`run` en arrière-plan, un fils créé par fork) a 2 secondes pour finir, puis
est arrêté.

## Différences avec BooleOS

- `pageref` répond ce que BooleOS répondrait : pour chaque page invitée,
  Balun compte combien de processus la partagent après `fork()`, et la
  première écriture dans une page partagée donne à celui qui écrit sa propre
  copie (c'est Linux qui copie). Une différence : un `read` dans un tampon
  donne d'un coup au lecteur sa propre copie du tampon entier, alors que
  BooleOS ne copie que les pages où il écrit.
- PCI montre le bus de la machine sur laquelle BooleOS est testé (la machine
  `pc` par défaut de QEMU : pont hôte 440FX, ISA et IDE PIIX3, ACPI PIIX4,
  VGA), sans la carte réseau et sans BAR. Les périphériques ne sont que des
  noms : on ne peut rien en faire.
- Pas de périphériques USB ni réseau. Sans carte réseau, `icmp_echo` renvoie
  -ENODEV et `ping` -1, comme sur une machine BooleOS qui n'en a pas.
- Le framebuffer est toujours en 1024x768 sur 32 bits. La fenêtre s'ouvre à
  cette taille, ou plus petite si l'écran n'a pas la place, et garde toujours
  sa forme 4:3 : après un redimensionnement elle reprend cette forme, donc
  l'image la remplit sans bandes noires (une fenêtre maximisée ou en plein
  écran peut quand même en avoir). La souris est le pointeur de la fenêtre :
  les mouvements arrivent au programme sous forme de mouvements relatifs, et
  chaque fois qu'un programme prend l'écran, Balun déplace d'abord son
  pointeur dans le coin supérieur gauche, puis là où se trouve le pointeur de
  la fenêtre. Au-dessus de la fenêtre, seul le pointeur du programme
  s'affiche (Raster en dessine un) : le curseur de l'hôte y est masqué.
- Un plantage du premier programme met fin à la session (sur BooleOS, c'est
  le shell de démarrage) ; un plantage de tout autre programme affiche la
  ligne `[FAULT] stopped` de BooleOS et ne met fin qu'à ce programme.
- `clock(MONOTONIC)` compte depuis le début de la session Balun en ticks de
  10 ms, comme `uptime` ; `clock(REALTIME)` renvoie -ENODEV, comme sur
  BooleOS 0.29.
- Les appels qui échouent renvoient les mêmes codes d'erreur négatifs que
  BooleOS (`-ENOENT`, `-EBADF`, `-EFAULT`, ... ; `kernel/nos_errno.h`), et un
  numéro d'appel inconnu renvoie -ENOSYS.
- `meminfo` et les colonnes RUNS et ESP de `ps` sont des approximations : les
  chiffres que BooleOS tire de son propre gestionnaire de mémoire et de son
  ordonnanceur n'existent pas sous Linux.
- Les programmes tournent aussi vite que l'hôte le permet, donc tout ce qui
  boucle sur un minuteur (`spintest`) va bien plus vite que sous QEMU.

## Comment Balun est construit

Le code est en deux parties, pour qu'un second système d'exploitation hôte
puisse être ajouté sans toucher au côté BooleOS :

```
src/core/         BooleOS lui-même, identique sur tous les hôtes
  abi.h           numéros d'appels système, limites, la note d'ABI
  elf.c           vérification d'un programme comme le fait le noyau BooleOS
  guest.c         la mémoire d'un programme, son début et sa fin
  pages.c         comptabilité de la copie sur écriture, pour pageref
  sys.c           les appels système et ce que chacun fait dans BooleOS
  fs.c            le ramfs et les règles FAT16 (noms longs, fichiers occupés)
  console.c       la console VGA et le clavier sur un terminal
  gui.c           le framebuffer et les événements d'entrée de la fenêtre
  proc.c          la table des processus que tous les processus invités partagent
  main.c          la commande balun
src/host.h        ce dont core a besoin de l'hôte, et rien d'autre
src/host/linux/   l'hôte Linux
  cpu.c           interception de int 0x80 (seccomp, SIGSYS), fautes, lancement du code invité
  system.c        mémoire à adresses fixes, processus, superviseur de session, temps
  files.c         fichiers, répertoires et tubes
  terminal.c      entrée brute du terminal, stdout et stderr
  gui.c           lancement de balun-gui
src/host/windows/ l'hôte Windows, les mêmes fichiers
src/gui/          balun-gui, la fenêtre (SDL2), le même code sur les deux hôtes
```

`src/core` n'inclut que des en-têtes C standard et `host.h` ; il est compilé
avec `-std=c11` et sans définitions POSIX, donc un appel Linux qui s'y
glisserait fait échouer la compilation. `make HOST=<name>` choisit le
répertoire `src/host/<name>`.

Sous Linux, chaque processus BooleOS est un processus Linux. Le programme
invité est projeté à ses adresses réelles (à partir de 0x00800000), et un
filtre seccomp transforme en SIGSYS tout appel système fait depuis une adresse
inférieure à 0x08000000 ; Balun traite ce signal sur sa propre pile et le
passe à `core_syscall()`. Le `fork()` de BooleOS est un `fork()` Linux ; `exec()`
démarre un nouveau processus qui charge le nouveau programme.

Sous Windows, `int 0x80` depuis le mode utilisateur est une violation d'accès,
qu'un gestionnaire d'exceptions vectorisé intercepte et passe à
`core_syscall()`. Windows n'a pas de `fork()`, donc chaque processus BooleOS
est un nouveau `balun.exe`, démarré suspendu et rempli par son parent avant de
s'exécuter : la mémoire de l'invité, les variables globales de Balun (dans
leurs propres sections), son tas (une arène à une adresse fixe) et les
projections partagées, le tout aux mêmes adresses, puisque `balun.exe` est lié
à une base fixe sans ASLR. Les fichiers et les tubes sont des handles
héritables, et un objet job contient les processus de la session. Les détails
sont dans `src/host/windows/win.h`.

La fenêtre est un programme séparé pour que `balun` lui-même reste indépendant
de SDL et des bibliothèques graphiques de l'hôte. `balun` et `balun-gui`
partagent un bloc de mémoire (`src/core/gui.h`) : les pixels, le propriétaire
de l'écran et un tampon circulaire d'événements d'entrée. Chaque processus
invité projette le bloc, donc `fb_blit` y copie directement et `balun-gui`
affiche la nouvelle image.

## Licence

Balun est un logiciel libre sous licence publique générale GNU (GNU General
Public License), version 3 ou (à votre choix) toute version ultérieure
(`GPL-3.0-or-later`) ; le texte complet est dans [LICENSE](../LICENSE). Chaque
fichier source commence par sa ligne SPDX.

Copyright (c) 2026 TheShannonDev. Certaines parties de Balun suivent le code
du noyau BooleOS (comportement des appels système, vérifications de l'ELF et
de la note d'ABI, règles de noms FAT16) et conservent le copyright de BooleOS.
