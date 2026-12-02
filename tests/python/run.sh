#!/bin/sh
# Types CASE into the python example a line at a time and prints the display
# it ends on, trailing blanks and empty rows dropped.
#     usage: run.sh KONE PYTHON_BIN CASE
#
# The REPL stops a run at any key, so each line waits until its run is done. The display starts
# over once its last row is full, so a case has to fit on one screen.

kone=$1
bin=$2
case=$3

tmp=$(mktemp -d) || exit 1
mkfifo "$tmp/in"
"$kone" -b "$bin" < "$tmp/in" > "$tmp/out" 2>&1 &
pid=$!

{
    while IFS= read -r line || [ -n "$line" ]; do
        printf '%s\n' "$line"
        ms=$(((${#line} + 1) * 60 + 500))
        sleep $((ms / 1000)).$(printf '%03d' $((ms % 1000)))
    done < "$case"
    sleep 1
} > "$tmp/in"

pkill -P $pid > /dev/null 2>&1
kill $pid > /dev/null 2>&1
wait $pid 2> /dev/null

# The last frame, unless the kill cut it short: then the one before.
awk 'BEGIN { RS = "\033\\[3J" } { p = c; c = $0 }
     END { n = gsub(/\n/, "&", c); m = gsub(/\n/, "&", p)
           printf "%s", n >= m ? c : p }' "$tmp/out" |
    sed 's/\x1b\[[0-9;?]*[A-Za-z]//g; s/[[:space:]]*$//' |
    awk 'NF { while (n) { print ""; n-- } print; next } { n++ }'

rm -rf "$tmp"
