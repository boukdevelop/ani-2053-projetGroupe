# GDD — AN2-J04 « Le taxi contre le benskin »

> Fiche de règles courte et paramétrable (référence directe pour `Sim/Rules.h`).  
> Vue : **2D du dessus** · Plateforme : **Nkentseu / NKCanvas** · Réseau : **Hôte autoritaire (1v1, prêt pour trinôme)**.

---

## 1. Concept et objectif

Deux conducteurs (ou trois en trinôme : 2 taxis + 1 benskin) s'affrontent dans **la même ville simulée** durant une soirée de **180 secondes** (configurable).  
Le gagnant est celui qui termine la soirée avec la **meilleure recette nette** :

- **Taxi** : recette nette = `courses_encaissées + pourboires - dépôt_restant_dû`
- **Benskin** : recette nette = `courses_encaissées + pourboires - pénalités_annulation`

---

## 2. Slots joueurs et rôles (prêt pour trinôme)

| Slot | Rôle par défaut | Description |
|---|---|---|
| `0` | `Taxi1` | Hôte autoritaire (1v1 et trinôme) |
| `1` | `Benskin` | Client 1 (duel 1v1) |
| `2` | `Taxi2` | Client 2 (extension trinôme, inactif en 1v1) |

Les structures de simulation et de protocole sont dimensionnées à **`kMaxPlayers = 3`** dès le départ.

---

## 3. Différences Taxi vs Benskin

| Paramètre | Taxi | Benskin |
|---|---|---|
| Capacité passagers | **3** simultanés | **1** unique |
| Vitesse max à vide (`px/s`) | 190 | 220 |
| Accélération (`px/s²`) | 240 | 360 |
| Rayon de braquage / agilité | Faible | Élevée |
| Ralentissement max en bouchon | **-70 %** | **-25 %** |
| Seuil de détection d'arrêt (`px/s`) | ≤ 25 | ≤ 25 |
| Rayon d'embarquement (`px`) | 46 | 42 |
| Mécanique propre | **Dépôt** (redevance fixe) | **Peur du passager** (`[0..100]`) |

---

## 4. Ville, routes et heures de pointe

- **Carte compacte** : grille urbaine `1280 × 720` unités monde (ex. 4 avenues horizontales × 5 rues verticales), intersections identifiées, blocs de bâtiments infranchissables.
- **Cycle des heures de pointe** (sur un match de 180 s) :
  - `0 → 45 s` : fluide (congestion de base `0.15`)
  - `45 → 105 s` : **Heure de pointe 1** (axes centraux montent progressivement jusqu'à `0.90`)
  - `105 → 135 s` : accalmie (`0.25`)
  - `135 → 175 s` : **Heure de pointe 2** (axes nord/sud + marché jusqu'à `1.00`)
  - `175 → 180 s` : fin de soirée (`0.30`)
- **Effet d'un bouchon d'intensité `c ∈ [0, 1]`** sur la vitesse max effective :
  - Taxi : `v_eff = v_max × (1 - 0.70 × c)`
  - Benskin : `v_eff = v_max × (1 - 0.25 × c)`

---

## 5. Clients communs (cycle de vie)

Un client possède un `id` stable attribué par l'hôte, une position de départ, une destination, un tarif de base et un délai d'attente.

```text
Disponible → Attribue → PrisEnCharge → Livre
     │            │            │
     └→ Expire    └→ Disponible (annulation négociation)
                               └→ Annule (peur benskin = 100)
```

- **Apparition** : contrôlée par l'hôte (PRNG déterministe), max `6` clients visibles simultanément.
- **Durée d'attente** : `25 s` par défaut (affiche un anneau/barre de patience).
- **Attribution** : un joueur s'arrête dans le rayon d'embarquement et envoie une demande ; **seul l'hôte** valide le passage `Disponible → Attribue`.

---

## 6. Négociation du prix

Lorsqu'un client est attribué à un véhicule, une négociation courte démarre (auto-résolue par défaut pour garder le rythme, ou interactive par choix d'offre) :

1. **Tarif de référence (`baseFare`)** :
   - `baseFare = 200 + distance × 1.2` (en FCFA virtuels, arrondi à 50).
   - Multiplicateur heure de pointe : `× (1.0 + 0.5 × congestionGlobale)`.
2. **Trois paliers d'offre** envoyés par le joueur :
   - `Prudent` (`× 0.90` du tarif réf.) : probabilité d'acceptation **100 %**.
   - `Juste` (`× 1.00` du tarif réf.) : probabilité d'acceptation **90 %**.
   - `Gourmand` (`× 1.30` du tarif réf.) : probabilité d'acceptation **55 %**.
3. **Résolution déterministe côté hôte** :
   - Acceptée → `agreedFare = offre`, le client passe à `PrisEnCharge`.
   - Refusée → le client émet une contre-offre à `× 1.05` (1 seule relance) ou redevient `Disponible` si le joueur refuse / délai dépassé (`4 s`).

---

## 7. Dépôt du taxi

Au début de la soirée, chaque **taxi** contracte une **redevance de dépôt** fixe (ex. **`2 500 FCFA`**, configurable).

- À chaque course livrée, la recette brute augmente la **caisse** du taxi.
- Le dépôt dû diminue au fur et à mesure que la caisse le couvre :
  - `depot_restant_du = max(0, depot_initial - caisse_totale)`
  - Une fois le dépôt couvert, chaque FCFA supplémentaire est du **bénéfice net**.
- En fin de soirée, le taxi qui n'a pas couvert son dépôt obtient un score net négatif (ex. `1 800 - 2 500 = -700`).

---

## 8. Peur du passager (benskin)

Chaque passager à bord du benskin possède une jauge de peur `fear ∈ [0, 100]` (initialisée à `10`).

- **Augmentation** :
  - Vitesse > 80 % de `v_max` : `+12 / s`
  - Traversée d'un bouchon dense (`c > 0.5`) à haute vitesse : `+18 / s`
  - Changement de direction brusque / freinage sec : `+8` (ponctuel)
- **Diminution** :
  - Conduite douce (vitesse < 55 % de `v_max`) : `-10 / s`
- **Conséquences à l'arrivée ou en chemin** :
  - `fear < 40` : **pourboire +20 %** sur `agreedFare`.
  - `40 ≤ fear < 80` : tarif convenu sans pourboire.
  - `fear ≥ 80` : malus `-20 %` sur `agreedFare`.
  - `fear == 100` : le passager panique et **annule la course** (pénalité `-100 FCFA`, client perdu).

---

## 9. Audio spatialisé (NKAudio)

Tous les sons sont joués **localement** à partir de l'état synchronisé (jamais de flux audio réseau) :
- Moteur taxi (boucle grave) et moteur benskin (boucle aiguë), pitch modulé par la vitesse.
- Klaxon déclenché par l'action dédiée (`H` / `E`).
- Appels de clients `Disponible` (bip/voix courte périodique).
- Panoramique stéréo calculé par rapport à la caméra/véhicule local : `pan = clamp((source.x - listener.x) / 480.0f, -1.0f, 1.0f)`.
