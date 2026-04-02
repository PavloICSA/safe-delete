#!/usr/bin/env bash
set -euo pipefail

BIN="/Volumes/D/IT_Projects/safe-delete/safe-rm"

TMP_WORKDIR="$(mktemp -d)"
export HOME="$TMP_WORKDIR/home"
mkdir -p "$HOME"
cd "$TMP_WORKDIR"

echo "== Test 1: File delete & restore =="
echo "hello" > file.txt
"$BIN" file.txt

ID="$(awk -v path="$TMP_WORKDIR/file.txt" '
  $1=="id:" {id=$2}
  $1=="original_path:" {if ($2==path){print id; exit}}
' "$HOME/.safe-trash"/*/meta.txt)"
"$BIN" safe-restore "$ID"

test -f file.txt
grep -q "hello" file.txt

echo "== Test 2: Directory recursive delete & restore =="
mkdir -p dir/sub
echo "data" > dir/sub/a.txt
"$BIN" -r dir

ID="$(awk -v path="$TMP_WORKDIR/dir" '
  $1=="id:" {id=$2}
  $1=="original_path:" {if ($2==path){print id; exit}}
' "$HOME/.safe-trash"/*/meta.txt)"
"$BIN" safe-restore "$ID"

test -f dir/sub/a.txt
grep -q "data" dir/sub/a.txt

echo "== Test 3: Symlink handling =="
echo "target" > real.txt
ln -s real.txt link.txt
"$BIN" link.txt

ID="$(awk -v path="$TMP_WORKDIR/link.txt" '
  $1=="id:" {id=$2}
  $1=="original_path:" {if ($2==path){print id; exit}}
' "$HOME/.safe-trash"/*/meta.txt)"
"$BIN" safe-restore "$ID"

test -L link.txt

echo "== Test 4: Purge older than N days (no-op if everything is fresh) =="
"$BIN" safe-purge 1

echo "All manual tests passed."
rm -rf "$TMP_WORKDIR"
