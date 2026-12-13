# Insomnia

Une station audio (DAW) inspirée de Reaper, en plus simple : seulement l'essentiel pour enregistrer, arranger et mixer.

Écrite en **C++20** avec **JUCE 9** (interface, audio, VST3) et **Tracktion Engine** (moteur de lecture, d'enregistrement et de rendu).

## Ce que fait la version 1.5

L'historique complet est dans `CHANGELOG.md`.

- **Mesures du mix** (bouton barres de spectre en haut) : volume perçu (LUFS), crête vraie, dynamique, variation, bruit de fond, écrêtage, stéréo et spectre en 8 bandes, pour le master et chaque piste. Les mesures portent sur la sélection, ou sur tout le projet. Survole un titre de colonne pour son explication, et lis les « Repères » en bas.
- **Étirer une prise** : Ctrl + glisser le bord d'un élément de prise l'étire ou le contracte (de 25 à 400 %) sans changer sa hauteur.
- **Projets rangés** : `Documents/Insomnia/Projets/<Nom>/` contient `<Nom>.tracktionedit`, un dossier `Audio/` pour les prises et les fichiers importés, et un dossier `Renders/` pour les exports. Les chemins sont relatifs, donc on peut déplacer le dossier.
- **Projets récents** : clic droit sur l'icône Insomnia épinglée dans la barre des tâches Windows, ou clic droit sur le bouton Ouvrir.
- **Démarrage sur un projet vierge**. Il vit dans un dossier temporaire jusqu'à la première sauvegarde (Ctrl+S), qui demande un nom.
- **Interface** :
  - thème clair (bleus et gris) ou sombre, animation d'ouverture, logo lune ;
  - bulles d'aide au survol des boutons.
- **Disposition à la Reaper** : outils en haut, grille sur au moins la moitié de la fenêtre, transport dessous, table de mixage en bas (Ctrl+M).
- **Piste master** en haut de l'arrangement et à gauche du mixeur.
- **Groupes de pistes** : Ctrl+G ou clic droit > Groupe. Les effets d'un groupe s'appliquent à toutes ses pistes, et un groupe peut se replier ou s'imbriquer dans un autre.
- **Tempo** : bouton **Tap** à droite du BPM (ou touche T). Il faut taper au moins 3 fois en rythme.
- **Écoute de l'entrée** : bouton casque sur chaque piste. Elle est coupée par défaut, pour ne pas renvoyer le souffle du micro dans les enceintes.
- **Duplication de piste** : la copie est numérotée (Piste 3 → Piste 4) et garde la même entrée.
- **Suivi de justesse (topline)** : effet à mettre sur la piste de voix (FX > Effets).
  - Il trace la courbe de hauteur du chant sur un clavier, en vert si c'est juste, orange en limite, rouge si c'est faux.
  - La courbe se trace en direct pendant la lecture ou l'enregistrement, ou d'un coup avec « Analyser les prises ».
  - La note chantée s'affiche en direct, avec son écart en cents.
  - Les notes MIDI des autres pistes servent de repère en filigrane.
- **Lecture** :
  - un clic dans la grille, même sur un clip, place le curseur ;
  - le retour au début ramène aussi la vue au début ;
  - Stop revient au curseur, Pause garde la position.
- **Sélection de mesures** : glisser dans le vide d'une piste ou sur la règle. Elle se cale sur les temps si le calage est actif (Alt = libre), et le clic droit propose l'export, la boucle ou l'humanisation.
- **Export WAV** du projet entier ou de la sélection, rangé dans `Renders/`.
- **Métronome** : clic droit pour régler le volume, la subdivision (noire, croche, triolet, double croche), l'accent, le mode « seulement en enregistrement » et le pré-compte (1 ou 2 mesures).
- **Humaniser** (H) : petits décalages et variations de volume aléatoires sur le clip, la sélection ou la piste.
- **FX** : une fenêtre flottante liste les effets appliqués (ouvrir, bypass, monter, supprimer) et le catalogue en deux parties, Instruments et Effets, triées par ordre alphabétique, avec une recherche. On ajoute un effet d'un clic, ou en le glissant à l'endroit voulu de la chaîne. Les interfaces des VST3 s'ouvrent depuis cette fenêtre.
- **Instruments et MIDI** :
  - un double-clic sur une piste qui a un instrument crée un clip MIDI de 4 mesures (ou de la taille de la sélection) et ouvre l'**éditeur MIDI** ;
  - sur une piste sans instrument, le double-clic ouvre la fenêtre FX pour en choisir un ;
  - un double-clic sur un clip MIDI existant le rouvre ;
  - les claviers MIDI branchés apparaissent dans le menu d'entrée de la piste pour jouer et enregistrer.
- **Éditeur MIDI** façon Reaper :
  - clavier vertical à gauche (clic = écouter la note) ;
  - grille au 1/4, 1/8, 1/16, 1/32 ou en triolets, avec calage ;
  - clic pour créer une note (glisser pour sa longueur) ;
  - glisser une note la déplace, son bord droit change sa longueur ;
  - clic droit pour sélectionner, Ctrl+clic pour sélectionner plusieurs notes, Suppr pour supprimer ;
  - vélocités modifiables en bas ;
  - Quantifier (Q) et Humaniser (H).
- Et aussi :
  - calage sur les temps (bouton aimant, G) ;
  - tempo et signature rythmique ;
  - entrées mono séparées ;
  - bus et envois ;
  - automation du volume (A) ;
  - duplication de piste (Ctrl+D) ;
  - sauvegarde automatique toutes les 2 minutes ;
  - annuler / rétablir.

## Raccourcis

| Touche | Action |
|---|---|
| Espace | Lecture / stop (retour au curseur), arrête aussi l'enregistrement |
| Ctrl+Espace | Pause / reprise |
| Ctrl+R (ou R) | Enregistrer |
| S | Couper le clip au curseur |
| H | Humaniser |
| G | Caler sur les temps (Alt pendant un glisser = sans calage) |
| Échap | Effacer la sélection de mesures |
| W ou Début | Retour au début |
| L | Activer / couper la boucle |
| C | Métronome (clic droit sur le bouton pour les réglages) |
| T | Tap tempo |
| Suppr | Supprimer le clip, la piste ou le groupe sélectionné |
| + / - / F | Zoom avant / arrière / tout voir |
| Molette | Zoom autour de la tête de lecture |
| Ctrl + molette | Défilement vertical des pistes |
| Maj + molette | Défilement horizontal |
| Ctrl+S / Ctrl+Maj+S | Sauvegarder (demande un nom la première fois) / sauvegarder sous |
| Ctrl+N / Ctrl+O | Nouveau projet / ouvrir |
| Ctrl+T | Nouvelle piste (dans le groupe sélectionné le cas échéant) |
| Ctrl+G | Mettre la piste dans un nouveau groupe |
| Ctrl+D | Dupliquer la piste |
| Ctrl+M | Afficher / masquer la table de mixage |
| Ctrl+I | Importer un fichier audio |
| Ctrl+E / Ctrl+Maj+E | Exporter le projet / la sélection en WAV |
| Ctrl+Z / Ctrl+Y | Annuler / rétablir |

Dans l'éditeur MIDI :

| Touche | Action |
|---|---|
| Clic court dans le vide (gauche ou droit) | Placer le curseur |
| Clic maintenu ou glissé dans le vide | Créer une double croche ; sans relâcher, droite = plus longue, haut/bas = autre note |
| Glisser une note / son bord droit | Déplacer / changer la longueur |
| Ctrl+clic (ou Maj+clic) | Ajouter ou retirer une note de la sélection |
| Clic droit glissé dans le vide | Sélection au lasso |
| Clic droit maintenu sur une note + haut/bas | Vélocité de la sélection (ou glisser dans la zone Vélocité) |
| Clic droit simple sur une note | Sélectionner cette note |
| Suppr | Supprimer la sélection |
| Ctrl+A / C / X / V | Tout sélectionner / copier / couper / coller au curseur |
| Ctrl+D | Dupliquer la sélection juste après elle |
| Q / H | Quantifier / humaniser (la sélection, sinon tout le clip) |
| Alt pendant un glisser | Sans calage |
| Molette / Ctrl+molette / Maj+molette | Zoom / défilement vertical / défilement horizontal |
| Espace, Ctrl+S… | Mêmes raccourcis que la fenêtre principale (la barre de transport est aussi en bas de l'éditeur) |

## Compiler sous Windows

Il faut installer **Visual Studio Community** avec la charge « Développement Desktop en C++ », puis **Git**.

Toutes les commandes suivantes se tapent dans **Developer PowerShell for VS**. Prends un chemin court et sans espace, par exemple `C:\insomnia`.

```powershell
# Une seule fois : HTTPS au lieu de SSH pour GitHub, et chemins longs autorisés
git config --global url."https://github.com/".insteadOf "git@github.com:"
git config --global core.longpaths true

# Une seule fois : télécharger le moteur (Tracktion + JUCE) dans le dossier du projet
cd C:\insomnia
git clone https://github.com/Tracktion/tracktion_engine.git
cd tracktion_engine
git checkout a0d03c5d7f2c6c24c7c25f6e8ead39e7cccf2d99
git submodule update --init modules/juce
cd ..

# Configurer puis compiler
cmake -B build -DFETCHCONTENT_SOURCE_DIR_TRACKTION=C:/insomnia/tracktion_engine
cmake --build build --config Release
```

L'exécutable se trouve dans `build\Insomnia_artefacts\Release\Insomnia.exe`.

**Après une mise à jour du code**, copie les nouveaux fichiers par-dessus, sans toucher à `tracktion_engine` ni à `build`. Relance ensuite seulement :

```powershell
cmake --build build --config Release
```

## Si l'enregistrement souffle ou grésille

1. **Écoute de l'entrée** : si le bouton casque de la piste est allumé, le micro repart dans les enceintes. Avec des enceintes, ça fait du souffle, voire du larsen. Coupe-le, ou écoute au casque.
2. **Pilote** : dans les Réglages audio, choisis le type **ASIO** et le pilote de ta carte son. « Windows Audio » ou DirectSound passent par le mélangeur de Windows, qui rééchantillonne et ajoute du bruit.
3. **Fréquence** : règle la même fréquence que dans Reaper (souvent 48 000 Hz) et une mémoire tampon de 256 ou 512 échantillons. Trop petite, elle crée des craquements.
4. **Gain** : règle le volume d'entrée sur la carte son, pas dans Insomnia. Les prises sont enregistrées en WAV 24 bits.

## Premier lancement

1. Ouvre les **Réglages audio** (icône engrenage) et choisis ta carte son. Sélectionne de préférence son pilote **ASIO**.
2. Ouvre les **Plugins** (icône prise), puis **Options > Scan for new or updated VST3 plugins**. Le scan n'est à faire qu'une fois.
3. Les projets sont rangés dans `Documents\Insomnia\`, un dossier par projet. Les prises enregistrées sont placées à côté du fichier `.tracktionedit`.

## Organisation du code

```
assets/icon.png       Icône de l'application
src/
  Main.cpp            Application, fenêtre, choix du thème au démarrage
  MainComponent.*     Disposition, dossiers de projet, export, humanisation, raccourcis
  Analysis.*          Mesures du mix : rendu par piste, LUFS, crêtes, spectre, repères
  Session.h           Curseur d'édition, lecture/pause/stop, calage sur les temps
  TopBar.h            Bandeau d'outils du haut
  FxPanel.h           Fenêtre FX : chaîne appliquée + catalogue Instruments / Effets
  MidiEditor.*        Éditeur MIDI : clavier, grille de notes, vélocités
  PitchTracker.*      Suivi de justesse : détection de hauteur (YIN) et courbe sur clavier
  JumpList.*          Projets récents dans la barre des tâches Windows
  Metronome.h         Métronome maison (subdivisions, accent, volume)
  TransportBar.*      Transport sous la grille : boutons, compteur, tempo, signature
  ArrangeView.*       Règle, piste master, pistes, clips, automation, tête de lecture
  TrackHeader.*       En-têtes de piste, de groupe et du master
  MixerView.*         Table de mixage : tranches, envois, master
  TrackControls.h     Menus communs (entrée, envois, piste) et réglages des curseurs
  Plugins.h           Fenêtres de plugins, éditeur générique, menus d'effets
  SplashOverlay.h     Animation d'ouverture
  Widgets.h           Logo, thème (LookAndFeel), boutons à icônes, vumètres
  Common.h            Palettes de couleurs et raccourcis vers l'API Tracktion
```

## Feuille de route

Voir la section « À venir » de `CHANGELOG.md`.

## Licence

Tracktion Engine est sous licence GPLv3 et JUCE sous licence AGPLv3. Insomnia hérite donc de la **GPLv3**.

C'est gratuit pour un usage personnel. Une diffusion commerciale fermée nécessiterait les licences payantes de ces deux bibliothèques.
