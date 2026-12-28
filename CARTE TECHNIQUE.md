# Carte technique de ReBorneArcade

À lire avant de chercher dans le code. Ajouter ici chaque nouvelle découverte, en une ligne. Aucune donnée de la ROM, seulement des adresses.

## Règles
- `pacman.zip` : lu sur place par le jeu et les tests. Ne jamais le copier ni le publier.
- Dessiner par-dessus l'image dans `draw()`, sans écrire dans la mémoire vidéo : sinon les deux PC peuvent se décaler en ligne.
- Un réglage forcé par le mode performance ne remplace pas le réglage enregistré (`Settings::heard`).
- Après un changement d'affichage : `--mesure verif` doit donner 0 image différente, en clair et en sombre.

## Mémoire de la borne (`G.ram`)
| Adresse | Contenu |
|---|---|
| 4E00 | mode ; 3 = partie |
| 4E04 | étape ; 3 = en jeu, 0C = niveau fini |
| 4E13 | niveau, à partir de 0 |
| 4E14, 4E15 | vies en réserve ; vies affichées |
| 4D00 à 4D07 | place des 4 fantômes, y puis x |
| 4D08, 4D09 | place de Pac-Man, y puis x |
| 4DA4 | fantôme touché, de 1 à 4 |
| 4DA5 | mort en cours |
| 4DA6 | super-pastille active |
| 4DA7 à 4DAA | fantôme bleu, un par fantôme |
| 4DA0 à 4DA3 | place des fantômes ; 1 = dehors |
| 4DAC à 4DAF | fantôme mangé (0 = vivant) |
| 4DD0 | nombre de fantômes mangés de suite |
| 4DD2, 4DD3 | place du fruit ; revient à 0 quand il est mangé (4DD4, sa valeur, reste un moment) |
| 4DBD, 4DBE | durée d'une super-pastille (720 au niveau 1, 0 aux derniers) ; 4DCB baisse de 2 par image |
| 4E0E | pastilles mangées ; F4 = niveau fini |
| 4E6F ; 4E73, 4E74 | vies et difficulté de départ, lues au lancement d'une partie |
| 4E83, 4E87 | bit 0 : vie en plus déjà donnée |
| 4DCB, 4DCC | temps restant de la super-pastille |
| 4DC0 | dessin des fantômes, 0 ou 1 |
| 4E0A, 4E0B | adresse de la difficulté du niveau (la valeur 14 est la dernière) |
| 4D0A à 4D11 | case où entre chaque fantôme, y puis x ; il y tournera selon 4D2C à 4D2F, et y va selon 4D28 à 4D2B (0 droite, 1 bas, 2 gauche, 3 haut) |
| 4DC1 | bit 0 : poursuite ; 4DB6 : Blinky poursuit toujours |
| 4E04 = 7 | GAME OVER |
| 3B08 (ROM) | fruits : case et couleur, un par niveau, 20 niveaux |
| 4EBC | bruits ; valeur 4 = fruit mangé |

Place à l'écran : `x = 240 - x mémoire`, `y = y mémoire + 16`. À deux : `G.duo.spot`.

Niveau 256 : 4E13 vaut FF, la routine des fruits en dessine 256 et efface la moitié du labyrinthe (342 cases, 123 pastilles sur 244). Gardé exprès. Le score repart de zéro après 999 990, comme sur la borne.

## Écran : 224 x 288 points, soit 28 x 36 cases de 8
- Lignes 2 à 33 : case `video_ram[0x40 + (27 - colonne) * 32 + ligne - 2]`. Mur : les deux bits hauts à 1.
- « PLAYER ONE » : ligne 14, colonnes 9 à 18. « READY » : ligne 20.
- Vies : x 16 à 95, y 272 à 287. Fruits : à partir de x 96.
- La borne n'affiche plus aucune vie à partir de 6 en réserve ; en mode facile, elle reste à 5.

## Où se trouve quoi
| Sujet | Endroit |
|---|---|
| Image, pause, reprise, touches, mesure | `main.cpp` |
| Couleurs en clair | `dayText`, `dayLight` dans `main.cpp` |
| Néon | `halo.h` (lumière), `neon.h` (événements), `shine` et `auras` dans `main.cpp` |
| Traînées ; couleur des murs | `trail.h`, `follow` ; `wallTint`, `paintWalls` dans `main.cpp` |
| Flou, voile, bords | `glass.h` |
| Fenêtre, plein écran, dessin par morceaux | `window.h` |
| Réglages | `panel.h` |
| Écrans du menu, vies, 3 2 1 | `menu.h` |
| Départ, mode facile, vitesse | `game.h` ; paliers de vie vérifiés par `test/palier.cpp` (sans ROM) |
| Deux joueurs, en ligne | `duo.h`, `session.h`, `online.h` |
| Modes en ligne, manches, réglages | `match.h`, `matchFrame` dans `game.h`, `fight` dans `duo.h`, `modes` et `match` dans `menu.h` ; test : `test/modes.cpp` avec la vraie ROM |
| Son 3D ; sons du menu | `espace.h` ; `sons.h`, `bruits.h` |
| Traductions | `lang.h` |
| Menu : `main` (Solo, Multi, En ligne), `alone`, `modes` (en ligne et sur le même PC) | `menu.h` ; touches dans `menuKey`, `setRule` de `main.cpp` |
| À deux sur ce PC : réglages `N.duo` ; borne neuve avant et après la partie ; test `test/local.cpp` | `play`, `toMenu` dans `main.cpp` |
| Niveau, fruits, chrono (rangée du bas) | `status.h` : `laps` = temps du niveau (même mesure que les records), `time` = temps total, `flip` au clic ; `leveled`, `levelNow`, `lap`, `showFruits` dans `main.cpp` ; ini : chrono_total ; variables LEVEL, FRUITS, CHRONO en version TEST |
| Pause : voile et clignotement | `shade`, `banner` dans `main.cpp`, dessinés sur la même couche que la question « Quitter ? » |
| Yeux du mode facile | `eyes.h` (prévision), `Game::eyes`, `look` dans `chips/namco.h` (hors des états sauvés) |
| Profil : stats, niveaux, temps | `progress.h` ; `profile`, `levels`, `statistics` dans `menu.h` ; `train`, `watch`, `keepLevel` dans `main.cpp` ; ini, section [Niveaux] : n12 (Normale), f12 (Facile), en ms |
| Liste des niveaux : anneau, glissement, molette | `ring.h` ; `levels` dans `menu.h`, `pickLevel` dans `main.cpp` |
| Démos | `demo.h` : état de départ et directions, dossier `demos` à côté du jeu ; augmenter `Demo::RULES` si la borne ou le mode facile change ; test `test/demo.cpp`. En solo, la borne avance par pas de 1 ms (`Game::tick`) |
| Fin du 255, question du 256 | `applaud`, `completed`, `finish` dans `main.cpp` ; test de tout cela avec la vraie ROM : `test/niveau.cpp` |
| Barre de la super-pastille | `fuel` dans `main.cpp`, `gauge` dans `window.h` ; variable JAUGE en version TEST |
| Vérifier la barre sans ouvrir d'image | `test/barre.py capture.png,part,gris` : place, taille et couleurs mesurées par script |
| Icônes | `app.rc` : 1 = `icon.ico`, affichée partout ; 2 = `icon2.ico`, l'ancienne, au choix dans « Changer d'icône » |
| Mode performance : fond opaque | `View::solid` dans `window.h` |
| Bug du fond manquant au lancement : tout dessin fait avant que la fenêtre soit visible est perdu | `View::lost` redemande une image entière (après `ShowWindow` et dans `WM_PAINT`) |
| Photo du bureau sans le jeu dedans | verrou `shot` dans `window.h` ; variable PHOTO en version TEST : compte dans `photo.txt` |
| Bruit des fantômes en série | `_namco_series` et `NAMCO_CLIMB` dans `chips/namco.h` ; `feast` dans `espace.h` ; mesures et fichiers à écouter : `test/serie.cpp` |
| Boutons du haut en gros pixels | `Icon::pixels` dans `ui.h` ; les autres icônes des réglages : `Icon::draw` |

## Étapes entre deux niveaux (4E04)
0C fini, 0E à 1C clignotement, 1E effacement, 20 intermède, 22 passage au niveau suivant (4E13 + 1), 23 READY, 25 retour à 3. Après une mort : 4.
Manche suivante sans intermède : 4E13 = 0, puis 4E04 = 1E ; à l'étape 23, écrire le niveau voulu (4E13) et sa difficulté (4E0A).
Intermède : étape 20, avancement en 4E06, 4E07 ou 4E08, minuteries en 4C90 à 4CBF. Le passer : tout cela à zéro, puis 4E04 = 22 (`endScene` dans `game.h`, `passScene` dans `main.cpp`, test `test/intermede.cpp`). En ligne : bit 20 des directions, protocole 9.
Places des super-pastilles dans `video_ram` : 64, 78, 384, 398 (case 14 ; pastille 10, vide 40).

## Versions
`X.Y.Z-beta.N` pour les essais, `X.Y.Z` une fois validée, une branche `version-X.Y.Z`. Une bêta passe avant la version finale dans les mises à jour.


## Essais dans le cloud
Wine marche seulement avec un environnement vide : `env -i PATH=/usr/bin:/bin HOME=… WINEPREFIX=… DISPLAY=… wine Test.exe`. Sinon : « free(): invalid pointer ». `--mesure verif` y marche aussi.
