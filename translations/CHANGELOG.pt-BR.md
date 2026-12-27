<!-- entry-sha256: 4bf8b81ff9c03021 -->
# Registro de mudanças

<!-- entry-sha256: 6a49ab87c6ffe16a -->
## [Unreleased]

### Adicionado

- `README.md` e `CHANGELOG.md` em português, espanhol, chinês simplificado,
  hindi e francês, em `translations/`.

<!-- entry-sha256: 5b4899514f26b5bb -->
## [0.7.0] - a ABI 1.0 do BooleOS

Para o BooleOS 1.0.0-rc.1, o primeiro candidato a lançamento. **Programas
compilados para o BooleOS antes da 1.0 não rodam mais**, igual no próprio
BooleOS: recompile, ou continue no Balun 0.6.0.

### Adicionado

- A ABI 1.0 do BooleOS: `wait_status()` (52), `stat()` (53), `dir_read()`
  (54), `spawn()` (55), `sysinfo()` (56) e `rename()` (57).
  `wait_status()` com `NOS_WAIT_CTRL_C` encerra o programa no Ctrl+C quando
  o Balun roda em um terminal.
- Nomes longos de arquivo: de 1 a 255 caracteres ASCII imprimíveis, guardados
  como foram escritos e comparados sem diferenciar maiúsculas, no lugar dos
  nomes 8.3 em maiúsculas. Os apelidos 8.3 dos nomes longos não existem no
  disco do Balun.
- A nota de ABI em chave/valor, com o que um programa exige (uma tela, SSE2), e
  pastas de aplicativo (`NAME.APP/I686.BAPP`).
- `SECURITY.md`: como relatar uma vulnerabilidade em particular.

### Alterado

- Um programa sem a nota, ou compilado para uma ABI anterior à 1.0, é recusado
  (código de saída 126).
- Como no BooleOS 1.0: `uptime()` (6) e `ping()` (37) saíram; strings e
  argumentos vão até 255 bytes e nunca são cortados (`-ENAMETOOLONG`,
  `-E2BIG`); `getarg()` responde `-ERANGE` para um buffer pequeno; uma escrita
  em um pipe que ninguém lê dá `-EPIPE`; `gotoxy()` fora da tela e `pci_find()`
  acima de 0xFFFF dão `-EINVAL`.
- Os programas do BooleOS agora são `NAME.bapp`.
- Os branches seguem a divisão do BooleOS: `nightly` -> `current` -> `stable`.
- A tabela de status em `README.md` tem uma linha por ABI do BooleOS.

### Testado

- Testado contra o BooleOS 1.0.0-rc.1, no Linux e no Windows: selftest 52/52,
  o programa de compatibilidade da 1.0 e um programa da 0.34 recusado. Os
  programas que o Balun instala são os do 1.0.0-rc.1.

<!-- entry-sha256: 5625adf86cbe9124 -->
## [0.6.0] - a ABI 0.34 do BooleOS

### Adicionado

- A ABI 0.34 do BooleOS: `mem_reserve()` (50), um bloco de memória zerada
  por programa em 0x10000000, de até 64 MB, mantido por um filho de `fork()` e
  liberado depois de `exec()`; e `sleep()` (51), pelo menos os milissegundos
  pedidos (0 cede a CPU). `pageref()` nesse bloco responde 1.

### Alterado

- No Windows, `balun.exe` é linkado em 0x20000000 em vez de 0x10000000, para
  que o bloco do `mem_reserve()` tenha o endereço livre; todo processo
  convidado também reserva essa janela, e o `fork()` a copia.

### Corrigido

- A seção de status e a tabela de versões do README paravam na 0.4.0; agora
  vão até a 0.5.2.

### Testado

- Testado contra o BooleOS 0.34.0, no Linux e no Windows: selftest 50/50 e
  os programas de compatibilidade da 0.27 à 0.34. Os programas que o Balun
  instala são os da 0.34.0.

<!-- entry-sha256: a1b45d77787958c8 -->
## [0.5.2] - o nome do programa na janela

### Alterado

- O título da janela é o programa que está com a tela (Raster, Edit,
  ...), não "BooleOS (Balun)", e acompanha quando outro programa assume
  a tela.
- O app id da janela (Wayland) e o WM_CLASS (X11) são balun-PROGRAM, então
  a barra de tarefas ou o dock mostra a entrada do próprio programa, com nome
  e ícone, em vez de balun-gui. As entradas de desktop declaram
  StartupWMClass para combinar.

### Corrigido

- No Windows, balun-app.cmd (os atalhos do menu Iniciar do Scoop) ainda
  passava um --disk vazio, então Raster, o shell e o edit paravam com
  "--disk : not a directory" na 0.5.0 e na 0.5.1. Agora usam o disco padrão,
  %USERPROFILE%\BooleOS, e o CI do Windows roda o lançador do jeito que o
  zip o organiza.

### Testado

- Testado contra o BooleOS 0.33.0 (o commit de fechamento, antes da tag): a
  mesma ABI (0.32) e os mesmos programas de usuário da 0.32.0, então nada
  novo para suportar; selftest 48/48. Os programas que o Balun instala
  continuam os da 0.32.0.

<!-- entry-sha256: f1c447cd5f53e96e -->
## [0.5.1] - o cursor do host escondido sobre a janela

### Corrigido
- Sobre a janela do Balun aparece só o ponteiro do próprio Raster: o balun-gui
  esconde o cursor do mouse do host enquanto ele está sobre a janela (o SDL o
  esconde só ali, no X11, no Wayland e no Windows), onde antes apareciam os
  dois cursores. Os casos de teste `window_*` verificam isso (novo passo de
  teste `cursor:`).
- O job do Arch no workflow de release instala o que o PKGBUILD lista
  (`depends`, `makedepends`), e a checagem de empacotamento também, então os
  dois não podem se desencontrar: a primeira execução do release da 0.5.0
  parou no `hicolor-icon-theme` que faltava, e que só a checagem de
  empacotamento instalava.

<!-- entry-sha256: 3cc4d1d2dee23e29 -->
## [0.5.0] - menu de aplicativos, janela 4:3, disco padrão

Testado contra o BooleOS 0.32.0 (stable), no Linux e no Windows: selftest
48/48 nos dois.

### Adicionado
- Um disco padrão. Sem `--disk`, o Balun usa a pasta `BooleOS` na pasta do
  usuário (`~/BooleOS`, `%USERPROFILE%\BooleOS`) ou `BALUN_DISK`, cria a pasta
  com um `README.TXT` quando ela não existe e mostra o caminho em uma linha,
  então o selftest, o shell e o edit funcionam sem opções. `--temp-disk` é um
  disco descartável apagado no fim, `--no-disk` é o comportamento antigo.
  `balun-app` usa o disco padrão (usava `~/.local/share/balun/disk`). Testes:
  `default_disk`, `balun_disk_env`, `temp_disk`, `no_disk`.
- Cada release ganha `balun-guests-A.B.C.zip`, os programas do release do
  BooleOS contra o qual o Balun foi testado (Raster, o shell e os outros) com
  o `ramfs.img` deles, compilados a partir daquela tag do BooleOS
  (`tools/guests-pack.sh`), para dar para testar o Raster sem toolchain.
  README: "Try Raster".
- Programas do BooleOS no menu de aplicativos: os pacotes `.deb`, `.rpm` e do
  Arch, e o `make install` depois do novo `make apps`, instalam os programas
  do release do BooleOS que acompanha o Balun (`tools/booleos-release.sh`, a
  partir da ABI) e entradas de desktop com ícones para Raster, shell e edit
  (`desktop/`). `balun-app NAME` roda cada um, com o disco padrão,
  `~/BooleOS`. No Windows o zip os leva em `booleos\` com `balun-app.cmd`, e
  o Scoop adiciona atalhos no menu Iniciar.
  `tests/desktop.sh` (no CI) valida as entradas e as executa; os jobs de
  pacote conferem depois de instalar.
- `tools/packaging.py booleos`, e o `check` agora também confere o release do
  BooleOS no spec do RPM e nos PKGBUILDs.

### Alterado

- A janela mantém o formato 4:3 do framebuffer, então não há faixas pretas ao
  lado da imagem: ela abre em 1024x768, ou no maior tamanho 4:3 que cabe em
  uma tela menor, e volta ao 4:3 depois de redimensionar, a menos que esteja
  maximizada ou em tela cheia. Os novos passos de teste `size:` e `winsize:` e
  os casos `window_*` verificam isso com o driver dummy do SDL, no X11 (também
  em uma tela de 1280x720) e no Wayland.
- O manifesto do Scoop instala o zip do Windows, a partir de
  `packaging/scoop/balun.json` (gravado em `bucket/` junto com o release).
- A versão é 0.5.0.

### Alterado

- `CONTRIBUTING.md`: um release move as entradas de `[Unreleased]` para baixo
  do título da sua versão.

<!-- entry-sha256: 7ef3be1799a3f64f -->
## [0.4.0] - BooleOS 0.32, pacotes

Testado contra o BooleOS 0.32.0 (stable), no Linux e no Windows: selftest
48/48 nos dois.

### Adicionado

- ABI 0.32, as chamadas do instalador do BooleOS 0.32: `disk_info` (46),
  `disk_io` (47), `disk_format` (48) e `boot_image` (49), com as verificações
  do kernel na ordem do kernel. O disco aparece como o disco ATA FAT16 de 32 MB
  com que o BooleOS é testado, com o volume sempre montado: leituras e
  escritas cruas e formatação são recusadas com `EBUSY`, então o `install`
  para com a mensagem "in use" e nada nunca grava setores crus. Sem `--disk`
  não há disco (`ENODEV`). `boot_image` entrega a imagem do `--ramfs`, ou
  empacota um diretório `--ramfs` em uma, do jeito que o
  `tools/make_ramfs.py` faz. Novos casos de teste `install_mounted` e
  `boot_image_dir`.

- Pacotes: um spec de RPM para Fedora (compilado pelo COPR, `.copr/Makefile`)
  e openSUSE, `debian/` para Debian e Ubuntu, PKGBUILDs do AUR (`balun` a
  partir do código, `balun-bin` a partir dos binários do release), um bucket
  do Scoop neste repositório e manifestos do winget (`packaging/README.md`). O
  workflow `packaging` compila, instala e roda cada um no seu próprio sistema.
- O workflow de release: em cada release do GitHub ele adiciona os binários
  do Linux, um `.deb`, um `.rpm` e um zip do Windows, grava o sha256 dos
  arquivos nos manifestos e, com os segredos configurados, envia os pacotes
  para o COPR, o AUR, o OBS e o winget.
- `make install` (os dois programas em `$(PREFIX)/bin`) e
  `tools/packaging.py` (versão e hashes de cada pacote). O mantenedor é
  BooleSystems <theshannondev@gmail.com>.
- Cada release também ganha um pacote do Arch (`.pkg.tar.zst`, para
  `pacman -U`), compilado a partir da tag com o PKGBUILD de código. O workflow
  de release pode ser rodado à mão com `only_files` para adicionar arquivos
  que faltam em um release existente sem mexer nos manifestos.
- Os pacotes do Fedora vêm do projeto COPR `shannondev/balun`
  (`dnf copr enable shannondev/balun`); o workflow `copr` pede um build a ele
  à mão.

### Corrigido

- `balun-gui` compila com SDL anterior à 2.24 (o Ubuntu 22.04 tem a 2.0.20):
  tenta o Wayland e depois a escolha do próprio SDL via `SDL_VIDEODRIVER`.

### Alterado

- O manifesto do Scoop só passa para uma versão nova junto com o release
  (`tools/packaging.py hashes`), já que o Scoop instala direto do `stable`;
  `tools/packaging.py version` o deixa no último release.
- `CONTRIBUTING.md`: a cada release estável do BooleOS o CI do Balun roda
  contra ele, e uma nova versão do Balun só sai quando aquele release traz
  algo que o Balun precisa suportar (ABI nova, chamadas de sistema novas ou
  alteradas). Um resultado verde sem novidade significa nenhum release do
  Balun.

<!-- entry-sha256: f57c825f244d2f2e -->
## [0.3.0] - Windows, uma janela, BooleOS 0.31

Testado contra o BooleOS 0.31.0 (stable), no Linux e no Windows: selftest
47/47 nos dois.

### Adicionado
- Host Windows (`src/host/windows/`): `balun.exe`, um programa MinGW-w64 de 32
  bits, roda os mesmos programas do BooleOS que no Linux, incluindo shell,
  pipes, `fork()` e o selftest. Um vectored exception handler captura
  `int 0x80`; cada processo do BooleOS é um novo `balun.exe` que o pai
  preenche antes de rodar, já que o Windows não tem `fork()`.
- Uma janela para programas que desenham: `balun-gui` (SDL2, `make gui`)
  mostra um framebuffer de 1024x768x32, e `fb_info`, `fb_take` e `fb_blit`
  funcionam como no BooleOS. Teclas e mouse na janela viram eventos de entrada
  do BooleOS para o programa que é dono da tela. O Raster roda.
  `--gui auto|on|off`; sem o programa auxiliar ou sem display, o Balun fica em
  modo texto e as chamadas de fb retornam -ENODEV. No Linux a janela vai
  primeiro para o Wayland e, sem ele, para o X11; `SDL_VIDEODRIVER` ainda
  escolhe.
- Testes: Raster no Balun com o driver de vídeo dummy do SDL, conferido a
  partir de imagens da janela (`tests/raster_check.py`), e o selftest com uma
  janela. No Linux o mesmo teste roda no Xvfb e em um weston headless
  (Wayland primeiro, X11 sem ele, o `SDL_VIDEODRIVER` da pessoa vence). O CI
  roda todos os testes também no Windows, contra o BooleOS `stable` e
  `nightly`, e compila o `balun-gui` nos dois hosts.

- `seek` (45), como no BooleOS 0.31: move a posição de um arquivo do ramfs ou
  do disco a partir do início, da posição atual ou do fim; -ESPIPE para um
  pipe ou a tela, -EINVAL além do fim ou antes do início.

### Alterado
- ABI 0.31. Segue o BooleOS 0.30: uma falha de CPU em qualquer programa que
  não seja o primeiro imprime a linha `[FAULT] stopped` do BooleOS e encerra
  só aquele programa (check 44 do selftest).
- Segue o BooleOS 0.31: um programa começa com `argc`, `argv` e um `envp`
  vazio na pilha (o argumento dividido em espaços e tabs), os registradores de
  uso geral zerados, só IF ligado em EFLAGS, a unidade x87 como depois de
  `fninit` e MXCSR 0x1F80. `getarg` retorna o argumento de cada processo, não o
  último que algum programa passou para `exec`. A linha `[EXEC] spawned`
  mostra esse primeiro esp.
- Uma escrita em um arquivo de disco move o tamanho que o `seek` vê a partir
  do fim.
- Programas convidados compilados com o gcc do host usam
  `-fno-omit-frame-pointer`: o GCC 13 guarda o resultado de
  `__builtin_ia32_readeflags_u32` no slot de pilha errado quando o endereça a
  partir de esp (o check 47 do selftest lia 0 em vez das flags iniciais).
- Enquanto um programa é dono da tela, o que ele escreve no console vai só
  para o log serial, como no BooleOS.

<!-- entry-sha256: 587a5371c31d5c27 -->
## [0.2.0] - BooleOS 0.29

Testado contra o BooleOS 0.29.0 (stable): selftest 42/42.

### Adicionado
- `clock` (43): o relógio monotônico em nanossegundos, dos mesmos ticks de
  10 ms que o `uptime`; o relógio de tempo real retorna -ENODEV.
- `icmp_echo` (44): confere os argumentos como o BooleOS e retorna -ENODEV,
  já que o Balun não tem placa de rede.
- Testes: os programas de compatibilidade binária do BooleOS (`tools/compat`,
  compilados para 0.27, 0.28 e 0.29) e o `abicheck` rodam como casos de teste.
- `tools/check-abi.sh` também compara os códigos de erro com
  `kernel/nos_errno.h`.
- CONTRIBUTING.md: cada release do Balun segue o último release estável do
  BooleOS, e os passos para atualizar o Balun quando sai um novo.

### Alterado
- ABI 0.29. Chamadas que falham retornam os códigos de erro negativos que o
  BooleOS 0.29 retorna (`-ENOENT`, `-EBADF`, `-EFAULT`, `-EINVAL`, ...) em vez
  de -1; um número de chamada desconhecido e `--lenient` retornam -ENOSYS.
- `setcolor` e `set_raw_mode` rejeitam argumentos fora do intervalo com
  -EINVAL, como o BooleOS 0.29 faz.
- Os programas convidados são linkados com `-lgcc`, como o BooleOS 0.29 os
  linka.

<!-- entry-sha256: 33db42a209403b78 -->
## [0.1.1] - selftest do BooleOS 41/41

Testado contra o BooleOS 0.28.0 (stable).

### Adicionado
- `pageref`: o Balun mantém as contagens de copy-on-write que o BooleOS
  mantém. Depois de `fork()` cada página do convidado é compartilhada e
  protegida contra escrita; a primeira escrita (do programa ou de uma chamada
  como `read` ou `getcwd`) dá a quem escreve sua própria cópia.
  `src/core/pages.c`.
- PCI: `pci_list` (o `lspci` do shell) e `pci_find` mostram o barramento da
  máquina `pc` padrão do QEMU, aquela em que o BooleOS é testado, sem a placa
  de rede.
- `--deny NUM`: trata uma chamada de sistema como não suportada, para ver se
  um programa precisa dela.
- Testes: `cowcall` (chamadas que escrevem em uma página compartilhada),
  `pci`, `pageref`; o caso de selftest agora exige que todo check passe, sem
  `--lenient`.

### Alterado
- O CI roda duas vezes: contra o BooleOS `stable` (tem que passar; os releases
  saem dele) e contra o BooleOS `nightly` (um aviso antecipado que nunca
  bloqueia).

### Corrigido
- `pci_find` retornava -1, que os programas liam como "encontrado".

<!-- entry-sha256: 301d030a592aff46 -->
## [0.1.0] - primeira versão

Programas do BooleOS 0.28 no Linux: o carregador ELF, as chamadas de sistema,
o ramfs, um diretório como disco FAT16, o console em um terminal, fork, exec e
pipes. Testado contra o BooleOS 0.28.0-nightly.
