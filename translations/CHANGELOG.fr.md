<!-- entry-sha256: 4bf8b81ff9c03021 -->
# Journal des modifications

<!-- entry-sha256: 6a49ab87c6ffe16a -->
## [Unreleased]

### Ajouté

- `README.md` et `CHANGELOG.md` en portugais, espagnol, chinois simplifié, hindi et français, dans `translations/`.

<!-- entry-sha256: 5b4899514f26b5bb -->
## [0.7.0] - l'ABI de BooleOS 1.0

Pour BooleOS 1.0.0-rc.1, la première version candidate. **Les programmes compilés pour BooleOS avant la 1.0 ne s'exécutent plus**, comme sur BooleOS lui-même : recompilez-les, ou restez sur Balun 0.6.0.

### Ajouté

- L'ABI de BooleOS 1.0 : `wait_status()` (52), `stat()` (53), `dir_read()` (54), `spawn()` (55), `sysinfo()` (56) et `rename()` (57). `wait_status()` avec `NOS_WAIT_CTRL_C` termine le programme sur Ctrl+C quand Balun tourne dans un terminal.
- Noms de fichiers longs : de 1 à 255 caractères ASCII imprimables, conservés tels qu'écrits et comparés sans tenir compte de la casse, à la place des noms 8.3 en majuscules. Les alias 8.3 des noms longs n'existent pas sur le disque de Balun.
- La note ABI clé/valeur, avec ce qu'un programme exige (un écran, SSE2), et les dossiers d'application (`NAME.APP/I686.BAPP`).
- `SECURITY.md` : comment signaler une vulnérabilité en privé.

### Modifié

- Un programme sans la note, ou compilé pour une ABI antérieure à la 1.0, est refusé (code de sortie 126).
- Comme dans BooleOS 1.0 : `uptime()` (6) et `ping()` (37) ont disparu ; les chaînes et les arguments vont jusqu'à 255 octets et ne sont jamais coupés (`-ENAMETOOLONG`, `-E2BIG`) ; `getarg()` répond `-ERANGE` pour un tampon trop petit ; une écriture dans un tube que personne ne lit donne `-EPIPE` ; `gotoxy()` hors de l'écran et `pci_find()` au-delà de 0xFFFF donnent `-EINVAL`.
- Les programmes BooleOS sont désormais `NAME.bapp`.
- Les branches suivent le découpage de BooleOS : `nightly` -> `current` -> `stable`.
- Le tableau d'état dans `README.md` a une ligne par ABI de BooleOS.

### Testé

- Testé avec BooleOS 1.0.0-rc.1, sous Linux et sous Windows : selftest 52/52, le programme de compatibilité 1.0, et un programme 0.34 refusé. Les programmes que Balun installe sont ceux de la 1.0.0-rc.1.

<!-- entry-sha256: 5625adf86cbe9124 -->
## [0.6.0] - l'ABI de BooleOS 0.34

### Ajouté

- L'ABI de BooleOS 0.34 : `mem_reserve()` (50), un bloc de mémoire mise à zéro par programme à 0x10000000, jusqu'à 64 Mo, conservé par un fils de `fork()` et perdu après `exec()` ; et `sleep()` (51), au moins le nombre de millisecondes donné (0 cède le processeur). `pageref()` sur ce bloc répond 1.

### Modifié

- Sous Windows, `balun.exe` est lié à 0x20000000 au lieu de 0x10000000, pour que l'adresse du bloc de `mem_reserve()` soit libre ; chaque processus invité réserve aussi cette fenêtre, et `fork()` la copie.

### Corrigé

- La section d'état du README et le tableau des versions s'arrêtaient à la 0.4.0 ; ils vont maintenant jusqu'à la 0.5.2.

### Testé

- Testé avec BooleOS 0.34.0, sous Linux et sous Windows : selftest 50/50 et les programmes de compatibilité de 0.27 à 0.34. Les programmes que Balun installe sont ceux de la 0.34.0.

<!-- entry-sha256: a1b45d77787958c8 -->
## [0.5.2] - le nom du programme sur sa fenêtre

### Modifié

- Le titre de la fenêtre est le programme qui a l'écran (Raster, Edit, ...), et non « BooleOS (Balun) », et il suit quand un autre programme prend l'écran.
- L'app id (Wayland) et le WM_CLASS (X11) de la fenêtre sont balun-PROGRAM, si bien que la barre des tâches ou le dock affiche l'entrée propre au programme, avec son nom et son icône, au lieu de balun-gui. Les entrées de bureau indiquent StartupWMClass en conséquence.

### Corrigé

- Sous Windows, balun-app.cmd (les raccourcis du menu Démarrer de Scoop) passait encore un --disk vide, si bien que Raster, le shell et edit s'arrêtaient avec « --disk : not a directory » en 0.5.0 et 0.5.1. Ils utilisent maintenant le disque par défaut, %USERPROFILE%\BooleOS, et la CI Windows exécute le lanceur tel que le zip le dispose.

### Testé

- Testé avec BooleOS 0.33.0 (son commit de clôture, avant le tag) : la même ABI (0.32) et les mêmes programmes utilisateur que la 0.32.0, donc rien de nouveau à prendre en charge ; selftest 48/48. Les programmes que Balun installe restent ceux de la 0.32.0.

<!-- entry-sha256: f1c447cd5f53e96e -->
## [0.5.1] - le curseur de l'hôte masqué sur la fenêtre

### Corrigé
- Sur la fenêtre de Balun, seul le pointeur de Raster s'affiche : balun-gui masque le curseur de souris de l'hôte tant qu'il est au-dessus de la fenêtre (SDL ne le masque que là, sous X11, Wayland et Windows), alors qu'on voyait auparavant les deux curseurs. Les cas de test `window_*` le vérifient (nouvelle étape de test `cursor:`).
- Le job Arch du workflow de release installe ce que liste le PKGBUILD (`depends`, `makedepends`), et la vérification des paquets aussi, pour que les deux ne puissent pas diverger : la première exécution de release de la 0.5.0 s'est arrêtée sur `hicolor-icon-theme` manquant, que seule la vérification des paquets installait.

<!-- entry-sha256: 3cc4d1d2dee23e29 -->
## [0.5.0] - menu des applications, fenêtre 4:3, disque par défaut

Testé avec BooleOS 0.32.0 (stable), sous Linux et sous Windows : selftest 48/48 sur les deux.

### Ajouté
- Un disque par défaut. Sans `--disk`, Balun utilise le dossier `BooleOS` du dossier personnel (`~/BooleOS`, `%USERPROFILE%\BooleOS`) ou `BALUN_DISK`, le crée avec un `README.TXT` s'il n'existe pas et affiche le dossier sur une ligne, si bien que le selftest, le shell et edit fonctionnent sans options. `--temp-disk` est un disque jetable supprimé à la fin, `--no-disk` l'ancien comportement. `balun-app` utilise le disque par défaut (il utilisait `~/.local/share/balun/disk`). Tests : `default_disk`, `balun_disk_env`, `temp_disk`, `no_disk`.
- Chaque release reçoit `balun-guests-A.B.C.zip`, les programmes de la release de BooleOS avec laquelle Balun a été testé (Raster, le shell et les autres) avec leur `ramfs.img`, compilés depuis ce tag BooleOS (`tools/guests-pack.sh`), pour qu'on puisse essayer Raster sans chaîne de compilation. README : « Try Raster ».
- Les programmes BooleOS dans le menu des applications : les paquets `.deb`, `.rpm` et Arch, ainsi que `make install` après le nouveau `make apps`, installent les programmes de la release de BooleOS avec laquelle Balun va (`tools/booleos-release.sh`, d'après l'ABI) et des entrées de bureau avec des icônes pour Raster, le shell et edit (`desktop/`). `balun-app NAME` les exécute, avec le disque par défaut, `~/BooleOS`. Sous Windows, le zip les contient dans `booleos\` avec `balun-app.cmd`, et Scoop ajoute des raccourcis au menu Démarrer. `tests/desktop.sh` (en CI) valide les entrées et les exécute ; les jobs de paquets les vérifient après l'installation.
- `tools/packaging.py booleos`, et `check` vérifie maintenant aussi la release de BooleOS dans la spec RPM et les PKGBUILD.

### Modifié

- La fenêtre garde la forme 4:3 du framebuffer, il n'y a donc pas de bandes noires sur les côtés de l'image : elle s'ouvre en 1024x768, ou à la plus grande taille 4:3 qui tient sur un écran plus petit, et revient au 4:3 après un redimensionnement, sauf si elle est agrandie ou en plein écran. De nouvelles étapes de test `size:` et `winsize:` et les cas `window_*` le vérifient avec le pilote factice de SDL, sous X11 (aussi sur un écran 1280x720) et sous Wayland.
- Le manifeste Scoop installe le zip Windows, à partir de `packaging/scoop/balun.json` (écrit dans `bucket/` avec la release).
- La version est 0.5.0.

### Modifié

- `CONTRIBUTING.md` : une release déplace les entrées `[Unreleased]` sous le titre de sa version.

<!-- entry-sha256: 7ef3be1799a3f64f -->
## [0.4.0] - BooleOS 0.32, des paquets

Testé avec BooleOS 0.32.0 (stable), sous Linux et sous Windows : selftest 48/48 sur les deux.

### Ajouté

- ABI 0.32, les appels de l'installateur de BooleOS 0.32 : `disk_info` (46), `disk_io` (47), `disk_format` (48) et `boot_image` (49), avec les vérifications du noyau dans l'ordre du noyau. Le disque est présenté comme le disque ATA FAT16 de 32 Mo avec lequel BooleOS est testé, son volume toujours monté : les lectures et écritures brutes et le formatage sont refusés avec `EBUSY`, si bien que `install` s'arrête sur son message « in use » et que rien n'écrit jamais de secteurs bruts. Sans `--disk`, il n'y a pas de disque (`ENODEV`). `boot_image` donne l'image `--ramfs`, ou empaquette un répertoire `--ramfs` en une image comme le fait `tools/make_ramfs.py`. Nouveaux cas de test `install_mounted` et `boot_image_dir`.

- Paquets : une spec RPM pour Fedora (construite par COPR, `.copr/Makefile`) et openSUSE, `debian/` pour Debian et Ubuntu, des PKGBUILD AUR (`balun` depuis les sources, `balun-bin` depuis les binaires de la release), un bucket Scoop dans ce dépôt et des manifestes winget (`packaging/README.md`). Le workflow `packaging` construit, installe et exécute chacun d'eux sur son propre système.
- Le workflow de release : à chaque release GitHub, il ajoute les binaires Linux, un `.deb`, un `.rpm` et un zip Windows, écrit les sha256 des fichiers dans les manifestes et, si les secrets sont définis, envoie les paquets à COPR, à l'AUR, à OBS et à winget.
- `make install` (les deux programmes dans `$(PREFIX)/bin`) et `tools/packaging.py` (version et empreintes de chaque paquet). Le mainteneur est BooleSystems <theshannondev@gmail.com>.
- Chaque release reçoit aussi un paquet Arch (`.pkg.tar.zst`, pour `pacman -U`), construit depuis le tag avec le PKGBUILD source. Le workflow de release peut être lancé à la main avec `only_files` pour ajouter les fichiers manquants à une release existante sans toucher aux manifestes.
- Les paquets Fedora viennent du projet COPR `shannondev/balun` (`dnf copr enable shannondev/balun`) ; le workflow `copr` lui demande une construction à la main.

### Corrigé

- `balun-gui` se compile avec un SDL antérieur à la 2.24 (Ubuntu 22.04 a la 2.0.20) : il essaie Wayland puis le choix propre de SDL via `SDL_VIDEODRIVER`.

### Modifié

- Le manifeste Scoop ne passe à une nouvelle version qu'avec la release (`tools/packaging.py hashes`), puisque Scoop installe directement depuis `stable` ; `tools/packaging.py version` le laisse sur la dernière release.
- `CONTRIBUTING.md` : à chaque release stable de BooleOS, la CI de Balun tourne contre elle, et une nouvelle version de Balun ne sort que lorsque cette release apporte quelque chose que Balun doit prendre en charge (nouvelle ABI, appels système nouveaux ou modifiés). Une exécution verte sans rien de nouveau signifie qu'il n'y a pas de release de Balun.

<!-- entry-sha256: f57c825f244d2f2e -->
## [0.3.0] - Windows, une fenêtre, BooleOS 0.31

Testé avec BooleOS 0.31.0 (stable), sous Linux et sous Windows : selftest 47/47 sur les deux.

### Ajouté
- Hôte Windows (`src/host/windows/`) : `balun.exe`, un programme MinGW-w64 32 bits, exécute les mêmes programmes BooleOS que sous Linux, shell, tubes, `fork()` et selftest compris. Un gestionnaire d'exceptions vectorisé intercepte `int 0x80` ; chaque processus BooleOS est un nouveau `balun.exe` que son parent remplit avant qu'il s'exécute, puisque Windows n'a pas de `fork()`.
- Une fenêtre pour les programmes qui dessinent : `balun-gui` (SDL2, `make gui`) affiche un framebuffer 1024x768x32, et `fb_info`, `fb_take` et `fb_blit` fonctionnent comme sur BooleOS. Les touches et la souris dans la fenêtre deviennent des événements d'entrée BooleOS pour le programme qui possède l'écran. Raster tourne. `--gui auto|on|off` ; sans l'assistant ou sans affichage, Balun reste en mode texte et les appels fb renvoient -ENODEV. Sous Linux, la fenêtre va d'abord vers Wayland, et vers X11 à défaut ; `SDL_VIDEODRIVER` choisit toujours.
- Tests : Raster sous Balun avec le pilote vidéo factice de SDL, vérifié à partir d'images de la fenêtre (`tests/raster_check.py`), et le selftest avec une fenêtre. Sous Linux, le même test tourne sur Xvfb et sur un weston sans écran (Wayland d'abord, X11 à défaut, le `SDL_VIDEODRIVER` de la personne l'emporte). La CI exécute aussi tous les tests sous Windows, contre BooleOS `stable` et `nightly`, et compile `balun-gui` sur les deux hôtes.

- `seek` (45), comme dans BooleOS 0.31 : déplace la position d'un fichier du ramfs ou du disque depuis le début, la position courante ou la fin ; -ESPIPE pour un tube ou l'écran, -EINVAL au-delà de la fin ou avant le début.

### Modifié
- ABI 0.31. Suit BooleOS 0.30 : une faute CPU dans n'importe quel programme sauf le premier affiche la ligne `[FAULT] stopped` de BooleOS et ne termine que ce programme (vérification 44 du selftest).
- Suit BooleOS 0.31 : un programme démarre avec `argc`, `argv` et un `envp` vide sur sa pile (l'argument découpé aux espaces et aux tabulations), les registres généraux à zéro, seul IF positionné dans EFLAGS, l'unité x87 comme après `fninit` et MXCSR à 0x1F80. `getarg` renvoie l'argument propre à chaque processus, et non le dernier qu'un programme quelconque a passé à `exec`. La ligne `[EXEC] spawned` montre ce premier esp.
- Une écriture dans un fichier du disque déplace la taille que `seek` voit depuis la fin.
- Les programmes invités compilés avec le gcc de l'hôte utilisent `-fno-omit-frame-pointer` : GCC 13 range le résultat de `__builtin_ia32_readeflags_u32` au mauvais emplacement de la pile quand il l'adresse depuis esp (la vérification 47 du selftest lisait 0 au lieu des drapeaux de départ).
- Tant qu'un programme possède l'écran, ce qu'il écrit dans la console ne va que dans le journal série, comme sur BooleOS.

<!-- entry-sha256: 587a5371c31d5c27 -->
## [0.2.0] - BooleOS 0.29

Testé avec BooleOS 0.29.0 (stable) : selftest 42/42.

### Ajouté
- `clock` (43) : l'horloge monotone en nanosecondes, à partir des mêmes tics de 10 ms que `uptime` ; l'horloge temps réel renvoie -ENODEV.
- `icmp_echo` (44) : vérifie ses arguments comme BooleOS et renvoie -ENODEV, puisque Balun n'a pas de carte réseau.
- Tests : les programmes de compatibilité binaire de BooleOS (`tools/compat`, compilés pour 0.27, 0.28 et 0.29) et `abicheck` s'exécutent comme cas de test.
- `tools/check-abi.sh` compare aussi les codes d'erreur avec `kernel/nos_errno.h`.
- CONTRIBUTING.md : chaque release de Balun suit la dernière release stable de BooleOS, avec les étapes pour mettre Balun à jour quand une nouvelle sort.

### Modifié
- ABI 0.29. Les appels qui échouent renvoient les codes d'erreur négatifs que renvoie BooleOS 0.29 (`-ENOENT`, `-EBADF`, `-EFAULT`, `-EINVAL`, ...) au lieu de -1 ; un numéro d'appel inconnu et `--lenient` renvoient -ENOSYS.
- `setcolor` et `set_raw_mode` rejettent les arguments hors limites avec -EINVAL, comme le fait BooleOS 0.29.
- Les programmes invités sont liés avec `-lgcc`, comme BooleOS 0.29 les lie.

<!-- entry-sha256: 33db42a209403b78 -->
## [0.1.1] - selftest de BooleOS 41/41

Testé avec BooleOS 0.28.0 (stable).

### Ajouté
- `pageref` : Balun tient les compteurs de copie à l'écriture que tient BooleOS. Après `fork()`, chaque page invitée est partagée et protégée en écriture ; la première écriture (par le programme ou par un appel tel que `read` ou `getcwd`) donne à celui qui écrit sa propre copie. `src/core/pages.c`.
- PCI : `pci_list` (le `lspci` du shell) et `pci_find` montrent le bus de la machine `pc` par défaut de QEMU, celle sur laquelle BooleOS est testé, sans la carte réseau.
- `--deny NUM` : traite un appel système comme non pris en charge, pour voir si un programme en a besoin.
- Tests : `cowcall` (appels qui écrivent dans une page partagée), `pci`, `pageref` ; le cas selftest exige maintenant que chaque vérification réussisse, sans `--lenient`.

### Modifié
- La CI tourne deux fois : contre BooleOS `stable` (doit réussir ; les releases en viennent) et contre BooleOS `nightly` (un avertissement précoce qui ne bloque jamais).

### Corrigé
- `pci_find` renvoyait -1, que les programmes lisaient comme « trouvé ».

<!-- entry-sha256: 301d030a592aff46 -->
## [0.1.0] - première version

Les programmes de BooleOS 0.28 sous Linux : le chargeur ELF, les appels système, le ramfs, un répertoire en guise de disque FAT16, la console dans un terminal, fork, exec et les tubes. Testé avec BooleOS 0.28.0-nightly.
