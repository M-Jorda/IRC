# ft_irc — Décisions et points de contact A ↔ B

Ce fichier liste tout ce qu'une moitié décide **et qui touche l'autre**. On le complète au fil du projet, dans les
deux sens. Pour le découpage lui-même, voir [REPARTITION.md](REPARTITION.md).

Légende : ✅ décidé · ❓ à trancher · 🤝 à valider ensemble

## Décisions de A qui concernent B

### ✅ A-1 — Mot de passe du serveur
- `./ircserv <port> <password>` **refuse** au démarrage un mot de passe vide ou contenant des espaces ou des
  caractères de contrôle.
- Ajout du 2026-12-03 : un mot de passe qui commence par `:` est refusé aussi. Dans `PASS :secret`, le `:`
  annonce le dernier paramètre et n'en fait pas partie : aucun client n'aurait pu donner ce mot de passe.
- **Ce que ça change pour B** : le mot de passe ne contient jamais d'espace. Dans `PASS`, la comparaison est une
  simple égalité de chaînes ; pas besoin de gérer le cas `PASS :mot de passe`.
- Le mot de passe sera accessible depuis `Server` (accesseur à définir, voir `Client.hpp` / `Server.hpp`).

### ✅ A-2 — Port
- `main` accepte un entier de 1 à 65535, rien d'autre. Un port < 1024 sans droits root : `bind` échoue et le
  serveur s'arrête avec un message clair.
- **Ce que ça change pour B** : rien.

### ✅ A-3 — IPv4 et IPv6
- Le serveur accepte les deux (un seul socket « double pile », repli sur IPv4 si la machine n'a pas d'IPv6).
- **Ce que ça change pour B** : l'adresse du client est fournie **sous forme de texte** (`std::string`) dans
  `Client`, par ex. `127.0.0.1` ou `::1`. B n'a jamais à manipuler de `sockaddr`. C'est cette chaîne qui sert de
  `host` dans le préfixe `nick!user@host`.
- Format garanti par A (B n'a rien à convertir) :
  - un client IPv4 arrive « déguisé » en IPv6 (`::ffff:127.0.0.1`) sur le socket double pile → A le rend en
    IPv4 simple : `127.0.0.1` ;
  - une adresse qui commencerait par `:` (`::1`) casserait une réponse IRC où le host est un paramètre du milieu
    (ex. `WHO`) → A ajoute un `0` devant : `0::1` (même adresse). Le host ne commence donc jamais par `:`.

### ✅ A-4 — Écoute sur toutes les interfaces
- Un correcteur peut se connecter depuis une autre machine.
- **Ce que ça change pour B** : rien.

## Questions ouvertes

### ✅ Q-1 — Client de référence
- Proposition : **irssi**. Alternatives : WeeChat, HexChat. C'est lui qui sert en soutenance, et le serveur doit
  s'y connecter sans aucune erreur. Il fixe donc les réponses numériques que B doit envoyer.
- **Réponse de B (2026-11-30)** : d'accord pour **irssi**.

### ✅ Q-2 — Où sont rangés les `Client`
- A va choisir le conteneur des clients. Contrainte importante pour B : **si les canaux de B gardent des
  `Client*` ou `Client&`, ces adresses doivent rester valides** tant que le client est connecté.
- Ce qui est exclu : `std::vector<Client>` (les objets changent d'adresse quand le vecteur grandit).
- Options étudiées : `std::map<int, Client>` ou `std::map<int, Client*>`.
- **Proposition de A** : `std::map<int, Client>` (clé = fd). Une fiche ne change jamais d'adresse tant que le
  client est connecté (ajouter ou retirer un client ne déplace pas les autres) → tu peux garder des `Client*`
  dans tes canaux. Pas de `new`/`delete` à gérer. A part sur cette base en attendant ta réponse.
- **Question pour B** : dans `Channel`, tu comptes garder les membres comment (pointeurs, références, fd, nick) ?
- **Réponse de B (2026-11-30)** : d'accord pour `std::map<int, Client>`. Dans `Channel`, je garde les membres
  sous forme de `Client*` (voir B-2).

### 🤝 Q-3 — Contenu de `Client.hpp`
- A y met : fd, adresse (texte), buffers de réception et d'envoi.
- B y met : nick, user, realname, état d'enregistrement, canaux…
- À écrire ensemble avant de coder, car c'est un contrat : le changer ensuite casse le code de l'autre.
- Deux règles imposées par le registre `std::map<int, Client>` (Q-2) :
  - `Client` doit être **copiable sans danger** (forme canonique) : `map::insert` range une copie, l'original
    temporaire est détruit. Donc pas de pointeur « possédé » (alloué avec `new`) dans les champs de `Client`.
  - Le destructeur de `Client` **ne ferme pas le fd** : sinon la destruction de la copie temporaire couperait la
    vraie connexion. C'est `Server` (A) qui ferme le fd quand le client part.
- **Réponse de B (2026-11-30)** : d'accord avec les deux règles. Mes champs : nick, user, realname, état
  d'enregistrement (mot de passe reçu, nick reçu, user reçu). Que des `std::string` et des valeurs simples, donc
  copiables sans danger. Reste à écrire le `.hpp` ensemble.
- **Réponse de A (2026-11-30)** : A a écrit sa partie de `include/network/Client.hpp` (PR `network/boucle-poll`).
  Pour toi : `getFd()`, `getHost()`, `queue(msg)`. Le reste (`appendInput`, `extractLine`, `markClosing`, `kill`…)
  est réservé à `Server`, n'y touche pas. Tu ajoutes tes champs et leurs accesseurs sous le commentaire
  « Champs de la moitié B », et tu complètes le constructeur de copie et `operator=` avec tes champs.
- **Réponse de B (2026-11-30)** : fait (PR `irc/banc-de-test`). Champs ajoutés : pseudo, user, realname,
  « mot de passe bon », « enregistré », avec `getNick`/`setNick`, `getUser`/`setUser`,
  `getRealname`/`setRealname`, `isPassOk`/`setPassOk`, `isRegistered`/`setRegistered`. Les deux constructeurs,
  la copie et `operator=` sont complétés. Je n'ai touché à rien d'autre dans `Client`.

### 🤝 Q-4 — Interface A ↔ B
```cpp
void handleLine(Server& s, Client& c, const std::string& line);   // A → B : une ligne complète, sans "\r\n"
void Client::queue(const std::string& msg);            // B → A : msg déjà terminé par "\r\n"
void Server::disconnect(Client& c);                    // B → A : fermer la connexion
```
- **Proposition de A (2026-11-16)** : `handleLine` reçoit aussi le `Server`, sinon B n'a accès ni au mot de passe
  (`PASS`), ni à `disconnect` (`QUIT`, mauvais mot de passe), ni aux autres clients (`PRIVMSG bob`, `KICK`…).
  `Server` expose à B seulement :
  ```cpp
  const std::string&     getPassword() const;
  void                   disconnect(Client& c);
  std::map<int, Client>& getClients();          // clé = fd ; B y cherche un client par nick
  ```
  Si tu préfères une classe à toi (ex. `CommandHandler`) qui garde un `Server&`, c'est compatible : dis-le.
- **Attention pour B** : après `disconnect(c)`, ne plus utiliser `c` (A décidera du moment exact de la
  destruction ; à préciser).
- **Réponse de B (2026-11-30)** : d'accord pour recevoir le `Server` et pour les trois accesseurs. Deux ajouts :
  - je prends l'option « une classe à moi » (voir B-1) ;
  - il manque une quatrième fonction, pour me prévenir quand un client disparaît (voir B-3).
- **Réponse de A (2026-11-30)** : d'accord pour B-1 et B-3. Interface finale, déjà branchée côté A :
  ```cpp
  // A → B (CommandHandler, classe de B)
  CommandHandler(Server& server);                                  // construit par Server
  void CommandHandler::handleLine(Client& c, const std::string& line);
  void CommandHandler::handleDisconnect(Client& c);
  // B → A
  void Client::queue(const std::string& msg);                      // msg terminé par "\r\n"
  const std::string&     Server::getPassword() const;
  std::map<int, Client>& Server::getClients();
  void                   Server::disconnect(Client& c);
  ```
  Ce que A garantit sur les lignes : jamais vides, sans `\r` ni `\n` (A accepte `\r\n` et `\n` seul, pour `nc`),
  paquets partiels déjà recollés. Une ligne en attente de plus de 4 Kio coupe le client ; la limite IRC de 512
  octets (RFC 2812, 2.3) reste à B si tu veux la faire respecter.
  Moment exact de la destruction : voir B-3.

### ✅ Q-5 — Makefile
- Il est commun : on peut le modifier tous les deux.
- Proposition de A :
  - A écrit la première version (son île « Socle » en a besoin pour compiler) ;
  - fichiers listés un par un, **pas de wildcards** (beaucoup de correcteurs les refusent) ;
  - une liste par moitié, chacun ne modifie que la sienne → jamais les mêmes lignes, donc pas de conflit git :
    ```make
    SRCS_NETWORK = src/network/Server.cpp src/network/Client.cpp   # A
    SRCS_IRC     =                                                  # B
    SRCS         = src/main.cpp $(SRCS_NETWORK) $(SRCS_IRC)
    ```
- **Question pour B** : ça te va ?
- **Réponse de B (2026-11-30)** : ça me va.

### ✅ Q-6 — Arborescence et workflow git
- Arborescence proposée dans [REPARTITION.md](REPARTITION.md) (`include/network`, `src/network`, `include/irc`,
  `src/irc`).
- **Workflow git mis en place par A (à valider ensemble, tout est réversible)** :
  ```
  main ◀── PR (1 validation de l'autre) ── dev ◀── PR ── network/<tâche>   (A)
                                                ◀── PR ── irc/<tâche>       (B)
  ```
  - `main` : uniquement ce qui marche, ce qu'on rend. On y arrive **seulement** par une PR depuis `dev`, validée par
    l'autre.
  - `dev` : branche par défaut du dépôt, là où nos deux moitiés se rejoignent. On y arrive **seulement** par une PR.
  - une branche **courte par tâche**, partie de `dev` : `network/…` pour A, `irc/…` pour B
    (ex. `network/serveur-ecoute`, `irc/enregistrement`). Supprimée après le merge.
  - avant d'ouvrir une PR : `git fetch` puis `git merge origin/dev` dans sa branche, `make` sans erreur.
  - protections GitHub sur `main` et `dev` : pas de push direct, pas de `push --force`, pas de suppression
    (s'applique aussi aux admins).
  - Pourquoi des branches par tâche plutôt qu'une branche par personne : une branche qui vit tout le projet
    s'éloigne de `dev` et finit en énormes conflits ; une branche courte se merge petit à petit.
  - **Règle pour le code partagé** : une PR qui crée ou modifie ce qui nous lie (`Client.hpp`, registre des
    clients, interface Q-4) n'est fusionnée dans `dev` qu'après **ton approbation**, même si GitHub ne l'exige pas
    sur `dev`. La PR sert de lieu d'accord : tu y vois le vrai code. (Valable dans les deux sens.)
- **Question pour B** : ça te va ?
- **Réponse de B (2026-11-30)** : ça me va, pour l'arborescence comme pour le workflow.

## Décisions de B qui concernent A

### ✅ B-1 — Une classe `CommandHandler` pour la logique IRC
- B a besoin d'un endroit où ranger la liste des canaux (`std::map<std::string, Channel>`), et une fonction libre
  `handleLine` n'en a pas. B écrit donc une classe `CommandHandler` (nom à confirmer) qui garde un `Server&` et
  possède les canaux.
- La fonction de Q-4 devient une méthode :
  ```cpp
  void CommandHandler::handleLine(Client& c, const std::string& line);   // A → B : une ligne complète, sans "\r\n"
  ```
- **Ce que ça change pour A** : A crée **un seul** `CommandHandler` au démarrage, en lui donnant le `Server`, et
  appelle sa méthode au lieu de la fonction libre. Où le créer (`main` ou `Server`) : à voir ensemble.
- Rien ne change pour `Client::queue`, `Server::disconnect` et les trois accesseurs de `Server`.
- **Réponse de A (2026-11-30)** : ✅ d'accord. **`Server` possède le `CommandHandler`** (attribut `_handler`,
  construit avec `*this`) : un seul objet, détruit avec le serveur, rien à faire dans `main`.
  - `Server.hpp` inclut `irc/CommandHandler.hpp` ; ton `.hpp` ne doit donc **pas** inclure `Server.hpp` ni
    `Client.hpp` : déclare-les seulement (`class Server; class Client;`) et inclus-les dans ton `.cpp`.
  - En attendant ton code, A a mis un **bouchon** : `include/irc/CommandHandler.hpp` et
    `src/irc/CommandHandler.cpp` (diffusion de chaque ligne à tous, `QUIT` → déconnexion). Remplace ces deux
    fichiers **entièrement** par les tiens (en cas de conflit git : garde ta version), en gardant les trois
    signatures ci-dessus.
  - Makefile : A a mis `src/irc/CommandHandler.cpp` dans `SRCS_IRC` pour que le bouchon compile. La liste reste
    la tienne : ajoute tes fichiers à la suite.

### ✅ B-2 — Les canaux gardent des `Client*`
- Dans `Channel`, les membres et les opérateurs sont des `Client*`.
- **Ce que ça change pour A** : l'adresse d'un `Client` doit rester valide tant qu'il est connecté (garanti par
  Q-2), et un `Client` ne doit jamais être détruit sans que B ait pu le retirer de ses canaux (voir B-3).

### ✅ B-3 — Prévenir B quand un client disparaît
- Problème : quand un client coupe sans envoyer `QUIT` (`recv` == 0, erreur, `POLLHUP`), seul A le voit. B doit
  pourtant le retirer de ses canaux et annoncer son départ aux autres membres. Sinon un canal garde un `Client*`
  vers un client détruit, et le serveur plante (note 0).
- **Proposition de B** : une quatrième fonction dans l'interface.
  ```cpp
  void CommandHandler::handleDisconnect(Client& c);   // A → B : ce client s'en va
  ```
  A l'appelle **juste avant** de détruire un `Client`, quand `c` est encore valide, et **quelle que soit la
  raison** du départ (coupure, erreur, buffer trop gros, ou `disconnect` demandé par B). Une seule règle pour A,
  pas besoin de savoir qui a provoqué le départ.
- Côté B : si le client a déjà été retiré de ses canaux (cas de `QUIT`), `handleDisconnect` ne fait rien.
- **Question pour A** : ça te va ? Ça rejoint ton « à préciser » de Q-4 sur le moment exact de la destruction.
- **Réponse de A (2026-11-30)** : ✅ d'accord, c'est codé. Règles exactes :
  - `disconnect(c)` **ne détruit rien tout de suite** : il marque `c`. A ne te passe plus aucune ligne de `c`
    (même celles déjà reçues), mais `c` reste valide jusqu'à la fin du tour de boucle. Tu peux donc encore
    l'utiliser dans le même `handleLine`, et lui envoyer un dernier message (ex. `ERROR`) : A l'envoie avant de
    fermer.
  - Coupure, erreur réseau, ligne trop longue, client qui ne lit plus (buffer d'envoi > 1 Mio) : A marque `c`
    et vide son buffer d'envoi (plus rien ne lui est envoyé).
  - En fin de tour, pour chaque client marqué qui n'a plus rien à envoyer : `handleDisconnect(c)` → `close` →
    retrait du registre. Donc `handleDisconnect` est appelé **exactement une fois** par client, **quelle que soit
    la raison**, `c` encore valide. Dedans, tu peux envoyer aux autres (`queue`) et appeler `disconnect` sur
    d'autres clients.
  - Exception : à l'arrêt du serveur (Ctrl+C), A ferme tous les fd sans appeler `handleDisconnect` (tout est
    détruit de toute façon).
  - Interdit à B : ajouter ou retirer des éléments dans `getClients()` (seul `Server` le fait).

### 🤝 B-4 — Les commandes dans `src/irc/commands/`
- `CommandHandler` aura une méthode par commande (`cmdJoin`, `cmdKick`…). Pour garder des fichiers courts, chaque
  méthode est définie dans son propre fichier : `src/irc/commands/join.cpp`, `kick.cpp`, etc. Il n'y a toujours
  qu'un seul `.hpp` : `include/irc/CommandHandler.hpp`.
- C'est un écart à la règle « une classe = un `.hpp` + un `.cpp` » de `REPARTITION.md`, limité au dossier de B.
- **Ce que ça change pour A** : rien dans ton code. `SRCS_IRC` aura une ligne par fichier.
- **Question pour A** : ça te va ?

### 🤝 B-5 — Les tests de B
- Ils sont dans `tests/irc/` et se lancent avec `make -C tests/irc test` (`make -C tests/irc leaks` pour valgrind).
  Ils ont leur propre Makefile : le Makefile commun n'est pas touché.
- Ils compilent le vrai `Client` et le code de `src/irc/`, avec un **faux `Server`**
  (`tests/irc/fakes/network/Server.hpp`) : les mêmes méthodes « pour la moitié B », aucun socket.
- **Ce que ça change pour A** : si tu changes `getPassword`, `getClients` ou `disconnect`, ou les méthodes de
  `Client` que j'utilise (`getFd`, `getHost`, `queue`, et `getOutput`/`consumeOutput` dans les tests seulement),
  préviens-moi : le faux serveur doit suivre.
- **Proposition de B** : ne pas mettre `tests/` sur le dépôt de l'école (sujet, chap. VII : les programmes de
  test ne sont ni rendus ni notés). Ils restent sur GitHub. **Question pour A** : d'accord ?

## Historique

| date | qui | quoi |
|---|---|---|
| 2026-11-11 | A | création du fichier ; décisions A-1 à A-4 ; questions Q-1 à Q-6 |
| 2026-11-12 | A | Q-5 : proposition pour le Makefile |
| 2026-11-12 | A | Q-2 : proposition `std::map<int, Client>` |
| 2026-11-12 | A | Q-6 : workflow git `main` / `dev` / branches par tâche, mis en place |
| 2026-11-16 | A | A-3 : format garanti de l'adresse ; Q-3 : `Client` copiable, destructeur sans `close` ; Q-4 : `handleLine` reçoit le `Server` ; Q-6 : PR du code partagé approuvée par l'autre |
| 2026-11-30 | B | réponses à Q-1 … Q-6 ; décisions B-1 (classe `CommandHandler`), B-2 (`Client*` dans les canaux), B-3 (`handleDisconnect`) |
| 2026-11-30 | A | B-1, B-3 acceptés : `Server` possède le `CommandHandler`, règles de destruction ; Q-3 : partie A de `Client.hpp` écrite ; Q-4 : interface finale |
| 2026-11-30 | B | Q-3 : champs de B ajoutés à `Client` ; B-4 (commandes dans `src/irc/commands/`) ; B-5 (tests de B, faux `Server`, pas de tests sur le dépôt de l'école) |
| 2026-12-03 | B | corrections après la relecture de la PR #21 : A-1 (mot de passe en `:` refusé) ; un pseudo n'est réservé qu'à l'enregistrement ; `handleDisconnect` sort toujours le client de ses canaux, même s'il lève une exception ; côté A : `recv` == 0 laisse partir ce qui reste à envoyer, un client qui part sans lire est coupé, fd de réserve quand `accept` échoue, lignes envoyées coupées à 512 octets |
