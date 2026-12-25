# OrbitOS

OrbitOS dà alla PSP un'interfaccia moderna e veloce al posto del menu Sony. Funziona su console con il custom firmware [ARK-4](https://github.com/PSP-Archive/ARK-4) e sta tutto sulla memory stick: la memoria interna della PSP non viene toccata.

Versione attuale: **1.8**

## Schermate

| | |
|:---:|:---:|
| ![Home](schermate/home.png)<br>Home | ![Giochi](schermate/giochi.png)<br>Giochi |
| ![Musica](schermate/musica.png)<br>Musica | ![Foto](schermate/foto.png)<br>Foto |
| ![Tasto PS](schermate/tasto-ps.png)<br>Pannello del tasto PS | ![Risparmio energetico](schermate/risparmio.png)<br>Risparmio energetico |

*Schermate della versione 1.8, fatte nell'emulatore con giochi, brani e foto di esempio.*

## Funzioni

- **Tutto in un posto:** giochi (homebrew, ISO/CSO e PS1), musica, foto, video e file.
- **Schermata iniziale:** la PSP si accende in OrbitOS e ci torna quando esci da un gioco.
- **Pannello del tasto PS:** nei menu e dentro i giochi.
- **Risparmio energetico:** a mano, oppure da solo sotto la soglia di batteria scelta.
- **Overclock:** giochi a 333 MHz, con un interruttore nel pannello del tasto PS.
- **Modalità USB:** per copiare file dal computer senza uscire da OrbitOS.
- **Aggiornamenti dalla PSP:** i file vengono controllati prima e dopo la copia.
- **9 lingue:** italiano, inglese, spagnolo, francese, tedesco, portoghese, russo, cinese e giapponese.

## Cosa serve

- Una PSP con ARK-4 già installato.
- Circa 20 MB liberi sulla memory stick.
- Batteria almeno al 15%.

| Modello | Stato |
|---|---|
| PSP-3004 | Provato sulla console |
| PSP-1000 | OrbitOS provato solo nell'emulatore |
| Altri modelli | Non provati |

## Installazione

1. Collega la PSP al computer (Impostazioni > Connessione USB).
2. Copia la cartella `installer-pronto/OrbitInstaller` in `PSP/GAME` sulla memory stick.
3. Dentro è già inclusa la 1.8. Per usare un'altra versione, metti lì la sua cartella. Se ce n'è più di una, l'installer ti fa scegliere.
4. Scollega la PSP e apri **Gioco > Memory Stick > OrbitOS Installer**.
5. Scegli se accendere la PSP in OrbitOS, poi premi **X**.

Giochi, salvataggi e impostazioni restano come sono. Il menu originale di ARK viene conservato come `VBOOT.ARK.PBP`.

Se la PSP si spegne a metà, riapri l'installer e ripeti l'installazione.

> L'installer è stato provato solo nell'emulatore, non ancora su una PSP vera. Fai una copia della memory stick prima di usarlo.

## Aggiornamento

1. Da OrbitOS attiva la modalità USB.
2. Copia i tre file della nuova versione (`EBOOT.PBP`, `orbithome.prx`, `UPDATE.TXT`) nella cartella `ORBIT_UPDATE` sulla memory stick.
3. Espelli la PSP dal computer: si apre la schermata degli aggiornamenti.

## Tornare al menu Sony

- **Per un momento:** tasto PS > **Menu Sony**.
- **Per sempre:** Impostazioni > Schermata iniziale > **Sony**.
- **Se OrbitOS non parte:** spegni del tutto la PSP, tieni premuto **R** e accendila, poi Custom Firmware Settings > Autoboot Launcher > **Disabled**.

## Limiti noti

- La carica tramite USB è intermittente: meglio il caricatore a muro.
- Gli interruttori di risparmio energetico e overclock dentro i giochi sono stati provati solo nell'emulatore.
- Gli aggiornamenti sono controllati contro i file rovinati, ma non hanno una firma: installa solo file di cui ti fidi.

## Contenuto

| Cartella | Contenuto |
|---|---|
| `installer-pronto/` | L'installer da copiare sulla PSP, con la 1.8 |
| `note-di-rilascio/` | Novità e correzioni di ogni versione |
| `installer/`, `plugin/` | Codice dell'installer e del plugin per i giochi |
| `lang/` | Testi nelle 9 lingue |
| `assets/`, `tools/`, `test/`, `vendor/` | Icone, strumenti, prove e file di ARK-4 |
| Cartella principale | Codice di OrbitOS |

## Compilazione

Serve un ambiente Linux (va bene anche WSL) con [pspdev](https://github.com/pspdev/pspdev) e Python 3 con Pillow.

Tre cose non sono incluse e vanno aggiunte a mano:

- `vendor/ark/lib/libpspsystemctrl_user.a`, dal pacchetto di ARK-4 (`PC/sdk/lib`);
- `plugin/lib/libpspsystemctrl_kernel.a`, dallo stesso pacchetto (serve solo per il plugin);
- il font [Manrope](https://fonts.google.com/specimen/Manrope) in `fonts/`: `Manrope-SemiBold.ttf`, `Manrope-Bold.ttf` e `Manrope-ExtraBold.ttf`.

```bash
export PSPDEV="$HOME/pspdev" PATH="$HOME/pspdev/bin:$PATH"
mkdir -p build
make package
```

Il programma finisce in `build/card/PSP/GAME/OrbitOS`. Il plugin per i giochi è in `plugin/`: prima `python3 plugin/bake.py`, poi `make` in quella cartella. L'installer è in `installer/`.

Per creare un pacchetto di aggiornamento:

```bash
python3 tools/make_update.py 1.8 cartella-di-uscita EBOOT.PBP orbithome.prx
```

## Licenza e crediti

OrbitOS è distribuito con licenza **GPL-3.0** (file `LICENSE`).

- Usa la libreria di [ARK-4](https://github.com/PSP-Archive/ARK-4) (GPL-3.0).
- Icone: [Phosphor Icons](https://phosphoricons.com) (MIT).

Progetto amatoriale, non collegato a Sony. Lo usi a tuo rischio.