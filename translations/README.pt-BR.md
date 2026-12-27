<!-- translation-source-sha256: 881cc511d9d8aab7 -->
# Balun

[English](../README.md) | **Português** | [Español](README.es.md) | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | [Français](README.fr.md)

O Balun roda programas do BooleOS no Linux e no Windows. Ele carrega um
programa ELF i686 do BooleOS num processo comum do sistema hospedeiro e
responde ele mesmo as chamadas de sistema (`int 0x80`), então um programa
compilado pro BooleOS roda num terminal sem máquina virtual. Programas que
desenham, como o Raster, ganham uma janela.

Um balun é o transformador que liga uma linha balanceada a uma desbalanceada.
O irmão gêmeo dele no sentido contrário, o Rectifier (programas do Linux no
BooleOS), está planejado pra depois do BooleOS 1.0.

## Status

O Balun 0.7.0 implementa todas as chamadas de sistema da ABI 1.0 do BooleOS e
é testado contra o BooleOS 1.0.0-rc.1, no Linux e no Windows. Os programas em
modo texto funcionam: `hello`, `init`, `cat`, `forktest` e o shell (`ls`,
`cd`, `mkdir`, `mv`, `cat`, `run`, `ps`, `lspci`, pipes, programas em segundo
plano). O Raster, o desktop do BooleOS, também funciona, numa janela com
teclado e mouse. O selftest do BooleOS passa em todas as 52 checagens que roda, e
o programa de compatibilidade binária que o BooleOS guarda em `tools/compat`
pra 1.0 também passa. Uma falha num programa que não seja o primeiro encerra
só aquele programa. Os arquivos têm nomes longos, como no BooleOS 1.0. As
chamadas de disco do instalador enxergam o disco do Balun como um disco ATA
FAT16 de 32 MB com o volume sempre montado, então o acesso direto a setores e
a formatação são recusados, como o BooleOS recusa num disco montado, e o
`install` avisa isso; o Balun nunca escreve setores diretamente.

| ABI do BooleOS | Balun         | Testado contra |
|----------------|---------------|----------------|
| 0.28           | 0.1.0 a 0.1.1 | BooleOS 0.28.0 |
| 0.29           | 0.2.0         | BooleOS 0.29.0 |
| 0.31           | 0.3.0         | BooleOS 0.31.0, Linux e Windows |
| 0.32           | 0.4.0 a 0.5.2 | BooleOS 0.32.0 e 0.33.0, Linux e Windows |
| 0.34           | 0.6.0         | BooleOS 0.34.0, Linux e Windows |
| 1.0            | 0.7.0         | BooleOS 1.0.0-rc.1, Linux e Windows |

Cada versão do Balun mira a última versão do BooleOS (a branch `stable` do
BooleOS). A cada nova versão estável do BooleOS, o CI do Balun roda contra
ela, e uma versão nova do Balun só sai quando aquela versão do BooleOS traz
algo que o Balun precisa suportar (uma ABI nova, chamadas de sistema novas ou
alteradas). A `nightly` do BooleOS é só observada, como aviso do que a
próxima versão vai mudar. Os passos estão no
[CONTRIBUTING.md](../CONTRIBUTING.md).

Todo programa do BooleOS carrega uma nota de ABI. `balun --info PROGRAM`
mostra pra qual ABI um programa foi compilado. Um programa compilado pra uma
ABI mais nova que a do Balun é recusado (código de saída 126), e um compilado
antes do BooleOS 1.0 também, como o próprio BooleOS recusa: recompile o
programa, ou use o Balun 0.6.0 com o BooleOS 0.34. Uma versão do Balun que
faz par com uma versão candidata do BooleOS é um pre-release no GitHub, e os
gerenciadores de pacotes ficam na versão anterior a ela.

## Instalação

Cada versão tem arquivos prontos na
[página de releases no GitHub](https://github.com/BooleSystems/balun/releases):
os binários pra Linux, um `.deb` (Debian 12 ou mais novo, Ubuntu 24.04 ou mais
novo), um `.rpm` (Fedora), um `.pkg.tar.zst` (Arch) e os arquivos pra Windows.
No Arch, baixe o `.pkg.tar.zst` e instale com
`sudo pacman -U balun-X.Y.Z-1-x86_64.pkg.tar.zst` (até os pacotes do AUR
estarem no ar, pra pegar uma versão nova é preciso baixar o arquivo novo).

No Windows, o [Scoop](https://scoop.sh) instala e atualiza:

```
scoop bucket add balun https://github.com/BooleSystems/balun
scoop install balun/balun
```

`scoop update balun` pega uma versão nova.

No Fedora, pelo [COPR](https://copr.fedorainfracloud.org/coprs/shannondev/balun/)
(quando a primeira build dele terminar); `dnf upgrade` pega as versões novas:

```
sudo dnf copr enable shannondev/balun
sudo dnf install balun
```

Os pacotes pra Arch (AUR), Debian, Ubuntu e openSUSE (OBS) e winget estão
preparados em [packaging/](../packaging/README.md) e chegam assim que forem
publicados.

No Linux, `balun` e `balun-gui` têm que ficar no mesmo diretório (o balun
procura o programa da janela ao lado dele mesmo); todos os pacotes fazem isso.

## No menu de aplicativos

Os pacotes (`.deb`, `.rpm`, Arch, e `make install` com `make apps`) também
instalam os programas da versão do BooleOS que faz par com o Balun, e colocam
três deles no menu de aplicativos, junto com os seus outros apps: **Raster
(BooleOS)**, o desktop, numa janela, e **BooleOS Shell** e **BooleOS Edit**,
num terminal. Por trás deles está o `balun-app NAME`, que roda qualquer um
desses programas (`raster`, `shell`, `edit`, `cat`, ...) a partir de
`/usr/share/balun/booleos/ramfs.img`, com o disco padrão do Balun,
`~/BooleOS` (veja "O disco" abaixo).

No Windows, o Scoop coloca os mesmos três no menu Iniciar (Scoop Apps), e o
`balun-app NAME` funciona num terminal; o disco é `%USERPROFILE%\BooleOS`.

A partir de um checkout do código-fonte:

```
tools/fetch-booleos.sh booleos-src      # a versão do BooleOS que faz par
make && make gui && make apps BOOLEOS=booleos-src
sudo make install PREFIX=/usr
```

## Teste o Raster

Cada versão também tem o `balun-guests-A.B.C.zip`: os programas da versão do
BooleOS contra a qual o Balun foi testado (o Raster, o shell, `edit`, `cat` e
os outros) com a imagem ramfs com que eles dão boot, então não precisa
compilar nada. Extraia o zip e, no diretório dele:

```
balun --ramfs ramfs.img raster.bapp
```

O Raster, o desktop do BooleOS, abre numa janela. O shell é
`balun --ramfs ramfs.img shell.bapp`; o que ele salva vai pra `~/BooleOS`
(a partir da 0.5.0; veja "O disco").
Com um pacote instalado (a partir da 0.5.0), eles ficam no menu de
aplicativos: veja "No menu de aplicativos".

## Como compilar

No Linux, o Balun é um programa x86 de 32 bits estático e não PIE. Num sistema
Debian ou Ubuntu de 64 bits:

```
sudo apt-get install gcc-multilib
make
```

No Windows, compile num shell MINGW32 do MSYS2 (ou faça a compilação cruzada
no Linux com `make HOST=windows CC=i686-w64-mingw32-gcc`):

```
pacman -S make python mingw-w64-i686-gcc
make HOST=windows
```

A janela dos programas que desenham é um segundo programa, o `balun-gui`,
feito com SDL2. Ele fica ao lado do `balun`; sem ele, o Balun só roda
programas em modo texto.

No Linux:

```
sudo apt-get install libsdl2-dev pkg-config
make gui
sudo make install        # os dois em /usr/local/bin (PREFIX=... pra mudar)
```

No Windows, o `balun-gui.exe` é um programa de 64 bits (ele só compartilha
campos simples de 32 bits com o `balun.exe`, e o MSYS2 tem o SDL2 pra Windows
de 64 bits):

```
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2 mingw-w64-x86_64-pkgconf
PATH=/mingw64/bin:$PATH make gui HOST=windows
```

Pra compilar os programas de usuário do BooleOS e rodar os testes, aponte
`BOOLEOS` pra um checkout do BooleOS (a branch `stable` dele, a última
versão):

```
make guests BOOLEOS=../BooleOS
make test
```

O `make guests` compila os programas de `user/` do BooleOS fora da árvore
dele, em `build/guests`, com o `i686-elf-gcc` quando está instalado e com o
gcc do sistema hospedeiro quando não está; nada muda na árvore do BooleOS.
`tools/check-abi.sh ../BooleOS` compara com o BooleOS a cópia que o Balun tem
dos números das chamadas de sistema e da versão da ABI. No Windows,
`make test HOST=windows` roda os mesmos testes; o CI compila os programas do
BooleOS uma vez, no Linux, e entrega eles pro job do Windows. O CI
(`.github/workflows/test.yml`) faz tudo isso a cada push e uma vez por dia,
no Linux e no Windows, duas vezes em cada um:

- contra a `stable` do BooleOS: este job tem que passar, e uma versão do Balun
  só é lançada quando ele passa;
- contra a `nightly` do BooleOS: um aviso antecipado. Ele pode falhar enquanto
  o BooleOS trabalha numa ABI nova (uma chamada de sistema nova, uma versão
  nova da ABI) e nunca bloqueia uma versão do Balun; ele diz o que a próxima
  versão do Balun vai ter que acrescentar.

## Como usar

```
balun [options] PROGRAM [ARG...]
balun --info PROGRAM
```

`PROGRAM` é um arquivo deste computador, ou um nome do BooleOS procurado do
jeito que o BooleOS procura: primeiro no ramfs, depois no disco. As palavras
depois dele viram a string única de argumentos que o programa lê com
`nos_getarg()`.

| Opção | O que faz |
|-------|-----------|
| `--disk DIR` | um diretório que faz o papel do disco FAT16 (nomes longos, sem diferenciar maiúsculas de minúsculas) |
| `--temp-disk` | um disco novo e vazio, apagado quando a sessão termina |
| `--no-disk` | nenhum disco |
| `--ramfs PATH` | o ramfs: um `ramfs.img` (como o BooleOS gera) ou um diretório de arquivos |
| `--timeout SECS` | encerra a sessão depois de SECS segundos |
| `--lenient` | uma chamada sem suporte retorna -ENOSYS (-38) em vez de parar o programa |
| `--gui MODE` | `auto`, `on` ou `off`: uma janela pros programas que desenham (veja abaixo) |
| `--deny NUM` | trata a chamada de sistema NUM como sem suporte, pra ver se um programa precisa dela (pode ser repetida) |
| `--ansi`, `--no-ansi` | cores e movimentos do cursor (padrão: ligado quando stdout é um terminal) |
| `--echo`, `--no-echo` | mostra o que o programa lê (padrão: ligado quando stdin é um terminal) |
| `-v`, `--verbose` | o log serial do BooleOS em stderr |
| `--version` | a versão e a ABI do Balun |

### O disco

Sem `--disk`, o disco é a pasta `BooleOS` na sua pasta pessoal (`~/BooleOS`,
no Windows `%USERPROFILE%\BooleOS`), ou a pasta em `BALUN_DISK`. O Balun cria
ela na primeira vez, com um `README.TXT` dizendo o que ela é, e mostra numa
linha a pasta que está usando. É uma pasta separada, e não a sua pasta pessoal
em si, porque programas do BooleOS criam e apagam arquivos no disco (o
selftest faz isso). Os arquivos que você copia pra lá aparecem no BooleOS se
um disco FAT puder guardar o nome deles (ASCII imprimível, nenhum destes
`\ / : * ? " < > |`, sem terminar em ponto ou espaço; maiúsculas e minúsculas
não fazem diferença); os arquivos que um programa salva ficam pra próxima
execução. O `--temp-disk` dá um disco descartável no lugar dela, e o
`--no-disk` nenhum, como numa máquina sem disco.

O shell:

```
balun --ramfs build/guests/ramfs.img build/guests/shell.bapp
```

Ctrl+C chega ao programa como no BooleOS; Ctrl+\ encerra a sessão.

O Raster, numa janela:

```
balun --ramfs build/guests/ramfs.img build/guests/raster.bapp
```

Com `--gui auto` (o padrão), o Balun inicia o `balun-gui` quando ele está ao
lado do `balun` e existe uma tela (no Linux, `DISPLAY` ou `WAYLAND_DISPLAY`).
No Linux a janela vai pro Wayland quando há uma sessão Wayland (GNOME, KDE,
COSMIC, sway...) e pro X11 caso contrário, em vez do padrão do próprio SDL,
que é X11 via XWayland; defina `SDL_VIDEODRIVER` (por exemplo `x11`) pra
escolher você mesmo. `balun-gui --video-drivers` lista os drivers que o SDL
dele tem, e `-v` mostra qual a janela usou.
A janela é uma tela do BooleOS de 1024x768: ela abre quando um programa assume
a tela (`fb_take`) e se esconde quando o programa solta a tela ou termina.
Enquanto ela está aberta, o programa recebe as teclas e o mouse da janela, e a
saída de texto dele vai pro log serial (`-v`), como no BooleOS. Fechar a
janela envia Esc. Com `--gui off`, ou sem o programa da janela ou sem uma
tela, o Balun é uma máquina BooleOS em modo texto: `fb_info` retorna -ENODEV e
o Raster diz que a tela está em modo texto. `--gui on` falha se a janela não
puder ser aberta.

Códigos de saída: o código de saída do primeiro programa, ou

| Código | Significado |
|--------|-------------|
| 124 | o tempo do `--timeout` acabou |
| 125 | o programa fez uma chamada de sistema que o Balun não suporta, ou uma passada pro `--deny` (a mensagem diz o número da chamada). Hoje o Balun suporta todas as chamadas da ABI dele, então isso vem de um programa mais novo ou do `--deny` |
| 126 | o programa não pôde ser carregado (ELF inválido, ABI mais nova) |
| 127 | o programa não foi encontrado |
| 128+N | o programa falhou (139 pra uma falta de página) |
| 130 | Ctrl+\ |

Quando o primeiro programa termina, tudo que ele deixou rodando (um `run` em
segundo plano, um filho criado com fork) tem 2 segundos pra terminar e depois
é parado.

## Diferenças em relação ao BooleOS

- O `pageref` responde o que o BooleOS responderia: o Balun conta, pra cada
  página do programa convidado, quantos processos compartilham ela depois do
  `fork()`, e a primeira escrita numa página compartilhada dá a quem escreveu
  uma cópia própria (quem copia é o Linux). Uma diferença: um `read` pra
  dentro de um buffer dá a quem lê uma cópia própria do buffer inteiro de uma
  vez, enquanto o BooleOS copia só as páginas em que escreve.
- O PCI mostra o barramento da máquina em que o BooleOS é testado (a máquina
  `pc` padrão do QEMU: host bridge 440FX, ISA e IDE PIIX3, ACPI PIIX4, VGA),
  sem a placa de rede e sem BARs. Os dispositivos são só nomes: não dá pra
  fazer nada com eles.
- Não tem dispositivos USB nem de rede. Sem placa de rede, `icmp_echo`
  retorna -ENODEV e `ping` -1, como numa máquina com BooleOS sem placa.
- O framebuffer é sempre 1024x768 em 32 bits. A janela abre nesse tamanho,
  ou menor quando a tela não tem espaço, e sempre mantém o formato 4:3:
  depois de redimensionada ela volta a esse formato, então a imagem ocupa a
  janela toda, sem barras pretas (uma janela maximizada ou em tela cheia
  ainda pode ter barras). O mouse é o ponteiro da janela: os movimentos
  chegam ao programa como movimentos relativos, e cada vez que um programa
  assume a tela o Balun primeiro leva o ponteiro dele pro canto superior
  esquerdo e depois pra onde o ponteiro da janela está. Em cima da janela só
  aparece o ponteiro do próprio programa (o Raster desenha um): o cursor do
  sistema hospedeiro fica escondido ali.
- Uma falha no primeiro programa encerra a sessão (no BooleOS, ele é o shell
  do boot); uma falha em qualquer outro programa imprime a linha `[FAULT]
  stopped` do BooleOS e encerra só aquele programa.
- `clock(MONOTONIC)` conta desde o início da sessão do Balun em ticks de
  10 ms, como o `uptime`; `clock(REALTIME)` retorna -ENODEV, como no BooleOS
  0.29.
- Chamadas que falham retornam os mesmos códigos de erro negativos que o
  BooleOS retorna (`-ENOENT`, `-EBADF`, `-EFAULT`, ...;
  `kernel/nos_errno.h`), e um número de chamada desconhecido retorna -ENOSYS.
- O `meminfo` e as colunas RUNS e ESP do `ps` são aproximações: os números
  que o BooleOS tira do próprio gerenciador de memória e do escalonador não
  existem no Linux.
- Os programas rodam tão rápido quanto o sistema hospedeiro deixa, então tudo
  que fica em loop esperando um timer (`spintest`) roda muito mais rápido que
  no QEMU.

## Como o Balun é construído

O código tem duas partes, pra que um segundo sistema hospedeiro possa ser
acrescentado sem mexer no lado do BooleOS:

```
src/core/         o BooleOS em si, igual em todos os hospedeiros
  abi.h           números das chamadas de sistema, limites, a nota de ABI
  elf.c           checagem de um programa como o kernel do BooleOS faz
  guest.c         memória, início e fim de um programa
  pages.c         contagem do copy-on-write, pro pageref
  sys.c           as chamadas de sistema e o que cada uma faz no BooleOS
  fs.c            o ramfs e as regras do FAT16 (nomes longos, arquivos em uso)
  console.c       o console VGA e o teclado num terminal
  gui.c           o framebuffer e os eventos de entrada da janela
  proc.c          a tabela de processos que todo processo convidado compartilha
  main.c          o comando balun
src/host.h        o que o core precisa do hospedeiro, e nada mais
src/host/linux/   o hospedeiro Linux
  cpu.c           captura do int 0x80 (seccomp, SIGSYS), falhas, início do código convidado
  system.c        memória em endereços fixos, processos, o supervisor da sessão, tempo
  files.c         arquivos, diretórios e pipes
  terminal.c      entrada crua do terminal, stdout e stderr
  gui.c           início do balun-gui
src/host/windows/ o hospedeiro Windows, os mesmos arquivos
src/gui/          balun-gui, a janela (SDL2), o mesmo código nos dois hospedeiros
```

`src/core` inclui só headers padrão de C e o `host.h`; ele é compilado com
`-std=c11` e sem definições POSIX, então uma chamada do Linux que escape pra
dentro dele quebra a build. `make HOST=<name>` escolhe o diretório
`src/host/<name>`.

No Linux, cada processo do BooleOS é um processo do Linux. O programa
convidado é mapeado nos endereços reais dele (a partir de 0x00800000), e um
filtro seccomp transforma toda chamada de sistema feita abaixo de 0x08000000
num SIGSYS, que o Balun trata na própria pilha e passa pro `core_syscall()`.
O `fork()` do BooleOS é um `fork()` do Linux; o `exec()` inicia um processo
novo que carrega o programa novo.

No Windows, `int 0x80` em modo usuário é uma violação de acesso, que um
vectored exception handler captura e passa pro `core_syscall()`. O Windows não
tem `fork()`, então cada processo do BooleOS é um `balun.exe` novo, iniciado
suspenso e preenchido pelo pai antes de rodar: a memória do convidado, as
variáveis globais do próprio Balun (em seções só delas), o heap dele (uma
arena num endereço fixo) e os mapeamentos compartilhados, tudo nos mesmos
endereços, já que o `balun.exe` é linkado numa base fixa, sem ASLR. Arquivos e
pipes são handles herdáveis, e um job object reúne os processos da sessão.
`src/host/windows/win.h` tem os detalhes.

A janela é um programa separado pra que o próprio `balun` fique livre do SDL e
das bibliotecas gráficas do sistema hospedeiro. `balun` e `balun-gui`
compartilham um bloco de memória (`src/core/gui.h`): os pixels, o dono da tela
e um anel de eventos de entrada. Todo processo convidado mapeia esse bloco,
então o `fb_blit` copia direto pra ele e o `balun-gui` mostra o quadro novo.

## Licença

O Balun é software livre sob a GNU General Public License, versão 3 ou (à sua
escolha) qualquer versão posterior (`GPL-3.0-or-later`); o texto completo está
em [LICENSE](../LICENSE). Todo arquivo de código começa com a linha SPDX dele.

Copyright (c) 2026 TheShannonDev. Partes do Balun seguem o código do kernel do
BooleOS (comportamento das chamadas de sistema, checagens de ELF e da nota de
ABI, regras de nomes do FAT16) e mantêm o copyright do BooleOS.
