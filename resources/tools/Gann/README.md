# Exemple Flappy et Gann

Cet exemple autonome entraîne 200 oiseaux à franchir des tuyaux. Chaque oiseau
possède un réseau `Gann` (3 entrées, deux couches cachées de 4 et 2 neurones,
1 sortie) : écart au centre de l'ouverture, distance au prochain tuyau et
vitesse verticale. Une sortie supérieure à 0,5 déclenche un saut. La fitness
combine le temps de survie et un bonus de 500 par tuyau franchi.

La configuration et la logique physique de la simulation sont déclarées dans
`World.hpp` et implémentées dans `World.cpp`.

Les deux programmes construisent une `GannPopulationConfig` transmise à
`FlappyTraining` : taille de population, topologie, fonctions d'activation et
paramètres génétiques. Le nombre de couches cachées et leur taille peuvent être
modifiés, mais le réseau doit conserver exactement 3 entrées et 1 sortie.

`GannPopulation` évalue tous les oiseaux, puis utilise `GannGenetics` pour la
sélection par tournoi, le croisement, la mutation et l'élitisme. Chaque manche
utilise le même parcours reproductible (graine 42) et se termine lorsque tous
les oiseaux sont morts. L'entraînement s'arrête dès qu'un oiseau franchit
1 000 tuyaux au cours d'une même manche, sans limite de durée ni de générations.
La fitness sert à faire évoluer la population, pas à déterminer l'arrêt.
La population et l'oiseau gagnant restent accessibles après cet arrêt ; la
fitness des autres oiseaux correspond alors à leur état à cet instant. Une
progression sur ce parcours ne garantit pas que les réseaux généraliseront à
d'autres parcours.

Depuis ce dossier, avec un compilateur C++23 :

```sh
make
./build/flappy_sim
```

`flappy_sim` exécute la simulation sans fenêtre et ne dépend pas de SDL3. La
cible `make` compile ce programme et la bibliothèque Gann ; si SDL3 est détecté,
elle compile aussi `flappy_demo`. Pour forcer la compilation graphique, installez
SDL3 puis lancez :

```sh
make demo
./build/flappy_demo
```

La bibliothèque peut aussi être compilée seule avec `make build/libgann.a`.

La fenêtre de `flappy_demo` affiche les oiseaux vivants, les tuyaux, la génération
et la vitesse. Espace met en pause ; les flèches haut/bas doublent ou divisent la
vitesse par deux ; Échap ferme la fenêtre. Les statistiques des générations sont
affichées dans le terminal. À l'objectif, le terminal indique l'oiseau gagnant,
la topologie, les fonctions d'activation et les poids et biais du réseau ; un
biais est associé à une entrée de valeur -1. La vitesse initiale est proche de
60 pas par seconde.

Les deux exécutables utilisent le même objectif, 500 tuyaux par défaut. Pour le
fixer à 20 tuyaux :

```sh
./build/flappy_demo --pipes 20
./build/flappy_sim --pipes 20
```

À chaque victoire, le réseau champion est automatiquement sauvegardé au format
Gann2 dans le répertoire `saved_networks` relatif au répertoire courant, sous le
nom `run_YYYY-MM-DD_HH-MM-SS-mmm.gann` (horodatage local, avec les deux-points
remplacés pour garder un nom portable). `--save-best chemin` permet en plus
d'écrire une copie à l'emplacement demandé ; un fichier existant à ce chemin
sera écrasé.

Les tests de Gann et de la simulation nécessitent Catch2 v3, mais pas SDL3 :

```sh
make test
```