# Insomnia

## À venir
### 1.6
- Piste : effets maison simples (EQ, compresseur, de-esser, limiteur)
- Piste : clavier de l'ordinateur utilisable comme clavier MIDI
- Piste : copier-coller de clips
### 1.7
- Piste : assistant de mixage avec une IA locale (Ollama) qui s'appuie sur les mesures du mix
- Piste : réglages proposés par l'assistant appliqués en un clic, avec comparaison avant/après
### 1.8
- Piste : comparaison avec un morceau de référence
- Piste : note de référence au choix dans le suivi de justesse
- Piste : prises multiples (comping) et fondus enchaînés automatiques
- Piste : normalisation et export MP3
- Piste : automation du panoramique et des effets, marqueurs, compensation de latence

## 1.5 — 2026-12-13 — Mesures du mix
### Nouveautés
- Fenêtre Mesures : volume perçu (LUFS), maximum sur 3 s, crête vraie, dynamique, variation, bruit de fond, écrêtage et stéréo, pour le master et chaque piste
- Spectre en 8 bandes par piste, du sub à l'air
- Repères en français calculés à partir des mesures (volume du master, saturation, graves, bruit, pistes qui se masquent)
- Explication de chaque mesure au survol des titres de colonnes
- Mesures sur la sélection ou sur tout le projet
- Ctrl + glisser le bord d'un élément de prise l'étire ou le contracte sans changer sa hauteur
- Ctrl + clic dans l'éditeur MIDI pour sélectionner plusieurs notes
- Numéro de version affiché à côté du logo
### Correctifs
- La sélection sur la grille se cale de nouveau sur les temps avec le bouton de calage
- Un clic droit sur une note MIDI la sélectionne au lieu de la supprimer
- Les raccourcis (espace pour la lecture, etc.) marchent dans la fenêtre du suivi de justesse et dans les fenêtres d'effets
- Alt + Tab permet de revenir à l'écran principal depuis une fenêtre de plugin
- Le zoom se fait autour de la tête de lecture et non plus autour de la souris

## 1.4 — 2026-12-04 — Suivi de justesse
### Nouveautés
- Projets récents au clic droit sur l'icône de la barre des tâches Windows et sur le bouton Ouvrir
- Bouton Tap pour trouver le tempo
- Liste des effets et instruments triée par ordre alphabétique
- Glisser-déposer d'un effet du catalogue vers la chaîne
- Suivi de justesse (topline) : note chantée en direct, écart en cents et courbe sur un clavier
- Barre de transport dans l'éditeur MIDI
- Bouton casque de retour d'écoute sur chaque piste
- En créant une note MIDI, glisser en haut ou en bas change sa hauteur
- Clic droit maintenu sur une note et glissé pour changer la vélocité de la sélection
### Correctifs
- Souffle dans les enceintes : le retour d'écoute est coupé par défaut
- Une piste dupliquée prend le numéro suivant et garde son entrée
- La fenêtre MIDI ne disparaît plus en sortant du plein écran
- Molette et Ctrl + molette inversées dans l'éditeur MIDI

## 1.3.1 — 2026-12-04
### Correctifs
- Éditeur MIDI : le clic droit place le curseur au lieu d'écrire une note
- Éditeur MIDI : rester appuyé crée une double croche, glisser l'allonge
- Éditeur MIDI : tout sélectionner et copier-coller des notes
- Éditeur MIDI : vélocité des notes sélectionnées modifiable en glissant
- Écran principal : molette et Ctrl + molette inversées

## 1.3 — 2026-12-04 — Éditeur MIDI
### Nouveautés
- Éditeur MIDI avec clavier vertical, ouvert par un double-clic sur une piste avec instrument
### Correctifs
- Revenir au début ramène aussi le curseur au début
- Les fenêtres des VST s'affichent

## 1.2 — 2026-12-03 — Projets et groupes
### Nouveautés
- Un dossier par projet, avec ses enregistrements et un dossier Renders pour les exports
- Raccourcis : Ctrl + R pour enregistrer, S pour couper, H pour humaniser, Ctrl + Z, Ctrl + S
- Réglages du métronome au clic droit : volume, subdivision, mesures de pré-compte
- Groupes de pistes imbriqués avec leurs propres effets
- Sélection de mesures sur la grille et export de cette partie en WAV
- Un projet vierge à l'ouverture
- Bouton carré pour le calage sur les temps
- Bulles d'aide au survol des boutons
- Fenêtre FX avec instruments et effets séparés et la liste des effets appliqués
- Barre du haut allégée : annuler, rétablir et ajouter une piste retirés
### Correctifs
- Un clic sur un élément de la grille déplace aussi le curseur

## 1.1 — 2026-12-03 — Nouvelle interface
### Nouveautés
- Logo en croissant de lune bleuté et thème clair bleu et gris par défaut
- Duplication de pistes
- Grille agrandie et boutons de lecture juste en dessous
- Piste master en haut à gauche et dans la table de mixage
- Choix de l'entrée 1 ou 2 d'une paire stéréo
- Calage sur les temps activé par défaut
- Signature rythmique à côté du tempo
- Animation à l'ouverture
### Correctifs
- Lecture après une pause : la lecture reprend là où on avait cliqué

## 1.0 — 2026-12-02 — Première version
### Nouveautés
- Pistes audio et MIDI, enregistrement et lecture
- Table de mixage
- Effets VST3
- Métronome
- Export en WAV
