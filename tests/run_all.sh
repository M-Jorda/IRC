#!/usr/bin/env bash
# Tous les tests automatiques, à lancer sur un poste de 42 avant le rendu :
#     bash tests/run_all.sh
# Compile le projet, vérifie le Makefile, lance les tests unitaires de la logique IRC,
# puis les tests de bout en bout du vrai serveur, sans et avec valgrind.
# Les journaux détaillés sont dans tests/logs/. Code de sortie : 0 si tout passe.

set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
LOGS="$ROOT/tests/logs"
mkdir -p "$LOGS"
cd "$ROOT" || exit 1

# fd 3 = le terminal : les messages OK/KO y vont même quand la commande testée est redirigée.
exec 3>&1
passed=0
failed=0
step() { printf '\n=== %s\n' "$1"; }
ok()   { printf '  OK  %s\n' "$1" >&3; passed=$((passed + 1)); }
ko()   { printf '  KO  %s\n' "$1" >&3; failed=$((failed + 1)); }
run()  { if "$@"; then ok "$label"; else ko "$label"; fi; }

step "Machine"
echo "  $(uname -srm) ; $(c++ --version 2>/dev/null | head -1)"
for tool in c++ make python3 valgrind; do
	label="$tool présent"; run command -v "$tool" >/dev/null
done

step "Compilation"
make fclean >/dev/null 2>&1
label="make sans erreur";                   run make > "$LOGS/make.log" 2>&1
label="aucun avertissement";                run bash -c "! grep -qi 'warning' '$LOGS/make.log'"
label="drapeaux -Wall -Wextra -Werror -std=c++98"
run bash -c "grep -q -- '-Wall' '$LOGS/make.log' && grep -q -- '-Wextra' '$LOGS/make.log' \
	&& grep -q -- '-Werror' '$LOGS/make.log' && grep -q -- '-std=c++98' '$LOGS/make.log'"
label="binaire ircserv créé";               run test -x ircserv
label="pas de relink (2e make)";            run bash -c "! make 2>&1 | grep -qE '(c\+\+|g\+\+|clang).* -o '"
label="règles all, clean, fclean, re, \$(NAME)"
run bash -c "grep -qE '^all:' Makefile && grep -qE '^clean:' Makefile && grep -qE '^fclean:' Makefile \
	&& grep -qE '^re:' Makefile && grep -qE '^\\\$\(NAME\):' Makefile"
label="make clean garde ircserv, enlève les .o"
run bash -c "make clean >/dev/null 2>&1 && test -x ircserv && ! find . -name '*.o' -path './obj/*' | grep -q ."
label="make re recompile";                  run bash -c "make re > '$LOGS/make_re.log' 2>&1 && test -x ircserv"

step "Tests unitaires (logique IRC)"
make -C tests/irc clean >/dev/null 2>&1
label="compilation des tests";              run make -C tests/irc > "$LOGS/unit_build.log" 2>&1
label="tests unitaires";                    run bash -c "cd tests/irc && ./run_tests > '$LOGS/unit.log' 2>&1"
tail -1 "$LOGS/unit.log" | sed 's/^/      /'
label="tests unitaires sous valgrind";      run make -C tests/irc leaks > "$LOGS/unit_valgrind.log" 2>&1

step "Tests de bout en bout (vrai serveur)"
label="scénarios";                          run python3 -I tests/e2e/e2e.py ./ircserv > "$LOGS/e2e.log" 2>&1
grep -E 'KO|échec' "$LOGS/e2e.log" | sed 's/^/    /'
label="scénarios sous valgrind";            run python3 -I tests/e2e/e2e.py --valgrind ./ircserv > "$LOGS/e2e_valgrind.log" 2>&1
grep -E 'KO|échec|journal' "$LOGS/e2e_valgrind.log" | sed 's/^/    /'

step "Nettoyage"
make fclean >/dev/null 2>&1
make -C tests/irc clean >/dev/null 2>&1
echo "  make fclean fait"

printf '\n%d OK, %d KO' "$passed" "$failed"
if [ "$failed" -eq 0 ]; then
	printf ' : tout est bon.\n'
else
	printf ' : voir tests/logs/.\n'
fi
[ "$failed" -eq 0 ]
