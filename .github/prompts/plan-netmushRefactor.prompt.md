## Plan : refactorisation incrémentale de src/netmush

Mis à jour le 26 décembre 2026, après la v4.0.0.931.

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

`src/netmush` contient 161 fichiers `.c` et environ 100 000 lignes. 17 fichiers dépassent 1000 lignes.

**Terminé :**
- Fonctions : `funstring`, `funstring_format`, `funmath`, `funmisc`, `funiter`, `funlist`, `funlist_advanced`
- Objets : `object`, `predicates`, `look`, `look_content`
- Évaluateur : `eval`, avec `eval_parse`, `eval_regs`, `eval_tcache`, `eval_gender` et `eval_subst`
- Commandes : `command.c` remplacé par `command_core`, `command_access`, `command_hooks` et `command_admin`, puis supprimé
- Étape 1 au complet : `game`, `netcommon`, `db_flatfile`
- Étape 2, en partie : `set`, `create`, `db_attributes`, `walkdb`, `db_objects`, `command_admin`

**Prochain fichier :** `ansi.c`, le dernier de l'étape 2. L'étape 3 vient ensuite.

## Étape 1 : les fichiers qui mélangent plusieurs rôles

### 1. game.c : terminé

`game.c` (4060 lignes) est réparti entre `notify.c`, `attr_match.c`, `backup.c`, `dump.c`, `dbconvert.c` et `game.c`. Ce dernier a encore 1550 lignes, dont 710 pour `main` (voir l'étape 3).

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
| `ansi.c` | 3829 | à faire | Ajouter des tests avant : une erreur de couleur se voit peu dans les tests actuels. |

## Étape 3 : les fonctions trop longues

Déplacer une fonction de 600 lignes ne la rend pas plus claire. Ce travail change le code : une fonction par PR, après le découpage de son fichier.

| Fonction | Fichier | Lignes environ |
|----------|---------|----------------|
| `main` | `game.c` | 710 |
| `perform_align` | `funstring_align.c` | 610 |
| `handle_ucall` | `funvars_registers.c` | 590 |
| `db_read_flatfile` | `db_flatfile.c` | 580 |
| `process_command` | `command_core.c` | 560 |
| `_notify_check_va` | `notify.c` | 540 |
| `backup_mush` | `backup.c` | 480 |
| `_eval_expand_percent` | `eval_subst.c` | 480 |
| `do_examine` | `look_scan.c` | 470 |
| `search_setup` | `walkdb_search.c` | 450 |
| `process_cmdent` | `command_core.c` | 440 |
| `list_memory` | `command_stats.c` | 440 |

## Trouvé en chemin, à corriger à part

Bogues, chacun avec un test :

- `list_textfiles()` (`command_stats.c`) : `@list textfiles` affiche le nom des fichiers d'aide à partir d'un texte déjà libéré.
- `cf_attr_access()` (`command_conf.c`) : `attr_access` répond « Set. » pour un attribut créé par un joueur, mais modifie une copie : rien ne change.
- `cf_cmd_alias()` (`command_conf.c`) : un alias qui existe déjà n'est pas remplacé, et la réponse est quand même « Set. ».
- `list_costs()` (`command_admin.c`) : le quota affiché pour un objet est celui d'une sortie.
- `list_process()` (`command_stats.c`) : la mémoire maximale est quatre fois trop grande en octets, car Linux la donne en Kio et non en pages.
- `list_df_flags()` (`command_admin.c`) : un « R » de trop devant chaque liste de drapeaux par défaut.
- `atr_encode()` (`db_attributes.c`) : un attribut de plus de 16 370 caractères environ perd les derniers, une douzaine au plus, quand il reçoit un drapeau ou un autre propriétaire. Vérifié.

Code inutilisé, à retirer dans un commit à part : `efo_convert()` (`db_upgrade.c`), `do_dbclean()` (`vattr.c`), `strip_mush_codes()` (`net_who.c`), et `edit_string_ansi` et `list_nhashstat`, déclarées mais jamais définies.

## À laisser tel quel, sauf besoin précis

- `nametabs.c` : surtout des tables.
- Les autres fichiers entre 1000 et 1600 lignes. Les découper n'est utile que si l'on y travaille déjà.
