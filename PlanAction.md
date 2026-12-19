Je vais relier le cahier des charges aux capacités déjà présentes dans Nkentseu — réseau, rendu, audio, scènes et build — puis proposer un plan par étapes avec les risques techniques explicitement isolés.

Search for `NetworkSession|NetworkDiscovery|NkReliableUDP|NkUdp|NkSocket|SendTo|RecvFrom|...`

Search for `spatial|pan|panning|position.*audio|AudioSource|NkAudio.*3D|SetPosition|Stere...`

Search for `NkCanvasApp|NkRenderWindow|BeginFrame|Display\(|NkRenderer2D|NkSceneManager|c...`

Search for `NK.*Network|NK.*Audio|nkentseudependson|startproject|windowedapp`

Ran terminal command: find Applications -maxdepth 2 -type f \( -name '*.jenga' -o -name '*.md' \) | grep -Ei 'Taxi|benskin|J04|multiplayer|NetWorld' | sort | head -80

Read , lines 1 to 220
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Applications/Pong/src/Pong/Net/NetworkSession.h",
  "view_range": [
    1,
    220
  ]
}

Read , lines 1 to 280
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Applications/Pong/src/Pong/Net/NetworkSession.cpp",
  "view_range": [
    1,
    280
  ]
}

Read , lines 1 to 200
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Kernel/System/NKNetwork/src/NKNetwork/Transport/NkReliableUDP.h",
  "view_range": [
    1,
    200
  ]
}

Read , lines 1 to 220
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Kernel/System/NKNetwork/src/NKNetwork/Transport/NkSocket.h",
  "view_range": [
    1,
    220
  ]
}

Search for `struct AudioSource3D|struct AudioListener3D|Play\(|Submit\(|SetListener|posit...`

Read , lines 1 to 220
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Kernel/Runtime/NKCanvas/src/NKCanvas/Renderer/Core/NkIRenderer2D.h",
  "view_range": [
    1,
    220
  ]
}

# Plan d’action — AN2-J04 « Le taxi contre le benskin »

## Compréhension du jeu

Deux joueurs conduisent dans **la même ville simulée** et se disputent des clients visibles par les deux. Le jeu doit rendre leurs véhicules différents en pratique, pas seulement en apparence :

- **Taxi** : peut prendre plusieurs clients, mais perd du temps dans les embouteillages. Le dépôt et la négociation du prix sont au cœur de son économie.
- **Benskin** : ne prend qu’un client à la fois, mais se faufile mieux. Il faut gérer la peur du passager et sa confiance.
- **Ville vivante** : les bouchons augmentent aux heures de pointe ; les appels des clients et les bruits des véhicules renseignent aussi sur ce qui se passe autour.
- **Multijoueur équitable** : si deux véhicules réclament le même client presque simultanément, **l’hôte décide** et diffuse un résultat unique aux deux jeux.
- **Trinôme** : extension ultérieure avec un deuxième taxi.

L’objectif n’est donc pas simplement de faire rouler deux véhicules en réseau : c’est de créer une course économique et tactique où chaque mode de transport a une vraie stratégie.

## Architecture recommandée avec Nkentseu

Je partirais sur un **jeu 2D vu du dessus**, pour consacrer le temps de l’équipe aux règles, au réseau et à la lisibilité du jeu plutôt qu’à une chaîne 3D complète.

- **Rendu** : NKCanvas et son interface 2D commune aux backends. L’interface `NkIRenderer2D` expose primitives, sprites, textes, vues et redimensionnement.
- **Application et scènes** : reprendre le modèle direct de Pong : une classe d’application, une boucle, puis des scènes et un `SceneManager`. C’est un exemple concret dans `Apps.cpp`, `PongApp.cpp` et `SceneManager.h`.
- **Réseau** : NKNetwork fournit sockets, transport UDP fiable et canaux réseau ; Pong a déjà une couche de session host/client dans [

Ask User
Completed with input: {
  "message": "Avant de figer le plan réseau et le périmètre du prototype, j’ai besoin de trancher deux choix qui changent l’architecture. Je recommande un prototype 2D vue du dessus et une première version jouable sur réseau local, avec un joueur hôte autoritaire; l’accès Internet pourra être ajouté ensuite si nécessaire.",
  "requestedSchema": {
    "properties": {
      "network_scope": {
        "type": "string",
        "title": "Connexion réseau visée",
        "description": "Le sujet exige deux machines, mais ne précise pas si elles seront sur le même LAN/Wi‑Fi ou séparées par Internet.",
        "oneOf": [
          {
            "const": "lan_first",
            "title": "LAN/Wi‑Fi d’abord, Internet plus tard (recommandé)"
          },
          {
            "const": "internet",
            "title": "Internet dès la première version"
          },
          {
            "const": "both",
            "title": "LAN et Internet dès la première version"
          }
        ],
        "default": "lan_first"
      },
      "visual_style": {
        "type": "string",
        "title": "Présentation du jeu",
        "description": "La stack permet les deux; cela influence caméra, carte et effort artistique.",
        "oneOf": [
          {
            "const": "topdown_2d",
            "title": "2D vue du dessus (recommandé pour le prototype)"
          },
          {
            "const": "isometric_2d",
            "title": "2D isométrique"
          },
          {
            "const": "3d",
            "title": "3D"
          }
        ],
        "default": "topdown_2d"
      }
    }
  }
}

Le choix retenu est donc une vue du dessus en 2D et un lancement LAN + Internet dès la première version. Je vérifie les limites réelles de la découverte et du transport réseau existants, car le passage LAN → Internet est le principal risque de planning.

Search for `class NkConnectionManager|StartServer\(|Connect\(|NAT|punch|relay|STUN|UPnP|p...`

Read , lines 1 to 200
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Applications/Pong/src/Pong/Net/NetworkDiscovery.h",
  "view_range": [
    1,
    200
  ]
}

Read , lines 1 to 260
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Applications/Pong/src/Pong/Net/NetworkDiscovery.cpp",
  "view_range": [
    1,
    260
  ]
}

Read , lines 1 to 180
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Applications/Pong/src/Pong/Net/NetProtocol.h",
  "view_range": [
    1,
    180
  ]
}

Read , lines 285 to 375
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Kernel/Runtime/NKAudio/src/NKAudio/NkAudio.h",
  "view_range": [
    285,
    375
  ]
}

Read , lines 1100 to 1235
Completed with input: {
  "path": "/home/boukala/Bureau/Nkentseu/Nkentseu/Kernel/Runtime/NKAudio/src/NKAudio/NkAudio.h",
  "view_range": [
    1100,
    1235
  ]
}

Ask User

Read , lines 660 to 840

Ran tool_search_tool
Completed with input: {
  "query": "semantic code search and symbol lookup across workspace, identify relevant network APIs, gameplay demos, and audio spatialization symbols"
}

Searched codebase for "Dans le dépôt Nkentseu, quels sont les mécanismes réseau disponibles pour des matchs sur Internet (NAT traversal, relay, matchmaker, lobby, discovery LAN) et quelles parties de NkNetwork ou des démos illustrent un serveur autoritaire ? Préciser les limites exactes.", no results
Completed with input: {
  "query": "Dans le dépôt Nkentseu, quels sont les mécanismes réseau disponibles pour des matchs sur Internet (NAT traversal, relay, matchmaker, lobby, discovery LAN) et quelles parties de NkNetwork ou des démos illustrent un serveur autoritaire ? Préciser les limites exactes."
}

Ask User
Completed with input: {
  "message": "Tu as choisi LAN + Internet dès la V1. J’ai vérifié le code réseau : la découverte existante est explicitement LAN-only (`NetworkDiscovery.h`); les API observées couvrent les connexions directes et UDP fiable, mais je n’ai trouvé ni relay ni traversée NAT. Pour que « Internet » fonctionne réellement derrière des routeurs domestiques, il faut choisir la stratégie de connexion. Laquelle inclure au plan ?",
  "requestedSchema": {
    "properties": {
      "internet_transport": {
        "type": "string",
        "title": "Transport Internet V1",
        "description": "Le relay est la recommandation pour une expérience robuste; cela implique toutefois un service hébergé et son exploitation.",
        "oneOf": [
          {
            "const": "relay",
            "title": "Rendez-vous + relay hébergé (recommandé, fiable derrière NAT)"
          },
          {
            "const": "direct",
            "title": "Connexion directe IP/port (simple, mais port forwarding/public IP requis)"
          },
          {
            "const": "nat_punch",
            "title": "Rendez-vous + hole-punching/STUN (plus complexe, pas fiable avec tous les NAT)"
          }
        ],
        "default": "relay"
      }
    }
  }
}

# Plan d’action — AN2-J04, « Le taxi contre le benskin »

## Compréhension du jeu

Un match oppose deux conducteurs dans une ville partagée. Les deux voient les mêmes clients, mais ne jouent pas le même véhicule : le taxi transporte plusieurs passagers et subit davantage les bouchons; le benskin ne prend qu’un client à la fois, mais se faufile plus facilement. Les joueurs négocient les courses et cherchent à obtenir la meilleure recette avant la fin du match.

Le réseau est le point critique : **l’hôte doit être l’unique autorité sur le monde**, notamment quand deux joueurs réclament le même client. Tu as choisi une **vue 2D du dessus** et **LAN + Internet dès la V1**. Le troisième joueur — un deuxième taxi — sera prévu dans la structure, puis ajouté après le cœur 1v1.

## Stack Nkentseu recommandée

Pour ce jeu 2D, je partirais sur :

- **NKCanvas** pour la fenêtre de jeu et le rendu 2D : `NkIRenderer2D.h`.
- **NKNetwork** pour sessions, messages et transport : `NkConnection.h` et `NkReliableUDP.h`.
- **NKAudio** pour les moteurs, appels, klaxons et leur spatialisation : `NkAudio.h`.
- **NKFont**, **NKImage**, **NKTime**, **NKLogger** et **NKContainers** selon les besoins du prototype.

Le manifeste `Pong.jenga` est un bon exemple de dépendances Jenga pour une application utilisant NKCanvas, NKAudio et NKNetwork. Je ne commencerais **pas** par Noge/NKRenderer : pour ce jeu 2D, le chemin direct NKCanvas, illustré par Pong, évite d’ajouter la pile de rendu 3D.

## Point réseau à traiter en premier

Le code existant fournit des connexions directes et des canaux fiables/non fiables. En revanche, la découverte de `NetworkDiscovery.h` est explicitement **LAN uniquement**. Je n’ai pas trouvé de relay ni de traversée NAT dans les fichiers réseau consultés.

Pour tenir l’objectif Internet dès la V1, le plan doit donc inclure un **service de rendez-vous et un relay hébergé**. Le service trouve la partie et fait transiter les paquets quand une connexion directe n’est pas possible; **il ne décide pas du gameplay**. Le joueur hôte reste l’autorité. C’est une nouvelle dépendance d’infrastructure à prototyper tôt, pas une capacité acquise de Nkentseu.

## Plan par étapes

### 0. Fixer les règles et le périmètre du match

Avant de construire les systèmes, formaliser une courte fiche de règles :

- durée du match et condition de victoire par recette;
- fonctionnement de la négociation du prix;
- montant du dépôt du taxi et conditions de restitution;
- effet de la peur du passager sur le benskin;
- heures de pointe, génération et disparition des clients;
- attribution des rôles au lancement et déconnexion de l’hôte.

Ces règles ne sont pas déterminées par le code existant : les définir maintenant évitera d’enfouir des choix de gameplay dans le protocole réseau.

### 1. Faire un prototype réseau à deux machines

Avant de développer toute la ville, valider une boucle minimale de connexion :

1. Créer le nouveau projet d’application sous `Applications/` avec un manifest `.jenga`.
2. Connecter deux machines sur le même LAN et échanger état de session et commandes.
3. Faire une preuve de concept Internet avec le service de rendez-vous et le relay.
4. Vérifier pertes, latence, reconnexion et fermeture propre.

Nkentseu expose `StartServer`, `Connect` et des canaux fiables/non fiables dans `NkConnection.h` et `NkReliableUDP.h`. Pong fournit un exemple de gestion de session dans `NetworkSession.h`, mais son code de découverte ne remplace pas le relay Internet.

**Critère de sortie :** deux joueurs peuvent rejoindre la même partie en LAN et via Internet avant d’investir dans le contenu complet.

### 2. Construire la simulation indépendante du rendu

Créer un modèle de jeu testable sans fenêtre :

- état du match et joueurs;
- carte compacte et routes;
- véhicules avec capacités taxi/benskin;
- clients communs dotés d’un identifiant stable;
- bouchons et heures de pointe;
- offres, négociations et courses;
- recettes, dépôt et satisfaction/peur.

Faire évoluer le monde à pas fixe et avec un générateur aléatoire contrôlé par l’hôte. NKentseu propose un ECS générique dans `NkWorld.h`, mais je garderais d’abord la simulation en types et systèmes propres au jeu : cela rend l’autorité réseau et les tests plus explicites. L’ECS pourra être introduit si le nombre d’entités ou de systèmes le justifie.

### 3. Établir le protocole autoritaire

Reprendre le principe de Pong — hôte autoritaire — sans réutiliser son protocole de jeu tel quel. Son document `NetProtocol.h` décrit une simulation côté hôte et des messages client→hôte.

Pour AN2-J04 :

- les clients envoient des **commandes** : accélérer, tourner, s’arrêter, proposer un prix, réclamer un client;
- l’hôte valide les commandes et simule véhicules, clients, trafic et argent;
- l’hôte diffuse des snapshots et des événements confirmés;
- le client peut prédire l’affichage de son véhicule, puis se corriger à partir des états hôte;
- les actions décisives utilisent un canal fiable; les mises à jour fréquentes de position utilisent un canal adapté à l’état récent.

Pour la course au même client, le serveur garde un état unique du client (`disponible → attribué → pris en charge → livré`). Il traite les demandes dans un ordre défini côté hôte; si elles tombent dans le même tick, un départage déterministe complète la règle. Seule la confirmation de l’hôte change l’état visible comme acquis. Cela empêche que les deux clients pensent avoir pris le même passager.

### 4. Ajouter les mécaniques dans l’ordre du jeu

Construire des tranches jouables successives :

1. conduite et arrêt près d’un client;
2. clients visibles pour les deux joueurs et prise confirmée par l’hôte;
3. négociation du prix et calcul de recette;
4. capacité multi-passagers du taxi et limite d’un client pour le benskin;
5. bouchons aux heures de pointe, avec ralentissement différencié;
6. dépôt du taxi et peur/satisfaction du passager du benskin;
7. score final, écran de résultat et relance.

Garder les règles et paramètres de simulation distincts du rendu. Cela facilitera les tests d’équilibre sans toucher au réseau ou aux scènes.

### 5. Construire l’expérience 2D

Prévoir des scènes séparées : menu, connexion/lobby, match, résultats. Le modèle de pile de scènes de Pong est illustré par `SceneManager.h`.

Commencer avec une seule zone urbaine lisible, une caméra du dessus, des repères clairs pour les clients et les courses, puis améliorer l’interface et l’ambiance. `PongApp.cpp` montre un usage réel de `NkRenderWindow` et de la boucle NKCanvas.

### 6. Ajouter l’audio et la finition

L’audio doit être joué localement à partir des événements et positions du monde synchronisé — pas transmis comme un flux audio de jeu. NKAudio fournit `VoiceParams.pan`, `SetPan` et des sources 3D dans `NkAudio.h`. On peut calculer le panoramique selon la position relative à la caméra, puis utiliser la spatialisation 3D si elle apporte un bénéfice à l’écoute.

Prévoir des tests d’écoute pour moteurs, klaxons et appels de clients, ainsi que des options de volume et de coupure audio.

### 7. Étendre au trinôme et valider

Dimensionner les structures de joueurs pour trois places dès le début, mais livrer d’abord le 1v1 taxi contre benskin. Ensuite, ajouter le troisième joueur comme second taxi et tester :

- trois clients réseau et les rôles;
- trois demandes concurrentes pour un même client;
- perte/reconnexion d’un joueur;
- comportement du match si l’hôte quitte;
- fonctionnement LAN et relay Internet sur plusieurs configurations réseau.

## Découpage conseillé

| Jalon | Résultat vérifiable |
|---|---|
| Règles + spike réseau | Deux machines connectées en LAN et via relay |
| Simulation 1v1 | Conduite et règles testées sans rendu |
| Autorité réseau | Une seule attribution même lors d’une demande simultanée |
| Vertical slice | Une course complète par véhicule, du client à la recette |
| Match complet | Trafic, négociation, score et résultats |
| Finition | Audio spatialisé, interface, reprise après coupure |
| Trinôme | Ajout du deuxième taxi sans changer le modèle d’autorité |

**Recommandation de priorité :** le premier livrable devrait être le spike réseau LAN + relay, suivi d’une seule course jouable et vérifiable. Le risque principal n’est pas le rendu 2D : c’est de prouver tôt que le relay Internet s’intègre au transport Nkentseu et que les deux clients convergent vers l’état autoritaire de l’hôte.# Plan d’action — AN2-J04 « Le taxi contre le benskin »

## Décisions retenues

- **Jeu 2D vue du dessus**, pour concentrer l’effort sur les déplacements, les clients et les courses plutôt que sur un pipeline 3D.
- **LAN et Internet dès la V1**.
- **Un hôte autoritaire** tranche les actions de jeu; un service hébergé de rendez-vous/relay rend les parties Internet accessibles derrière les routeurs.
- Le mode **3 joueurs** est prévu dans le modèle dès le départ : hôte taxi, benskin et second taxi. On le stabilise après le duel à deux.

## Stack Nkentseu recommandée

Je partirais sur **NKCanvas + NKNetwork + NKAudio**, avec **NKECS** pour les entités et systèmes du monde, ainsi que NKFont/NKImage pour l’interface et les assets. **Noge/NKRenderer ne sont pas nécessaires** pour cette version 2D : NKCanvas suffit et évite d’embarquer les couches de rendu 3D.

C’est cohérent avec les dépendances de l’application Pong dans `Pong.jenga`. Son architecture fournit de bons exemples pour le rendu et les scènes dans `PongApp.cpp`, et pour le cycle de boucle dans `Apps.cpp`.

## Plan par étapes

### 0. Verrouiller les règles du jeu

Avant le contenu, écrire une fiche de règles courte qui répond sans ambiguïté à ces questions :

- Comment un client apparaît-il, combien de temps reste-t-il disponible, et quand disparaît-il ?
- Comment se déroule la négociation du prix ? Quel est le rôle exact du dépôt taxi ?
- Comment la peur du passager influe-t-elle sur le benskin : confort, risque de refus, récompense ?
- Comment sont calculés recette, pénalité et score final ?
- Quand et comment les embouteillages apparaissent-ils aux heures de pointe ?

**Ne pas inventer ces valeurs pendant le développement** : les rendre configurables pour pouvoir tester l’équilibrage.

### 1. Faire en premier un spike réseau Internet

C’est le risque principal. Le code de découverte Pong indique explicitement que le broadcast est **LAN uniquement** et qu’il faudra un matchmaker pour Internet dans `NetworkDiscovery.h`. Les APIs observées de NKNetwork couvrent sockets, connexions et transport fiable, notamment `NkSocket.h` et `NkReliableUDP.h`, mais je n’ai pas trouvé de relay ou de traversée NAT existants.

Le spike doit donc valider, sur **deux réseaux distincts** :

1. création d’une partie et code de session ;
2. connexion des joueurs au service de rendez-vous/relay ;
3. transfert de messages bidirectionnels ;
4. retour au lobby si l’hôte ou un joueur se déconnecte.

Je recommande que le relay ne simule pas le jeu : **il achemine les messages, l’hôte reste l’autorité gameplay**. Le chemin LAN peut utiliser la connexion directe; le chemin Internet passe par le relay. L’intégration avec le transport NKNetwork devra être prouvée avant de construire le reste autour de cette hypothèse.

### 2. Construire une tranche jouable locale

Créer un nouveau projet Jenga sous `Applications/AN2J04TaxiBenskin/` — nom à confirmer — et un squelette avec :

- fenêtre et boucle d’application ;
- carte 2D simple ;
- un taxi et un benskin contrôlables ;
- un client commun, ramassé puis livré ;
- calcul d’une recette et écran de fin.

Garder le cycle de jeu séparé du rendu : le rendu affiche l’état, il ne décide pas qui a gagné le client. Pour l’ECS, `NkWorld.h` fournit le monde générique, tandis que `NkSystem.h` donne les hooks et phases de système. Je garderais ces mises à jour sur le thread du jeu.

### 3. Faire le duel LAN autoritaire

S’appuyer sur l’exemple de session de Pong dans `NetworkSession.h` et sur son protocole documenté dans `NetProtocol.h`, sans reprendre ses paquets tels quels : celui-ci documente une hypothèse little-endian.

Le client envoie ses **inputs** et demandes d’action; l’hôte simule et diffuse l’état confirmé. Séparer :

- **fiable et ordonné** : attribution d’un client, négociation, dépôt, début/fin de course et recette ;
- **fréquent et remplaçable par le plus récent** : commandes de conduite et positions.

#### Arbitrage du client disputé

Traiter cette règle comme un invariant central :

1. le client est d’abord marqué `Disponible` ;
2. l’hôte collecte et valide les demandes de prise ;
3. à chaque tick serveur, il attribue le client à **un seul** joueur, selon l’ordre de réception serveur ;
4. en cas d’égalité dans le même tick, appliquer une règle de départage déterministe ;
5. l’hôte diffuse le résultat — gagnant et refus pour les autres — avec un numéro de version d’état.

Les clients peuvent afficher une réponse provisoire, mais ne doivent jamais attribuer eux-mêmes un client.

### 4. Ajouter la ville, le trafic et les règles distinctives

Une fois le duel validé, compléter progressivement :

- carte de routes et intersections ;
- clients communs au match, générés par l’hôte ;
- paramètres différents pour taxi et moto-taxi : capacité, vitesse et effet des bouchons ;
- heures de pointe et congestion ;
- négociation, dépôt taxi et peur du passager benskin ;
- score de fin de soirée.

Le temps, l’aléatoire et les transitions qui affectent le score doivent être autoritaires. Les messages réseau peuvent transporter les événements importants, mais le jeu doit pouvoir reconstruire l’état depuis les snapshots reçus.

### 5. Intégrer le relay et tester la V1 Internet

Faire fonctionner le même match sur relay avant la sortie V1; ne pas considérer la découverte LAN comme une solution Internet. Tester au minimum :

- joueurs sur le même LAN ;
- joueurs sur des réseaux distincts ;
- perte et retard de paquets ;
- déconnexion/reconnexion ;
- demandes de prise simultanées ;
- hôte qui quitte pendant une course.

### 6. Ajouter l’audio et la présentation

Créer les scènes menu, lobby, partie et résultats, sur le modèle de pile de scènes observable dans `SceneManager.h`.

NKAudio expose `VoiceParams.pan`, `AudioSource3D`, `SetSourcePosition` et `SetPan` dans `NkAudio.h`. On pourra ainsi placer klaxons, appels et moteurs selon leur position dans la ville. Chaque machine joue localement les sons issus de l’état du jeu; on synchronise des événements de jeu, pas des flux audio.

### 7. Étendre à trois joueurs et peaufiner

Prévoir dès les structures de session jusqu’à trois joueurs et des rôles configurables. Ensuite ajouter le second taxi, vérifier les courses et arbitrages à trois, puis équilibrer les recettes et les temps de trajet.

## Critères de réussite

- Un client disputé ne peut jamais être attribué à deux joueurs.
- Les deux joueurs convergent vers le même état après une prise simultanée.
- Une partie se lance sur LAN **et** via relay Internet.
- Les recettes et règles de véhicule sont calculées par l’hôte.
- Le mode à trois joueurs ajoute un second taxi sans changer les règles d’autorité.

**Point à traiter avant de coder le gameplay réseau :** le service relay doit être disponible, ou au moins prototypé. C’est la seule capacité essentielle de la V1 qui n’apparaît pas comme déjà fournie par les composants Nkentseu examinés.