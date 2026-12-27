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
| 4DD2, 4DD3 | place du fruit |
| 4DCB, 4DCC | temps restant de la super-pastille |
| 4DC0 | dessin des fantômes, 0 ou 1 |
| 4E0A, 4E0B | adresse de la difficulté du niveau (la valeur 14 est la dernière) |
| 4EBC | bruits ; valeur 4 = fruit mangé |

Place à l'écran : `x = 240 - x mémoire`, `y = y mémoire + 16`. À deux : `G.duo.spot`.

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
| Son 3D ; sons du menu | `espace.h` ; `sons.h`, `bruits.h` |
| Traductions | `lang.h` |

## Étapes entre deux niveaux (4E04)
0C fini, 0E à 1C clignotement, 1E effacement, 20 intermède, 22 passage au niveau suivant (4E13 + 1), 23 READY, 25 retour à 3. Après une mort : 4.
