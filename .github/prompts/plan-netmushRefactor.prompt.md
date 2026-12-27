## Plan : refactorisation incrémentale de src/netmush

Mis à jour le 26 décembre 2026, après la v4.0.0.1029.

**Objectif :** des fichiers qui ont chacun un rôle précis, sans changement de comportement visible. La taille est un indice, pas un but : environ 1000 lignes par fichier, sauf si le contenu est une table ou forme un tout.

## Règles

1. **Déplacer sans modifier.** Un commit qui déplace du code ne fait rien d'autre. Un nettoyage, un renommage ou un correctif va dans un autre commit.
2. **Une branche et une PR par fichier découpé.**
3. **Garder les fonctions publiques** : même nom, mêmes paramètres, déclaration dans `prototypes.h`, sous le nom du nouveau fichier.
4. **Garder `static` ce qui l'est.** Une fonction interne suit celles qui l'utilisent. Si deux nouveaux fichiers en ont besoin, revoir d'abord le découpage.
5. **Supprimer l'ancienne copie dans le même commit.** `command.c` est resté 11 mois à côté de ses quatre remplaçants, sans être compilé, avec des failles corrigées seulement dans les nouveaux.
6. **Un bogue trouvé en chemin** est noté, puis corrigé à part, avec un test.
7. Ajouter chaque nouveau fichier à `NETMUSH_SOURCES` dans `src/netmush/CMakeLists.txt`. Nom : `module_composant.c`.

## Vérification de chaque étape

1. Aucun nouvel avertissement à la compilation. Il en existe un, connu, dans `create.c`.
2. Tous les tests passent sur les trois variantes de `.github/workflows/server-tests.yml` (AddressSanitizer, GDBM, Release) :

   ```bash
   python3 scripts/server_tests.py game
   python3 scripts/server_tests.py game --only regression
   ```

3. Le code déplacé est identique : `git diff --color-moved=dimmed-zebra` ne montre que les en-têtes et les `#include`.
4. Tous les fichiers `.c` du dossier sont compilés. Cette commande ne doit rien afficher :

   ```bash
   cd src/netmush && for f in *.c; do grep -qwF "$f" CMakeLists.txt || echo "$f"; done
   ```

5. Si les tests ne couvrent pas une partie déplacée, ajouter le test **avant** le déplacement.

## État

`src/netmush` contient 165 fichiers `.c` et environ 99 000 lignes. 15 fichiers dépassent 1000 lignes.

**Terminé :**
- Fonctions : `funstring`, `funstring_format`, `funmath`, `funmisc`, `funiter`, `funlist`, `funlist_advanced`
- Objets : `object`, `predicates`, `look`, `look_content`
- Évaluateur : `eval`, avec `eval_parse`, `eval_regs`, `eval_tcache`, `eval_gender` et `eval_subst`
- Commandes : `command.c` remplacé par `command_core`, `command_access`, `command_hooks` et `command_admin`, puis supprimé
- Étape 1 au complet : `game`, `netcommon`, `db_flatfile`
- Étape 2 au complet : `set`, `create`, `db_attributes`, `walkdb`, `db_objects`, `command_admin`, `ansi`
- Étape 3 au complet : les douze fonctions trop longues

**En cours :** l'étape 4, la vérification des fonctions du jeu.

## Étape 1 : les fichiers qui mélangent plusieurs rôles

### 1. game.c : terminé

`game.c` (4060 lignes) est réparti entre `notify.c`, `attr_match.c`, `backup.c`, `dump.c`, `dbconvert.c` et `game.c`. Sa fonction `main` a été découpée à l'étape 3.

### 2. netcommon.c : terminé

`netcommon.c` (3399 lignes) est réparti entre `net_output.c`, `net_login.c`, `net_who.c`, `net_site.c` et `netcommon.c`.

### 3. db_flatfile.c : terminé

`db_flatfile.c` (2422 lignes) est réparti entre `db_boolexp.c` (verrous), `db_upgrade.c` (anciens formats), `db_records.c` (enregistrements de la base), `db_module.c` (fichiers des modules) et `db_flatfile.c`.

## Étape 2 : les autres gros fichiers

Décider du découpage après lecture.

| Fichier | Lignes avant | État | Réparti entre |
|---------|--------------|------|---------------|
| `set.c` | 2022 | terminé | `set_attr` (attributs), `set_name` (noms, alias), `set_owner` (propriétaire, zone), `set_lock` (verrous), `set` |
| `create.c` | 1782 | terminé | `create_object` (`@create`, `@pcreate`, `@robot`, `@parent`), `create_destroy` (`@destroy`), `create` (`@dig`, `@open`, `@link`, `@clone`) |
| `db_attributes.c` | 1713 | terminé | `db_attr_names` (noms et numéros), `db_attr_list` (listes d'attributs d'un objet), `db_attributes` (lecture, écriture, héritage) |
| `walkdb.c` | 1703 | terminé | `walkdb_search` (`@search`, `@mark`, `search()`), `walkdb_mark` (marques, `@floaters`), `olist` (listes d'objets), `walkdb` (`@dolist`, `@find`, `@stats`, `@chownall`) |
| `db_objects.c` | 1681 | terminé | `db_admin` (`@fixdb`, `@attribute`), `db_values` (numéros d'objets, valeurs des fichiers), `db_restart` (état gardé par `@restart`), `db_zone` (contrôle par la zone), `db_objects` (noms, taille de la base) |
| `command_admin.c` | 1996 | terminé | `command_list` (`@list` : commandes et attributs), `command_stats` (`@list` : tables, processus, mémoire), `command_conf` (permissions et alias dans la configuration), `command_admin` (`@list`, coûts, paramètres) |
| `ansi.c` | 3826 | terminé | `ansi_color` (table des couleurs, recherche de la plus proche), `ansi_parse` (couleurs écrites par les joueurs, `%x`), `ansi_sequence` (lecture des séquences ANSI), `ansi_mushcode` (conversion en MUSHcode), `ansi` (séquences envoyées au terminal) |

## Étape 3 : les fonctions trop longues

Déplacer une fonction de 600 lignes ne la rend pas plus claire. Ce travail change le code : une fonction par PR, après le découpage de son fichier.

| Fonction | Fichier | Lignes environ | État |
|----------|---------|----------------|------|
| `main` | `game.c` | 710 | terminé : 100 lignes et 21 petites fonctions, test `startup` |
| `perform_align` | `funstring_align.c` | 610 | terminé : 50 lignes et 10 petites fonctions, test `align` |
| `handle_ucall` | `funvars_registers.c` | 590 | terminé : 60 lignes et 6 petites fonctions, test `ucall` |
| `db_read_flatfile` | `db_flatfile.c` | 580 | terminé : 90 lignes et 10 petites fonctions, tests `oldformats` et `flatnumbers` |
| `process_command` | `command_core.c` | 560 | terminé : `execute_command()`, 50 lignes, et 20 petites fonctions, test `matching` |
| `_notify_check_va` | `notify.c` | 540 | terminé : 30 lignes et 18 petites fonctions, tests `delivery` et `listening` |
| `backup_mush` | `backup.c` | 480 | terminé : 30 lignes et 19 petites fonctions, tests `backup` et `backupfailures` |
| `_eval_expand_percent` | `eval_subst.c` | 480 | terminé : 159 lignes (un `switch` simple) et 8 petites fonctions, tests `substitutions` et `percentcolors` |
| `do_examine` | `look_scan.c` | 470 | terminé : 80 lignes et 13 petites fonctions, tests `examining` et `examineothers` |
| `search_setup` | `walkdb_search.c` | 450 | terminé : 37 lignes, 6 petites fonctions et une table des classes, test `searchclasses` |
| `process_cmdent` | `command_core.c` | 440 | terminé : 43 lignes, 13 petites fonctions et une structure `CMDRUN`, tests `commandforms` et `wildcards` |
| `list_memory` | `command_stats.c` | 440 | terminé : 22 lignes, une table des lignes affichées et 30 très petites fonctions, test `memorylist` |

## Étape 4 : vérifier chaque fonction du jeu

Le découpage est fini. Il reste à s'assurer que les 431 fonctions que les joueurs peuvent appeler répondent comme avant, et qu'aucune ne met le serveur en danger.

### Méthode

1. **Comparer avec TinyMUSH 3.2** : les mêmes appels au hasard sur les deux serveurs. Une différence est un bogue, sauf si l'aide ou une décision l'explique. TinyMUSH 3.2 ne tourne que dans un réseau isolé.
2. **Exécuter les exemples de l'aide** et comparer les réponses.
3. **Appeler toutes les fonctions au hasard**, imbriquées, avec AddressSanitizer : textes longs, couleurs, arguments vides, nombres extrêmes. Chercher les erreurs de mémoire, les blocages et la mémoire qui grossit.
4. Chaque défaut est corrigé avec un test qui échoue sur l'ancien serveur.

### Avancement

| Partie | État |
|--------|------|
| Fonctions communes à la 3.2, appels au hasard | fait : environ 780 000 appels, puis 1,2 million avec les couleurs affichées |
| Exemples de l'aide | fait : 534 exemples |
| Appels imbriqués avec AddressSanitizer | fait : environ 4,4 millions d'appels par un joueur ordinaire, les 820 000 derniers sans erreur |
| Fonctions sans aucun test, fonctions des modules `mail` et `comsys` | fait : test `otherfunctions` |
| Fonctions qui changent le jeu, vues par un magicien (`create()`, `set()`, `tel()`, `force()`...) | fait : environ 15 000 appels comparés avec la 3.2, par #1 et par un joueur, avec l'état du jeu après chaque appel |
| Fonctions qui dépendent de l'heure, du hasard ou des connexions | fait : environ 1,8 million d'appels pour les dates, répartition des tirages, deux connexions du même joueur |
| Commandes, appels au hasard avec AddressSanitizer | fait : environ 300 000 commandes par un joueur et un magicien, aucune erreur |
| Commandes, comparaison avec la 3.2 | fait : environ 57 000 commandes par #1 et par un joueur, canaux et courrier compris |
| Mode Pueblo (drapeau `HTML`, `PUEBLOCLIENT`), comparaison avec la 3.2 | fait : environ 19 000 commandes, aucun défaut |
| Mémoire perdue par les commandes et les fonctions (`@list raw_memory`) | fait : environ 3 100 appels |

### Défauts trouvés

Corrigés dans la v4.0.0.1052 (branche `fix/names-and-dates`), tests `renamememory` et `otherfunctions` : le jour du mois dans les dates (`Jan 01` au lieu de `Jan  1`), `lrand()` avec une borne négative (déjà dans la 3.2), et l'ancien nom d'un objet, qui n'était jamais libéré.

Corrigés dans la v4.0.0.1047, tests `commandanswers`, `quotafix`, `channeladmin` et `functionmemory` : `@quota/fix`, `@cdestroy` sans aucun alias, le total de `@cwho/all`, le nom des sorties dans `@decompile` et `@sweep`, les pièces sans description, les messages dans un objet que l'on porte, et la mémoire perdue par `look`, le courrier et sept fonctions.

Différences avec la 3.2 gardées : `think` n'évalue son texte qu'une fois dans la file (correctif de sécurité) ; `set()` copie un attribut que le joueur peut lire, comme `@set` ; `@create`, `give`, `@notify`, `@kick`, `@quota` et `@channel/charge` refusent un nombre mal écrit ; `examine` ne montre la description qu'une fois ; `@mail/replyall` répond aussi quand l'expéditeur est le seul destinataire ; `@list` affiche des tableaux.

Corrigés dans la v4.0.0.1040 (branche `fix/functions`), tests `functionlimits`, `asbefore`, `plainfunctions`, `coloredfunctions` et `otherfunctions` :

- `table()` : nombre de colonnes nul ou énorme.
- Séparateur de 128 caractères, un de trop, dans les fonctions qui en acceptent un.
- `div()` arrondissait au lieu de tronquer.
- `and()`, `or()`, `xor()`, `not()`, `cand()`, `cor()`, `land()` et `lor()` prenaient un nombre négatif pour faux.
- `before()` rendait un texte vide si le texte cherché était plus long que l'autre.
- `stripchars()` exigeait son troisième argument, qui est facultatif.
- `secure()`, `escape()` et `esc()` abîmaient les textes en couleur.
- Après une fonction inconnue, la fin de l'appel s'affichait.
- `pi()`, `e()` et la trigonométrie en degrés n'avaient que la précision d'un `double` : `asind(1)` donnait 90.0000000000000035.
- `left()`, `mid()`, `before()`, `delete()`, `strtrunc()` ajoutaient un code invisible à un texte sans couleur : `switch(left(abc,1),a,yes,no)` répondait `no`. La comparaison avec la 3.2 ne l'avait pas vu, car le joueur de test n'affichait pas les couleurs.
- `reverse()` et `scramble()` coupaient les longs textes en couleur et laissaient du gras.
- `comsys` : copie sans zéro final d'une commande de la longueur maximale.
- `convsecs()` et `timefmt()` : dates hors du calendrier.
- Séparateur d'un caractère sans zéro final, que `extract()` compare comme un texte.
- `qsub()` avec un nom vide, `ansipos()` hors du texte.
- Lenteur : `__xfind()` lisait la liste de tous les blocs de mémoire du serveur. Ils sont maintenant aussi dans un arbre trié par adresse. La recherche de la couleur la plus proche garde ses dernières réponses.

L'option `-ftrivial-auto-var-init=pattern` remplit les variables locales non initialisées : elle rend visibles des erreurs qui dépendaient du hasard. La CI l'utilise maintenant avec AddressSanitizer.

### Écritures de LMDB

Décidé et fait (v4.0.0.1047, test `groupedcommits`) : les écritures partagent une transaction, validée au bout de `db_commit_interval` secondes (5 par défaut), à chaque sauvegarde et avant chaque fermeture. `MDB_NOSYNC` a été écarté : une panne de courant pourrait abîmer toute la base. Si le serveur plante au milieu d'une écriture, la transaction est abandonnée.

Étendu dans la v4.0.0.1063 (branche `fix/save-objects`), tests `savedobjects`, `wholecommands` et `fulldisk` : les objets, les flags et les noms d'attributs sont écrits avec les attributs. La validation se fait dans la boucle principale, entre deux commandes. Elle avait lieu avant dès 1 000 écritures, parfois au milieu d'une commande : un objet créé à moitié faisait planter le serveur quand son numéro resservait. Pour mesurer ces dégâts, ne pas compter les messages de `@dbck` après un `@destroy/instant` : il en donne aussi sans aucun arrêt brutal.

Étendu aux modules dans la v4.0.0.1079 (branche `feature/save-modules`, test `savedmodules`) : `db_module_save_changes()` demande leurs données aux modules, compare leur somme de contrôle, et n'écrit que ce qui a changé. L'intervalle vaut au moins 100 fois la durée de l'opération. 85 arrêts brutaux au hasard : aucun fichier abîmé. Pour 100 000 messages (54 Mo), l'opération bloque le serveur 0,8 seconde, au plus toutes les 80 secondes.

### Format des flatfiles

Première étape faite (v4.0.0.1067, branche `feature/module-flatfiles`, test `moduleflatfiles`) : un fichier par module, avec un en-tête `nom valeur`, une taille et une somme de contrôle. L'en-tête nomme le flatfile du jeu écrit en même temps. Le format est décrit dans `docs/Code/MODULES_DEVELOPMENT.md`.

Deuxième étape faite (v4.0.0.1072, branche `feature/flatfile-format`, test `flatformat`) : le format principal a la même enveloppe, des champs nommés, les flags, les pouvoirs et les attributs par leur nom. Il est décrit dans `docs/Code/FLATFILE_FORMAT.md`, et son code est dans `db_flatfile4.c`. Les anciens formats restent lisibles, et `dbconvert -3` écrit encore celui de TinyMUSH 3. Environ 24 000 fichiers abîmés au hasard : aucun plantage. L'aller-retour entre les deux formats ne perd rien.

Troisième étape faite (v4.0.0.1075, branche `feature/dbconvert-modules`, test `dbconvertmodules`) : `dbconvert --file` écrit aussi les flatfiles des modules, copiés de leur fichier de `db/`, à côté de la base.

Reste à faire : TinyMUSH 4 aura un jour un mode Legacy et un mode UTF-8 : l'en-tête nomme déjà le jeu de caractères, mais pas encore la base LMDB ou GDBM.

## Trouvé en chemin, à corriger à part

Terminé : le code inutilisé est retiré, `wizhelp.txt` décrit les réglages qui existent, et les réglages qui ne marchaient pas sont corrigés (v4.0.0.1029).

Petits défauts corrigés (v4.0.0.1085, branche `fix/small-defects-2`, test `smalldefects`) : les noms de `let()`, les fausses alertes `DAMAG` à la destruction d'une pièce, le nom des signaux dans le journal, `SIGXFSZ`, les flatfiles des modules qui ne sont pas chargés.

Corrigé ensuite (v4.0.0.1089, branche `fix/signal-in-log`, test `signalinlog`) : un plantage pendant l'écriture d'une ligne du journal y laisse maintenant le nom du signal, au lieu de `Recursive logging request`.

Puis (v4.0.0.1093, branche `fix/dns-queue`, tests `slowdns` et `manyarrivals`) : le thread DNS utilise une liste protégée par un verrou au lieu d'une file System V, et la file des connexions en attente passe de 5 à `SOMAXCONN`.

Ensuite (v4.0.0.1100, branche `fix/small-defects-3`, test `smalldefects`) : `round()` et `translate()` répondent comme la 3.2, l'aide de `dbconvert` est corrigée, et il n'y a plus d'avertissement du compilateur.

Examen de ce qui se passe avant la connexion à un personnage (v4.0.0.1104, branche `fix/before-login`, test `visitors`) : lignes en attente, options Telnet, adresses refusées, visiteurs nombreux ou lents.

## À laisser tel quel, sauf besoin précis

- `nametabs.c` : surtout des tables.
- Les autres fichiers entre 1000 et 1600 lignes. Les découper n'est utile que si l'on y travaille déjà.
