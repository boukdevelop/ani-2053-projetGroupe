# Protocole réseau — AN2-J04 « Le taxi contre le benskin »

> Architecture : **hôte autoritaire** (slot `0`, `Taxi1`) + clients (`slot 1` = `Benskin`, `slot 2` = `Taxi2`).  
> Transport : **NKNetwork** (`NkConnectionManager` + `NkReliableUDP` / 4 canaux).  
> Encodage : `#pragma pack(push, 1)`, **little-endian** (plateformes cibles x86_64/ARM64 ; à convertir en `NkHToN*` si port big-endian).

---

## 1. En-tête commun et constantes

| Constante | Valeur | Rôle |
|---|---|---|
| `kProtoMagic` | `0x5442` (`"TB"`) | Signature des paquets TaxiVsBenskin |
| `kProtoVersion` | `1` | Version de compatibilité (rejet immédiat si mismatch) |
| `kMaxPlayers` | `3` | `Taxi1`, `Benskin`, `Taxi2` |
| `kMaxClients` | `12` | Limite mémoire des clients dans un snapshot |
| `kMaxTrafficZones` | `6` | Zones d'embouteillage répliquées |
| `kSimTickRateHz` | `30` | Tick fixe de simulation hôte (`dt = 1/30 s`) |
| `kSnapshotRateHz` | `20` | Fréquence d'envoi des snapshots d'état |

```cpp
struct PktHeader {
    uint16 magic;     // kProtoMagic (0x5442)
    uint8  version;   // kProtoVersion (1)
    uint8  type;      // NetMsgType
    uint32 seq;       // séquence émetteur
    uint32 tick;      // tick de simulation hôte (0 si client)
}; // 12 octets
```

---

## 2. Attribution des canaux `NkReliableUDP`

| Canal NKNetwork | Messages | Garantie |
|---|---|---|
| `Sequenced` | `Input`, `Snapshot` | Seul le plus récent compte ; aucune attente sur perte |
| `ReliableOrdered` | `Hello`, `AssignRole`, `MatchStart`, `MatchEnd`, `ClaimRequest`, `ClaimResult`, `NegotiateOffer`, `NegotiateResult`, `TripEvent` | Livraison garantie dans l'ordre exact |
| `Unreliable` | `HornEvent` | Cosmétique / audio, latence minimale |

---

## 3. Catalogue des messages (`NetMsgType`)

| ID | Nom | Sens | Description |
|---|---|---|---|
| `1` | `Hello` | Client → Hôte | Version protocole, pseudo, préférence de rôle |
| `2` | `AssignRole` | Hôte → Client | Slot attribué (`0..2`), rôle, `seed` du match |
| `3` | `MatchStart` | Hôte → Tous | Début officiel du match + règles (`MatchRules`) |
| `4` | `MatchEnd` | Hôte → Tous | Scores finaux et vainqueur |
| `5` | `Input` | Client → Hôte | Commandes (`throttle`, `steer`, `brake`, `horn`) |
| `6` | `ClaimRequest` | Client → Hôte | Demande de prise en charge d'un `clientId` |
| `7` | `ClaimResult` | Hôte → Tous | Verdict unique (`Approved` / `Denied` + raison + `stateVersion`) |
| `8` | `NegotiateOffer` | Client → Hôte | Choix de palier (`Prudent` / `Juste` / `Gourmand` / `AcceptCounter` / `Decline`) |
| `9` | `NegotiateResult` | Hôte → Tous | Prix accepté, contre-offre ou remise en disponibilité |
| `10` | `TripEvent` | Hôte → Tous | `PickedUp`, `Delivered`, `CancelledByFear`, `Expired` + montant/pourboire |
| `11` | `Snapshot` | Hôte → Tous | État complet compact (temps, congestion, véhicules, clients) |
| `12` | `HornEvent` | Hôte → Tous | Position `(x, y)` et slot émetteur pour klaxon spatialisé |

---

## 4. Point critique : arbitrage d'un client disputé

Quand deux (ou trois) véhicules s'arrêtent pour le même client presque au même instant, **aucun client ne s'attribue jamais le passager localement**.

### Flux d'arbitrage (hôte uniquement)

1. Le client détecte qu'il est arrêté dans le rayon d'embarquement d'un client `Disponible` et envoie `ClaimRequest(clientId, clientTick)`.
2. L'hôte empile toutes les `ClaimRequest` reçues pour le tick serveur courant `T`.
3. À la fin du tick `T`, `ClaimArbiter::ResolveClaims()` traite chaque `clientId` disputé :
   - **Éligibilité** : client en état `Disponible`, véhicule non plein, véhicule arrêté (`vitesse ≤ stopSpeedThreshold`), distance `≤ pickupRadius`.
   - **Départage déterministe** si plusieurs demandes éligibles arrivent dans le même tick :
     1. Plus petite distance au client (`distSq`) ;
     2. En cas d'égalité stricte (`|d1 - d2| < 0.01f`), `arrivalOrder` (ordre de réception serveur) ;
     3. Ultime départage stable : plus petit `playerSlot`.
4. Le gagnant reçoit `ClaimResult(Approved)`, les autres reçoivent `ClaimResult(Denied, ReasonAlreadyClaimed)`.
5. L'état du client passe à `Attribue` avec `stateVersion++` et est diffusé **à tous les joueurs**.

### Codes de refus (`ClaimDenyReason`)

- `None` (0) — demande acceptée
- `ClientNotAvailable` (1) — déjà pris, en négociation ou expiré
- `AlreadyClaimed` (2) — perdu un départage simultané dans le même tick
- `VehicleFull` (3) — capacité atteinte (3 taxi / 1 benskin)
- `VehicleNotStopped` (4) — vitesse > seuil d'arrêt
- `TooFar` (5) — hors du rayon d'embarquement
- `InvalidPlayer` (6) — slot inconnu ou inactif

---

## 5. Résilience et déconnexions

- **Perte / retard de paquets** : les `Snapshot` périodiques (20 Hz) écrasent les dérives visuelles ; les événements critiques (`ClaimResult`, `NegotiateResult`, `TripEvent`) transitent sur `ReliableOrdered`.
- **Déconnexion d'un client** : son véhicule s'arrête ; les clients `Attribue` à lui redeviennent `Disponible` après timeout (`3 s`) ; les passagers `PrisEnCharge` sont annulés sans pénalité pour les autres joueurs.
- **Déconnexion de l'hôte** : les clients détectent le timeout `NkConnectionManager` (10 s) et retournent au lobby avec un message explicite.

---

## 6. LAN et Internet

- **LAN** : `NkConnectionManager::StartServer` / `Connect` + découverte locale par broadcast UDP (`NkDiscovery`, port `7778`, magic propre `"TXBK"` distinct de `"PONG"`).
- **Internet** : comme `NKNetwork` ne fournit ni relay ni traversée NAT intégrée, la V1 Internet repose soit sur une connexion directe (IP publique / port forwarding), soit sur un petit **relay UDP externe** qui transfère les paquets `PktHeader` sans simuler le jeu (l'hôte reste autoritaire).
