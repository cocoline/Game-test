# KERNEL QUEST — un RPG au cœur de la machine

RPG au tour par tour sur le thème de l'informatique, développé en **C++ pour Unreal Engine 5**.

Vous incarnez **Root**, le dernier processus de sécurité encore actif chez NeoCorp. Le réseau de l'entreprise est infesté de menaces : bugs, spams, vers, chevaux de Troie, rançongiciels… Votre mission : remonter du Bureau jusqu'au Noyau du système et éliminer la faille à l'origine de tout, **le Zéro-Day**.

> Le projet ne contient **aucun asset binaire** (`.uasset` / `.umap`). Tout est généré par le code : le monde 3D (à partir de cartes ASCII et des formes de base du moteur), l'interface (dessinée sur le Canvas du HUD), les combats et tout le contenu. Il s'ouvre et se joue tel quel.

---

## Lancer le jeu

**Prérequis :** Unreal Engine **5.3 ou plus récent** (le projet cible la 5.4), et un compilateur C++ : Visual Studio 2022 sous Windows, Xcode sous macOS, clang sous Linux.

1. Clic droit sur `KernelQuest.uproject` → **Generate Visual Studio project files**. Si votre version du moteur n'est pas la 5.4, choisissez-la via **Switch Unreal Engine version**.
2. Double-cliquez sur `KernelQuest.uproject` et acceptez la compilation du module `KernelQuest`. Vous pouvez aussi ouvrir la solution et compiler la cible `KernelQuestEditor` en *Development Editor*.
3. Dans l'éditeur, cliquez sur **Play**. Pour la meilleure expérience, utilisez **Play → Standalone Game** ou **New Editor Window**.

Le jeu démarre sur la map vide `/Engine/Maps/Entry` avec le GameMode `AKQGameMode` (voir `Config/DefaultEngine.ini`), puis construit tout le reste à l'exécution.

Pour créer une version distribuable : **Platforms → Windows/Linux → Package Project**. Les formes de base et les polices du moteur sont déjà incluses dans le *cook* via `Config/DefaultGame.ini`.

## Commandes

| Action | Clavier | Manette |
|---|---|---|
| Se déplacer / naviguer | ZQSD (AZERTY), WASD (QWERTY) ou flèches | Croix directionnelle / stick gauche |
| Interagir / valider | Entrée, Espace ou E | A (Croix) |
| Annuler / retour | Échap ou Retour arrière | B (Rond) |
| Menu | Tab, I, M ou Échap | Start |

Pour parler à un PNJ, ouvrir un coffre ou utiliser un terminal : placez-vous devant et appuyez sur **E**. Vous pouvez aussi appuyer une seule fois dans sa direction.

---

## Le jeu

### Trois classes jouables

| Classe | Profil | Spécialités |
|---|---|---|
| **Développeur Full-Stack** | Équilibré | Débogage, Refactoring (soin), Compilation -O3 (Overclock), Déploiement continu (zone), Réécriture totale… |
| **Administrateur Système** | Tank (PV et défense élevés) | Ping de la mort, Pare-feu (Bouclier), Quarantaine (gel), Patch Tuesday (zone), `sudo kill -9`… |
| **Hacker Éthique** | Rapide, critiques fréquents | Injection SQL, Proxy furtif, Phishing inversé (infection), DDoS (zone), Exploit inédit… |

Chaque classe possède **7 compétences**, débloquées du niveau 1 au niveau 14. Le niveau maximum est 20.

### Statistiques

- **PV** : points de vie. À 0, c'est le *Kernel Panic*.
- **RAM** : ressource consommée par les compétences.
- **CPU** : attaque.
- **Pare-feu** : défense.
- **Bande passante** : esquive et chance de fuite.
- **Chance** : pourcentage de coup critique (×1,6).

### Combat au tour par tour

- Commandes : **Attaquer**, **Compétences**, **Objets**, **Fuir** (impossible contre un boss).
- **Faiblesses élémentaires** : chaque menace est faible au *Logiciel*, au *Réseau* ou au *Matériel*. Viser la faiblesse inflige +50 % de dégâts.
- **Altérations d'état** :
  - **Infecté** : perd 6 % de ses PV par tour.
  - **Gelé** : « écran bleu », perd son tour.
  - **Bouclier** : défense ×1,8.
  - **Overclock** : attaque ×1,35.
- Les menaces ont leurs propres capacités : infection, gel, vol de RAM, coups lourds, auto-réparation.
- Formule de dégâts : `A² / (A + D)`, avec une variance de ±10 %, les critiques et les faiblesses.
- La victoire rapporte de l'XP, des octets (la monnaie du jeu) et parfois du butin. La montée de niveau restaure intégralement PV et RAM.

### Monde (4 zones)

| Zone | Menaces | Boss |
|---|---|---|
| **Le Bureau** (hub) | — | — |
| **Le Réseau Local** | Bug mineur, Spam, Cookie traqueur, Pop-up publicitaire | Le Bug Originel |
| **Le Datacenter** (Clé SSH requise) | Ver réseau, Cheval de Troie, Adware, Keylogger | Rançongiciel Cryptor |
| **Le Noyau** (Certificat Root requis) | Rootkit, Botnet zombie, Fuite mémoire, Glitch quantique | **Le Zéro-Day** (boss final) |

Chaque zone contient aussi :

- des **PNJ** marqués d'un symbole : `!` pour les quêtes, `$` pour les marchands, `+` pour les soins ;
- des **coffres** (archives compressées) ;
- des **terminaux de sauvegarde verts** (SAVE), qui sauvegardent la partie et restaurent PV et RAM ;
- des **zones de rencontres aléatoires** (dalles plus sombres).

### Quêtes

- **Principales :** *Le Bug Originel* → *Rançon numérique* → *Kernel Panic*. Elles débloquent la Clé SSH puis le Certificat Root.
- **Secondaires :** *Boîte de réception saturée* (Kévin le stagiaire), *Consentement non recueilli* (Inès, juriste RGPD), *Contamination* (Grace, technicienne), *Ramasse-miettes* (le Processus orphelin).

### Objets et équipement

- **Consommables :** Café, Double espresso, Boisson énergisante, Patch de sécurité, Kit de restauration, Bombe logique.
- **Armes (CPU) :** du Clavier à membrane au Clavier RGB légendaire, en passant par le Fer à souder sacré.
- **Armures (Pare-feu) :** du T-shirt geek à l'Armure en fibre optique.
- Trois marchands. On peut **acheter** et **revendre** à moitié prix.

### Autres fonctionnalités

- Menu complet avec six onglets : Statut, Objets, Équipement (avec comparaison), Compétences, Quêtes, Système.
- Sauvegarde et chargement (`USaveGame`), option *Continuer* sur l'écran titre.
- Game over façon écran bleu : redémarrage au Bureau (perte de la moitié des octets) ou rechargement de la sauvegarde.
- Écran de fin avec statistiques (temps de jeu, combats, niveau…).
- Minicarte, suivi des quêtes en cours, notifications, transitions en fondu.

### Style graphique low poly

Tout le décor et les personnages sont des **meshes low poly générés par le code** : des facettes planes et des couleurs unies, sans aucun asset importé.

- Chaque zone est une **île flottante** posée dans le vide, avec un relief facetté, des falaises et du décor autour de la carte :
  - le Bureau a des plantes en pot ;
  - le Réseau Local a des arbres d'automne ;
  - le Datacenter a des baies de serveurs ;
  - le Noyau a des cristaux.
- Les murs sont des blocs de hauteurs variées, coiffés d'un chanfrein. Le flux de données a une surface d'eau facettée. Les zones de rencontres sont couvertes de hautes herbes.
- Le héros et les PNJ ont des corps hexagonaux et des têtes à 20 faces. Les accessoires dépendent du rôle :
  - les donneurs de quête portent une casquette ;
  - les marchands portent une caisse dans le dos ;
  - les soigneurs sont des programmes, avec une antenne, une visière et une croix ;
  - les sages portent un chapeau pointu et une barbe.
- Les boss sont des noyaux hérissés de pointes, avec un œil. Les coffres, les terminaux et les téléporteurs ont aussi leur modèle.
- Le héros se dandine en marchant et respire au repos.

Ce rendu utilise le plugin **ProceduralMeshComponent**, livré avec Unreal Engine et activé dans `KernelQuest.uproject`.

### Musique et bruitages

Tout le son est **synthétisé par le code** au lancement du jeu, façon console 8 bits. Il n'y a aucun fichier audio.

- **11 musiques** : écran titre, une par zone (Bureau, Réseau Local, Datacenter, Noyau), combat, boss, jingle de victoire, game over et fin. Chaque mélodie est composée à partir d'une grille d'accords et d'une graine fixe : elle est donc identique à chaque partie.
- **21 bruitages** : curseur, validation, dialogue, coups, critiques, esquives, soins, altérations, coffres, pièces, sauvegarde, téléporteurs, rencontres, montée de niveau, quête terminée…
- **Réglage du volume** : menu → onglet *Système* → *Volume musique* / *Volume effets*. Chaque appui fait passer le volume de 100 à 75, 50, 25, puis 0 %. Les réglages sont conservés entre les parties.

---

## Architecture du code

Tout se trouve dans `Source/KernelQuest/` :

| Fichier | Rôle |
|---|---|
| `KQTypes.h` | Énumérations, statistiques, structures de sauvegarde (`FKQGameData`) |
| `KQUtils.h` | Utilitaires : conversion case → monde, noms et couleurs des éléments et altérations |
| `KQDatabase.h/.cpp` | **Tout le contenu du jeu** : classes, compétences, objets, menaces, quêtes, cartes ASCII |
| `KQGameMode.h/.cpp` | Machine à états (titre, exploration, dialogue, combat, menu, boutique, game over, fin), quêtes, progression, inventaire, sauvegarde |
| `KQCombat.h/.cpp` | Moteur de combat au tour par tour (actions, IA ennemie, altérations, récompenses) |
| `KQLowPoly.h/.cpp` | Générateur de meshes low poly : pavés, prismes, icosaèdres, personnages complets |
| `KQWorldBuilder.h/.cpp` | Construit le monde 3D low poly à partir de la carte ASCII (île, murs, décor par zone, PNJ, boss, étiquettes, éclairage) |
| `KQPlayerPawn.h/.cpp` | Héros : déplacement case par case animé, caméra isométrique |
| `KQPlayerController.h/.cpp` | Entrées clavier (AZERTY et QWERTY) et manette |
| `KQHUD.h/.cpp` | Toute l'interface, dessinée sur le Canvas |
| `KQSaveGame.h/.cpp` | Objet de sauvegarde |
| `KQSynth.h/.cpp` | Synthétiseur chiptune en C++ standard : séquenceur, compositeur de mélodies, bruitages |
| `KQAudio.h/.cpp` | Diffuse le son dans Unreal (`USoundWaveProcedural`), règle les volumes |

### Ajouter du contenu

Tout se passe dans `KQDatabase.cpp` :

- **Une menace** : un appel `Add(...)` dans `BuildEnemies()`, puis son identifiant dans le `EnemyPool` d'une carte.
- **Un objet** : un appel `Add(...)` dans `BuildItems()`, puis son identifiant dans les `ShopItems` d'un marchand ou dans un coffre.
- **Une quête** : un bloc dans `BuildQuests()`, puis son identifiant dans la liste `Quests` d'un PNJ.
- **Une carte** : un nouveau bloc dans `BuildMaps()`. Légende ASCII :
  - `#` mur, `.` sol, `,` zone de rencontres ;
  - `~` flux de données (infranchissable), `T` obstacle ;
  - `C` coffre, `S` terminal de sauvegarde, `B` boss ;
  - `1`–`9` PNJ (index dans `Npcs`), `a`–`z` téléporteurs (définis dans `Warps`).

### Modifier la musique

Dans `KQSynth.cpp`, la fonction `MakeTrackDefs()` décrit chaque morceau : tempo, tonalité, grille d'accords, graine de la mélodie, style de batterie, de basse et d'arpège. Changez la graine (`Seed`) pour obtenir une autre mélodie sur les mêmes accords. Les bruitages se trouvent dans `RenderSfx()`.

### Modifier les visuels

- **Un personnage** : `FKQLowPolyMesh::AddCharacter` dans `KQLowPoly.cpp` dessine le modèle. Son apparence (couleurs, chapeau, accessoires) se règle avec `FKQCharacterStyle`. Le style de chaque rôle de PNJ est choisi dans `AKQWorldBuilder::AddNpc`, celui du héros dans `AKQPlayerPawn::RebuildModel`.
- **Le décor d'une zone** : `AKQWorldBuilder::AddZoneProp` (plantes, arbres, serveurs, cristaux), et `GetZoneTheme` pour les couleurs de l'île.
- **L'éclairage** : les intensités se trouvent dans `AKQWorldBuilder::SpawnLighting`.
