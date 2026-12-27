# ReBorneArcade

**English** · [Français](#français)

A player for the 1980 Pac-Man arcade machine, in a modern glass window sitting on your Windows desktop. The game runs unchanged from your own file; only the shell around it is new.

**Fan project, not affiliated with Bandai Namco.** Pac-Man is a trademark of Bandai Namco Entertainment. This repository and its releases contain no ROM, image, music or sound from the game: everything is read from the file you provide. Please never add ROMs here, or links to download them.

### Play
1. Put `ReBorneArcade.exe` in a folder, on 64-bit Windows 10 or 11.
2. Put your own `pacman.zip` next to it (MAME set "pacman", Midway version, 10 files, checked at launch).
3. Start `ReBorneArcade.exe`. Settings are kept next to it in `ReBorneArcade.ini`.

### Features
- Normal difficulty (the exact arcade game) or Easy, speed at 75, 100 or 125 %, one high score per difficulty.
- Two players at the same time: on one PC, on a local network, or online with a code. Both players need the same version.
- Glass background with adjustable opacity and blur, light or dark, neon light, 3D sound.
- Performance mode, frame rate limit, and window animations that can be turned off.
- Six languages: English, French, German, Brazilian Portuguese, Spanish and Italian.

Online codes contain your IP address: only give them to your friend, never post them in public.

At launch, the program asks GitHub for the latest version. It sends nothing about the player and installs nothing without asking.

To build it, use 64-bit MinGW-w64: `build.bat` on Windows, `build.sh` on Linux. Licences of the parts used are listed at the end of this page.

---

# Français

Un lecteur pour la borne d'arcade Pac-Man de 1980, dans une fenêtre moderne en verre, posée sur le bureau Windows. Le jeu tourne tel quel à partir de ton propre fichier, seul l'habillage est neuf.

**Projet de fan, sans lien avec Bandai Namco.** Pac-Man est une marque de Bandai Namco Entertainment. Ce dépôt et les versions publiées ne contiennent ni ROM, ni image, ni musique, ni son du jeu : tout est lu dans le fichier que tu fournis. Merci de ne jamais ajouter de ROM ici, ni de lien pour en télécharger.

## Jouer
1. Mettre `ReBorneArcade.exe` dans un dossier, sous Windows 10 ou 11 en 64 bits.
2. Poser à côté ton propre `pacman.zip` (jeu MAME « pacman », version Midway, 10 fichiers, vérifiés au lancement).
3. Lancer `ReBorneArcade.exe`. Les réglages sont gardés dans `ReBorneArcade.ini`, à côté.

## Ce qu'il y a dedans
Les nouveautés de chaque version sont dans [CHANGELOG.md](CHANGELOG.md).

- Difficulté Normale (la borne exacte) ou Facile, vitesse 75, 100 ou 125 %, un high score pour chaque difficulté.
- Deux joueurs en même temps : sur le même PC, en réseau local ou en ligne avec un code. Les deux joueurs doivent avoir la même version.
- Fond en verre : opacité, flou, clair ou sombre, avec des réglages automatiques.
- Six langues : français, anglais, allemand, portugais du Brésil, espagnol, italien.
- Mode performance pour les PC modestes, et animations de la fenêtre désactivables.
- Néon sous le plateau, son 3D, réverbération calculée sur les murs du labyrinthe.

Les codes du jeu en ligne contiennent l'adresse IP : ne les donner qu'à son ami, pas en public.

## Mises à jour
Au lancement, le programme demande à GitHub quelle est la dernière version publiée. Il ne transmet rien sur le joueur, et n'installe rien sans son accord. Le fichier reçu n'est gardé que si son empreinte SHA-256 est celle annoncée par GitHub.

Pour publier une version : changer les deux lignes de `version.h`, compléter `CHANGELOG.md`, compiler, puis créer une version GitHub avec l'étiquette `v` suivie du numéro (par exemple `v1.1.0`) et y joindre `ReBorneArcade.exe`. Le dépôt doit être public pour que les joueurs la reçoivent.

## Compiler
Avec MinGW-w64 64 bits : `build.bat` sous Windows (par exemple avec MSYS2), `build.sh` sous Linux.

## Fichiers
| Fichier | Rôle |
| --- | --- |
| `main.cpp` | fenêtre, son, clavier, boucle de jeu |
| `menu.h` | menus dessinés avec la police lue dans le fichier |
| `game.h`, `duo.h` | pilotage de la borne, mode Facile, deuxième Pac-Man |
| `online.h`, `session.h` | codes, réseau local, jeu en ligne avec retour en arrière |
| `window.h`, `glass.h`, `panel.h`, `ui.h` | fenêtre en verre, réglages, animations |
| `update.h`, `version.h` | mises à jour et numéro de version |
| `lang.h` | tous les textes, dans chaque langue |
| `neon.h`, `halo.h` | néon : ce qui le renforce, et la lumière sous le plateau |
| `espace.h`, `terrain.h` | son 3D et acoustique des murs |
| `bruits.h`, `sons.h` | sons du menu, tirés de ceux de la borne |
| `roms.h`, `core.c`, `chips/` | lecture du zip et émulateur |
| `test/` | essais, à lancer avec son propre `pacman.zip` |

## Licences des éléments utilisés
- Émulateur : [floooh/chips](https://github.com/floooh/chips), modifié, licence zlib (`chips/LICENSE.txt`).
- Police Inter : licence dans `lib/Inter-LICENSE.txt`.
- `stb_truetype.h` : domaine public.
- Adresses de la mémoire de la borne : commentaires de [paul-franke/Pacman-decompiled](https://github.com/paul-franke/Pacman-decompiled).
