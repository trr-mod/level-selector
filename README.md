# Level Select

Fa partire dall'inizio uno qualsiasi dei livelli già completati, scegliendolo dal menu. A differenza della Modalità Sfida il livello è
quello normale, e dopo si va avanti con il successivo. Si può scegliere tra nuova partita e Nuova partita +, quanto avere nello zaino e se
vedere un cronometro; i tempi migliori di ogni livello sono ricordati. È una mod per TR Mod Loader e **Tomb Raider I-III Remastered**.

Versione 0.6.

## Giochi

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | da provare nel gioco |
| Tomb Raider II | `2` | da provare nel gioco |
| Tomb Raider III | `3` | da provare nel gioco |

## Installare

Scarica lo zip dell'ultima versione dalle [Release](../../releases/latest) ed estrailo in una cartella qualsiasi, non in quella del gioco.

Serve prima **TR Mod Loader 0.10.0 o successivo** (repository `tr-mod-loader`). Poi, a gioco chiuso:

1. copia il contenuto di `dist\1` nella cartella `1` del gioco per Tomb Raider I, quello di `dist\2` nella `2` per il II
   e quello di `dist\3` nella `3` per il III: `levels.dll` finisce in `mods`;
2. avvia il gioco, premi F11, apri "Loader e mod" e accendi `levels.dll`;
3. riavvia il gioco.

## Usare

Con F11, alla pagina "Selezione livello", dalla schermata del titolo o mentre giochi:

| Voce | |
|---|---|
| Inizia come | nuova partita o Nuova partita +, per i livelli avviati da qui |
| Risorse | minime, normali o massime (vedi sotto) |
| Cronometro | nascosto, oppure dove si vede: in alto o in basso, a sinistra, al centro o a destra |
| Tempo migliore (PB) sotto il cronometro | se si vede; spento, il cronometro mostra solo il tempo del livello |
| Posizione del cronometro | fissa o dinamica (vedi sotto) |
| Ricomincia il livello | un tasto che riporta subito all'inizio del livello in cui sei; all'inizio non ce n'è uno |
| Livelli completati | quanti sono |
| Avvia | uno per ogni livello, anche quelli bonus; in basso, al posto della descrizione, i tempi migliori di quel livello |

**La partita in corso viene abbandonata senza salvarla**: se ti serve, salvala prima.

Si possono avviare solo i livelli completati: l'elenco è quello che il gioco tiene per la Modalità Sfida, e si aggiorna da solo. Avviare un
livello non segna nulla come completato. Ogni gioco mostra i suoi livelli.

### Cronometro e tempi migliori

Il cronometro mostra il tempo del livello, lo stesso che il gioco conta per le statistiche, e sotto, se vuoi, il tuo migliore (PB). Si vede in tutti i
livelli, anche in quelli non avviati da qui; non nella casa di Lara. Non copre le barre del gioco (salute, aria, scatto, freddo, e in basso al centro quella dei nemici più forti) né il
numero delle munizioni. La sua posizione può essere:

- **fissa**: lascia sempre libero il posto delle barre e delle munizioni, anche quando non ci sono, e non si muove mai. In alto a
  destra sta subito sotto le barre, a sinistra del numero delle munizioni;
- **dinamica**: sta al bordo dello schermo e si sposta solo quanto serve, finché ne compare una; quando spariscono torna al suo posto dopo
  poco più di mezzo secondo.

Un tempo conta quando arrivi alla fine del livello, anche con il cronometro o il PB nascosti. Ogni livello ne ha due, uno per la nuova partita e uno per la
Nuova partita +, qualunque siano le risorse; i livelli dove la Nuova partita + non esiste ne hanno uno solo. Sotto il cronometro c'è quello del
tipo di partita che stai giocando. Le sfide non contano. Se carichi un salvataggio, il tempo riparte da quello del salvataggio, come nelle statistiche. Anche un livello
saltato con un trucco conta come finito.

I tempi sono in `mods\levels\times.txt`, un file per ogni gioco: il numero del livello, seguito da `+` per la Nuova partita +, e il tempo. Per
dimenticarne uno, a gioco chiuso, cancella la sua riga. Quelli salvati dalla versione 0.3, che non li distingueva, valgono per la nuova partita.

### Ricominciare il livello

Il tasto fa quello che fa "ricomincia livello" nel passaporto dopo la morte di Lara, ma in ogni momento: anche mentre muore e con quel
passaporto aperto. Lara riparte con quello che aveva all'inizio del livello, il tempo torna a zero e i filmati iniziali sono saltati. Vale per ogni
livello, non solo per quelli avviati da qui, e anche in una sfida; non nella casa di Lara. Non chiede conferma, e **quello che hai fatto dopo
l'ultimo salvataggio è perso**. Con l'inventario o il menu aperto il tasto non fa nulla.

### Risorse

| | |
|---|---|
| Minime | solo le pistole, anche se ricominci il livello |
| Normali | tutto quello che si può raccogliere nei livelli precedenti, più quello che il gioco dà all'inizio di una nuova partita (o della Nuova partita +) |
| Massime | lo stesso, più quello che si trova nei segreti di quei livelli; nel II, dove il gioco dà un premio quando si trova il terzo segreto del livello, i premi come se li avessi trovati tutti e tre |

- Si conta tutto, come se nei livelli precedenti non si fosse consumato nulla: verso la fine munizioni e medikit sono molti.
- I livelli precedenti sono quelli dall'inizio della stessa avventura: i livelli bonus non ereditano nulla da quelli principali. Nel III, dove
  le regioni si giocano in un ordine a scelta, vale quello del menu.
- Le regole del gioco vengono dopo: al primo livello di un'avventura si parte sempre con quello che dà il gioco (o con le sole pistole), e dove
  la storia toglie le armi a Lara, come nelle Miniere di Natla o nel Reparto di Massima Sicurezza, le armi non ci sono.
- Nei livelli bonus la Nuova partita + non esiste: iniziano sempre come nuova partita. Lo stesso per All Hallows, nel III.
- Nei livelli bonus del II trovare i tre segreti non dà oggetti (serve ad aprire Incubo a Las Vegas): normali e massime sono uguali.

## Lingue

Nel codice i testi sono in inglese; le traduzioni sono in `lang\`, un file per lingua con righe `inglese = traduzione`, per
tutte le lingue del gioco. Il loader li mostra nella lingua del gioco. I nomi dei livelli sono quelli ufficiali. `build.ps1` controlla che i testi corrispondano al codice.

## Compilare

Serve solo PowerShell 7.

    .\build.ps1          # crea levels.dll in dist\1\mods, dist\2\mods e dist\3\mods
    .\build.ps1 -Test    # la crea ed esegue le prove

Il compilatore è quello di `tr-mod-loader`, se quella repository è nella cartella accanto e l'ha già scaricato; altrimenti
viene scaricato in `.toolchain\` (circa 180 MB, 700 su disco). Non installa nulla: per toglierlo basta cancellare la cartella.

Le prove avviano ogni livello sul codice di una copia dei tre giochi che non vengono avviati (il caricamento e il gioco vero e proprio sono
simulati), e caricano la mod nel loader compilato. Servono il gioco (la sua cartella viene solo letta) e `tr-mod-loader` compilato; se
manca qualcosa viene saltato.

`src\items.h`, con quello che c'è in ogni livello, è fatto da `tools\items.py` (Python 3) dai file del gioco:

    python tools\items.py "<cartella del gioco>" > src\items.h

`sdk\` è una copia di quella del loader. Per aggiornarla, con le due repository affiancate: `.\tools\update-sdk.ps1`. Una mod
compilata con un SDK più nuovo del loader installato non parte, e il menu lo dice.

## Pubblicare una versione

1. Cambia la versione in `src\levels.cpp` (`TRML_MOD`), in `src\levels.rc` (due volte) e in questo README ("Versione ..."): se non coincidono, `build.ps1` si ferma e lo dice.
2. Prova con `.\build.ps1 -Test` e nel gioco: su GitHub il gioco non c'è, e le prove che ne hanno bisogno vengono saltate.
3. Fai il commit e il push su `main`.

GitHub compila, esegue le altre prove e pubblica la versione tra le [Release](../../releases), con il tag `v<versione>`, lo zip di
`dist` e l'elenco dei commit dalla versione precedente. Un push che non cambia la versione non pubblica nulla. Il lavoro è in
[release.yml](.github/workflows/release.yml); lo stesso zip si fa qui con `.\tools\package.ps1`, che lo mette in `build\`.

## Cartelle

| | |
|---|---|
| `src` | la mod |
| `lang` | le traduzioni |
| `sdk` | l'interfaccia con il loader |
| `tests` | le prove |
| `tools` | il compilatore, il controllo delle traduzioni, la versione e lo zip, `items.py`, `update-sdk.ps1` |

## Licenza

Da scegliere. I file di `sdk` vengono da TR Mod Loader e sono MIT: vedi `sdk\LICENSE`.
