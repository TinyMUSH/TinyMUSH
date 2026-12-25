## Plan : refactorisation incrémentale de src/netmush

Mis à jour le 25 décembre 2026, après la v4.0.0.877.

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

`src/netmush` contient 130 fichiers `.c` et environ 99 300 lignes. 24 fichiers dépassent 1000 lignes.

**Terminé :**
- Fonctions : `funstring`, `funstring_format`, `funmath`, `funmisc`, `funiter`, `funlist`, `funlist_advanced`
- Objets : `object`, `predicates`, `look`, `look_content`
- Évaluateur : `eval`, avec `eval_parse`, `eval_regs`, `eval_tcache`, `eval_gender` et `eval_subst`
- Commandes : `command.c` remplacé par `command_core`, `command_access`, `command_hooks` et `command_admin`, puis supprimé

## Étape 1 : les fichiers qui mélangent plusieurs rôles

### 1. game.c (4060 lignes)

| Nouveau fichier | Contenu |
|-----------------|---------|
| `notify.c` | `check_filter`, `add_prefix`, `dflt_from_msg`, `html_escape`, `notify_*` |
| `attr_match.c` | `regexp_match`, `atr_match`, `atr_match1`, `list_check`, `Hearer` |
| `backup.c` | `do_backup_mush`, `fork_and_backup`, `backup_mush`, `backup_copy`, `copy_file`, `add_array` |
| `dump.c` | `do_dump`, `dump_database*`, `fork_and_dump`, `load_game` |
| `dbconvert.c` | `info`, `usage`, `dbconvert_*`, `recover_flatfile` |
| `game.c` | `main`, démarrage, arrêt, fichier pid |

### 2. netcommon.c (3399 lignes)

| Nouveau fichier | Contenu |
|-----------------|---------|
| `net_output.c` | `queue_*`, `postprocess_*`, `raw_notify*`, `raw_broadcast` |
| `net_login.c` | `parse_connect`, `check_connect`, `failconn`, `announce_*`, `welcome_user` |
| `net_who.c` | `dump_users`, `dump_info`, `do_doing`, `make_*list`, `make_sessioninfo` |
| `net_site.c` | `site_check`, `list_sites`, `list_siteinfo`, `mask_to_prefix`, `stat_string` |
| `netcommon.c` | descripteurs, quotas, `do_command`, `process_commands` |

### 3. db_flatfile.c (2422 lignes)

Séparer la lecture, l'écriture, les expressions booléennes et les conversions d'anciens formats (`upgrade_flags`, `efo_convert`, `fix_mux_zones`, `fix_typed_quotas`).

## Étape 2 : les autres gros fichiers

Décider du découpage après lecture, dans cet ordre :

1. `set.c` (2022), `create.c` (1782)
2. `db_attributes.c` (1713), `walkdb.c` (1703), `db_objects.c` (1681)
3. `command_admin.c` (1996)
4. `ansi.c` (3829) : ajouter des tests avant, car une erreur de couleur se voit peu dans les tests actuels.

## Étape 3 : les fonctions trop longues

Déplacer une fonction de 600 lignes ne la rend pas plus claire. Ce travail change le code : une fonction par PR, après le découpage de son fichier.

| Fonction | Fichier | Lignes environ |
|----------|---------|----------------|
| `main` | `game.c` | 710 |
| `perform_align` | `funstring_align.c` | 610 |
| `handle_ucall` | `funvars_registers.c` | 590 |
| `db_read_flatfile` | `db_flatfile.c` | 580 |
| `_notify_check_va` | `game.c` | 540 |
| `backup_mush` | `game.c` | 480 |
| `do_examine` | `look_scan.c` | 470 |
| `search_setup` | `walkdb.c` | 450 |

## À laisser tel quel, sauf besoin précis

- `nametabs.c` : surtout des tables.
- Les autres fichiers entre 1000 et 1600 lignes. Les découper n'est utile que si l'on y travaille déjà.
