# OpenClaw-Vita

*[Read in English](README.md)*

Captain Claw (Monolith, 1997) per PS Vita, Windows, Linux e macOS. È un fork di [theheroGAC/OpenClaw-Vita](https://github.com/theheroGAC/OpenClaw-Vita), basato a sua volta su [pjasicek/OpenClaw](https://github.com/pjasicek/OpenClaw), che riscrive il gioco in C++.

<img src="docs/screenshots/1.png" width="32%" alt="">
<img src="docs/screenshots/2.png" width="32%" alt="">
<img src="docs/screenshots/3.png" width="32%" alt="">
<img src="docs/screenshots/4.png" width="32%" alt="">
<img src="docs/screenshots/5.png" width="32%" alt="">
<img src="docs/screenshots/6.png" width="32%" alt="">
<img src="docs/screenshots/7.png" width="32%" alt="">
<img src="docs/screenshots/8.png" width="32%" alt="">
<img src="docs/screenshots/9.png" width="32%" alt="">

**I dati del gioco non sono inclusi.** Servono `CLAW.REZ` (più `CLAW4.SF2` per la musica e `CLAW.FEC` per i filmati) presi dalla tua copia di Captain Claw.

> **Stato: beta.** Ci sono tutti i 14 livelli, ma il gioco non è ancora identico all'originale: vedi [Cosa è ancora diverso](#cosa-è-ancora-diverso). Dalla versione 0.3.2 il gioco **gira su una PS Vita vera** in tutti i 14 livelli: un giocatore automatico li ha attraversati da un capo all'altro a 60 immagini al secondo. Nessuno li ha ancora giocati tutti a mano sulla console. **La versione 0.3.1 e le precedenti non partono su una console vera**: si fermano su "Loading assets".

## Download

Tutti i file sono nelle [release](../../releases).

| Sistema | File | Provato su |
|---|---|---|
| PS Vita | `openclaw.vpk` e `data.zip` | una PS Vita vera (giocatore automatico in tutti i 14 livelli) e l'emulatore Vita3K |
| Windows 7, 10, 11 (64 bit) | `OpenClaw-0.3.2-windows-x64.zip` | Wine; la 0.3 anche su Windows 7 e 10 in macchina virtuale; non su 11 |
| Linux (PC a 64 bit) | `OpenClaw-0.3.2-linux-x64.tar.gz` | Debian 12, Ubuntu 22.04 e 24.04, Arch |
| macOS (Apple Silicon) | `OpenClaw-macos-arm64.dmg` | compilato da GitHub, non provato da noi su un Mac vero |

I pacchetti per Windows e Linux contengono già le librerie che servono. Non c'è una versione per Android o per Linux su ARM.

### Windows e Linux

1. Estrai il pacchetto in una cartella tua.
2. Copia lì dentro `CLAW.REZ`, `CLAW4.SF2` e `CLAW.FEC` dal disco del gioco (vedi la tabella più sotto).
3. Windows: apri `openclaw.exe`. Linux: avvia `./openclaw` da quella cartella.

Su macOS segui [MACOS.md](MACOS.md).

### Schermo intero

Premi **F11** oppure **Alt+Invio**, o fai doppio clic sulla finestra, su Windows, Linux e macOS, o usa il menu Options. La scelta viene salvata. L'immagine si ingrandisce senza deformarsi, con bande nere ai lati. Su PS Vita il gioco è sempre a schermo intero.

## Installazione su PS Vita

1. Scarica `openclaw.vpk` e `data.zip` dalle [release](../../releases) e installa il VPK con VitaShell.
2. Estrai `data.zip` in `ux0:data/`. Si crea la cartella `ux0:data/openclaw/`.
3. Copia dal disco del gioco in `ux0:data/openclaw/`:

| File sul disco | Nome da dare | A cosa serve |
|---|---|---|
| `DATA/CLAW.REZ` | `CLAW.REZ` | grafica, suoni, livelli (obbligatorio) |
| `MOVIES/claw.fec` | `CLAW.FEC` | filmati (facoltativo) |
| `MUSIC/CLAW4.SF2` | `CLAW4.SF2` | strumenti della musica: senza questo file la musica non si sente |

Se hai già una versione più vecchia, installa sempre il VPK **e** il nuovo `ASSETS.ZIP` di `data.zip`: con un `ASSETS.ZIP` vecchio il gioco si chiude durante il caricamento. Dalla 0.3.1 o precedenti sostituisci anche `config.xml`; tieni invece il tuo `SAVES.XML`, che contiene i tuoi progressi.

### Comandi

| Tasto | Azione |
|---|---|
| Croce direzionale | cammina, si arrampica, si abbassa |
| Croce | salta; conferma nei menu |
| Cerchio o R | spada |
| Quadrato | usa l'arma scelta |
| Triangolo | solleva / lancia |
| L | cambia arma |
| Start | pausa; conferma nei menu |
| Select | pausa; in gara apre la chat |

### Opzioni

Nei menu, su tutti i sistemi:

- **Opzioni, Lingua**: italiano, inglese, francese o spagnolo. La prima volta il gioco prende la lingua del sistema. Voci e filmati restano in inglese.
- **Opzioni, Schermo, Formato**: 16:9 riempie lo schermo e mostra più livello ai lati, 4:3 è l'inquadratura originale 640x480. La PS Vita parte in 16:9, i computer in 4:3. Si può cambiare anche dalla pausa.

In `config.xml` (su PS Vita `ux0:data/openclaw/config.xml`):

- `ShowFps`: mostra i fotogrammi al secondo.

## Cosa aggiunge questo fork

**Livelli e boss**
- Livelli 11, 12, 13 e 14 completati, fino al finale.
- Scontri con Aquatis, Red Tail e Omar.
- Le Rauxe, Katherine, Wolvington, Gabriel e Marrow seguono le regole originali: scelte, distanze, danni e schivate. Il pappagallo di Marrow lo porta dall'altra parte della fossa e il pavimento si apre e si chiude.
- Camaleonti, tigri, laser, terremoto, stalattiti, lava e geyser.
- Punti che fanno saltare i nemici da un piano all'altro. Seguono i dati originali; provati ai livelli 5 e 14.

**Nemici**
- I 13 tipi di nemici comuni si comportano come nel gioco originale: quando vedono Claw, quando attaccano, parano, schivano, rotolano, saltano indietro o lasciano perdere.
- Anche topi, topi cannonieri, camaleonti e pesci seguono l'originale. I nemici uccisi volano via ad arco.
- Zone dei colpi, danni e misure del corpo originali, e velocità originale di quasi tutti i loro proiettili.
- L'abbraccio dell'orso: toglie vita, e premendo i tasti in fretta ci si libera.

**Colpi di Claw**
- Come nell'originale, appena partito un colpo o uno sparo, premendo una direzione o il salto Claw si muove subito, e la pistola può sparare di nuovo durante il rinculo. Misurato fotogramma per fotogramma con spada, pistola, magia e dinamite, in piedi, accovacciato e in salto.
- La dinamite da accovacciato funziona di nuovo, e Claw non scivola più mentre carica il lancio.
- La spada non fa scoppiare i barili: ci riescono solo pallottole, dinamite ed esplosioni.

**Oggetti**
- Casse, statue e barili al posto esatto dell'originale. Le pile di casse cadono come nell'originale e contengono tutti i loro tesori.
- Bombe, dinamite e barili feriscono un attimo dopo lo scoppio, come nell'originale.
- I montacarichi che partono quando Claw ci sale vanno alla velocità dell'originale e partono nello stesso momento. Il punto dove Claw poggia è misurato sull'originale.
- Molle, spuntoni, lame, dinamite e bombe dei topi confrontati con l'originale, uno accanto all'altro.
- I tesori escono dalle casse con le velocità originali, e la stella del colpo appare dove la disegna l'originale.

**Immagine e filmati**
- Inquadratura originale 640x480, ingrandita senza deformarla, con gli indicatori al posto giusto.
- Filmati originali letti da `CLAW.FEC`: logo, introduzione e scene tra i livelli. Quelli iniziali e gli 8 tra i livelli sono stati controllati su PC.

**Menu**
- Tutte le voci dell'originale: giocatori, filmati, aiuto, livelli speciali (i file della cartella `CUSTOM` del disco), opzioni di schermo e audio, frasi pronte, e i crediti con il loro testo e la loro musica. Nei crediti, tenendo premuto Giù si va più veloci.

**Gare a livelli su internet**
- Il multigiocatore dell'originale usava un servizio chiuso da molti anni. Qui i giocatori si trovano in una stanza IRC: non serve nessun bot e nessun nostro server. Uno crea la gara, gli altri la vedono nell'elenco ed entrano.
- Ci sono maratone su più livelli, livelli speciali, maledizioni, chat con frasi pronte e classifica finale. Gli avversari si vedono con qualche secondo di ritardo, perché i server IRC accettano pochi messaggi alla volta.
- La prima schermata mostra il server (`irc.quakenet.org`) e la stanza (`#openclaw-vita`): si possono cambiare tutti e due. Il collegamento non è cifrato e il server può mostrare il tuo indirizzo IP a chi è nella stanza.
- Provate su PC con un server IRC locale, non ancora su uno pubblico.

**Vita**
- Tasti sistemati.
- Memoria: con quella di base 10 livelli su 14 si chiudevano durante il caricamento. Ora il gioco ne chiede di più e la libera a ogni cambio di livello.
- Musica con gli strumenti originali del gioco (FluidSynth).
- Conversione delle immagini più leggera, meno memoria usata e meno passi di fisica.
- Console vera: l'indice di `CLAW.REZ` si legge tutto insieme (prima il gioco non superava "Loading assets"), le figure vanno alla scheda video in un colpo solo (da 10-17 a 60 immagini al secondo) e i livelli si caricano in 6-14 secondi.
- Claw non finisce più dentro il pavimento, cadendo senza fine, dopo un fotogramma molto lento.
- Per misurare la velocità basta creare il file vuoto `ux0:data/openclaw/misura.txt`: il gioco scrive i tempi in `tempi.txt`, nella stessa cartella.

**Preso da altri fork**
- [10ne1](https://github.com/10ne1/OpenClaw): salto, caduta e movimento misurati sull'originale.
- [skowronmateusz](https://github.com/skowronmateusz/OpenClaw): sollevare e lanciare, danni originali, filmati, opzioni e scelta dei tasti, macOS e versione polacca (vedi [MACOS.md](MACOS.md)).
- [Synaps33](https://github.com/Synaps33/FroggyClaw): meno memoria usata nei caricamenti e salvataggi più sicuri.

## Cosa è ancora diverso

- **Codici dei trucchi**: mancano solo quelli che cambiano la risoluzione (`MPJAZZY`, `MPINCVID`, `MPDECVID`, `MPDEFVID`), che qui non servono. L'[elenco](README.md#cheat-codes) è nel README in inglese; si scrivono con la tastiera durante il gioco. Con `MPJORDAN` la velocità del salto è quella originale, l'altezza non è stata confrontata.
- I livelli sono stati provati a pezzi, non ancora giocati per intero dall'inizio alla fine.
- Alcuni tempi degli oggetti e valori dei bonus non sono ancora stati confrontati con l'originale.
- Nel livello 3 ci sono almeno due buchi senza niente di mortale in fondo. Nell'originale Claw resta bloccato lì e bisogna ricominciare il livello; qui perde una vita e torna all'ultimo punto di salvataggio.

## Compilazione

Le istruzioni sono nel [README in inglese](README.md#building).

## Crediti

[OpenClaw](https://github.com/pjasicek/OpenClaw), il progetto da cui nasce questo: Petr Jasicek, Pavel Löbl, RicoRodriges, Denis Papec, BakasuraRCE, valpackett, krzema12. Primo port per Vita: theheroGAC. Altri miglioramenti: Adrian Ratiu, Mateusz Skowron, Synaps33. Il carattere piccolo dei crediti viene dal font System di [Wine](https://www.winehq.org) (LGPL). Captain Claw è di Monolith Productions; questo progetto non è collegato a loro.

Licenza GPL-3.0, vedi [LICENSE.txt](LICENSE.txt).
