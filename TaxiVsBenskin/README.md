# AN2-J04 — Le taxi contre le benskin (Standalone)

Projet **100 % indépendant** du dossier `Nkentseu` : tu peux déplacer le dossier `TaxiVsBenskin` n'importe où sur Kali Linux Purple et le compiler avec `jenga` dans le `PATH`.

## Dépendances système (Kali Linux Purple)
Utilise uniquement les bibliothèques déjà présentes : `clang++`, `libX11`, `libGL` (GLX), `pthread`, `libm`.

## Compiler avec Jenga

```bash
cd TaxiVsBenskin
jenga build --config Debug --platform linux
# ou en Release :
jenga build --config Release --platform linux
```

## Lancer le jeu

```bash
./Build/Bin/Debug-Linux/TaxiVsBenskin/TaxiVsBenskin
# ou en Release :
./Build/Bin/Release-Linux/TaxiVsBenskin/TaxiVsBenskin
```

## Auto-test headless (sans fenêtre)

```bash
./Build/Bin/Debug-Linux/TaxiVsBenskin/TaxiVsBenskin --selftest
```

## Contrôles locaux (1v1)
- **Taxi (jaune, slot 0)** : `W/S/A/D` conduire · `Espace` frein · `E` réclamer client / accepter offre juste
- **Benskin (cyan, slot 1)** : `Flèches` conduire · `Shift droit` frein · `Entrée` réclamer client / accepter offre juste
- **Global** : `R` réinitialiser · `Échap` quitter

## Tests unitaires de la simulation

```bash
clang++ -std=c++17 -Wall -Wextra -Isrc src/Sim/Simulation.cpp tests/test_sim.cpp -o /tmp/test_sim && /tmp/test_sim
```
