# Vérifications sur un poste de 42, avant le rendu

Le dossier `tests/` n'est pas rendu (`.gitattributes`). Tout se lance depuis la racine du dépôt.

## 1. Tests automatiques (environ 1 minute)

```sh
bash tests/run_all.sh
```

Le script enchaîne :

| Étape | Ce qui est vérifié |
|---|---|
| Machine | `c++`, `make`, `python3`, `valgrind` présents |
| Compilation | aucun avertissement, `-Wall -Wextra -Werror -std=c++98`, pas de relink, règles `all clean fclean re $(NAME)` |
| Tests unitaires | `tests/irc` (logique IRC sans réseau), puis les mêmes sous valgrind |
| Bout en bout | `tests/e2e/e2e.py` : le vrai `ircserv`, de vrais sockets (arguments, enregistrement, paquets partiels, canaux et modes, départs, robustesse, limite de fd) |
| Bout en bout sous valgrind | les mêmes scénarios, puis 0 erreur mémoire, toute la mémoire libérée et aucun fd resté ouvert après Ctrl+C |

Il doit finir sur `0 KO`. Sinon, le détail est dans `tests/logs/`.
On peut lancer une seule partie : `python3 tests/e2e/e2e.py --verbose ./ircserv`.

## 2. À la main, comme pendant la correction

Dans un premier terminal : `make && ./ircserv 6667 pw`.

**Avec `nc`** (le test du sujet) :

- [ ] `nc -C 127.0.0.1 6667`, puis `PASS pw`, `NICK a`, `USER a 0 * :a` : réponse `001`.
- [ ] Taper `com`, Ctrl+D, `man`, Ctrl+D, `d`, Entrée : la commande arrive en entier (`421 a COMMAND` puisqu'elle n'existe pas).
  Même chose avec une vraie commande, par exemple `PI`, Ctrl+D, `NG x`, Entrée : `PONG`.
- [ ] Ctrl+Z sur un `nc` membre d'un canal, puis un autre client envoie beaucoup de messages dans ce canal :
  le serveur et les autres clients restent fluides. `fg` sur le `nc` : il reçoit ce qui l'attendait, ou il a été déconnecté proprement.
- [ ] Fermer brutalement un `nc` (fermer le terminal, ou `kill -9`) : les autres membres de ses canaux reçoivent un `QUIT`, et le serveur continue.

**Avec irssi** (le client de référence) : `irssi`, puis `/connect 127.0.0.1 6667 pw alice`.

- [ ] Connexion sans aucune erreur dans la fenêtre de statut.
- [ ] Deuxième irssi (`bob`) : `/join #test` des deux côtés, les messages passent dans les deux sens, `/msg alice salut` en privé.
- [ ] Opérateur (`alice`, la créatrice du canal) : `/topic`, `/mode #test +i`, `/invite bob`, `/kick bob`,
  `/mode #test +k cle`, `/mode #test +l 2`, `/mode #test +o bob`, `/mode #test -o bob`, `/mode #test +t`.
- [ ] Non-opérateur (`bob`) : `/kick`, `/mode` et `/topic` (avec +t) sont refusés, avec un message d'erreur.
- [ ] `/quit` d'un côté : l'autre voit le départ.

**Arrêt** : Ctrl+C dans le terminal du serveur, qui s'arrête proprement (pas de message d'erreur, code `0`).

## 3. Avant de pousser sur le dépôt de rendu

- [ ] `git status` est propre et `make fclean` a été fait (pas de `.o` ni de binaire suivis par git).
- [ ] `git archive HEAD | tar -t` ne contient ni `tests/` ni `docs/`.
