# BL MicroMaqam : plugin MIDI de gammes microtonales

MicroMaqam est un **effet MIDI** (VST3 / AU) qu'on insère **avant un instrument**. Il ré-accorde les notes que vous jouez selon une gamme microtonale (maqam arabe, makam turc, dastgah persan, raga indien, division égale de l'octave, intonation juste ou fichier Scala), à partir de la **note fondamentale** que vous choisissez.

![interface](docs/interface.png)

## Gammes intégrées (66)

| Famille | Gammes |
|---|---|
| **Divisions égales** | 12, **24 (quarts de ton)**, **43**, 53, 72, 19, 22, 31, 36, 41, 48, 17, 5, 7 EDO, Bohlen-Pierce (13 divisions de la tritave) |
| **Maqamat arabes** (24-EDO) | Rast, Bayati, Husayni, Saba, Saba Zamzam, Hijaz, Hijazkar, Sikah, Huzam, Iraq, Suznak, Nahawand, Kurd, Ajam, Nawa Athar, Nakriz |
| **Makamlar turcs** (53 commas de Holder, système Arel-Ezgi-Uzdilek) | Rast, Uşşak, Hüseyni, Hicaz, Segâh, Hüzzam, Saba, Kürdi, Nihavend, Karcığar, Bûselik, Mâhur |
| **Dastgah persans** | Shur, Chahargah, Homayun, Esfahan |
| **Inde : thaats** (intonation juste) | Bilaval, Khamaj, Kafi, Asavari, Bhairavi, Bhairav, Kalyan (Yaman), Marva, Purvi, Todi |
| **Inde : shrutis & ragas** | 22 shrutis, Darbari Kanada, Bhupali, Malkauns |
| **Justes & historiques** | Pythagoricien, juste 5-limite, mésotonique 1/4 de comma, **Partch 43 tons**, série harmonique |
| **Personnalisée** | n'importe quel fichier **Scala `.scl`** (la bibliothèque Scala en compte plus de 5000) |

« Octave en 43 micro-tons » existe sous deux formes : **43-EDO** (43 pas égaux de 27,9 cents, les « mérides » de Sauveur) et **Partch 43** (43 intervalles purs inégaux).

Pour les maqamat et makamlar, les intervalles sont des valeurs théoriques de référence. L'intonation réelle varie selon l'école et la région. Pour l'affiner, importez un `.scl` ou utilisez l'ajustement fin de la fondamentale.

## Réglages

L'interface est en anglais et se redimensionne avec le coin en bas à droite (de 75 % à 200 %). Le clavier affiche Do4 à Si5 : écart en cents par rapport au 12-TET (mode 12-key) ou numéro de degré (mode Sequential).

- **Gamme** et **note fondamentale** (Do … Si), plus un **ajustement fin** en cents et le **diapason** (La = 400 à 480 Hz).
- **Disposition du clavier**
  - *12-key* : chaque touche est ré-accordée. En Rast sur Do, la touche **Mi** joue le Mi demi-bémol et la touche **Si** le Si demi-bémol. C'est la disposition la plus naturelle pour les maqamat et les ragas à 7 notes.
  - *Sequential* : chaque touche joue le degré suivant (pour 24, 43, 53 EDO, les 22 shrutis, Partch 43…). La fondamentale se trouve sur la touche de même nom à l'octave 4 (ex. Do4 = MIDI 60).
  - *Auto* : 12 notes si la gamme a au plus 12 degrés, sinon séquentiel.
- **Out-of-scale keys** (mode 12-key) : *Play 12-TET*, *Mute* ou *Nearest* (degré le plus proche).

## Export de la gamme vers un synthé

- **Export .tun** : fichier AnaMark avec la hauteur exacte des 128 notes (fondamentale, disposition, diapason inclus). Pour Diva, Repro, Omnisphere, Serum... à charger dans le menu d'accordage (microtuning / scale) du synthé.
- **Export .scl + .kbm** : paire de fichiers Scala (gamme + disposition du clavier), à charger ensemble. Pour Ableton Live 12, Surge XT, Pianoteq...

Le synthé est alors accordé lui-même : les accords marchent sans MPE, et chaque synthé garde son propre accordage. L'accordage est figé : pour changer de gamme ou de fondamentale, il faut réexporter. Les touches « Mute » sont marquées « x » (non jouées) dans le .kbm ; dans le .tun elles restent en 12-TET.

## Les 3 méthodes de sortie : laquelle choisir ?

| Méthode | Fonctionne avec | Accords | Réglage côté instrument |
|---|---|---|---|
| **Pitch bend multicanal (MPE)** | Tout instrument qui reçoit le MIDI multicanal | Oui avec un instrument **MPE** ou multitimbral. Les autres n'acceptent qu'une ligne monophonique. | Plage de pitch bend = celle du plugin (±2 par défaut, ±48 pour la plupart des synthés MPE) |
| **MIDI Tuning Standard (SysEx)** | Instruments qui acceptent le SysEx MTS (Surge XT, certains synthés matériels…). L'hôte doit transmettre le SysEx entre plugins. | Oui | Accepter le SysEx de l'hôte |
| **MTS-ESP** | Instruments compatibles MTS-ESP, par exemple Surge XT, Vital, u-he, Pianoteq (liste complète sur oddsound.com) | Oui | Aucun. Installez **MTS-ESP Mini** (gratuit, oddsound.com) une fois pour toutes. |

**Pitch bend** : chaque note jouée part sur son propre canal (2 à 16 par défaut), précédée d'un pitch bend qui la décale de la fraction de demi-ton voulue. Le plugin envoie aussi la plage de bend à l'instrument (RPN 0). Si l'instrument l'ignore, réglez cette plage à la main pour qu'elle corresponde. La molette de pitch bend, le sustain, les CC et l'aftertouch sont redistribués sur tous les canaux. Avec un synthé non MPE, l'accord fonctionne pour des mélodies jouées une note à la fois.

**MTS-ESP** : c'est souvent la solution la plus simple pour jouer des accords. Le plugin devient le « maître » d'accordage, et tous les instruments compatibles du projet suivent la gamme, même sur d'autres pistes.

## Deux versions du plugin

- **MicroMaqam** : effet MIDI pur. Pour Reaper, Bitwig, Gig Performer et le slot MIDI FX de Logic.
- **MicroMaqam Instrument** : même plugin, mais il se présente comme un instrument (avec une sortie audio silencieuse) et envoie son MIDI à une autre piste. Pour **Ableton Live** et les **wrappers Pro Tools**.

## Insertion dans le DAW

- **Reaper, Bitwig** : placez MicroMaqam juste avant l'instrument dans la chaîne d'effets de la piste.
- **FL Studio** : dans les réglages de MicroMaqam, choisissez un *port MIDI de sortie*, puis réglez le même port en entrée de l'instrument (ou utilisez Patcher).
- **Logic Pro** : version AU, dans un emplacement **MIDI FX**.
- **Ableton Live** : mettez **MicroMaqam Instrument** sur une piste MIDI A qui reçoit le clavier. Sur la piste B de votre instrument, réglez *MIDI From* = piste A, puis *MicroMaqam Instrument* juste en dessous, et réglez le *Monitor* de B sur *In*. Le mode **MTS-ESP** est le plus fiable dans Live. En mode pitch bend, activez MPE sur l'entrée de la piste B.
- **Gig Performer** : dans la vue *Wiring*, câblez MIDI In → MicroMaqam (MIDI) → instrument (MIDI).
- **Pro Tools** : chargez MicroMaqam puis l'instrument dans un wrapper qui passe le MIDI d'un plugin à l'autre (Blue Cat PatchWork, Kushview Element...), ou utilisez MTS-ESP.
- **Cubase** : n'accepte pas les effets MIDI VST3 tiers en insert MIDI. Utilisez le mode **MTS-ESP**.

## Compiler les plugins (Windows / Mac / Linux)

### Option 1 : sans rien installer (GitHub)
1. Créez un dépôt GitHub et envoyez-y ce dossier (le fichier `.github/workflows/build.yml` est inclus).
2. Onglet **Actions** : une compilation se lance pour Windows, macOS (Intel + Apple Silicon) et Linux.
3. Téléchargez l'« artifact » de votre système et copiez `MicroMaqam.vst3` dans :
   - Windows : `C:\Program Files\Common Files\VST3\`
   - macOS : `/Library/Audio/Plug-Ins/VST3/` (et `MicroMaqam.component` dans `/Library/Audio/Plug-Ins/Components/`). Le plugin n'est pas signé : exécutez `xattr -cr /Library/Audio/Plug-Ins/VST3/MicroMaqam.vst3` si macOS le bloque.
   - Linux : `~/.vst3/`

### Option 2 : en local
Il vous faut CMake 3.22+, Git et un compilateur C++17 (Visual Studio 2022, Xcode ou GCC/Clang). JUCE et MTS-ESP se téléchargent automatiquement.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
# plugins dans build/MicroMaqam_artefacts/Release/
```
Options : `-DMICROMAQAM_MTS_ESP=OFF` (sans MTS-ESP), `-DJUCE_DIR=/chemin/JUCE` (copie locale de JUCE).

## Structure du code

```
Source/core/Scales.h     base des gammes (ajoutez les nouvelles À LA FIN pour garder la compatibilité des projets)
Source/core/Tuning.h     calcul de la table d'accordage (128 touches)
Source/core/Retuner.h    moteur MIDI : rotation de canaux et pitch bend, SysEx MTS
Source/core/Scala.h      lecture des fichiers .scl
Source/Plugin*.cpp/.h    plugin JUCE et interface
tests/core_tests.cpp     tests du moteur (ctest)
```

Licences : JUCE (AGPLv3 ou licence commerciale JUCE), bibliothèque MTS-ESP d'ODDSound (0BSD).
