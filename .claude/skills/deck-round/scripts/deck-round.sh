#!/usr/bin/env bash
# Opens and closes a test round on the Steam Deck, so that it is left exactly as it was found.
#   deck-round.sh <user@host> begin [--no-mod] [--probe]
#       Hash list of all game files and a copy of everything the game, the mod or a test can change, in
#       ~/rr-round on the Deck. --no-mod moves RivellonRenewed.asi away, --probe adds ddmod_probe.asi.
#       Refuses while the game runs or a round is open.
#   deck-round.sh <user@host> status
#       Read only: is a round open, does the game run, what differs from the hash list.
#   deck-round.sh <user@host> end [--close-game] [<local dir for the logs>]
#       Fetches the logs, moves files that were not there before to ~/rr-round/new (test saves too, nothing
#       is deleted), restores changed files and checks every hash. Only then the round counts as closed
#       and is renamed to ~/rr-round-<time>. --close-game ends a div.exe that still runs.
set -euo pipefail
usage() { sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
[ $# -ge 2 ] || usage
host=$1; action=$2; shift 2
repo=$(cd "$(dirname "$0")/../../../.." && pwd)
game=${RR_GAMEDIR:-.local/share/Steam/steamapps/common/divine_divinity}   # relative to the Deck user's home
opts=(-o BatchMode=yes -o ConnectTimeout=15)
remote() { ssh "${opts[@]}" "$host" 'bash -s' -- "$@"; }

# Shared by the remote parts: files that belong to the state (mod backups stay out).
common='set -euo pipefail; R=~/rr-round; cd ~/"$1"
files() { find . -path "./_backup*" -prune -o -type f -print0 | sort -z; }
running() { pgrep -x div.exe >/dev/null; }
differs() { { sha256sum -c "$R/hashes.txt" 2>/dev/null || true; } | sed -n "s/: FAILED.*$//p"; }
extra() { comm -13 <(sed "s/^[0-9a-f]\{64\} [ *]//" "$R/hashes.txt" | LC_ALL=C sort) <(files | tr "\0" "\n" | LC_ALL=C sort); }
'

case $action in
begin)
    nomod=0; probe=
    while [ $# -gt 0 ]; do case $1 in
        --no-mod) nomod=1 ;; --probe) probe=$repo/build/Release/ddmod_probe.asi; [ -f "$probe" ] || { echo "Missing: $probe"; exit 1; } ;;
        *) usage ;; esac; shift; done
    { echo "$common"; cat <<'EOF'
running && { echo "div.exe is running - close the game first"; exit 1; }
[ -e "$R" ] && { echo "A round is still open ($R) - end it first"; exit 1; }
mkdir -p "$R.tmp/state"
files | xargs -0 sha256sum > "$R.tmp/hashes.txt"
find . -maxdepth 1 -type f -exec cp -p {} "$R.tmp/state/" \;
for d in savegames dynamic RivellonRenewed; do if [ -d "$d" ]; then cp -a "$d" "$R.tmp/state/"; fi; done
mv "$R.tmp" "$R"
if [ "$2" = 1 ]; then rm -f RivellonRenewed.asi; echo "Mod moved away (copy in $R/state)"; fi
echo "Round open: $(wc -l < "$R/hashes.txt") files listed, $(du -sh "$R/state" | cut -f1) copied"
EOF
    } | remote "$game" "$nomod"
    if [ -n "$probe" ]; then ssh "${opts[@]}" "$host" "cat > ~/'$game'/ddmod_probe.asi" < "$probe"; echo "Probe installed"; fi
    ;;

status)
    { echo "$common"; cat <<'EOF'
running && echo "Game: RUNNING" || echo "Game: not running"
[ -e "$R" ] || { echo "No round open"; exit 0; }
echo "Round open. Changed or missing:"; differs | head -40
echo "New:"; extra | cut -d/ -f1-3 | uniq -c | head -60
EOF
    } | remote "$game"
    ;;

end)
    close=0
    if [ "${1:-}" = --close-game ]; then close=1; shift; fi
    dest=${1:-$(dirname "$repo")/screenshots/deck/round-$(date +%Y%m%d-%H%M%S)}
    { echo "$common"; cat <<'EOF'
[ -e "$R" ] || { echo "No round open"; exit 1; }
if running; then
    [ "$2" = 1 ] || { echo "div.exe is running - close it, or use --close-game"; exit 1; }
    pkill -x div.exe || true
    for i in $(seq 1 15); do running || break; sleep 1; done
    running && { echo "div.exe does not end - nothing changed"; exit 1; }
    echo "Game closed"
fi
EOF
    } | remote "$game" "$close"
    mkdir -p "$dest"
    ssh "${opts[@]}" "$host" "cd ~/'$game' && find . -maxdepth 1 \( -name '*.log' -o -name error.txt \) -print0 | tar --null -T - -cf -" | tar -C "$dest" -xf -
    echo "Logs in $dest"
    { echo "$common"; cat <<'EOF'
extra > "$R/new.txt"; differs > "$R/changed.txt"
while IFS= read -r f; do mkdir -p "$R/new/$(dirname "$f")"; mv "$f" "$R/new/$f"; done < "$R/new.txt"
find savegames -mindepth 1 -type d -empty -delete 2>/dev/null || true
while IFS= read -r f; do
    if [ -f "$R/state/$f" ]; then mkdir -p "$(dirname "$f")"; cp -p "$R/state/$f" "$f"; else echo "No copy of $f"; fi
done < "$R/changed.txt"
echo "$(wc -l < "$R/new.txt") new files moved to new/, $(wc -l < "$R/changed.txt") changed files restored"
left=$(differs; extra)
if [ -n "$left" ]; then echo "NOT RESTORED, the round stays open:"; echo "$left"; exit 1; fi
done_=$R-$(date +%Y%m%d-%H%M%S); rm -r "$R/state"; mv "$R" "$done_"
echo "All $(wc -l < "$done_/hashes.txt") files as before. Round closed: $done_"
EOF
    } | remote "$game"
    ;;
*) usage ;;
esac
